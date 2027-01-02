"""Orisune masonry, patch and maintenance feed."""

from math import sin, tau

import numpy as np
from forge import grid


def surface(high, key, lod):
    field = np.load(high / (key + ".npy"), mmap_mode="r")
    n = (241, 121, 61, 1537)[lod]
    idx = np.linspace(0, len(field) - 1, n).round().astype(int)
    h = field[np.ix_(idx[::-1], idx)].copy()
    u, v = np.meshgrid(np.linspace(0, 6, n), np.linspace(0, 6, n))
    f = (u - 3, 1.5 - h, v) if key == "Wall" else (u - 3, v - 4.5, h)
    return grid(key, key, np.stack(f, axis=-1), n, n)


def frame(p):
    B = p.box
    for x in (-2.85, 0.485, 2.85):
        for sign in (-1, 1):
            # Two parts of a load-bearing rib fan out toward the missing gallery.
            for mat, off, w, front, depth in [
                ("Stone", 0.008, 0.124, 1.19, 0.385),
                ("Jade", 0.052, 0.044, 1.174, 0.022),
                ("Gold", 0.10, 0.009, 1.165, 0.032),
            ]:
                rows = []
                for i in range(45):
                    u = i / 44
                    end = 1.55 if (x == 0.485 and sign < 0) or (x < 0 and sign > 0) else 1.07
                    if x * sign > 2:
                        end = 0.11
                    d = end * max(0, (u - 0.32) / 0.68) ** 2.4
                    s = x + sign * (off + d)
                    f = front - 0.6 * d - 0.052 * (1 - u) ** 9
                    rows.append(
                        [
                            (s + sign * a, f + b, u * 5.4 - 0.01)
                            for a, b in [
                                (0, 0.02),
                                (min(0.018, w * 0.26), 0),
                                (w - min(0.014, w * 0.26), 0),
                                (w, 0.02),
                                (w, depth),
                                (0, depth),
                            ]
                        ]
                    )
                p.sweep(mat, rows)
        for z, w in [(0.14, 0.46), (0.31, 0.38), (0.42, 0.34)]:
            B("Stone", (x, 1.29, z), (w, 0.51, 0.28 if z == 0.14 else 0.116), 0.022)
            B("Gold", (x, 1.281, z + 0.053), (w + 0.005, 0.51, 0.014))
    for z in (0.12, 0.257, 3.55, 3.64):
        B(
            "Jade" if z in (0.12, 3.55) else "Gold",
            (0, 1.45, z),
            (6, 0.128, 0.21 if z == 0.12 else 0.032),
        )
    for x in (-2.65, 0.72, 2.65):
        B("Gold", (x, -1.5, 0.001), (0.019, 6, 0.007))
    for i in range(2):
        x = -0.076 + i * 0.358
        B("Patch", (x, 1.4435, 2.42), (0.357, 0.163, 0.715), 0.01)
        for t in (1, -1):
            for dz in (0.295, -0.295):
                p.bolt(x + t * 0.134, 1.361, 2.42 + dz, 0.018)
    B("Rim", (0.103, 1.353, 2.42), (0.032, 0.023, 0.70))
    if p.lod < 2:
        for i in range(56):
            z = 2.08 + i * 0.012
            x = 0.103 + 0.0018 * sin(1.37 * i)
            w = 0.016 + 0.002 * sin(i * 1.73)
            p.pipe(
                "Scuff",
                [
                    (x - w, 1.353, z),
                    (x - w * 0.54, 1.343, z + 0.004),
                    (x, 1.339, z + 0.006),
                    (x + 0.54 * w, 1.341, z + 0.004),
                    (x + w, 1.353, z + 0.001),
                ],
                [0.005, 0.008, 0.008 + 0.001 * sin(i), 0.008, 0.005],
                9,
            )
    # Controls, three power runs and bolted saddle clamps.
    B("Paint", (-2.39, 1.33, 2.87), (0.444, 0.29, 0.49), 0.028)
    B("Rim", (-2.39, 1.177, 2.87), (0.393, 0.023, 0.428))
    for i in range(5):
        B("Black", (-2.39, 1.16, 2.91 + i * 0.031), (0.27, 0.025, 0.014))
    for i in range(3):
        x = -2.51 + 0.105 * i
        p.rod("Brass", (x, 1.155, 2.765), (x, 1.12, 2.765), 0.033)
    for i in range(3):
        r = 0.037 - i * 0.006
        pts = []
        for j in range(61):
            t = j / 60
            section = min(3, int(t * 4))
            v = t * 4 - section
            sag = (0.065, 0.104, 0.052, 0.085)[section] * (1 - 0.13 * i)
            pts.append(
                (
                    -2.17 + t * 5.17,
                    1.063 - 0.018 * sin(t * tau * 2) ** 2,
                    2.812 + 0.09 * i - sag * 4 * v * (1 - v),
                )
            )
        p.pipe(["Black", "Cable", "Black"][i], pts, r)
        p.rod(
            "Tool", (-2.18, 1.063, 2.812 + 0.09 * i), (-2.066, 1.063, 2.812 + 0.09 * i), r + 0.015
        )
    B("Paint", (-2.165, 1.15, 2.91), (0.104, 0.254, 0.32))
    for x in (-2.15, -0.88, 0.414, 1.707, 2.94):
        B("Rim", (x, 1.021, 2.90), (0.068, 0.032, 0.361))
        for z in (2.745, 3.052):
            B("Steel", (x, 1.27, z), (0.067, 0.465, 0.038))
            p.bolt(x, 1.007, z, 0.016)
    p.pipe(
        "Cable",
        [
            (-2.397, 1.265, 2.65),
            (-2.397, 1.265, 2.51),
            (-2.35, 1.246, 2.435),
            (-2.174, 1.21, 2.37),
            (-2.12, 1.1, 2.327),
            (-2.12, 0.922, 2.30),
        ],
        0.019,
    )
    for x in (-2.12, -0.44):
        B("Steel", (x, 1.125, 2.293), (0.06, 0.68, 0.069))
        B("Paint", (x, 1.416, 2.31), (0.13, 0.135, 0.22))
    B("Paint", (-1.28, 0.822, 2.284), (1.96, 0.29, 0.135), 0.021)
    B("Black", (-1.28, 0.815, 2.216), (1.915, 0.26, 0.033))
    B("Lamp", (-1.28, 0.808, 2.19), (1.847, 0.173, 0.033), 0.013)
    for i in range(7):
        x = -2.16 + 0.293 * i
        p.pipe(
            "Tool",
            [(x, 0.699, 2.226), (x, 0.699, 2.168), (x, 0.91, 2.168), (x, 0.91, 2.226)],
            0.005,
            8,
        )
    p.light("Task", (-1.28, 0.811, 2.16), (0.79, 0.91, 1), 43, 0.1)


