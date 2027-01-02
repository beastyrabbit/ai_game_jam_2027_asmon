"""Shared helpers, zero-overlap UV packer, and real BC1/BC4/BC5 + mip-chain + compact-mesh Deflate-9 estimator."""

from pathlib import Path
import sys, json, zlib, struct, bpy, numpy as np

HERE = Path(__file__).resolve().parent
OVID_SRC = HERE.parent
REPO_ROOT = HERE.parents[3]
sys.path[:0] = [str(OVID_SRC), str(OVID_SRC.parent), str(REPO_ROOT / "art-source/lib")]

LOCAL_STORE = Path.home() / ".local/share/down-comes-heaven/modelle"
MASTER_BLEND = LOCAL_STORE / "ovid-master-3bd3cf6/Ovid_Master.blend"
WORK_DIR = LOCAL_STORE / "ovid-vestments-57b9966"
EXPORT_DIR = REPO_ROOT / "art-source/export/ovid-vestments"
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


def box_downsample_2x(arr):
    h, w = arr.shape[:2]
    h2, w2 = max(1, h // 2), max(1, w // 2)
    if h == 1 and w == 1:
        return arr
    if h >= 2 and w >= 2:
        a = arr[: 2 * h2, : 2 * w2]
        return 0.25 * (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2])
    if h >= 2:
        return 0.5 * (arr[0:2*h2:2, :] + arr[1:2*h2:2, :])
    return 0.5 * (arr[:, 0:2*w2:2] + arr[:, 1:2*w2:2])


def _pad4(arr):
    h, w = arr.shape[:2]
    ph = (4 - h % 4) % 4
    pw = (4 - w % 4) % 4
    if ph or pw:
        pad_spec = ((0, ph), (0, pw)) + ((0, 0),) * (arr.ndim - 2)
        arr = np.pad(arr, pad_spec, mode="edge")
    return arr


