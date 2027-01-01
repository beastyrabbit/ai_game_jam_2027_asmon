"""Soft shells, welt seams and draped hospital blankets, in local bed coordinates."""

from math import cos, exp, sin, tau

from forms import steps
from metal import F, T, block, pipe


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


def blanket(p, base, on_bed):
    p.smooth_angle = 56
    n = (32, 16, 6)[p.lod]
    width = 0.41 if on_bed else 0.415
    drop = 0.219 if on_bed else 0.104

    def point(t, k):
        x = -0.412 + 1.383 * t
        # The lower edge hangs over the frame, with independent folds near the two corners.
        v = k / 10
        y = -width + v * 2 * width
        z = (
            base
            + 0.024
            + 0.011 * cos(19 * t + 2 * v)
            + 0.009 * sin(7 * t + 6 * v)
            + 0.012 * sin(15 * v - 3 * t)
        )
        z += 0.032 * (1 - exp(-((t - 0.42) ** 2 / 0.092 + (v - 0.52) ** 2 / 0.097)))
        z += 0.026 * sin(23 * t + 11 * v) * exp(-((v - 0.12) ** 2 / 0.066)) + 0.011 * sin(21 * v + 7 * t)
        if k < 0:
            y = -width - 0.025 - 0.012 * cos(32 * t)
            z = base - drop + 0.027 * cos(11 * t) + 0.014 * sin(21 * t)
        if k == 10:
            z -= 0.032
        return (x + 0.014 * cos(11 * y + 14 * t), y, z)

    rows = []
    for t in steps(n):
        line = [point(t, k) for k in range(-1, 11)]
        rows.append(
            line
            + [(x, y + 0.016 if i == 0 else y, z - 0.026) for i, (x, y, z) in reversed(list(enumerate(line)))]
        )
    p.solid(rows, F if on_bed else "Rotstoff")
    if p.lod == 2:
        return
    # Fold back the head end over the blanket, following the hollow beneath it.
    turn = []
    for k in range(11):
        row = []
        for t, h in (
            (0, 0.009),
            (-0.008, 0.033),
            (0.004, 0.052),
            (0.046, 0.054),
            (0.116, 0.038),
            (0.119, 0.013),
            (0.04, 0.009),
        ):
            x, y, z = point(t + 0.011 * sin(k * 0.65), k)
            row.append((x, y, z + h))
        turn.append(row)
    p.solid(turn, "Leinen" if on_bed else T)
    for t in (0.878, 0.926):
        rows = []
        for k in range(-1, 11):
            a, b = [point(t + d, k) for d in (-0.011, 0.011)]
            rows.append(
                [
                    (x, y - (0.006 if k < 0 else 0), z + dz)
                    for (x, y, z), dz in ((a, -0.006), (b, -0.006), (b, 0.006), (a, 0.006))
                ]
            )
        p.solid(rows, "Rotstoff" if on_bed else "Leinen")
    if not p.lod:
        pipe(p, "Leinen", [point(t, -1) for t in steps(n)], 0.004, 5)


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
