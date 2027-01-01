"""Parametric mesh kit.

Everything is built from regular point grids ("charts"). A chart knows its
surface material, its size in centimetres and its distance to the nearest rim,
so the same data drives geometry, UV layout, textures and every detail level.

Units: centimetres. Axes: +X forward, +Y left, +Z up.
"""
import numpy as np

# Surface materials, also used by texkit
SHELL, FLESH, DARK, AMBER, EYE, FAN, HORN, MOSS, CORE, SHELL_IN = range(10)
MAT_NAMES = ["shell", "flesh", "dark", "amber", "eye", "fan", "horn", "moss", "core", "shell_in"]


# ---------------------------------------------------------------- noise
def _hash(ix, iy, iz, seed):
    h = (ix.astype(np.int64) * 374761393 + iy.astype(np.int64) * 668265263
         + iz.astype(np.int64) * 2147483647 + int(seed) * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 16)) * 2246822519) & 0xFFFFFFFF
    return ((h ^ (h >> 15)) & 0xFFFFFF) / float(0xFFFFFF)


def vnoise(p, seed=0):
    """Smooth value noise in -1..1 for points (..., 3)."""
    p = np.asarray(p, float)
    i = np.floor(p).astype(np.int64)
    f = p - i
    f = f * f * f * (f * (f * 6 - 15) + 10)
    r = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (np.where(dx, f[..., 0], 1 - f[..., 0])
                     * np.where(dy, f[..., 1], 1 - f[..., 1])
                     * np.where(dz, f[..., 2], 1 - f[..., 2]))
                r = r + w * _hash(i[..., 0] + dx, i[..., 1] + dy, i[..., 2] + dz, seed)
    return r * 2 - 1


def fbm(p, octaves=4, seed=0, gain=0.5, lac=2.03):
    p = np.asarray(p, float)
    a, s, n = 1.0, 0.0, 0.0
    for o in range(octaves):
        s = s + a * vnoise(p, seed + o * 17)
        n += a
        a *= gain
        p = p * lac + 11.3
    return s / n


def voronoi(p, seed=0, jitter=0.9):
    """Return F1, F2, cell id (0..1) and the vector from the cell point."""
    p = np.asarray(p, float)
    i = np.floor(p).astype(np.int64)
    f1 = np.full(p.shape[:-1], 1e9)
    f2 = np.full(p.shape[:-1], 1e9)
    cid = np.zeros(p.shape[:-1])
    vec = np.zeros(p.shape)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                c = i + np.array([dx, dy, dz])
                o = np.stack([_hash(c[..., 0], c[..., 1], c[..., 2], seed + k) for k in (1, 2, 3)], -1)
                v = p - (c + 0.5 + (o - 0.5) * jitter)
                d = np.sqrt((v * v).sum(-1))
                closer = d < f1
                f2 = np.where(closer, f1, np.minimum(f2, d))
                cid = np.where(closer, _hash(c[..., 0], c[..., 1], c[..., 2], seed + 9), cid)
                vec = np.where(closer[..., None], v, vec)
                f1 = np.where(closer, d, f1)
    return f1, f2, cid, vec


def facets(p, cell, seed=0):
    """Chiselled height: every cell is a randomly tilted flat plane, in -1..1."""
    f1, f2, cid, vec = voronoi(np.asarray(p) / cell, seed)
    a = cid * 6.2831
    b = ((cid * 7919.0) % 1.0) * 2 - 1
    d = np.stack([np.cos(a) * np.sqrt(1 - b * b), np.sin(a) * np.sqrt(1 - b * b), b], -1)
    return np.clip((vec * d).sum(-1) * 1.6, -1, 1)


# ---------------------------------------------------------------- curves
def interp(ctrl, t, mode="smooth"):
    """Interpolate control points along axis 0 at parameters t in 0..1."""
    c = np.asarray(ctrl, float)
    n = len(c)
    t = np.clip(np.asarray(t, float), 0, 1) * (n - 1)
    i = np.minimum(t.astype(int), n - 2)
    f = (t - i).reshape((-1,) + (1,) * (c.ndim - 1))
    p1, p2 = c[i], c[i + 1]
    if mode == "linear" or n == 2:
        return p1 + (p2 - p1) * f
    p0 = np.where((i > 0).reshape(f.shape), c[np.maximum(i - 1, 0)], 2 * p1 - p2)
    p3 = np.where((i < n - 2).reshape(f.shape), c[np.minimum(i + 2, n - 1)], 2 * p2 - p1)
    return 0.5 * (2 * p1 + (p2 - p0) * f + (2 * p0 - 5 * p1 + 4 * p2 - p3) * f ** 2
                  + (3 * p1 - p0 - 3 * p2 + p3) * f ** 3)


