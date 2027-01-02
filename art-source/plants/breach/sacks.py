"""Static cloth relaxation on staggered, sand-filled supports."""

import numpy as np
from numpy import cos, pi, sin

from breach.common import R, grid, material, patch, rng, rock, rod, xyz
from breach.road import slope


def settle(rest, floor, load):
    # Damped membrane with a soft fill constraint and compression by the next row.
    p = rest.copy()
    speed = np.zeros_like(rest)
    springs = []
    for axis in (0, 1):
        lengths = np.linalg.norm(np.diff(rest, axis=axis), axis=-1, keepdims=True)
        springs.append(lengths)
    for _ in range(65):
        force = 0.022 * (rest - p)
        force[..., 2] -= 0.00063 + load
        for axis, length in enumerate(springs):
            d = np.diff(p, axis=axis)
            tension = (
                0.19
                * d
                * (
                    1
                    - length
                    / np.maximum(0.00001, np.linalg.norm(d, axis=-1, keepdims=True))
                )
            )
            f = np.moveaxis(force, axis, 0)
            f[:-1] += np.moveaxis(tension, axis, 0)
            f[1:] -= np.moveaxis(tension, axis, 0)
        speed = 0.73 * speed + force
        p += speed
        p[..., 2] = np.maximum(floor, p[..., 2])
        p[:, 0] = p[:, -1] = (p[:, 0] + p[:, -1]) * 0.5
    return p


def stack(cloth, cord):
    sand = material("Füllsand", (0.52, 0.347, 0.159), 0.9, scale=410, bump=0.002)
    supports = []
    seed = np.random.default_rng(451)
    angles = [R(-0.38, 0.21) for _ in range(7)]
    state = rng.getstate()
    for i, a in enumerate(angles):
        upper = i >= 4
        cx = -3.26 + (i % 4) * 0.615 + 0.28 * upper
        cy = 1.25 - (i % 4) * 0.19 + 0.055 * sin(i * 4)
        u, t = grid(72, 104)
        q = u * 2 * pi
        shape = np.interp(
            t,
            [0, 0.035, 0.12, 0.34, 0.64, 0.79, 0.87, 0.91, 0.94, 1],
            [0.06, 0.59, 0.9, 1, 0.97, 0.84, 0.57, 0.17, 0.14, 0.33],
        )
        # Pleats bunch up at the drawstring, the base seam flattens out.
        wrinkles = (
            0.044 * sin(7 * q + 12 * t + i)
            + 0.022 * cos(13 * q - 9 * t)
            + (0.11 * sin(16 * q + 4 * t) + 0.09 * cos(9 * q - 6 * t)) * t**6
        )
        shape *= 1 + wrinkles
        x = (t - 0.45) * 0.715 + 0.013 * sin(4 * q + i) * (1 - t) ** 5
        y = 0.201 * shape * cos(q) + 0.026 * sin(5 * t + i)
        z = (
            (0.138 + 0.023 * cos(i * 4)) * shape * sin(q)
            + 0.027 * sin(6 * t + i)
            - 0.063 * t**5
        )
        X = cx + x * cos(a) - y * sin(a)
        Y = cy + x * sin(a) + y * cos(a)
        floor = slope(X, Y, 2)
        if upper:
            for sx, sy, sa, sz in supports:
                dx, dy = X - sx, Y - sy
                dist = ((dx * cos(sa) + dy * sin(sa)) / 0.34) ** 4 + (
                    (dy * cos(sa) - dx * sin(sa)) / 0.235
                ) ** 2
                floor = np.maximum(floor, sz - 0.083 * np.minimum(dist, 3))
        else:
            supports.append(
                (cx, cy, a, float(slope(cx, cy, 2)) + 0.162 + 0.023 * cos(i * 4))
            )
        base = float(slope(cx, cy, 2)) + 0.094 + upper * 0.146
        load = (
            0
            if upper
            else 0.0012
            * np.maximum(0, sin(q))
            * np.exp(-(((abs(x) - 0.21) / 0.095) ** 2))
        )
        p = settle(xyz(X, Y, z + base), floor, load)
        tear = ((t - 0.48) / 0.092) ** 2 + (
            (u - 0.444 + 0.022 * sin(28 * t)) / 0.058
        ) ** 2
        patch("Sandsack", p, cloth, u, t, tear > 1 if i == 3 else None)
        rod("Naht", p[:, 36], 0.0018, cord, 4)
        for row in [95, 96, 97]:
            rod("Bindfaden", p[row], 0.0026, cord, 5)
        for k in (-1, 1):
            rod(
                "Knoten",
                [
                    p[96, 36] + xyz(0.05 * f, -0.035 * f, k * 0.025 * f - 0.045 * f * f)
                    for f in np.linspace(0, 1, 16)
                ],
                0.0024,
                cord,
                4,
            )
        if i == 3:
            center = p[50, 32]
            for row, col in np.argwhere((tear > 1) & (tear < 1.38)):
                rod(
                    "Faser",
                    [
                        p[row, col],
                        p[row, col] + xyz(seed.uniform(-0.009, 0.009), -0.006, -0.013),
                    ],
                    0.00058,
                    cord,
                    4,
                )
            # Back the opening with the sand still held inside the fabric.
            patch("Füllung", p + xyz(0, 0.009, -0.005), sand, u, t, tear < 2.1)
            v, w = grid(128, 72)
            angle = 2 * pi * v
            d = w * (
                1
                + 0.11 * sin(5 * angle)
                + 0.047 * cos(11 * angle)
                + 0.026 * sin(23 * angle)
            )
            xx = center[0] + 0.274 * d * cos(angle) + 0.035 * w
            yy = center[1] + 0.017 + 0.32 * d * sin(angle) - 0.106 * w
            zz = (
                slope(xx, yy, 2)
                + 0.157 * (1 - w) ** 1.62
                - 0.013 * w
                + 0.004 * sin(7 * angle) * w
                + seed.normal(0, 0.0017, w.shape)
            )
            patch("Schüttung", xyz(xx, yy, zz), sand, v, w, reverse=True)
            for _ in range(185):
                row, col = seed.integers([20, 0], [72, 128])
                rock(
                    (xx[row, col], yy[row, col], zz[row, col]),
                    (0.004, 0.003, 0.002),
                    sand,
                )
    rng.setstate(state)
