"""Orisune masonry, patch and maintenance feed."""

from math import sin, tau

import numpy as np
from forge import grid


def surface(high, key, lod):
    field = np.load(high / (key + ".npy"), mmap_mode="r")
    n = (241, 121, 61, 1537)[lod]
    if key == "Wall" and lod == 0:
        u = np.concatenate(
            (
                np.linspace(0, 2.93, 77, endpoint=False),
                np.linspace(2.93, 3.376, 135, endpoint=False),
                np.linspace(3.376, 6, 71),
            )
        )
        v = np.concatenate(
            (
                np.linspace(0, 0.89, 23, endpoint=False),
                np.linspace(0.89, 2.09, 313, endpoint=False),
                np.linspace(2.09, 6, 106),
            )
        )
    elif key == "Floor" and lod != -1:
        # Keep samples on both lips and on the bottom of each narrow joint.
        def axis(pitch):
            main = np.linspace(0, 6, n)
            if lod == 0:
                lo, hi = (3.0, 3.75) if pitch == 0.75 else (1.2, 1.8)
                main = np.r_[
                    main[(main < lo) | (main > hi)],
                    np.linspace(lo, hi, round((hi - lo) / 0.005) + 1),
                ]
            edges = np.arange(0, 6.001, pitch)
            offsets = [-0.010, -0.005, 0, 0.005, 0.010] if lod == 0 else [-0.01, 0, 0.01]
            extra = (edges[:, None] + offsets).ravel()
            return np.unique(np.round(np.clip(np.r_[main, extra], 0, 6), 5))

        u, v = axis(0.75), axis(1.2)
    else:
        u = v = np.linspace(0, 6, n)
    idx = lambda a: np.rint(a * (len(field) - 1) / 6).astype(int)
    u, v = np.meshgrid(u, v)
    if lod == 0:
        # Break up staircase patterns along fractured edges. Preserve joint rows.
        rng = np.random.default_rng(16)
        mask = (
            (u > 2.93) & (u < 3.376) & (v > 0.89) & (v < 2.09)
            if key == "Wall"
            else (u > 3.01) & (u < 3.74) & (v > 1.21) & (v < 1.799)
        )
        u[mask] += rng.uniform(-0.00088, 0.00088, mask.sum())
        v[mask] += rng.uniform(-0.00088, 0.00088, mask.sum())
    h = field[idx(6 - v), idx(u)]
    f = (u - 3, 1.5 - h, v) if key == "Wall" else (u - 3, v - 4.5, h)
    mesh = grid(key, key, np.stack(f, axis=-1), *h.shape)
    mesh.polygons.foreach_set("use_smooth", np.zeros(len(mesh.polygons), dtype=bool))
    return mesh


def frame(p, high):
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
    floor = np.load(high / "Floor.npy", mmap_mode="r")
    for x in (-2.65, 0.72, 2.65):
        # Cut back the inlay on both sides of any section without bearing.
        index = np.rint((x + 3 + np.linspace(-0.0095, 0.0095, 13)) * (len(floor) - 1) / 6).astype(
            int
        )
        section = floor[::-1, index]
        fail = section.min(axis=1) < -0.007
        safe = np.convolve(fail.astype(int), np.ones(25), mode="same") == 0
        edges = np.flatnonzero(np.diff(np.r_[False, safe, False]))
        for i, j in edges.reshape(-1, 2):
            if (j - i) * 6 / len(floor) < 0.083:
                continue
            assert not fail[i:j].any()
            lo, hi = np.array([i, j]) * 6 / len(floor) - 4.5
            B("Gold", (x, (lo + hi) / 2, -0.003), (0.019, hi - lo, 0.012), 0.002)
    for i in range(2):
        x = -0.076 + i * 0.358
        B("Patch", (x, 1.4435, 2.42), (0.357, 0.163, 0.715), 0.01)
        for t in (1, -1):
            for dz in (0.295, -0.295):
                p.bolt(x + t * 0.134, 1.361, 2.42 + dz, 0.018)
    weld(p)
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


def weld(p):
    """Single continuous pool. Both toes enter the surface of the plate."""
    rng = np.random.default_rng(72)
    n = (354, 158, 63, 714)[p.lod]
    rows = []
    for i in range(n):
        t = i / (n - 1)
        z = 2.073 + 0.694 * t
        x = 0.103 + 0.00109 * sin(49 * t) + 0.00058 * sin(192 * t)
        w = 0.011 + 0.00127 * sin(65 * t) + 0.0013 * sin(24 * t) + rng.normal(0, 0.00037)
        row = []
        for j in range(13):
            v = (j - 6) / 6
            wave = sin(512 * t + 1.6 * sin(37 * t) - v * v * 2.7)
            h = (0.0046 + 0.00085 * wave + 0.0007 * sin(91 * t) + rng.normal(0, 0.00018)) * (
                1 - v * v
            ) - 0.00025
            row.append((x + w * v, 1.362 - h, z))
        row.extend([(x + w, 1.365, z), (x - w, 1.365, z)])
        rows.append(row)
    p.sweep("Weld", rows)
    if p.lod < 2:
        for i in range(66):
            x = 0.103 + rng.choice([-1, 1]) * rng.uniform(0.013, 0.045)
            z = rng.uniform(2.07, 2.77)
            r = rng.uniform(0.00055, 0.0024)
            p.pipe(
                "Weld",
                [(x, 1.363, z), (x, 1.3617, z), (x, 1.362 - r * 0.69, z)],
                [r, r * 0.87, r * 0.4],
                8,
            )