def grid_normals(P, closed_v=False):
    if closed_v:
        Q = np.concatenate([P[:, -2:-1], P, P[:, 1:2]], 1)
        dv = Q[:, 2:] - Q[:, :-2]
    else:
        dv = np.gradient(P, axis=1)
    du = np.gradient(P, axis=0)
    n = np.cross(du, dv)
    l = np.linalg.norm(n, axis=-1, keepdims=True)
    bad = l[..., 0] < 1e-6
    n = n / np.maximum(l, 1e-9)
    if bad.any():
        m = n[~bad].mean(0) if (~bad).any() else np.array([0, 0, 1.0])
        rows = n.copy()
        for i, j in zip(*np.where(bad)):
            k = min(max(i, 1), len(P) - 2)
            v = rows[k].mean(0)
            s = np.linalg.norm(v)
            n[i, j] = v / s if s > 1e-3 else m / max(np.linalg.norm(m), 1e-9)
    return n


# ---------------------------------------------------------------- charts
class Chart:
    """A point grid with UV layout in centimetres."""

    def __init__(self, name, P, mat, density=1.0, edge=None, flip=False, seed=0, extra=None):
        self.name, self.P, self.mat = name, np.asarray(P, float), mat
        self.density, self.flip, self.seed = density, flip, seed
        a, b = self.P.shape[:2]
        self.edge = np.full((a, b), 99.0) if edge is None else np.asarray(edge, float)
        self.extra = np.zeros((a, b)) if extra is None else np.asarray(extra, float)
        dv = np.linalg.norm(np.diff(self.P, axis=1), axis=-1)
        cv = np.concatenate([np.zeros((a, 1)), np.cumsum(dv, 1)], 1)
        cv = cv - cv[:, -1:] * 0.5
        du = np.linalg.norm(np.diff(self.P, axis=0), axis=-1)
        cu = np.concatenate([[0], np.cumsum(du.mean(1) * 0.5 + du.max(1) * 0.5)])
        # keep tips from collapsing to zero width in the layout
        uv = np.stack([np.repeat(cu[:, None], b, 1), cv], -1)
        self.uv_min = uv.reshape(-1, 2).min(0)
        self.size = np.maximum(uv.reshape(-1, 2).max(0) - self.uv_min, 0.05)
        self.uv = (uv - self.uv_min) / self.size  # 0..1 inside the chart rectangle

    def faces(self):
        a, b = self.P.shape[:2]
        i = np.arange(a * b).reshape(a, b)
        q = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1).reshape(-1, 4)
        return q[:, ::-1] if self.flip else q


class Piece:
    """One placed chart with its bone weights."""

    def __init__(self, chart, P, weights, mirrored=False, group="body"):
        self.chart, self.P, self.weights = chart, P, weights
        self.mirrored, self.group = mirrored, group


class Surface:
    """Smooth patch through a control grid; the base for plates and moss."""

    def __init__(self, ctrl, umode="smooth", vmode="smooth"):
        self.ctrl, self.umode, self.vmode = np.asarray(ctrl, float), umode, vmode

    def at(self, U, V):
        """Evaluate at matching parameter grids U, V of shape (a, b)."""
        U, V = np.asarray(U, float), np.asarray(V, float)
        a, b = U.shape
        rows = interp(self.ctrl, U.reshape(-1), self.umode)  # (ab, N, 3)
        r = np.moveaxis(rows, 1, 0)
        n = len(r)
        t = np.clip(V.reshape(-1), 0, 1) * (n - 1)
        i = np.minimum(t.astype(int), n - 2)
        f = (t - i)[:, None]
        k = np.arange(a * b)
        p1, p2 = r[i, k], r[i + 1, k]
        if self.vmode == "linear" or n == 2:
            out = p1 + (p2 - p1) * f
        else:
            p0 = np.where((i > 0)[:, None], r[np.maximum(i - 1, 0), k], 2 * p1 - p2)
            p3 = np.where((i < n - 2)[:, None], r[np.minimum(i + 2, n - 1), k], 2 * p2 - p1)
            out = 0.5 * (2 * p1 + (p2 - p0) * f + (2 * p0 - 5 * p1 + 4 * p2 - p3) * f ** 2
                         + (3 * p1 - p0 - 3 * p2 + p3) * f ** 3)
        return out.reshape(a, b, 3)

    def frame(self, U, V, outward):
        P = self.at(U, V)
        e = 0.01
        du = self.at(np.clip(U + e, 0, 1), V) - self.at(np.clip(U - e, 0, 1), V)
        dv = self.at(U, np.clip(V + e, 0, 1)) - self.at(U, np.clip(V - e, 0, 1))
        n = np.cross(du, dv)
        l = np.linalg.norm(n, axis=-1, keepdims=True)
        ok = l[..., 0] > 1e-5
        n = n / np.maximum(l, 1e-9)
        if not ok.all():
            m = n[ok].mean(0)
            n[~ok] = m / np.linalg.norm(m)
        o = np.asarray(outward, float)
        o = o if o.ndim == 1 else o
        ref = (n * o).sum(-1).mean()
        sgn = 1.0 if ref >= 0 else -1.0
        return P, n * sgn, sgn


