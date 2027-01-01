"""Recovered fragments of the same porcelain and glass. Keep the lanes clear."""

import math
import random
from forms import rect, polar
from build_graybox import FACES


def rubble(p, seed):
    rng = random.Random(seed)
    for i in range((118, 42, 12)[p.lod]):
        size = (
            rng.uniform(0.72, 1.08) if i < 4 else rng.uniform(0.22, 0.62) if i < 10 else rng.uniform(0.047, 0.285)
        )
        a = rng.uniform(0, 360)
        r = rng.uniform(0.19, 0.89) if i < 10 else rng.uniform(0.44, 2.38)
        x, y, _ = polar(r, a, 0)
        z = max(0.022, (1 - r * 0.94) * 0.57) if i < 10 else 0.014
        sx, sy = rng.uniform(-0.62, 0.65), rng.uniform(-0.38, 0.43)
        n = rng.randrange(5, 9)
        h = size * rng.uniform(0.059, 0.143)
        # A polygonal break line with occasional deep scallops. The original upper
        # skin and the granular core meet on different outlines.
        shape = []
        angle = rng.uniform(0, 360)
        for k in range(n):
            radius = size * rng.uniform(0.71, 1.14)
            u, v, _ = polar(radius, (k + rng.uniform(-0.18, 0.18)) * 360 / n, 0)
            shape.append(polar(u, angle, 0, v * 0.64)[:2])
        border = []
        for k, (u, v) in enumerate(shape):
            a0, b0 = shape[(k + 1) % n]
            border.append((u, v))
            if i < 10:
                for t in (0.19, 0.24, 0.31, 0.43, 0.47, 0.74, 0.92):
                    f = rng.uniform(0.72, 1.01) if 0.22 < t < 0.45 else rng.uniform(0.91, 1.02)
                    border.append(((u + (a0 - u) * t) * f, (v + (b0 - v) * t) * f))
        mat = rng.choice(("Glas", "Stein", "Stein", "Erde", "Rille"))
        rows = []
        for k, dz in ((0.93, -h), (1, 0.16 * h), (0.947, 0.88 * h), (0.908, h)):
            row = []
            for u, v in border:
                f = k + rng.uniform(-0.029, 0.026) if dz < h else k
                variation = rng.uniform(-0.105, 0.082) * h if dz < h else 0
                row.append((x + u * f, y + v * f, z + dz + f * (sx * u + sy * v) + variation))
            rows.append(row)
        if p.lod and i < 10:
            stride = 4 if p.lod == 1 else 8
            rows = [row[::stride] for row in rows]
        if p.lod == 2:
            rows = [rows[0], rows[-1]]
        p.solid(rows, "Bruchkern" if i < 9 else mat)
        p.slots[-1] = mat
        if i < 4:
            for j in (0, 3):
                u, v = shape[j]
                p.beam(
                    "Kante",
                    (x, y, z + h + 0.004),
                    (x + 0.88 * u, y + 0.88 * v, z + h + 0.88 * (sx * u + sy * v)),
                    0.026,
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
    """Buckled sections of a pressure shell, glass shards and exposed torn spars."""
    for i in range(6):
        rng = random.Random(102 + i)
        x = i * 0.548 - 1.42
        shift = rng.uniform(-0.45, 0.29)
        tilt = rng.uniform(-0.22, 0.25)
        apex = 1.38 - 0.29 * abs(x) + rng.uniform(-0.29, 0.17)
        cut = (0.69, 0.39, 0.61, 0.88, 0.57, 0.45)[i]
        twist = (0.03, -0.21, 0.165, -0.095, -0.19, 0.137)[i]

        def shell(t, u, dz=0):
            return (
                x + u + twist * t + 0.04 * math.sin(t * 12 + i),
                shift + 2.18 * (t - 0.5) + tilt * u,
                0.04 + dz + apex * math.sin(math.pi * t) + u * (tilt + twist * 3) + 0.24 * math.sin(t * 5 + i) * t,
            )

        n = (18, 8, 3)[p.lod]
        edge = [(-0.25, -0.052), (-0.23, -0.098), (0.23, -0.098), (0.25, -0.04), (0.24, 0.046), (-0.24, 0.046)]
        rows = []
        for j in range(n + 1):
            t = cut * j / n
            rows.append(
                [
                    shell(t + (rng.uniform(-0.018, 0.022) if j == n else 0), u + rng.uniform(-0.018, 0.018), z)
                    for u, z in edge
                ]
            )
        p.solid(rows, ["Bruchkern", "Rille", "Bruchkern", "Stein", "Splitterglas" if i % 3 else "Stein", "Stein"])
        p.slots[-2:] = ["Bruchkern", "Bruchkern"]
        for side in (-1, 1):
            p.solid(
                [
                    [
                        shell(
                            cut * j / n * (1.025 if side > 0 else 0.927),
                            0.237 * side + u,
                            z + 0.013 * math.sin(56 * j / n + i),
                        )
                        for u, z in rect(-0.019, 0.019, 0.016, 0.076)
                    ]
                    for j in range(n + 1)
                ],
                "Altmetall",
            )
        if p.lod < 2:
            for t in (0.26, cut * 0.89):
                p.beam("Altmetall", shell(t, -0.243, 0.056), shell(t, 0.243, 0.056), 0.033)
            for k in range(4):
                u = rng.uniform(-0.23, 0.23)
                p.beam("Rille", shell(cut - 0.08, u), shell(cut + 0.09, u + 0.05, rng.uniform(-0.05, 0.17)), 0.035)
    # Irregular shatter cones, sharp splinters and a skirt of crumbled stone.
    rng = random.Random(131)
    for j in range((137, 51, 14)[p.lod]):
        a = rng.uniform(0, 360)
        r = rng.uniform(0.33, 1.08)
        x, y, _ = polar(r, a, 0)
        x *= 1.87
        y *= 1.42
        size = rng.uniform(0.22, 0.62) if j < 17 else rng.uniform(0.033, 0.29)
        h = size * rng.uniform(0.21, 0.89)
        n = rng.randint(4, 8)
        border = [
            polar(size * rng.uniform(0.52, 1.03), (k + rng.uniform(-0.26, 0.26)) * 360 / n, 0) for k in range(n)
        ]
        mat = rng.choice(("Erde", "Glas", "Bruchkern", "Stein", "Stein", "Rille"))
        dx = rng.uniform(-0.58, 0.58)
        rows = [
            [(x + k * u + dx * z, y + k * v * 0.71, z + h * rng.uniform(-0.18, 0.18)) for u, v, _ in border]
            for k, z in ((0.97, -h * 0.23), (1, h * 0.28), (0.54, h * 0.82), (0.23, h))
        ]
        p.solid(rows, mat)
        if mat == "Glas" and j < 24:
            p.slots[-1] = "Kante"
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
