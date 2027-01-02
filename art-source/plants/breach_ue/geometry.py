"""Sample the original parameter grids. Keep shared borders and split UV seams."""

import numpy as np


def read(items, key, width, dtype="f"):
    a = np.empty(len(items) * width, dtype)
    items.foreach_get(key, a)
    return a.reshape(-1, width)


def triangles(q):
    return q[:, [0, 1, 2, 0, 2, 3]].reshape(-1, 3)


def gridmesh(me, step):
    p = read(me.vertices, "co", 3)
    if len(me.loops) == len(me.polygons) * 3:
        return p, read(me.loops, "vertex_index", 1, "i").reshape(-1, 3), None
    q = read(me.loops, "vertex_index", 1, "i").reshape(-1, 4)
    uv = np.zeros((len(p), 2), "f")
    uv[q.ravel()] = read(me.uv_layers.active.data, "uv", 2)
    cols = int(q[0].max() - q[0].min()) - 1
    rows = len(p) // cols
    assert rows * cols == len(p)
    if step == 1:
        return p, triangles(q), uv

    def ticks(n):
        return np.unique(np.r_[np.arange(0, n, step), n - 1])

    y, x = ticks(rows), ticks(cols)
    if me.name.startswith("Scholle"):
        return slab(p, uv, x, y, cols)
    # Keep every fracture and matching edge sample along the outer perimeter.
    if me.name.startswith("Bruchkante"):
        x = np.arange(cols)
    ids = y[:, None] * cols + x
    f = np.arange(ids.size).reshape(ids.shape)[:-1, :-1].ravel()
    faces = f[:, None] + [0, 1, len(x) + 1, len(x)]
    if len(q) < (rows - 1) * (cols - 1):
        keep = np.zeros(len(p), bool)
        keep[q.min(axis=1)] = True
        faces = faces[keep[ids[:-1, :-1].ravel()]]
    if q[0, 0] > q[0, 2]:
        faces = faces[:, ::-1]
    return p[ids.ravel()], triangles(faces), uv[ids.ravel()]


def tube(o, level):
    pts = o.data.splines[0].points
    indices = np.unique(
        np.r_[np.arange(0, len(pts), [1, 2, 3, 6][level]), len(pts) - 1]
    )
    line = read(pts, "co", 4)[indices, :3]
    r = read(pts, "radius", 1)[indices] * o.data.bevel_depth
    tangent = np.gradient(line, axis=0)

    def unit(v):
        return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)

    z = unit(tangent)
    # Transport binormals along the curve without changing frame at vertical bends.
    x = np.empty_like(z)
    last = np.eye(3)[np.argmin(abs(z[0]))]
    for i, d in enumerate(z):
        last = unit(last - d * np.dot(last, d))
        x[i] = last
    y = np.cross(z, x)
    count = [8, 6, 4, 3][level] if r.max() > 0.005 else [5, 4, 3, 3][level]
    a = np.arange(count) * 2 * np.pi / count
    p = line[:, None, :] + r[:, :, None] * (
        np.cos(a)[:, None] * x[:, None, :] + np.sin(a)[:, None] * y[:, None, :]
    )
    k = np.arange((len(line) - 1) * count)
    l = k + 1 - (k % count == count - 1) * count
    return (
        p.reshape(-1, 3),
        triangles(np.stack([k, l, l + count, k + count], axis=1)),
        None,
    )


def distortion(p, uv):
    # For Jacobian singular values s,t this returns s/t+t/s.
    a, b = p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]
    c, d = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    det = np.abs(c[:, 0] * d[:, 1] - c[:, 1] * d[:, 0])
    area = np.linalg.norm(np.cross(a, b), axis=1)
    num = ((a * d[:, 1:] - b * c[:, 1:]) ** 2 + (b * c[:, :1] - a * d[:, :1]) ** 2).sum(
        axis=1
    )
    return num / np.maximum(det * area, 1e-30), det, area


def prepare(p, f, uv):
    p = p.astype("f")
    tri = p[f]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    valid = np.linalg.norm(n, axis=1) > 1e-10
    f = f[valid]
    tri = tri[valid]
    tex = np.zeros((len(f), 3, 2), "f") if uv is None else uv[f].copy()
    ratio, det, _ = distortion(tri, tex)
    fix = (ratio > 16) | (det < 1e-10)
    axis = abs(n[valid]).argmax(axis=1)
    for i in range(3):
        mask = fix & (axis == i)
        tex[mask] = tri[mask][:, :, [(i + 1) % 3, (i + 2) % 3]]
    return p, f, tex


def slab(p, uv, x, y, cols):
    """Fan the outer coarse cells out to all original edge samples."""
    ids = y[:, None] * cols + x
    quads = np.stack([ids[:-1, :-1], ids[:-1, 1:], ids[1:, 1:], ids[1:, :-1]], axis=-1)
    faces = triangles(quads[1:-1, 1:-1].reshape(-1, 4))
    boundary = np.ones(quads.shape[:2], bool)
    boundary[1:-1, 1:-1] = False
    fan = []
    for j, i in np.argwhere(boundary):
        a, b, c, d = quads[j, i]
        ring = [*range(a, b)] if j == 0 else [a]
        ring.extend(range(b, c, cols) if i == len(x) - 2 else [b])
        ring.extend(range(c, d, -1) if j == len(y) - 2 else [c])
        ring.extend(range(d, a, -cols) if i == 0 else [d])
        center = (y[j] + y[j + 1]) // 2 * cols + (x[i] + x[i + 1]) // 2
        fan.extend((r, s, center) for r, s in zip(ring, ring[1:] + ring[:1]))
    used, f = np.unique(np.vstack((faces, fan)), return_inverse=True)
    return p[used], f.reshape(-1, 3), uv[used]