def rim_distance(P):
    """Distance of every grid point to the outline of the grid."""
    rim = np.concatenate([P[0], P[-1], P[:, 0], P[:, -1]])
    d = np.linalg.norm(P[:, :, None] - rim[None, None], axis=-1)
    return d.min(-1)


def plate(name, ctrl, nu, nv, thick, outward, *, bevel=0.9, jag_v1=0.0, jag_v0=0.0, jag_u0=0.0,
          jag_u1=0.0, seed=1, facet=0.0, facet_cell=14.0, umode="smooth", vmode="smooth",
          density=1.0, in_density=0.45, mat=SHELL, in_mat=SHELL_IN, notches=7, bulge=0.0, vparams=None, v1_fn=None):
    """A solid armour plate: bevelled outer face, rim wall and inner face.

    thick is a number or a function of (u, v). Returns [outer, inner] charts
    and the Surface, so moss can be grown on it.
    """
    S = Surface(ctrl, umode, vmode)
    nu, nv = max(int(nu), 2), max(int(nv), 2)
    lu = np.linalg.norm(np.diff(S.at(np.linspace(0, 1, 9)[:, None], np.full((9, 1), 0.5))[:, 0], axis=0), axis=-1).sum()
    lv = np.linalg.norm(np.diff(S.at(np.full((1, 9), 0.5), np.linspace(0, 1, 9)[None])[0], axis=0), axis=-1).sum()
    bu, bv = min(bevel / max(lu, 1), 0.2), min(bevel / max(lv, 1), 0.2)
    u = np.concatenate([[0], np.linspace(bu, 1 - bu, nu), [1]])
    if vparams is None:
        v = np.concatenate([[0], np.linspace(bv, 1 - bv, nv), [1]])
    else:
        v = np.concatenate([[0], np.clip(np.asarray(vparams, float), bv, 1 - bv), [1]])
    U, V = np.meshgrid(u, v, indexing="ij")

    def rag(t, k):
        x = np.stack([t * notches, np.full_like(t, seed * 3.7 + k), np.zeros_like(t)], -1)
        saw = np.abs(((t * notches * 0.5 + seed * 0.37 + 0.25 * vnoise(x, seed)) % 1.0) * 2 - 1)
        return np.clip(0.55 * saw + 0.45 * (vnoise(x * 2.3, seed + 5) * 0.5 + 0.5), 0, 1)

    v0 = jag_v0 * rag(U, 1)
    v1 = 1 - jag_v1 * rag(U, 2)
    if v1_fn is not None:
        v1 = v1 - v1_fn(U)
    u0 = jag_u0 * rag(V, 3)
    u1 = 1 - jag_u1 * rag(V, 4)
    Uw, Vw = u0 + U * (u1 - u0), v0 + V * (v1 - v0)
    P, N, sgn = S.frame(Uw, Vw, outward)
    th = thick(Uw, Vw) if callable(thick) else np.full(U.shape, float(thick))
    if bulge:
        P = P + N * (bulge * np.sin(np.pi * U) * np.sin(np.pi * V))[..., None]
    if facet:
        P = P + N * (facet * facets(P, facet_cell, seed))[..., None]
    drop = np.zeros(U.shape)
    drop[0], drop[-1], drop[:, 0], drop[:, -1] = 1, 1, 1, 1
    top = P - N * (drop * np.minimum(bevel * 0.8, th * 0.45))[..., None]
    bot = P - N * th[..., None]

    a, b = U.shape
    O = np.zeros((a + 2, b + 2, 3))
    O[1:-1, 1:-1] = top
    O[0, 1:-1], O[-1, 1:-1] = bot[0], bot[-1]
    O[1:-1, 0], O[1:-1, -1] = bot[:, 0], bot[:, -1]
    O[0, 0], O[0, -1], O[-1, 0], O[-1, -1] = bot[0, 0], bot[0, -1], bot[-1, 0], bot[-1, -1]
    e = np.zeros((a + 2, b + 2))
    e[1:-1, 1:-1] = rim_distance(top)
    e[0], e[-1], e[:, 0], e[:, -1] = -1, -1, -1, -1
    flip = sgn < 0
    outer = Chart(name, O, mat, density, e, flip, seed)
    inner = Chart(name + "_in", bot, in_mat, in_density, rim_distance(bot), not flip, seed + 50)
    return [outer, inner], S


