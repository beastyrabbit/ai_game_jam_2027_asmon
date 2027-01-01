"""Soft shells, welt seams and draped hospital blankets, in local bed coordinates."""

from math import cos, sin, tau

from folds import blanket
from forms import steps
from metal import T, block, pipe

__all__ = ["blanket", "pillow", "spring_mat"]


def pillow(p, x, z):
    if p.lod == 2:
        block(p, "Leinen", (x, 0, z), (0.43, 0.68, 0.15))
        return
    n = (32, 16)[p.lod]

    def point(a, r, d):
        u, v = cos(a), sin(a)
        u = u / abs(u) ** 0.57 if abs(u) > 1e-6 else 0
        v = v / abs(v) ** 0.57 if abs(v) > 1e-6 else 0
        fold = (0.012 * sin(a * 13 + r * 7) + 0.008 * cos(a * 8 - r * 3)) * r**3
        return (
            x + (0.215 * u + 0.032 * v) * r,
            (0.344 * v - 0.019 * u) * r,
            z + d * (1 - 0.12 * abs(v)) + fold,
        )

    rings = [
        (0.31, -0.069),
        (0.83, -0.053),
        (1, -0.005),
        (1, 0.006),
        (0.9, 0.04),
        (0.61, 0.077),
        (0.32, 0.08),
        (0.17, 0.067),
    ]
    p.solid([[point(i * tau / n, r, d) for i in range(n)] for r, d in rings], "Leinen")
    if not p.lod:
        pipe(p, T, [point(a * tau, 1.008, 0) for a in steps(n)], 0.004, 5)


def spring_mat(p, z, length):
    block(p, T, (0, 0, z), (length, 0.8, 0.142), radius=0.057)
    if not p.lod:
        for side in (-1, 1):
            for dz in (-0.041, 0.041):
                pipe(
                    p,
                    "Leinen",
                    [(x, side * 0.4, z + dz) for x in (-length / 2 + 0.055, length / 2 - 0.055)],
                    0.004,
                    5,
                )
