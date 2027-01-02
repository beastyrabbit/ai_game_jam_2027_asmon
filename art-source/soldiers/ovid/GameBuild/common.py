"""Shared helpers for building, baking, verifying and comparing Ovid's Unreal 5.9 game-ready model."""

from pathlib import Path
import sys, json, zlib, struct, bpy, numpy as np

HERE = Path(__file__).resolve().parent
OVID_SRC = HERE.parent
REPO_ROOT = HERE.parents[3]
sys.path[:0] = [str(OVID_SRC), str(OVID_SRC.parent), str(REPO_ROOT / "art-source/lib")]

LOCAL_STORE = Path.home() / ".local/share/down-comes-heaven/modelle"
MASTER_BLEND = LOCAL_STORE / "ovid-master-3bd3cf6/Ovid_Master.blend"
WORK_DIR = LOCAL_STORE / "ovid-game-3bd3cf6"
EXPORT_DIR = REPO_ROOT / "art-source/export/ovid-game"
SHARED_DIR = EXPORT_DIR / "shared"


def ensure_dirs():
    WORK_DIR.mkdir(parents=True, exist_ok=True)
    EXPORT_DIR.mkdir(parents=True, exist_ok=True)
    SHARED_DIR.mkdir(parents=True, exist_ok=True)


def get(col, attr, width=1, dtype="f"):
    arr = np.empty((len(col), width), dtype)
    col.foreach_get(attr, arr.ravel())
    return arr if width > 1 else arr.ravel()


def arrays(me):
    xyz = get(me.vertices, "co", 3)
    ix = get(me.loops, "vertex_index", 1, "i").reshape(-1, 3)
    ids = get(me.polygons, "material_index", 1, "i")
    return xyz, ix, ids


def unit(v):
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(n, 1e-12)


def dump_json(path, obj):
    path.write_text(json.dumps(obj, indent=2) + "\n")


def enable_metal():
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    try:
        pr = bpy.context.preferences.addons["cycles"].preferences
        pr.compute_device_type = "METAL"
        pr.get_devices()
        for d in pr.devices:
            d.use = d.type == "METAL"
        sc.cycles.device = "GPU" if any(d.use for d in pr.devices) else "CPU"
    except Exception:
        sc.cycles.device = "CPU"
    print("Cycles bake device:", sc.cycles.device, flush=True)
    return sc.cycles.device


def write_png_gray(path, data):
    def chunk(key, p):
        return struct.pack(">I", len(p)) + key + p + struct.pack(">I", zlib.crc32(key + p))
    h, w = data.shape
    raw = np.pad(np.clip(data[::-1] * 255.0 + 0.5, 0, 255).astype("uint8"), ((0, 0), (1, 0)))
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw.tobytes(), 9))
        + chunk(b"IEND", b"")
    )


def write_png_rgb(path, rgb_u8):
    """Write an HxWx3 uint8 RGB PNG (bottom-to-top Blender convention -> top-to-bottom PNG)."""
    def chunk(key, p):
        return struct.pack(">I", len(p)) + key + p + struct.pack(">I", zlib.crc32(key + p))
    h, w, c = rgb_u8.shape
    assert c == 3
    rows = rgb_u8[::-1].reshape(h, w * 3)
    raw = np.pad(rows, ((0, 0), (1, 0)))
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw.tobytes(), 9))
        + chunk(b"IEND", b"")
    )


