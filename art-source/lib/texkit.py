"""Procedural surfaces. Every texel knows its place on the model, so cracks,
worn rims and fibres follow the shape. No external images are used.

Output per family: base colour, normal, and ORE (R occlusion, G roughness, B glow).
"""
import numpy as np

import meshkit as mk
from meshkit import facets, fbm, vnoise, voronoi


def srgb(*c):
    return np.array(c, float) / 255.0


def lerp(a, b, t):
    t = np.asarray(t)[..., None] if np.ndim(a) and np.shape(a)[-1:] == (3,) else t
    return a + (b - a) * t


def ss(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def sample_chart(c, a, b):
    """Look up position, tangent, rim distance and along-value at chart coordinates (1D a, 1D b)."""
    cu, cv = c.uv[:, 0, 0], c.uv[..., 1]
    r = np.interp(a, cu, np.arange(len(cu)))
    i = np.minimum(r.astype(int), len(cu) - 2)
    f = r - i
    cols = np.arange(cv.shape[1])
    col = np.empty((len(a), len(b)))
    for k in range(len(a)):
        row = cv[i[k]] * (1 - f[k]) + cv[i[k] + 1] * f[k]
        col[k] = np.interp(b, row, cols)
    j = np.minimum(col.astype(int), cv.shape[1] - 2)
    g = col - j
    I = np.repeat(i[:, None], len(b), 1)
    F = np.repeat(f[:, None], len(b), 1)

    def bil(G):
        w = (F, g) if G.ndim == 2 else (F[..., None], g[..., None])
        return ((G[I, j] * (1 - w[1]) + G[I, j + 1] * w[1]) * (1 - w[0])
                + (G[I + 1, j] * (1 - w[1]) + G[I + 1, j + 1] * w[1]) * w[0])

    T = np.gradient(c.P, axis=0)
    T = T / np.maximum(np.linalg.norm(T, axis=-1, keepdims=True), 1e-9)
    T = bil(T)
    T = T / np.maximum(np.linalg.norm(T, axis=-1, keepdims=True), 1e-9)
    return bil(c.P), T, bil(c.edge), bil(c.extra), col / (cv.shape[1] - 1)


def stretched(P, T, k):
    """Noise domain compressed along the growth direction, which makes fibres."""
    Q = P - P.reshape(-1, 3).mean(0)
    return Q - T * ((Q * T).sum(-1) * (1 - 1.0 / k))[..., None]


def cracks(Q, cell, width, seed, warp=0.35):
    q = Q / cell
    q = q + warp * np.stack([vnoise(q * 1.7, seed + k) for k in (1, 2, 3)], -1)
    f1, f2, cid, _ = voronoi(q, seed)
    return 1 - ss((f2 - f1) * cell, 0, width), cid


# each painter returns colour (sRGB), height in cm, roughness, glow
def paint_shell(c, P, T, e, t, col, A, B):
    s = c.seed
    Qs = stretched(P, T, 2.6)
    Qs = Qs + 0.9 * np.stack([vnoise(P / 2.1, s + k) for k in (61, 62, 63)], -1)
    brk = 0.25 + 0.75 * ss(vnoise(P / 7.0, s + 64), -0.35, 0.35)
    scute, cid = cracks(Qs, 13.0, 0.34, s + 100, 0.10)
    scute = scute * brk
    hair, _ = cracks(stretched(P, T, 3.2) + 0.5 * np.stack([vnoise(P / 1.3, s + k) for k in (65, 66, 67)], -1), 6.0, 0.15, s + 200, 0.12)
    hair = hair * ss(vnoise(P / 9.0, s + 5), -0.05, 0.45)
    fib = fbm(stretched(P, T, 9.0) / 1.1, 3, s + 7)
    big = fbm(P / 17.0, 3, s + 9)
    chip = facets(stretched(P, T, 2.0), 5.0, s + 11)
    chip2 = facets(P, 2.2, s + 12)
    pit1, _, pid, _ = voronoi(P / 1.7, s + 13)
    pits = (1 - ss(pit1, 0.10, 0.26)) * (pid > 0.72)
    rim = e < 0
    wear = np.exp(-np.maximum(e, 0) / 0.55) * ss(vnoise(P / 2.4, s + 21), -0.75, 0.25)
    h = 0.55 * cid + 0.34 * chip + 0.10 * chip2 + 0.12 * fib - 0.42 * scute - 0.14 * hair - 0.16 * pits
    tone = np.clip(0.50 + 0.34 * big + 0.20 * chip + 0.26 * (cid - 0.5) + 0.34 * fib, 0, 1)
    C = lerp(np.broadcast_to(srgb(112, 96, 80), P.shape), srgb(205, 193, 173), tone)
    C = lerp(C, srgb(146, 118, 86), 0.45 * ss(vnoise(P / 8.0, s + 31), 0.1, 0.8))
    grime = np.exp(-np.maximum(e, 0) / 5.0) * 0.28 * ss(vnoise(P / 5.0, s + 33), -0.5, 0.6)
    C = lerp(C, srgb(78, 63, 48), grime)
    C = lerp(C, srgb(44, 34, 26), np.clip(0.88 * scute + 0.6 * hair + 0.75 * pits, 0, 0.92))
    green = ss(vnoise(P / 9.0, s + 41) + 0.5 * vnoise(P / 3.0, s + 42), 0.25, 0.8)
    C = lerp(C, srgb(92, 98, 42), 0.5 * green * (0.35 + 0.65 * scute))
    C = lerp(C, srgb(224, 205, 172), 0.72 * np.clip(wear, 0, 1))
    lay = 0.5 + 0.5 * np.sin(e * 17 + 2.5 * vnoise(P / 2.0, s + 51))
    Cr = lerp(np.broadcast_to(srgb(150, 121, 86), P.shape), srgb(84, 64, 46), 0.65 * lay)
    C = np.where(rim[..., None], Cr, C)
    h = np.where(rim, 0.12 * lay + 0.08 * chip2, h)
    return C, h, 0.66 + 0.14 * scute + 0.10 * fib - 0.10 * wear, 0 * h


def paint_flesh(c, P, T, e, t, col, A, B):
    s = c.seed
    q = stretched(P, T, 5.0) / 3.2
    q = q + 0.35 * np.stack([vnoise(q * 0.6, s + k) for k in (1, 2, 3)], -1)
    ridge = 1 - np.abs(fbm(q, 3, s + 5)) * 2.6
    ridge = np.clip(ridge, -0.6, 1)
    big = fbm(P / 10.0, 3, s + 6)
    fine = fbm(stretched(P, T, 7.0) / 0.8, 2, s + 7)
    chip = facets(P, 4.0, s + 8)
    h = 0.48 * ridge + 0.09 * fine + 0.14 * chip
    k = np.clip(0.34 + 0.34 * ridge + 0.26 * big + 0.12 * fine, 0, 1)
    C = lerp(np.broadcast_to(srgb(62, 48, 38), P.shape), srgb(168, 143, 117), k)
    C = lerp(C, srgb(96, 72, 50), 0.35 * ss(vnoise(P / 6.0, s + 15), 0, 0.7))
    return C, h, 0.60 + 0.16 * (1 - k), 0 * h


def paint_dark(c, P, T, e, t, col, A, B):
    s = c.seed
    ring = np.sin(A * 2 * np.pi / 2.3 + 0.6 * vnoise(P / 4, s))
    n = fbm(P / 2.0, 3, s + 1)
    C = lerp(np.broadcast_to(srgb(20, 18, 18), P.shape), srgb(62, 54, 49), np.clip(0.35 + 0.35 * ring + 0.3 * n, 0, 1))
    return C, 0.13 * ring + 0.05 * n, 0.46 + 0.14 * n, 0 * n


def paint_amber(c, P, T, e, t, col, A, B):
    s = c.seed
    v1, _ = cracks(stretched(P, T, 1.8), 10.0, 0.85, s + 1, 0.3)
    v2, _ = cracks(stretched(P, T, 1.5), 4.6, 0.32, s + 2, 0.35)
    vein = np.clip(v1 + 0.45 * v2, 0, 1)
    depth = fbm(P / 9.0, 3, s + 3)
    x = (P - P.reshape(-1, 3).mean(0))
    hot = np.exp(-((x[..., 0] - 9) ** 2 + 1.6 * x[..., 1] ** 2 + 0.6 * (x[..., 2]) ** 2) / 620.0)
    g = np.clip(0.40 + 0.75 * hot + 0.28 * depth, 0, 1)
    C = lerp(np.broadcast_to(srgb(150, 62, 4), P.shape), srgb(255, 172, 22), g)
    C = lerp(C, srgb(112, 46, 4), 0.78 * vein)
    glow = np.clip((0.24 + 0.76 * g) * (1 - 0.72 * vein), 0.05, 1)
    return C, 0.16 * vein + 0.10 * depth, 0.36 + 0.18 * vein, glow


def paint_eye(c, P, T, e, t, col, A, B):
    f1, f2, cid, _ = voronoi(P / 0.62, c.seed, 0.25)
    b = 1 - ss(f2 - f1, 0.0, 0.25)
    C = lerp(np.broadcast_to(srgb(9, 9, 11), P.shape), srgb(38, 36, 36), b)
    return C, -0.018 * b, 0.16 + 0.25 * b, 0 * b


def paint_fan(c, P, T, e, t, col, A, B):
    s = c.seed
    L = c.size[0]
    y = (col - 0.5) * 2
    warp = 0.10 * vnoise(P / 4.0, s)
    mid = np.exp(-(np.abs(y) / 0.07) ** 2)
    ph = A / L * 9.0 - np.abs(y) * 2.6 + warp
    d = np.abs((ph % 1.0) - 0.5) * 2
    side = ss(d, 0.80, 0.97)
    net, _ = cracks(P, 2.3, 0.26, s + 3, 0.5)
    vein = np.clip(mid + 0.9 * side + 0.45 * net, 0, 1)
    border = np.exp(-np.maximum(e, 0) / 0.8)
    C = lerp(np.broadcast_to(srgb(150, 146, 112), P.shape), srgb(196, 188, 152), np.clip(0.5 + 0.6 * vnoise(P / 7, s + 5), 0, 1))
    C = lerp(C, srgb(74, 58, 40), 0.88 * vein)
    C = lerp(C, srgb(182, 155, 116), 0.85 * border)
    return C, 0.22 * vein + 0.25 * border, 0.55 + 0.1 * vein, 0 * vein


def paint_horn(c, P, T, e, t, col, A, B):
    s = c.seed
    fib = fbm(stretched(P, T, 12.0) / 0.7, 3, s + 1)
    big = fbm(P / 6.0, 2, s + 2)
    chip = facets(stretched(P, T, 3), 3.0, s + 3)
    k = np.clip(ss(t, 0.15, 1.0) + 0.25 * big, 0, 1)
    C = lerp(np.broadcast_to(srgb(205, 184, 150), P.shape), srgb(112, 86, 60), k ** 1.9)
    C = C * (1 + 0.28 * fib + 0.10 * chip)[..., None]
    ring = np.exp(-(((t - 0.05) / 0.07) ** 2))
    C = lerp(C, srgb(70, 54, 40), 0.6 * ring)
    return C, 0.10 * fib + 0.05 * chip, 0.55 + 0.14 * fib, 0 * fib


def paint_moss(c, P, T, e, t, col, A, B):
    s = c.seed
    f1, f2, cid, _ = voronoi(P / 1.25, s)
    tuft = 1 - f1
    n = fbm(P / 3.5, 3, s + 1)
    fine = vnoise(P / 0.35, s + 2)
    k = np.clip(0.34 * tuft + 0.30 * n + 0.24 * fine + 0.22 * (cid - 0.5) + 0.62 * t - 0.12, 0, 1)
    C = lerp(np.broadcast_to(srgb(40, 40, 14), P.shape), srgb(158, 156, 58), k)
    return C, 0.7 * tuft + 0.15 * fine, 0.92 + 0 * n, 0 * n


def paint_core(c, P, T, e, t, col, A, B):
    """Torn inside: ochre to green-amber, deliberately free of red."""
    s = c.seed
    v, cid = cracks(P, 2.6, 0.7, s, 0.5)
    n = fbm(P / 2.2, 3, s + 1)
    k = np.clip(0.5 + 0.5 * n + 0.3 * (cid - 0.5), 0, 1)
    C = lerp(np.broadcast_to(srgb(104, 84, 18), P.shape), srgb(216, 178, 52), k)
    C = lerp(C, srgb(58, 56, 20), 0.8 * v)
    return C, 0.35 * n - 0.3 * v, 0.28 + 0.2 * v, np.clip(0.16 * k * (1 - v), 0, 1)


def paint_shell_in(c, P, T, e, t, col, A, B):
    s = c.seed
    ridge = 1 - np.abs(fbm(stretched(P, T, 6.0) / 3.0, 3, s)) * 2.4
    n = fbm(P / 9.0, 3, s + 1)
    k = np.clip(0.3 + 0.35 * ridge + 0.3 * n, 0, 1)
    C = lerp(np.broadcast_to(srgb(40, 30, 23), P.shape), srgb(122, 97, 72), k)
    C = lerp(C, srgb(190, 165, 130), 0.7 * np.exp(-np.maximum(e, 0) / 0.5))
    return C, 0.25 * ridge, 0.75 + 0 * n, 0 * n


PAINT = {mk.SHELL: paint_shell, mk.FLESH: paint_flesh, mk.DARK: paint_dark, mk.AMBER: paint_amber, mk.EYE: paint_eye,
         mk.FAN: paint_fan, mk.HORN: paint_horn, mk.MOSS: paint_moss, mk.CORE: paint_core, mk.SHELL_IN: paint_shell_in}


def render_atlas(charts, rects, scale, size, painters=PAINT, margin=4):
    """Returns colour, normal (+Y up) and ORE arrays, row 0 at the bottom."""
    col = np.zeros((size, size, 3), np.float32) + 0.25
    nor = np.zeros((size, size, 3), np.float32) + np.array([0.5, 0.5, 1.0], np.float32)
    ore = np.zeros((size, size, 3), np.float32) + np.array([1.0, 0.7, 0.0], np.float32)
    for c in charts:
        x, y, w, h, rot = rects[c.name]
        x0, x1 = int(np.floor(x * size)) - margin, int(np.ceil((x + w) * size)) + margin
        y0, y1 = int(np.floor(y * size)) - margin, int(np.ceil((y + h) * size)) + margin
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, size), min(y1, size)
        px = (np.arange(x0, x1) + 0.5) / size
        py = (np.arange(y0, y1) + 0.5) / size
        gx, gy = np.clip((px - x) / w, 0, 1), np.clip((py - y) / h, 0, 1)
        a, b = (1 - gy, gx) if rot else (gx, gy)
        o = np.argsort(a)
        P, T, e, t, cc = sample_chart(c, a[o], b)
        inv = np.argsort(o)
        P, T, e, t, cc = P[inv], T[inv], e[inv], t[inv], cc[inv]
        A = np.repeat((a * c.size[0])[:, None], len(b), 1)
        Bc = np.repeat((b * c.size[1])[None], len(a), 0)
        C, H, R, G = painters[c.mat](c, P, T, e, t, cc, A, Bc)
        H = H + np.zeros(P.shape[:2])
        d = 1.0 / (scale * c.density)  # centimetres per texel
        ga, gb = np.gradient(H, d)
        # image axes: rotated charts run a downwards and b to the right
        if rot:
            dx, dy = gb, ga
        else:
            dx, dy = ga.T, gb.T
            C, R, G = np.swapaxes(C, 0, 1), (R + 0 * H).T, (G + 0 * H).T
        n = np.stack([-dx, -dy, np.ones_like(dx)], -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        sl = (slice(y0, y1), slice(x0, x1))
        col[sl] = np.clip(C, 0, 1)
        nor[sl] = n * 0.5 + 0.5
        ore[sl][..., 1] = np.clip(R + np.zeros(C.shape[:2]), 0.04, 1)
        ore[sl][..., 2] = np.clip(G + np.zeros(C.shape[:2]), 0, 1)
    return col, nor, ore


def downsample(A, k=2):
    h, w = A.shape[:2]
    return A.reshape(h // k, k, w // k, k, -1).mean((1, 3))