def chips(p, high):
    """Trap angular grains inside the broken lips, following each version of the relief."""
    if p.lod == 2:
        return
    field = np.load(high / "Floor.npy", mmap_mode="r")
    n = (241, 121, 61, 1537)[p.lod]
    idx = np.linspace(0, len(field) - 1, n).round().astype(int)
    h = field[np.ix_(idx[::-1], idx)]
    rng = np.random.default_rng(59)
    for x, y in rng.uniform((0.063, -3.39), (0.721, -2.83), (909, 2)):
        u, v = np.array((x + 3, y + 4.5)) * (n - 1) / 6
        i, j = int(u), int(v)
        a, b = u - i, v - j
        z = (1 - b) * ((1 - a) * h[j, i] + a * h[j, i + 1]) + b * (
            (1 - a) * h[j + 1, i] + a * h[j + 1, i + 1]
        )
        if not -0.037 < z < -0.009:
            continue
        r = rng.uniform(0.0017, 0.0085)
        rows = []
        for elev, w in ((-r - 0.008, 1), (r * 0.34, 0.93), (r * 0.77, 0.49)):
            rows.append(
                [
                    (x + w * r * cx, y + w * r * cy, z + elev + r * rng.uniform(-0.29, 0.29))
                    for cx, cy in (
                        (-0.62, -0.91),
                        (1.2, -0.55),
                        (0.8, 0.57),
                        (-0.21, 1),
                        (-1, 0.36),
                    )
                ]
            )
        p.sweep("Shard", rows)
