import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import bpy, restore, save, arrays, np
from audit_uv import overlaps
from stitch import unit

restore("low")
ob = bpy.data.objects["SM_Ovid_Study"]
me = ob.data
xyz, ix, ids = arrays(me)
tri = xyz[ix].astype(float)
ab, ac = (tri[:, 1:] - tri[:, :1]).transpose(1, 0, 2)
area = np.cross(ab, ac)
normal = unit(area)
# Grow a chart only while the projection stays within the stretch threshold.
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
    n = normal[seed]
    batch = [seed]
    for i in batch:
        for j in links[i]:
            if labels[j] < 0 and n @ normal[j] > 0.655:
                labels[j] = k
                batch.append(j)
    axes.append(n)
axes = np.asarray(axes)
u = unit(np.cross(axes, np.where(abs(axes[:, :1]) < 0.9, [1, 0, 0], [0, 1, 0])))
v = np.cross(axes, u)
uv = tri @ np.stack([u, v], 2)[labels]
print("Charts", len(axes), flush=True)


def place(labels, uv):
    # Rotate each projection to minimise its rectangle. Use the same physical
    # scale within an island, with higher density at hands, yoke and embroidery.
    count = labels.max() + 1
    idx = np.argsort(labels)
    starts = np.r_[0, np.flatnonzero(np.diff(labels[idx])) + 1]
    which = labels[idx[starts]]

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
        score = np.prod(delta + 0.16, axis=1)
        select = score < best
        best[select] = score[select]
        angle[select] = a + (np.pi / 2) * (delta[select, 1] > delta[select, 0])
    p = uv @ rot(angle[labels])
    lo, hi = bounds(p)
    dims = hi - lo
    names = [m.name.split("_")[-1] for m in me.materials]
    weight = np.array(
        [
            {
                "Clay": 3.35,
                "Ink": 1.55,
                "Braid": 1.55,
                "Couching": 2.4,
                "Hide": 1.55,
                "Gilt": 2.05,
                "Niello": 1.8,
                "Steel": 1.6,
                "Vermilion": 2.2,
            }.get(n, 1.0)
            for n in names
        ]
    )
    density = np.ones(count)
    density[which] = weight[ids[idx[starts]]]
    high = np.zeros(count)
    high[which] = np.maximum.reduceat(tri[idx, :, 2].max(1), starts)
    # Give more of the atlas to outer cloth and the detailed right side.
    centers = tri[idx[starts]].mean(1)
    right = (centers[:, 1] < -8) & (centers[:, 2] > 89) & (centers[:, 2] < 162)
    visible = (centers[:, 0] > -4) & (centers[:, 2] > 86) & (centers[:, 2] < 162)
    density[which] *= np.where(right, 1.55, np.where(visible, 1.18, 0.85))
    density *= np.where(high < 82, 0.69, np.where(high > 166, 0.65, 1.2))
    density *= np.where(high < 86, 1.0, np.where(dims[:, 0] > 12, 1.0, 1.15))
    density = np.minimum(density, 320 / np.maximum(dims[:, 0], 1e-4))

    # Every isolated chart has a gutter on each side, even at half resolution.
    def pack(scale):
        factors = np.maximum(density * scale, 2 / np.maximum(dims[:, 0], 0.0001))
        factors = np.minimum(factors, 4040 / np.maximum(dims[:, 0], 0.0001))
        box = np.ceil(dims * factors[:, None]).astype(int) + 8
        order = which[np.argsort(-box[which, 1])]
        pos = np.zeros((count, 2))
        x = y = h = 0
        for k in order:
            w, b = box[k]
            if x + w > 4096:
                x = 0
                y += h
                h = 0
            pos[k] = (x + 4, y + 4)
            x += w
            h = max(h, b)
        return y + h, pos, factors

    left, right = 0.0, 32.0
    for _ in range(16):
        mid = (left + right) * 0.5
        if pack(mid)[0] <= 4096:
            left = mid
        else:
            right = mid
    h, pos, factors = pack(left)
    assert h <= 4096 and left > 0
    print("density", left, "charts", len(which), "height", h, flush=True)
    return (
        ((p - lo[labels, None, :]) * factors[labels, None, None] + pos[labels, None, :])
        / 4096
    ).astype("f")


# Split sweeping crescents at natural changes of direction. Without these
# cuts, the empty interior of each curved cord consumes a large rectangle.
def subdivide(labels, uv):
    groups = []
    for _ in range(5):
        idx = np.argsort(labels)
        starts = np.r_[0, np.flatnonzero(np.diff(labels[idx])) + 1]
        areas = np.abs(np.linalg.det(uv[:, 1:] - uv[:, :1])) * 0.5
        a = np.add.reduceat(areas[idx], starts)
        lo = np.minimum.reduceat(uv[idx].min(1), starts, axis=0)
        hi = np.maximum.reduceat(uv[idx].max(1), starts, axis=0)
        groups = np.flatnonzero(
            (np.diff(np.r_[starts, len(idx)]) >= 12)
            & ((hi - lo).max(1) > 5)
            & (a < 0.45 * np.prod(hi - lo, axis=1))
        )
        if not len(groups):
            break
        first = labels.max() + 1
        for offset, k in enumerate(groups):
            js = idx[starts[k] : starts[k + 1] if k + 1 < len(starts) else len(idx)]
            x = uv[js].mean(1)
            _, _, vh = np.linalg.svd(x - x.mean(0), full_matrices=False)
            bbox = np.ptp(uv[js] @ vh.T, axis=(0, 1))
            if a[k] > 0.46 * bbox.prod():
                continue
            val = x @ vh[0]
            labels[js[val > np.median(val)]] = first + offset
    return np.unique(labels, return_inverse=True)[1]


labels = subdivide(labels, uv)
for step in range(4):
    result = place(labels, uv)
    bad = overlaps(result.astype(float))
    print("overlap", bad.sum(), flush=True)
    if not bad.any():
        break
    labels[bad] = labels.max() + 1 + np.arange(bad.sum())
    # Remove conflicted faces from their folded chart and repack.
else:
    raise RuntimeError("chart collision")
layer = me.uv_layers.new(name="Atlas", do_init=False)
me.uv_layers.active = layer
layer.active_render = True
layer.data.foreach_set("uv", result.ravel())
me.update()
print(
    "covered",
    np.abs(np.linalg.det(result[:, 1:] - result[:, :1])).sum() / 2,
    flush=True,
)
save("layout")
