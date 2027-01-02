"""Felled seams and individually laid bullion threads on the settled garment."""

import numpy as np
from math import pi, tau
from study import grid, high


def unit(p):
    return p / np.maximum(np.linalg.norm(p, axis=-1, keepdims=True), 1e-8)


def refine(p, n=2):
    # Quad subdivision with fixed garment boundary, sampled in pattern space.
    for _ in range(n):
        for axis in (0, 1):
            p = np.swapaxes(p, 0, axis)
            q = np.empty((2 * len(p) - 1, *p.shape[1:]))
            q[1::2] = (p[:-1] + p[1:]) / 2
            q[::2] = p
            q[2:-2:2] = (p[:-2] + 6 * p[1:-1] + p[2:]) / 8
            p = np.swapaxes(q, 0, axis)
    return p


def sample(p, u, v):
    x, y = np.clip(u, 0, 1) * (p.shape[1] - 1), np.clip(v, 0, 1) * (len(p) - 1)
    i, j = (
        np.minimum(x.astype(int), p.shape[1] - 2),
        np.minimum(y.astype(int), len(p) - 2),
    )
    a, b = (x - i)[..., None], (y - j)[..., None]
    return (p[j, i] * (1 - a) + p[j, i + 1] * a) * (1 - b) + (
        p[j + 1, i] * (1 - a) + p[j + 1, i + 1] * a
    ) * b


def normal(p):
    return unit(np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0)))


def cord(path, n, r, m, label="Thread", count=8):
    a = unit(np.gradient(path, axis=0))
    b = unit(np.cross(n, a))
    c = unit(np.cross(a, b))
    t = np.linspace(0, tau, count + 1)[None, :, None]
    return grid(
        label, path[:, None] + r * (np.cos(t) * b[:, None] + np.sin(t) * c[:, None]), m
    )


def run(p, n, r, m, spacing=0.39, twist=False):
    lengths = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=-1))]

    def along(a, t):
        return np.stack([np.interp(t, lengths, k) for k in a.T], -1)

    t = np.linspace(0, lengths[-1], max(12, round(lengths[-1] / spacing) * 12 + 1))
    q = along(p, t)
    z = unit(along(n, t))
    side = unit(np.cross(z, np.gradient(q, axis=0)))
    a = (np.arange(len(t)) * tau / 12)[:, None]
    if twist:
        for i in [0, pi]:
            cord(
                q + r * 0.49 * (side * np.cos(a + i) + z * np.sin(a + i)),
                z,
                r * 0.63,
                m,
                "Twist",
                6,
            )
    else:
        cord(
            q + z * r * (0.05 - 1.6 * np.cos(a)) + 0.46 * r * side * np.sin(a),
            z,
            r,
            m,
            "Back stitch",
            5,
        )


def tapes(p, mats, short):
    f = refine(p, 3)
    n = normal(f)
    # Fold the edge around the facing and close it with two rows of running stitches.
    for path, up, inside in [
        (f[-1], n[-1], f[-6] - f[-1]),
        (f[:, 0], n[:, 0], f[:, 5] - f[:, 0]),
    ]:
        d = unit(inside)
        edge = path + up * 0.04
        rim = np.stack(
            [
                edge - 0.17 * up - 0.055 * d,
                edge - 0.025 * up - 0.09 * d,
                edge + 0.07 * up,
                edge + 0.085 * up + 0.44 * d,
                edge + 0.073 * up + 0.78 * d,
                edge - 0.09 * up + 0.82 * d,
            ],
            1,
        )
        high(grid("Facing", rim, mats["Braid"]), 1)
        run(edge + 0.073 * up + d * 0.085, up, 0.096, mats["Couching"], 0.31, True)
        run(edge + 0.083 * up + d * 0.655, up, 0.041, mats["Pearl"], 0.355)
        run(edge + 0.082 * up + d * 0.44, up, 0.04, mats["Couching"], 0.32)
        cord(edge - 0.133 * up, up, 0.073, mats["Hide"])
    if short:
        for i in range(3):
            off = i * 0.065
            design = np.array(
                [
                    [0.026 + off, 0.07],
                    [0.035 + off, 0.25],
                    [0.12 + off, 0.43],
                    [0.128 + off, 0.61],
                    [0.219 + off, 0.86 - i * 0.064],
                    [0.32 + off, 0.86 - i * 0.064],
                ]
            )
            uv = np.concatenate(
                [
                    np.linspace(a, b, 64, endpoint=False)
                    for a, b in zip(design, design[1:])
                ]
            )
            q = sample(f, *uv.T)
            z = unit(sample(n, *uv.T))
            run(q + 0.09 * z, z, 0.122, mats["Couching"], 0.29, True)
            for u, v in design[[2, 4, 5]]:
                point = sample(f, u, v)
                axis = sample(n, u, v)
                side = unit(np.cross(axis, [0, 1, 0]))
                up = unit(np.cross(axis, side))
                a = np.linspace(0, tau, 22)[:, None]
                rim = np.cos(a) * side + np.sin(a) * up
                grid(
                    "Rivet",
                    np.stack(
                        [
                            point + axis * h + rim * r
                            for h, r in [
                                (-0.09, 0.34),
                                (0.15, 0.43),
                                (0.23, 0.41),
                                (0.31, 0.28),
                                (0.33, 0.015),
                            ]
                        ]
                    ),
                    mats["Gilt"],
                )
                grid(
                    "Pin",
                    np.stack(
                        [
                            point + axis * h + rim * r
                            for h, r in [(0.31, 0.14), (0.363, 0.09), (0.37, 0.001)]
                        ]
                    ),
                    mats["Niello"],
                )


def seams(objs, mats):
    def patch(k, h, w, start=0):
        return refine(
            np.array(
                [
                    v.co[:]
                    for v in objs["Ovid_" + k].data.vertices[start : start + w * h]
                ]
            ).reshape(h, w, 3),
            3,
        )

    for k in ("Stole_R", "Stole_L"):
        p = patch(k, 30, 11)
        n = normal(p) * (-1 if k.endswith("R") else 1)
        for i in (4, -5):
            run(p[:, i] + n[:, i] * 0.22, n[:, i], 0.047, mats["Couching"], 0.37)
        for i in (8, -9):
            run(p[:, i] + n[:, i] * 0.105, n[:, i], 0.076, mats["Couching"], 0.31, True)
    p = patch("Belt", 6, 65)
    for j in (17, 23):
        z = unit(p[j] * [1, 1, 0])
        run(p[j] + z * 0.045, z, 0.052, mats["Braid"], 0.51)
    for k in ("Sleeve_r", "Sleeve_l"):
        p = patch(k, 6, 33, 23 * 33)
        n = normal(p) * (-1 if k.endswith("r") else 1)
        for j in (3, 37):
            run(p[j] + 0.175 * n[j], n[j], 0.074, mats["Couching"], 0.31, True)
        for j in (6, 34):
            run(p[j] + 0.178 * n[j], n[j], 0.048, mats["Pearl"], 0.44)
        o = grid("Cuff lining", p - 0.12 * n, mats["Linen"], k.endswith("r"))
        high(o, 0, 0.146)
        cord(p[0] - 0.031 * n[0], n[0], 0.15, mats["Braid"])
        p = patch(k, 23, 33)
        n = normal(p) * (-1 if k.endswith("r") else 1)
        i = 167
        cord(p[:, i], n[:, i], 0.085, mats["Linen"])
        for j in (i - 2, i + 2):
            run(p[:, j] + 0.04 * n[:, j], n[:, j], 0.033, mats["Pearl"], 0.27)