def tube(name, path, radii, nu, nv, mat=FLESH, *, up=(0, 0, 1), density=1.0, seed=1, power=2.0,
         close=(True, True), noise=0.0, noise_scale=10.0, ridge=None, pmode="smooth"):
    """Tapered organic tube through path points. radii: (ry, rz) per point."""
    path, radii = np.asarray(path, float), np.asarray(radii, float)
    if radii.ndim == 1:
        radii = np.stack([radii, radii], -1)
    t = np.linspace(0, 1, max(int(nu), 3))
    C = interp(path, t, pmode)
    R = np.maximum(interp(radii, t), 0.02)
    T = np.gradient(C, axis=0)
    T /= np.linalg.norm(T, axis=-1, keepdims=True)
    upv = np.asarray(up, float)
    Y = np.cross(upv, T)
    Y /= np.maximum(np.linalg.norm(Y, axis=-1, keepdims=True), 1e-6)
    Z = np.cross(T, Y)
    if close[0]:
        s = R[0].mean() * 0.55
        C = np.concatenate([[C[0] - T[0] * s], [C[0] - T[0] * s * 0.75], C])
        R = np.concatenate([[R[0] * 0.02], [R[0] * 0.66], R])
        Y, Z, T, t = (np.concatenate([[q[0]], [q[0]], q]) for q in (Y, Z, T, t))
    if close[1]:
        s = R[-1].mean() * 0.55
        C = np.concatenate([C, [C[-1] + T[-1] * s * 0.75], [C[-1] + T[-1] * s]])
        R = np.concatenate([R, [R[-1] * 0.66], [R[-1] * 0.02]])
        Y, Z, T, t = (np.concatenate([q, [q[-1]], [q[-1]]]) for q in (Y, Z, T, t))
    ang = np.linspace(0, 2 * np.pi, max(int(nv), 3) + 1) - np.pi * 0.5  # seam below
    ca, sa = np.cos(ang), np.sin(ang)
    k = (np.abs(ca) ** power + np.abs(sa) ** power) ** (-1.0 / power)
    if ridge is not None:
        k = k * (1 + ridge(ang))
    P = C[:, None] + Y[:, None] * (R[:, None, :1] * (ca * k)[None, :, None]) \
        + Z[:, None] * (R[:, None, 1:] * (sa * k)[None, :, None])
    if noise:
        N = grid_normals(P, True)
        P = P + N * (noise * fbm(P / noise_scale, 3, seed))[..., None]
        P[:, -1] = P[:, 0]
    return Chart(name, P, mat, density, None, False, seed, np.repeat(t[:, None], P.shape[1], 1))


def ellipsoid(name, center, axes, nu, nv, mat, *, density=1.0, seed=1, noise=0.0, noise_scale=8.0):
    """axes: 3 row vectors including their length; the first is the pole axis."""
    A = np.asarray(axes, float)
    th = np.linspace(0, np.pi, max(int(nu), 4))
    ph = np.linspace(0, 2 * np.pi, max(int(nv), 4) + 1) - np.pi * 0.5
    d = np.stack([np.repeat(-np.cos(th)[:, None], len(ph), 1), np.sin(th)[:, None] * np.cos(ph)[None],
                  np.sin(th)[:, None] * np.sin(ph)[None]], -1)
    P = np.asarray(center, float) + d @ A
    if noise:
        P = P + (P - np.asarray(center)) * (noise * fbm(P / noise_scale, 2, seed))[..., None]
        P[:, -1] = P[:, 0]
        P[0], P[-1] = P[0].mean(0), P[-1].mean(0)
    flip = np.linalg.det(A) < 0
    return Chart(name, P, mat, density, None, flip, seed)