def pack_charts(xyz, ix, ids, mat_weights, size=2048, dot_thresh=0.66, gutter=6, density_fn=None):
    """Chart-grow + minimum-area-box UV atlas packer (zero overlaps, stretch < 1.8)."""
    from audit_uv import overlaps

    tri = xyz[ix].astype("d")
    ab, ac = (tri[:, 1:] - tri[:, :1]).transpose(1, 0, 2)
    area = np.cross(ab, ac)
    normal = unit(area)

    links = [[] for _ in ix]
    edges = {}
    for i, (a, b, c) in enumerate(ix.tolist()):
        for u, v in ((a, b), (b, c), (c, a)):
            j = edges.pop((v, u), None)
            if j is None:
                edges[u, v] = i
            elif ids[i] == ids[j]:
                links[i].append(j)
                links[j].append(i)

    labels = np.full(len(ix), -1, int)
    axes = []
    for seed in np.argsort(-np.linalg.norm(area, axis=1)).tolist():
        if labels[seed] >= 0:
            continue
        k = len(axes)
        labels[seed] = k
        n0 = normal[seed]
        batch = [seed]
        for i in batch:
            for j in links[i]:
                if labels[j] < 0 and n0 @ normal[j] > dot_thresh:
                    labels[j] = k
                    batch.append(j)
        axes.append(n0)
    axes = np.asarray(axes)
    u_ax = unit(np.cross(axes, np.where(abs(axes[:, :1]) < 0.9, [1, 0, 0], [0, 1, 0])))
    v_ax = np.cross(axes, u_ax)
    uv = tri @ np.stack([u_ax, v_ax], 2)[labels]

    # Split sweeping crescent charts so empty interiors don't waste atlas space
    for _ in range(5):
        idx = np.argsort(labels)
        starts = np.r_[0, np.flatnonzero(np.diff(labels[idx])) + 1]
        areas = np.abs(np.linalg.det(uv[:, 1:] - uv[:, :1])) * 0.5
        a_sum = np.add.reduceat(areas[idx], starts)
        lo = np.minimum.reduceat(uv[idx].min(1), starts, axis=0)
        hi = np.maximum.reduceat(uv[idx].max(1), starts, axis=0)
        groups = np.flatnonzero(
            (np.diff(np.r_[starts, len(idx)]) >= 12)
            & ((hi - lo).max(1) > 4.0)
            & (a_sum < 0.45 * np.prod(hi - lo, axis=1))
        )
        if not len(groups):
            break
        first = labels.max() + 1
        for offset, k in enumerate(groups):
            js = idx[starts[k] : starts[k + 1] if k + 1 < len(starts) else len(idx)]
            pts = uv[js].mean(1)
            _, _, vh = np.linalg.svd(pts - pts.mean(0), full_matrices=False)
            bbox = np.ptp(uv[js] @ vh.T, axis=(0, 1))
            if a_sum[k] > 0.46 * bbox.prod():
                continue
            val = pts @ vh[0]
            labels[js[val > np.median(val)]] = first + offset
    labels = np.unique(labels, return_inverse=True)[1]

    def place(lbl):
        count = lbl.max() + 1
        idx = np.argsort(lbl)
        starts = np.r_[0, np.flatnonzero(np.diff(lbl[idx])) + 1]
        which = lbl[idx[starts]]

        def bounds(p):
            lo = np.zeros((count, 2))
            hi = lo.copy()
            lo[which] = np.minimum.reduceat(p[idx].min(1), starts, axis=0)
            hi[which] = np.maximum.reduceat(p[idx].max(1), starts, axis=0)
            return lo, hi

        best = np.full(count, np.inf)
        angle = np.zeros(count)

        def rot(a):
            s, c = np.sin(a), np.cos(a)
            return np.stack((c, s, -s, c), -1).reshape((*np.shape(a), 2, 2))

        for a in np.arange(24) * np.pi / 48:
            lo, hi = bounds(uv @ rot(a))
            delta = hi - lo
            score = np.prod(delta + 0.14, axis=1)
            sel = score < best
            best[sel] = score[sel]
            angle[sel] = a + (np.pi / 2) * (delta[sel, 1] > delta[sel, 0])

        p = uv @ rot(angle[lbl])
        lo, hi = bounds(p)
        dims = hi - lo
        density = np.ones(count)
        density[which] = mat_weights[ids[idx[starts]]]
        if density_fn is not None:
            centers = tri[idx[starts]].mean(1)
            density[which] *= density_fn(centers, dims[which])
        density = np.minimum(density, (size * 0.45) / np.maximum(dims[:, 0], 1e-4))

        def pack(scale):
            factors = np.maximum(density * scale, 2.0 / np.maximum(dims[:, 0], 1e-4))
            factors = np.minimum(factors, (size - 2 * gutter - 4) / np.maximum(dims[:, 0], 1e-4))
            box = np.ceil(dims * factors[:, None]).astype(int) + 2 * gutter
            order = which[np.argsort(-box[which, 1])]
            pos = np.zeros((count, 2))
            x = y = h = 0
            for k in order:
                w, b = box[k]
                if x + w > size:
                    x = 0
                    y += h
                    h = 0
                pos[k] = (x + gutter, y + gutter)
                x += w
                h = max(h, b)
            return y + h, pos, factors

        lo_s, hi_s = 0.0, 64.0
        for _ in range(18):
            mid = (lo_s + hi_s) * 0.5
            if pack(mid)[0] <= size:
                lo_s = mid
            else:
                hi_s = mid
        h, pos, factors = pack(lo_s)
        assert h <= size and lo_s > 0, (h, lo_s)
        out = ((p - lo[lbl, None, :]) * factors[lbl, None, None] + pos[lbl, None, :]) / float(size)
        return out.astype("f"), lo_s, h, len(which)

    for step in range(5):
        res, scale, h, ncharts = place(labels)
        bad = overlaps(res.astype(float))
        print(f"  UV pack step {step}: charts={ncharts} height={h}/{size} scale={scale:.2f} overlap={bad.sum()}", flush=True)
        if not bad.any():
            return res
        labels[bad] = labels.max() + 1 + np.arange(bad.sum())
    raise RuntimeError(f"UV chart overlap remained: {bad.sum()}")
