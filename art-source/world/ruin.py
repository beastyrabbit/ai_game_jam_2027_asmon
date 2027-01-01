"""Recovered fragments of the same porcelain and glass. Keep the lanes clear."""

import math
import random
from forms import rect, polar
from build_graybox import FACES


def rubble(p, seed):
    rng = random.Random(seed)
    # Edge of a collapsed dome panel, glass ribs and splinters.
    for i in range((63, 23, 7)[p.lod]):
        size = 1.45 if i < 3 else 0.88 if i < 8 else rng.uniform(0.12, 0.55)
        a = rng.uniform(0, 360)
        r = rng.uniform(0.17, 0.95) if i < 8 else rng.uniform(0.6, 2.4)
        x, y, _ = polar(r, a, 0)
        z = max(0.01, (1 - r * 0.73) * 0.83) if i < 8 else 0.025
        slope = rng.uniform(-0.45, 0.54) if i < 8 else rng.uniform(-0.13, 0.14)
        h = size * 0.125
        path = [(-0.91, -0.32), (-0.49, -0.46), (0.27, -0.53), (0.89, -0.21), (0.63, 0.39), (-0.32, 0.56)]
        points = [polar(size * u, a + 21, 0, size * v) for u, v in path]
        mat = rng.choice(("Glas", "Stein", "Keramik", "Rille"))
        p.solid(
            [
                [(x + dx * k, y + dy * k, z + dz + slope * dx) for dx, dy, _ in points]
                for dz, k in ((-h, 1), (h, 0.97), (h * 1.25, 0.91))
            ],
            mat,
        )
        if i < 5:
            for j in (0, 2, 4):
                p.beam(
                    "Kante",
                    (x, y, z + h * 1.3),
                    (x + points[j][0], y + points[j][1], z + h * 1.3 + slope * points[j][0]),
                    0.038,
                )
    p.hulls.append(([(x, y, z) for z, w in ((0, 1.42), (0.91, 0.67)) for x, y in rect(-w, w, -w, w)], FACES))


def resin(p):
    # A thin translucent-looking amber curtain clinging to a gallery joint.
    rng = random.Random(351)
    for i in range((28, 13, 5)[p.lod]):
        y = rng.uniform(-1.07, 1.07)
        h = (0.28 + 2.42 * rng.random() ** 3) * (1 - 0.4 * abs(y))
        width = rng.uniform(0.025, 0.088)
        p.solid(
            [
                [(x + dx, y + dy, -h * t) for dx, dy in rect(-r, r, -r, r)]
                for t, x, r in (
                    (0, 0, width * 1.54),
                    (0.14, -0.07, width),
                    (0.38, -0.085, width * 0.32),
                    (0.94, -0.079, width * 0.1),
                    (0.98, -0.079, width * 0.22),
                    (1, -0.079, width * 0.04),
                )
            ],
            "Harz",
        )
    p.box("Harz", (0.04, 0, -0.045), (0.14, 1.83, 0.09), collision=True)


def cracked(p):
    """Radial fractures with a chipped centre. One shallow hull for the whole field."""
    rng = random.Random(871)
    p.box("Rille", (0, 0, -0.15), (4, 4, 0.22), collision=True)
    for i in (-1, 1):
        for j in (-1, 1):
            cx, cy = i + rng.uniform(-0.63, 0.63), j + rng.uniform(-0.6, 0.6)
            path = []
            for side in range(4):
                for f in (-0.99, rng.uniform(-0.64, 0.64)):
                    x, y, _ = polar(0.99, side * 90, 0, f)
                    path.append((i + x, j + y))
            for k, (x, y) in enumerate(path):
                u, v = path[(k + 1) % len(path)]
                t = rng.uniform(0.035, 0.18)
                h = rng.uniform(-0.022, 0.028)
                edge = [
                    (x, y),
                    (u, v),
                    (cx + (u - cx) * t, cy + (v - cy) * t),
                    (cx + (x - cx) * t, cy + (y - cy) * t),
                ]
                gx, gy = sum(a for a, b in edge) / 4, sum(b for a, b in edge) / 4
                p.solid(
                    [
                        [
                            (gx + (a - gx) * w, gy + (b - gy) * w, z + (h if n >= 2 else 0))
                            for n, (a, b) in enumerate(edge)
                        ]
                        for w, z in ((1, -0.085), (0.986, -0.013), (0.94, 0.002))
                    ]
                    if not p.lod
                    else [[(a, b, z) for a, b in edge] for z in (-0.08, h)],
                    "Stein",
                )
    p.hulls[0] = ([(x, y, z) for z in (-0.26, 0) for x, y in rect(-2, 2, -2, 2)], FACES)


def wreck(p):
    # Split cowl from the vault. Each shard follows the same roll, with gaps at the fracture.
    rng = random.Random(102)
    for i in range(7):
        x = i * 0.53 - 1.6
        depth = rng.uniform(0.72, 1.35)
        fall = rng.uniform(-0.08, 0.12)
        for mat, dx, w, thick in (("Stein", 0, 0.25, 0.12), ("Kante", -0.228, 0.023, 0.158)):
            p.solid(
                [
                    [
                        (
                            x + dx + off,
                            depth * (2 * t - 1),
                            0.05 + rise + (1.45 - abs(x) * 0.28) * math.sin(t * 2.67) + fall + t * x * 0.23,
                        )
                        for off, rise in rect(-w, w, -thick, thick)
                    ]
                    for t in (j / p.N for j in range(p.N + 1))
                ],
                mat,
            )
    for i in range(3):
        p.box("Rille", (0.5 - i * 0.46, 0.21, 0.65), (0.1, 0.22, 2.4), 20, 58 - i * 14)
    p.hulls.append(([(x, y, z) for z, w in ((0, 1.85), (1.54, 1.17)) for x, y in rect(-w, w, -0.97, 0.97)], FACES))


def deposits():
    for k, (x, y) in enumerate(
        (
            (-3.1, -14.5),
            (-1, -16),
            (6, -14),
            (13, -9),
            (15, -5),
            (15, 5),
            (13, 9),
            (-7, 12.5),
            (-11, 10),
            (-13, 6),
            (-16, 4),
            (-18, -10),
            (4, 15),
            (0, 16),
            (-20, 6),
            (19, -9),
        )
    ):
        yield ("Bruch" if k % 2 else "Schale"), (x, y, 0), (0, 0, k * 137 % 360)
    for x, y, a in ((-12, 7, 24), (-6, 13, -17), (12, -9, 126), (13, 8, -78), (-2.3, -14, 65), (-15, -12, 28)):
        yield "Absturz", (x, y, 0), (0, 0, a)
    for a in (8, 28, 37, 96, 156, 202, 311):
        yield "Harz", polar(16.89, a, 5.88), (0, 0, a)