def moss_pad(name, S, outward, u0, u1, v0, v1, nu, nv, height=3.0, seed=1, density=0.8, lift=0.0):
    """A lumpy moss cushion that follows a plate surface and sinks in at its rim."""
    u, v = np.linspace(0, 1, max(int(nu), 3)), np.linspace(0, 1, max(int(nv), 3))
    U, V = np.meshgrid(u, v, indexing="ij")
    P, N, sgn = S.frame(u0 + U * (u1 - u0), v0 + V * (v1 - v0), outward)
    r = np.sqrt((2 * U - 1) ** 2 + (2 * V - 1) ** 2)
    wob = vnoise(P / 8.5, seed) * 0.75 + vnoise(P / 4.0, seed + 3) * 0.45
    h = np.clip(0.98 - r + wob * (1.15 - 0.5 * (r > 0.95)), -0.8, 1.0)
    brim = 1 - np.maximum(np.abs(2 * U - 1), np.abs(2 * V - 1))
    h = np.minimum(h, brim * 2.6 - 0.25 + 0.5 * vnoise(P / 3.4, seed + 5))
    h = np.where((U == 0) | (U == 1) | (V == 0) | (V == 1), np.minimum(h, -0.35), h)
    lump = 0.62 + 0.75 * vnoise(P / 4.3, seed + 7)
    P = P + N * (lift + height * np.where(h > 0, np.sqrt(np.maximum(h, 0)) * lump, h))[..., None]
    P = P + np.stack([vnoise(P / 2.2, seed + k) for k in (11, 12, 13)], -1) * 0.7
    return Chart(name, P, MOSS, density, None, sgn < 0, seed, np.clip(h * lump * 1.3, 0, 1))


# ---------------------------------------------------------------- placement
def place(chart, M=None, mirror=False):
    P = chart.P
    if M is not None:
        P = P @ np.asarray(M)[:3, :3].T + np.asarray(M)[:3, 3]
    if mirror:
        P = P * np.array([1, -1, 1.0])
    return P


def frame_matrix(origin, x_axis, up, scale=(1, 1, 1)):
    x = np.asarray(x_axis, float)
    x = x / np.linalg.norm(x)
    y = np.cross(np.asarray(up, float), x)
    y /= np.linalg.norm(y)
    z = np.cross(x, y)
    M = np.eye(4)
    M[:3, 0], M[:3, 1], M[:3, 2] = x * scale[0], y * scale[1], z * scale[2]
    M[:3, 3] = origin
    return M


def pack(charts, size=2048, pad=8):
    """Shelf-pack chart rectangles into the unit square. Returns {name: rect}, texels per cm."""
    def attempt(scale):
        items = []
        for c in charts:
            w, h = c.size * c.density * scale
            rot = h > w
            if rot:
                w, h = h, w
            items.append((h + pad, w + pad, rot, c.name))
        items.sort(key=lambda q: (-q[0], -q[1], q[3]))
        shelves, y, out = [], 0.0, {}
        for h, w, rot, nm in items:
            if w > size:
                return None
            for s in shelves:
                if s[2] + w <= size and h <= s[1]:
                    out[nm] = (s[2], s[0], w - pad, h - pad, rot)
                    s[2] += w
                    break
            else:
                if y + h > size:
                    return None
                shelves.append([y, h, w])
                out[nm] = (0.0, y, w - pad, h - pad, rot)
                y += h
        return out

    lo, hi, best = 0.5, 60.0, None
    for _ in range(26):
        mid = (lo + hi) / 2
        r = attempt(mid)
        if r:
            best, lo = (r, mid), mid
        else:
            hi = mid
    rects, scale = best
    half = pad / 2
    return {k: ((x + half) / size, (y + half) / size, w / size, h / size, rot)
            for k, (x, y, w, h, rot) in rects.items()}, scale


def chart_uv(chart, rect):
    x, y, w, h, rot = rect
    a, b = chart.uv[..., 0], chart.uv[..., 1]
    if rot:
        a, b = b, 1 - a
    return np.stack([x + a * w, y + b * h], -1)