def encode_bc1_level(rgb_u8):
    """Fast vectorized real BC1 (DXT1, 8 bytes per 4x4 block) encoder for accurate Deflate-9 size."""
    a = _pad4(rgb_u8).astype(np.float32)
    h, w, _ = a.shape
    blk = a.reshape(h // 4, 4, w // 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 3)
    lo = blk.min(1)
    hi = blk.max(1)
    # RGB565 endpoints
    def to565(c):
        r = np.clip(np.rint(c[:, 0] * 31.0 / 255.0), 0, 31).astype(np.uint16)
        g = np.clip(np.rint(c[:, 1] * 63.0 / 255.0), 0, 63).astype(np.uint16)
        b = np.clip(np.rint(c[:, 2] * 31.0 / 255.0), 0, 31).astype(np.uint16)
        return (r << 11) | (g << 5) | b
    c0 = to565(hi)
    c1 = to565(lo)
    swap = c0 < c1
    c0_f = np.where(swap, c1, c0)
    c1_f = np.where(swap, c0, c1)
    axis = hi - lo
    len2 = np.maximum((axis * axis).sum(1, keepdims=True), 1e-4)
    t = np.clip(((blk - lo[:, None, :]) * axis[:, None, :]).sum(2) / len2, 0.0, 1.0)
    t = np.where(swap[:, None], 1.0 - t, t)
    # 4-color DXT1 palette indices (0=c0, 2=2/3 c0, 3=1/3 c0, 1=c1)
    q = np.rint(t * 3.0).astype(np.uint32)
    lut = np.array([1, 3, 2, 0], dtype=np.uint32)
    idx = lut[q]
    shifts = (np.arange(16, dtype=np.uint32) * 2)[None, :]
    bits = (idx << shifts).sum(1, dtype=np.uint32)
    out = np.empty((len(blk), 8), dtype=np.uint8)
    out[:, 0] = c0_f & 0xFF; out[:, 1] = c0_f >> 8
    out[:, 2] = c1_f & 0xFF; out[:, 3] = c1_f >> 8
    out[:, 4:8] = bits.view(np.uint8).reshape(-1, 4)
    return out.tobytes()


def encode_bc4_level(ch_u8):
    """Fast vectorized real BC4 (8 bytes per 4x4 block) encoder for single-channel height or 1/2 of BC5."""
    a = _pad4(ch_u8).astype(np.float32)
    h, w = a.shape
    blk = a.reshape(h // 4, 4, w // 4, 4).transpose(0, 2, 1, 3).reshape(-1, 16)
    lo = blk.min(1)
    hi = blk.max(1)
    a0 = np.clip(np.rint(hi), 0, 255).astype(np.uint8)
    a1 = np.clip(np.rint(lo), 0, 255).astype(np.uint8)
    span = np.maximum(hi - lo, 1e-4)
    t = np.clip((hi[:, None] - blk) / span[:, None], 0.0, 1.0)
    q = np.rint(t * 7.0).astype(np.uint64)
    lut = np.array([0, 2, 3, 4, 5, 6, 7, 1], dtype=np.uint64)
    idx = lut[q]
    shifts = (np.arange(16, dtype=np.uint64) * 3)[None, :]
    bits = (idx << shifts).sum(1, dtype=np.uint64)
    out = np.empty((len(blk), 8), dtype=np.uint8)
    out[:, 0] = a0
    out[:, 1] = a1
    raw64 = bits.view(np.uint8).reshape(-1, 8)
    out[:, 2:8] = raw64[:, :6]
    return out.tobytes()


def estimate_bc_mips_deflate9(img_u8, fmt):
    """Compute REAL block-compressed full mip-chain (N..1) raw and Deflate-9 byte sizes (BC1, BC4, or BC5)."""
    cur = img_u8.astype(np.float32)
    chunks = []
    while True:
        u8 = np.clip(np.rint(cur), 0, 255).astype(np.uint8)
        if fmt == "BC1":
            chunks.append(encode_bc1_level(u8[:, :, :3]))
        elif fmt == "BC4":
            ch = u8[:, :, 0] if u8.ndim == 3 else u8
            chunks.append(encode_bc4_level(ch))
        elif fmt == "BC5":
            chunks.append(encode_bc4_level(u8[:, :, 0]))
            chunks.append(encode_bc4_level(u8[:, :, 1]))
        else:
            raise ValueError(fmt)
        if cur.shape[0] == 1 and cur.shape[1] == 1:
            break
        cur = box_downsample_2x(cur)
        if fmt == "BC5":
            # Re-normalize normal mips
            xy = cur[:, :, :2] / 127.5 - 1.0
            z = np.sqrt(np.maximum(0.0, 1.0 - np.minimum(0.999, (xy * xy).sum(-1))))
            n = unit(np.stack([xy[:, :, 0], xy[:, :, 1], z], -1))
            cur[:, :, :2] = (n[:, :, :2] * 0.5 + 0.5) * 255.0
    blob = b"".join(chunks)
    comp = zlib.compress(blob, 9)
    return len(blob), len(comp)


def estimate_compact_mesh_deflate9(mesh_objects):
    """Compute compact Unreal-style mesh buffer size (pos f32x3, nrm i8x4, tan i8x4, uv f16x2, idx u32, Deflate-9)."""
    parts = []
    for ob in mesh_objects:
        me = ob.data
        me.calc_tangents()
        xyz = get(me.vertices, "co", 3, "f").astype("<f4")
        ix = get(me.loops, "vertex_index", 1, "i").astype("<u4")
        nrm = np.clip(np.rint(get(me.loops, "normal", 3, "f") * 127.0), -127, 127).astype("i1")
        nrm4 = np.pad(nrm, ((0, 0), (0, 1)))
        tan = np.clip(np.rint(get(me.loops, "tangent", 3, "f") * 127.0), -127, 127).astype("i1")
        sgn = np.rint(get(me.loops, "bitangent_sign", 1, "f") * 127.0).astype("i1")[:, None]
        tan4 = np.hstack([tan, sgn])
        uv = get(me.uv_layers.active.data, "uv", 2, "f").astype("<f2")
        mat = get(me.polygons, "material_index", 1, "i").astype("u1")
        parts.extend([xyz.tobytes(), ix.tobytes(), nrm4.tobytes(), tan4.tobytes(), uv.tobytes(), mat.tobytes()])
    raw = b"".join(parts)
    comp = zlib.compress(raw, 9)
    return len(raw), len(comp)


def pack_charts(xyz, ix, ids, mat_weights, size=2048, dot_thresh=0.56, gutter=2, density_fn=None):
    """Chart-grow + minimum-area-box UV atlas packer (zero overlaps, stretch < 2.0)."""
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
