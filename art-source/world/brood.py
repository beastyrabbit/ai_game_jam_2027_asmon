"""Under Relief. The central 40-m arena and the sight line to the ceiling stay open."""

import math
import random
from math import sin, cos, pi
from forms import steps, polar, rect, chamfer
from build_graybox import FACES
from graybox_layout import CAVE, NEST_Z
from mathutils import Vector
from metal import pipe
import kit

D, B, E, F, H = "Erde", "Rinde", "Eihaut", "Nesthaut", "Harzfaden"
PALETTE = {
    D: ((0.08, 0.063, 0.052), 0.48, 0.21, 0),
    B: ((0.165, 0.078, 0.055), 0.37, 0.18, 0),
    E: ((1, 0.33, 0.076), 0.31, 0.03, 0.058),
    F: ((0.217, 0.043, 0.039), 0.21, 0.08, 0),
    H: ((0.46, 0.21, 0.048), 0.17, 0.09, 0),
    "Polster": ((0.019, 0.066, 0.079), 0.33, 0.05, 0),
    "Faser": ((0.15, 0.031, 0.12), 0.37, 0.04, 0),
    "Kiemen": ((0.17, 0.16, 0.11), 0.46, 0.04, 0),
    "Blase": ((0.43, 0.39, 0.24), 0.146, 0.035, 0),
    **{k: kit.PALETTE[k] for k in ("Keramik", "Stein", "Bruchkern", "Altmetall")},
}


def shell(p, material, c, radius, height, seed, tilt=0):
    # Offset each latitudinal ring to make the chambers lean towards the opening.
    k = ((9, 6, 4) if radius > 0.24 else (8, 4, 3))[p.lod]
    rings = []
    for t in steps(k):
        a = 0.025 + t * (pi - 0.05)
        w = radius * sin(a) * (1.02 + 0.12 * cos(a))
        rings.append(
            [
                (
                    c[0] + tilt * t + cos(b) * w * (1 + 0.042 * sin(seed + 5 * b + a)),
                    c[1] + sin(b) * w * (1 + 0.035 * sin(7 * b - a)),
                    c[2] + height * (1 - cos(a)) / 2,
                )
                for b in (j * pi / k for j in range(2 * k))
            ]
        )
    p.solid(rings, material)


def egg(p, x, y, h):
    p.smooth_angle = 68
    r = 0.342 * h
    seed = int(137 * h + 21 * x)
    rng = random.Random(seed)

    def skin(t, a, d=0):
        k = math.sqrt(max(0.0002, 4 * t * (1 - t)))
        R = (
            r
            * k
            * (1.15 - 0.32 * t)
            * (
                0.972
                + 0.076 * sin(a * 5 + 4 * t + seed)
                + 0.027 * cos(a * 7 - t * 9)
                + 0.018 * sin(a * 12 + sin(28 * t))
            )
            + d
        )
        return Vector((x + 0.094 * h * t + R * cos(a), y + 0.034 * sin(3 * t) + R * sin(a), h * t))

    n = (36, 18, 10)[p.lod]
    p.solid([[skin(0.5 - 0.4999 * cos(pi * t), a * 2 * pi / n) for a in range(n)] for t in steps(n // 2)], E)
    for i in range((8, 5, 3)[p.lod]):
        a = i * 2.399
        peak = 0.29 + 0.21 * cos(i * 27 + seed)

        def cuff(t, u):
            return skin(
                0.012 + t * peak,
                a + u * 0.44 * (1 - 0.83 * t) + 0.21 * sin(t * 4 + i),
                0.019 + 0.041 * sin(pi * t) + 0.01 * cos(u * 18),
            )

        p.solid(
            [
                [cuff(t, u) for u in (-1, -0.53, 0, 0.61, 1)]
                + [skin(0.012 + t * peak, a + 0.21 * sin(t * 4 + i), -0.031)]
                for t in steps(p.N)
            ],
            B if i % 2 else F,
        )
    for i in range((11, 7, 4)[p.lod]):
        a = i * 2.399
        height = rng.uniform(0.43, 0.965)
        twist = rng.uniform(-0.88, 0.97)

        def vein(t):
            return a + twist * t + 0.115 * sin(13 * t + a) + 0.036 * sin(37 * t + a)

        times = [0.018 + u * (height - 0.018) for u in steps((19, 10, 5)[p.lod])]
        pipe(
            p,
            F if i % 3 else B,
            [skin(t, vein(t), 0.003) for t in times],
            [h * (0.003 + 0.054 * (1 - t / height) ** 2) for t in times],
            (7, 5, 4)[p.lod],
        )
        if not p.lod:
            for j in range(2):
                start = height * (0.35 + 0.19 * j)
                pipe(
                    p,
                    H if i % 3 == 0 else F,
                    [
                        skin(start + 0.23 * u, vein(start + 0.23 * u) + (-1) ** j * 0.48 * u, 0.002)
                        for u in steps(7)
                    ],
                    [0.002 + 0.006 * (1 - u) for u in steps(7)],
                    4,
                )
            for j in range(2):
                q = skin(rng.uniform(0.15, 0.43), a + rng.uniform(-0.35, 0.35), 0.005)
                s = rng.uniform(0.008, 0.028)
                shell(p, F if j else H, (q.x, q.y, q.z - s), s, s * 1.83, i)
        if i % 2 == 0:
            end = skin(0.11, a)
            path = [
                Vector((x + r * 1.42 * cos(a), y + r * 1.42 * sin(a), 0.018)).lerp(end, t)
                + Vector((0.018 * sin(t * 9), 0, -0.045 * sin(pi * t)))
                for t in steps(6)
            ]
            pipe(p, B, path, [0.016 + 0.037 * t for t in steps(6)], 6)
    p.hulls.append(([(x + u, y + v, z) for z in (0, h * 0.93) for u, v in rect(-r, r, -r, r)], FACES))


def eggs(p):
    for x, y, h in (
        (-0.906, 0.022, 0.94),
        (-0.15, 0.312, 1.4),
        (0.77, 0.12, 1.06),
        (0.15, -0.429, 0.68),
        (1.06, -0.395, 0.46),
        (-0.568, -0.485, 0.363),
    ):
        egg(p, x, y, h)
    rng = random.Random(582)
    for i in range((27, 12, 5)[p.lod]):
        a = i * 2.39
        r = rng.uniform(0.57, 1.05)
        x, y = 1.19 * r * cos(a), 0.87 * r * sin(a)
        h = rng.uniform(0.046, 0.13)
        shell(p, ("Blase", B, "Polster", F)[i % 4], (x, y, -0.015), h * 0.49, h, i)
    for i in range((33, 15, 6)[p.lod]):
        a = i * 2.399
        r = rng.uniform(0.43, 1.08)
        x, y = 1.1 * r * cos(a), 0.8 * r * sin(a)
        pipe(
            p,
            (B, "Polster", F, "Faser")[i % 4],
            [
                (
                    x + 0.24 * t,
                    y + 0.049 * sin(6 * t + a),
                    0.019 + 0.073 * sin(pi * t) ** 0.6 + 0.022 * sin(17 * t + a),
                )
                for t in steps(p.N)
            ],
            [0.009 + 0.036 * sin(t * pi) for t in steps(p.N)],
            6,
        )
    for i in range((24, 12, 4)[p.lod]):
        a = i * 2.399
        pipe(
            p,
            ("Faser", F, H, "Polster")[i % 4],
            [
                (
                    1.28 * (0.18 + t * 0.82) * cos(a + 0.58 * t),
                    0.98 * (0.18 + t * 0.82) * sin(a + 0.58 * t),
                    0.02 + 0.055 * sin(pi * t) + 0.014 * sin(22 * t),
                )
                for t in steps(p.N)
            ],
            [0.012 + 0.031 * (1 - t) for t in steps(p.N)],
            5,
        )


def root(p):
    # Elliptical arch in the YZ plane. Four metres of clearance under the crown.
    for strand in range((7, 4, 2)[p.lod]):
        rows = []
        for t in steps(3 * p.N):
            a = pi * t
            phase = strand * 2.39 + 6 * t
            d = 0.274 if strand else 0
            x = 0.21 * sin(2 * a) + d * sin(phase)
            y = 2.73 * math.copysign(abs(cos(a)) ** 0.45, cos(a)) + d * cos(phase)
            z = 4.68 * sin(a) ** 0.39 + 0.09 * sin(8 * a) + d * sin(phase)
            r = (0.243 if not strand else 0.089) * (1 + 0.23 * sin(12 * t + strand))
            rows.append(
                [
                    (x + r * cos(b), y + r * sin(b) * cos(a), z + r * sin(b) * sin(a))
                    for b in (j * pi / 4 for j in range(8))
                ]
            )
        p.solid(rows, B if strand % 3 != 1 else F)
    for sign in (-1, 1):
        for i in range(4):
            x = -0.17 + 0.19 * i
            p.solid(
                [
                    [(x + dx + off, sign * (y + dy), z) for dx, dy in rect(-r, r, -r, r)]
                    for off, y, z, r in (
                        (-0.86, 2.38, 0.01, 0.05),
                        (-0.57, 2.58, 0.16, 0.12),
                        (-0.17, 2.73, 0.63, 0.17),
                        (0, 2.81, 1.45, 0.09),
                        (0.17, 2.61, 2.77, 0.035),
                    )
                ],
                B,
            )
    for y in (-2.71, 2.71):
        p.hulls.append(([(x, y + dy, z) for z in (0, 4.52) for x, dy in rect(-0.42, 0.42, -0.33, 0.33)], FACES))
    p.hulls.append(([(x, y, z) for z in (4.22, 4.98) for x, y in rect(-0.4, 0.4, -2.62, 2.62)], FACES))


def growth(p):
    p.smooth_angle = 65
    for i in range((38, 15, 5)[p.lod]):
        rng = random.Random(i + 631)
        a, b = rng.uniform(-1, 1), rng.uniform(-0.45, 0.45)
        n = p.N
        q = steps(n)
        pipe(
            p,
            ("Faser", "Polster", "Polster", B)[i % 4],
            [
                (
                    a + 0.57 * t,
                    b + 0.098 * sin(9 * t + i),
                    0.026 + 0.13 * sin(pi * t) ** 2 + 0.048 * cos(11 * t + i),
                )
                for t in q
            ],
            [0.008 + 0.051 * sin(pi * t) ** 0.54 for t in q],
            6,
        )
    for i in range((9, 4, 1)[p.lod]):
        x = 0.84 * sin(i * 9.92)
        y = 0.32 * cos(i * 7.7)
        h = 0.19 + 0.13 * cos(i * 13.9)

        # Gills on the underside of an asymmetric, folded membrane.
        def fan(t, u):
            return (
                x + t * 0.24 * cos(u),
                y + t * 0.29 * sin(u),
                h * (1.07 - 0.43 * t * t) + 0.021 * t * sin(9 * u),
            )

        pipe(p, "Kiemen", [(x, y, 0), (x, y, h * 1.07)], [0.016, 0.036], 6)
        p.solid(
            [
                [
                    (dx, dy, z + dz)
                    for t, dz in ((0.09, 0), (1, 0), (1, 0.011), (0.09, 0.011))
                    for dx, dy, z in [fan(t, -1.7 + 3.4 * v)]
                ]
                for v in steps(p.N * 2)
            ],
            "Kiemen",
        )
        if not p.lod:
            for j in range(10):
                u = -1.65 + j * 0.363
                pipe(p, "Kiemen", [(x, y, h * 0.44), fan(0.58, u), fan(0.98, u)], [0.019, 0.011, 0.003], 4)
    p.box(D, (0, 0, -0.013), (1.85, 0.61, 0.039), collision=True)


def bubbles(p):
    p.smooth_angle = 58
    for i in range((13, 7, 3)[p.lod]):
        r = 0.148 if not i else 0.027 + 0.054 * abs(sin(i * 1.3))
        x, y, _ = polar(0.21 if i else 0, i * 137, 0)
        shell(p, "Blase", (x, y, -0.021), r, r * 2.39, i, 0.035)
    p.box("Polster", (0, 0, 0.014), (0.34, 0.26, 0.081), collision=True)


def shed(p):
    p.smooth_angle = 46
    for j in range((10, 7, 5)[p.lod]):
        t = j / (10, 7, 5)[p.lod]
        w = 0.16 * (0.51 + 0.55 * sin(pi * t))
        x = t - 0.5
        y = 0.14 * sin(4 * t)
        p.solid(
            [
                [
                    (x + dx, y + r * cos(u), 0.037 + 0.81 * r * sin(u))
                    for dx, r in rect(-0.071, 0.058, w - 0.025, w)
                ]
                for u in (q * (pi - 0.37) + 0.19 for q in steps(p.N))
            ],
            B if j % 3 else H,
        )
        if p.lod == 0:
            for s in (-1, 1):
                pipe(
                    p,
                    B,
                    [
                        (x, y + s * w, 0.095),
                        (x - 0.04, y + s * w * 1.31, 0.057),
                        (x - 0.13, y + s * w * 1.7, 0.015),
                    ],
                    [0.014, 0.009, 0.003],
                    5,
                )
    p.box(F, (0, 0.07, 0.031), (0.87, 0.147, 0.05), collision=True)


def web(p):
    p.smooth_angle = 57
    for i in range((15, 8, 4)[p.lod]):
        y = sin(i * 2.43) * 0.84
        h = 0.29 + 1.17 * (0.5 + 0.5 * cos(i * 4.29)) ** 3
        pipe(
            p,
            H,
            [(0.062 * sin(t * 4 + i), y + 0.081 * sin(t * 4), -t * h) for t in steps(9)],
            [0.004 + 0.068 * (1 - t) ** 8 + 0.021 * t**14 for t in steps(9)],
            6,
        )
        if not p.lod:
            pipe(p, H, [(0, y - 0.26 + 0.51 * t, -0.026 - 0.29 * sin(t * pi)) for t in steps(12)], 0.009, 5)
    p.box(H, (0, 0, -0.014), (0.08, 1.66, 0.067), collision=True)


def bulge(p):
    p.smooth_angle = 54
    shell(p, F, (0, 0, -0.06), 0.66, 2.44, 18, 0.14)
    for i in range((21, 11, 4)[p.lod]):
        a = i * 2.399
        q = steps(p.N * 2)
        pipe(
            p,
            (B, F, H)[i % 3],
            [
                (
                    0.14 * t + 0.69 * sin(pi * t) ** 0.64 * cos(a + 0.53 * t),
                    0.69 * sin(pi * t) ** 0.64 * sin(a + 0.53 * t),
                    2.37 * t,
                )
                for t in q
            ],
            [0.013 + 0.05 * sin(pi * t) ** 0.55 for t in q],
            6,
        )
    p.hulls.append(([(x, y, z) for z in (0, 2.32) for x, y in rect(-0.49, 0.62, -0.51, 0.51)], FACES))


def crag(p):
    for i in range((19, 9, 3)[p.lod]):
        a = i * 2.39
        q = steps(p.N * 2)
        pipe(
            p,
            (B, "Faser", "Polster")[i % 3],
            [
                (
                    (1.68 - 0.98 * t) * cos(a + t * 0.71),
                    (2.31 - 0.82 * t) * sin(a + t * 0.71),
                    0.029 + (1.54 + 0.34 * sin(i * 8)) * t * t + 0.064 * sin(19 * t),
                )
                for t in q
            ],
            [0.012 + 0.058 * sin(pi * t) ** 0.6 for t in q],
            6,
        )
    for i in range((26, 9, 4)[p.lod]):
        rng = random.Random(854 + i)
        y = rng.uniform(-1.92, 1.92)
        x = rng.choice((-1, 1)) * rng.uniform(0.72, 1.27)
        h = rng.uniform(0.44, 2.38) * (1 - 0.18 * abs(y))
        w = rng.uniform(0.13, 0.41)
        p.solid(
            [
                [
                    (x + 0.19 * t + u * k, y + v * k + 0.28 * t, h * t * (1 + 0.37 * u))
                    for u, v in chamfer(w, 0.29, 0.094)
                ]
                for t, k in ((-0.02, 1.2), (0.56, 1), (1, 0.35))
            ],
            ("Stein", "Bruchkern", D)[i % 3],
        )
    for i in range((14, 8, 4)[p.lod]):
        rng = random.Random(632 + i)
        y = (i - 1.5) * 0.81 if i < 4 else rng.uniform(-1.72, 1.72)
        x = 0 if i < 4 else rng.uniform(-0.81, 0.81)
        h = (2.18, 3.39, 3.17, 2.59)[i] if i < 4 else rng.uniform(0.26, 1.79)
        outline = [
            (a * rng.uniform(0.81, 1.04), b * rng.uniform(0.81, 1.03))
            for a, b in chamfer(1.09 if i < 4 else 0.49, 0.68, 0.216)
        ]
        rows = [
            [(x + a * s + 0.36 * t, y + b * s - 0.34 * t, t * (h + 0.38 * a - 0.24 * b)) for a, b in outline]
            for s, t in ((1.04, 0), (0.93, 0.26), (0.81, 0.72), (0.59, 0.96), (0.43, 1))
        ]
        for j, row in enumerate(rows):
            if j in (1, 2, 3):
                rows[j] = [
                    (u + rng.uniform(-0.17, 0.17), v + rng.uniform(-0.13, 0.14), z + rng.uniform(-0.18, 0.18))
                    for u, v, z in row
                ]
        p.solid(rows, "Bruchkern" if i % 3 else "Stein")
        p.slots[-1] = "Bruchkern" if i % 2 else "Keramik"
        if p.lod < 2:
            for j in (0, 3, 6):
                pipe(p, "Altmetall", [row[j] for row in rows], 0.019, 5)
    p.hulls.append(
        (
            [
                (u * s + 0.29 * t, v * s, t * 3.5)
                for t, s in ((0, 1), (1, 0.73))
                for u, v in rect(-1.25, 1.25, -2, 2)
            ],
            FACES,
        )
    )


def wall(p, gate=False):
    for i in range((8, 5, 2)[p.lod]):
        a = i * 2.39
        q = steps(p.N * 3)
        pipe(
            p,
            (B, F, B, "Polster")[i % 4],
            [
                (
                    19.31 + 0.24 * sin(19 * t + a) - 11.8 * t * t,
                    1.54 * sin(6 * t + a) + 0.23 * cos(21 * t),
                    7.04 + 12.44 * t + 0.19 * cos(a + t * 16),
                )
                for t in q
            ],
            [0.024 + (0.126 + 0.083 * sin(12 * t + i)) * sin(t * pi) ** 0.54 for t in q],
            7,
        )
    base = 6 if gate else 0
    if gate:
        for y in (-3.28, 3.28):
            p.box("Stein", (20.21, y, 3), (0.91, 0.56, 6), collision=True)
    p.arc("Stein", 20, 20.65, base, 12.16, -10, 10)
    if not gate:
        for i in range((11, 5, 2)[p.lod]):
            q = steps(p.N * 2)
            pipe(
                p,
                (B, "Polster", F)[i % 3],
                [
                    (
                        19.78 + 0.12 * cos(13 * t + i),
                        0.29 * i - 1.42 + 0.69 * sin(7 * t + i * 0.53),
                        t * (5.53 + 1.55 * sin(i * 8)),
                    )
                    for t in q
                ],
                [0.027 + 0.1 * (1 - t) ** 0.4 for t in q],
                6,
            )
    p.lathe("Stein", [(20, 12), (8.44, 20), (8.44, 20.49), (20.65, 12.21)], -10, 10)
    for j in (-1, 1):
        p.arc("Altmetall", 19.92, 20.1, base, 12, j * 8.81, j * 8.81 + 0.28)
    p.wedge(20, 20.65, base, 12, -10, 10)
    p.hulls.append(
        (
            [
                polar(r, a, h + dz)
                for dz in (0, 0.43)
                for r, h, a in ((8.44, 20, -10), (20, 12, -10), (20, 12, 10), (8.44, 20, 10))
            ],
            FACES,
        )
    )


def rib(p):
    for mat, w, offset in (("Keramik", 0.28, 0), ("Altmetall", 0.052, -0.304)):
        # Always below the shell, so both feet and the crown are visible.
        p.solid(
            [
                [
                    (19.22 - 11.35 * t**2 + x + offset, y, 5.63 + 13.96 * (1 - (1 - t) ** 1.11) + t * x)
                    for x, y in chamfer(w, 0.32, min(0.024, w * 0.39))
                ]
                for t in steps(3 * p.N)
            ],
            mat,
        )
    for side in (-1, 1):
        p.solid(
            [
                [
                    (19.14 - 0.42 * t + x, y + side * (0.06 + 2.94 * t**5), 6.69 * sin(t * pi / 2))
                    for x, y in chamfer(0.29 + 0.27 * (1 - t) ** 5, 0.19 + 0.58 * t**6, 0.076)
                ]
                for t in steps(2 * p.N)
            ],
            "Keramik",
        )
        pipe(
            p,
            "Altmetall",
            [(18.81 - 0.42 * t, side * (0.06 + 2.94 * t**5), 6.69 * sin(t * pi / 2)) for t in steps(2 * p.N)],
            0.042,
            6,
        )
    p.wedge(18.47, 19.77, 0, 9, -1, 1)


def infestation(p):
    for i in range((13, 6, 3)[p.lod]):
        a = i * 2.39
        q = steps(p.N * 3)
        pipe(
            p,
            ("Polster", B, F, "Faser")[i % 4],
            [
                (
                    17.79 + 0.14 * sin(a + t * 16),
                    5.63 * (t - 0.5),
                    0.09 + 0.18 * cos(a + t * 16) + 0.085 * sin(t * 12),
                )
                for t in q
            ],
            0.069 + 0.048 * sin(i * 0.9),
            6,
        )
    for i in range((9, 4, 2)[p.lod]):
        q = steps(2 * p.N)
        pipe(
            p,
            H,
            [
                (
                    17.79 - 0.19 * sin(pi * t),
                    -2.55 + 5.1 * t,
                    -0.041 - (0.69 + 0.089 * i) * sin(t * pi) ** 0.75 + 0.064 * cos(19 * t + i),
                )
                for t in q
            ],
            0.013 + 0.003 * i,
            5,
        )
    p.wedge(17.65, 18.02, -0.09, 0.19, -8, 8)


def fall(p):
    # Broken fan of floor plates slumped against the nest.
    rng = random.Random(855)
    for i in range((56, 24, 7)[p.lod]):
        a = i * 137.5
        r = rng.uniform(0.36, 1.58)
        x, y, _ = polar(r, a, 0)
        size = rng.uniform(0.135, 0.61) if i < 9 else rng.uniform(0.048, 0.211)
        h = size * rng.uniform(0.18, 0.56)
        border = [polar(size * rng.uniform(0.57, 1.03), j * 60 + rng.uniform(-16, 16), 0) for j in range(6)]
        p.solid(
            [
                [(x + k * u, 0.59 * y + k * v * 0.71, z + u * 0.36 + v * 0.11) for u, v, _ in border]
                for k, z in ((1, -h), (0.99, h * 0.75), (0.77, h))
            ],
            "Bruchkern",
        )
        p.slots[-1] = ("Stein", "Erde", "Altmetall")[i % 3]
    p.box(D, (0, 0, -0.076), (1.72, 0.8, 0.168), collision=True)


def ring(p):
    rng = random.Random(44)
    for j in range(5):
        a, b = -10 + 4 * j, -6 + 4 * j
        p.solid(
            [
                [
                    polar(
                        14 + x,
                        a + (b - a) * t + (rng.uniform(-0.58, 0.62) if (j, t) in ((0, 0), (4, 1)) else 0),
                        z,
                    )
                    for x, z in chamfer(0.41, 0.38, 0.064)
                ]
                for t in steps(p.N)
            ],
            "Keramik",
        )
        p.slots[-2:] = ["Bruchkern"] * 2
        p.arc("Altmetall", 13.59, 14.4, -0.431, -0.36, a, b)
        p.arc("Altmetall", 13.566, 13.61, -0.389, 0.36, a, a + 0.07)
    for j in range((11, 5, 2)[p.lod]):
        a = rng.uniform(-9.8, 9.8)
        f = rng.uniform(0.36, 2.1)
        pipe(
            p,
            H,
            [polar(13.74, a, -0.31 - t * f) for t in steps(8)],
            [0.006 + 0.061 * (1 - t) ** 5 + 0.016 * t**8 for t in steps(8)],
            6,
        )
    p.wedge(13.55, 14.41, -0.43, 0.38, -10, 10)


def gallery(p):
    p.arc("Stein", 17.84, 20.14, -0.38, 0, -8, 8)
    p.arc("Keramik", 17.78, 17.92, -0.4, -0.06, -8, 8)
    p.arc("Altmetall", 17.73, 17.94, -0.09, 0.035, -8, 8)
    p.wedge(17.78, 20.14, -0.38, 0.03, -8, 8)


def cavefloor(p):
    p.arc("Erde", 0.01, 20.15, -0.39, -0.042, -10, 10)
    for i in range(10):
        r = i * 2 + 0.013
        n = 1 + i // 3
        for j in range(n):
            a = -10 + j * 20 / n
            p.arc("Stein", r, r + 1.979, -0.082, 0, a + 0.038, a + 20 / n - 0.038, p.N // 2)
        if i in (2, 4, 6, 8):
            p.arc("Altmetall", r, r + 0.035, -0.02, 0.002, -10, 10)
    p.wedge(0.01, 20.25, -0.39, 0, -10, 10)


def cap(p):
    p.arc("Stein", 0.01, 8.61, 20, 20.47, 0, 360, 6 * p.N)
    for a in range(0, 360, 20):
        p.wedge(0.01, 8.61, 20, 20.47, a, a + 20)


def niche(p):
    for y in (-3.46, 3.46):
        p.box("Stein", (23, y, 2.51), (6.64, 0.92, 5.1), collision=True)
    p.box("Stein", (23, 0, -0.17), (6.7, 6, 0.34), collision=True)
    p.box("Stein", (23, 0, 5.48), (6.7, 6, 0.96), collision=True)


NAME = "brut"
KIT = {
    "Wurzelbogen": root,
    "Eigruppe": eggs,
    "Ei": lambda p: egg(p, 0, 0, 1.5),
    "Wandwulst": bulge,
    "Brutbelag": growth,
    "Deckungsfels": crag,
    "Haut": shed,
    "Blasen": bubbles,
    "Harzfaeden": web,
    "Hoehlenwand": wall,
    "Durchlass": lambda p: wall(p, True),
    "Gewoelberippe": rib,
    "Ringbruch": ring,
    "Nestgalerie": gallery,
    "Befall": infestation,
    "Bruchsaum": fall,
    "Nestboden": cavefloor,
    "Deckenkappe": cap,
    "Nische": niche,
}
MOTION = {
    "Wandwulst": (0, 4.7, 0.063),
    "Blasen": (2, 2.71, 0.105),
    "Harzfaeden": (2, 3.84, 0.124),
    "Eigruppe": (2, 5.7, 0.018),
    "Ei": (2, 5.1, 0.022),
}


def at(a, r, z=0, t=0):
    x, y, _ = polar(r, a, 0, t)
    return (CAVE[0] + x, CAVE[1] + y, NEST_Z + z)


def layout():
    for k in ("Deckenkappe", "Nische"):
        yield k, at(0, 0), (0, 0, 0)
    for a in range(0, 360, 20):
        rot = (0, 0, a)
        for k in ("Durchlass" if a % 180 == 0 else "Hoehlenwand", "Nestboden"):
            yield k, at(a, 0), rot
        yield "Gewoelberippe", at(a, 0), (0, 0, a + 10)
        if a % 60:
            yield "Nestgalerie", at(a, 0, 7), rot
            yield "Befall", at(a, 0, 7), rot
            yield "Ringbruch", at(a, 0, 12.41 + 0.34 * sin(a)), rot
            yield "Harzfaeden", at(a, 17.74, 7), rot
            yield "Brutbelag", at(a, 18.19, 7), (0, 0, a + 90)
        if a % 180 == 0:
            continue
        yield "Bruchsaum", at(a, 17.1), (0, 0, a + 90)
        yield "Wandwulst", at(a, 19.84), (0, 0, a + 180)
        yield "Brutbelag", at(a, 18.54), (0, 0, a + 90)
        yield "Blasen", at(a, 18.11), (0, 0, a)
    for a in (0, 120, 240):
        yield "Deckungsfels", at(a, 9.75), (0, 0, a)
        for j in range(8):
            b = a + j * 45
            x, y, z = at(a, 9.75)
            u, v, _ = polar(1.43 if j % 4 == 0 else 2.19, b, 0)
            yield "Brutbelag", (x + u, y + v, z), (0, 0, b + 90)
            if j % 2 == 0:
                yield "Bruchsaum", (x + u * 1.1, y + v * 1.1, z), (0, 0, b + 90)
            if j % 2:
                yield "Blasen", (x + u * 1.12, y + v * 1.12, z), (0, 0, b)
                yield "Haut", (x + u * 1.4, y + v * 1.4, z), (0, 0, b + 19)
    for a in (195, 199, 202, 206, 212, 218, 124, 111, 132, 268, 255, 262, 273, 303, 310, 38, 51, 96):
        yield "Brutbelag", at(a, 11.43 + 0.64 * sin(a)), (0, 0, a + 48)
        yield "Blasen", at(a, 11.12 + 0.64 * sin(a)), (0, 0, a)
    for a in (187, 198, 215, 223, 227, 135, 81, 332, 58, 14, 24, 290):
        for i in range(3):
            yield "Bruchsaum", at(a + i * 4, 11.86 + i * 0.83), (0, 0, a + 13 * i)
        yield "Brutbelag", at(a, 12.69), (0, 0, a + 31)
    for a in (45, 135, 225, 315):
        yield "Eigruppe", at(a, 16.75), (0, 0, a - 90)
    for y in (-1.8, 0, 1.8):
        yield "Ei", at(0, 24.1, 0, y), (0, 0, 0)
    yield "Wurzelbogen", at(180, 19.97), (0, 0, 0)


def assemble(scene, parts, layout, mats, folder):
    import common
    import bpy
    import json
    from preview_kit import light
    from mathutils.bvhtree import BVHTree
    from check_graybox import Walker

    verts, faces = [], []
    for key, pos, rot in layout:
        if key in ("Bruchsaum", "Befall", "Haut", "Harzfaeden", "Brutbelag", "Blasen", "Ei"):
            continue
        matrix = kit.pose(pos, rot)
        for vs, fs in parts[key][1]:
            n = len(verts)
            verts.extend(matrix @ Vector(v) for v in vs)
            faces.extend([[n + i for i in f] for f in fs])
    walk = Walker.__new__(Walker)
    walk.bvh = BVHTree.FromPolygons(verts, faces)
    walk.floors, walk.free = {}, {}
    assert walk.sees(at(180, 19, 1.62), at(0, 0, 18))
    for a in (0, 120, 240):
        assert not walk.sees(at(0, 0, 1.64), at(a, 12.5, 1.64))
        assert walk.sees(at(a, 12.5, 0.1), at(a, 12.5, 2))
    for y in (-1.99, 0, 1.99):
        for z in (0.08, 1.8, 4):
            assert walk.sees(at(180, 22, z, y), at(180, 15, z, y))
            assert walk.sees(at(0, 17, z, y), at(0, 26, z, y))
    assert walk.path(at(180, 20), at(0, 0)) and walk.path(at(0, 0), at(0, 25))
    for a in range(0, 360, 10):
        assert walk.sees(at(0, 0, 0.16), at(a, 5.5, 0.16))
    instances = json.loads((folder / "teile.json").read_text())
    for entry, (name, pos, rot) in zip(instances, layout):
        if name in MOTION:
            entry["pivotCm"] = entry["cm"]
            entry["phaseRad"] = round(0.11 * pos[0] + 0.31 * pos[1], 5)
    for obj in scene.objects:
        key = obj.name.split(".")[0]
        if key in MOTION:
            axis, period, amp = MOTION[key]
            phase = round(0.11 * obj.location.x + 0.31 * obj.location.y, 5)
            obj.driver_add(
                "scale", axis
            ).driver.expression = f"1+{amp}*sin((frame-1)*{math.tau / 24 / period}+({phase}))"
    lamps = []
    for a, r, h, power, col, size in [
        (0, 0, 19.72, 5200, (0.59, 0.77, 1), 6),
        (176, 10, 9, 1150, (1, 0.68, 0.39), 5),
        (0, 23, 4, 920, (1, 0.62, 0.35), 2),
    ] + [(a, 16.77, 1.98, 156, (1, 0.47, 0.16), 1.85) for a in (45, 135, 225, 315)]:
        pos = at(a, r, h)
        target = at(a, r * 0.79, 0.35)
        light("AREA", pos, target, col, power, size)
        lamps.append(
            dict(
                cm=[round(v * 100, 3) for v in (pos[0], -pos[1], pos[2])],
                aimCm=[round(v * 100, 3) for v in (target[0], -target[1], target[2])],
                powerW=power,
                colorLinear=col,
                diameterCm=size * 100,
            )
        )
    common.write_json(
        folder / "hoehle.json",
        dict(
            instances=instances,
            motion={
                "SM_Brut_" + k: dict(scaleAxis="XYZ"[ax], periodSeconds=period, amplitude=amp)
                for k, (ax, period, amp) in MOTION.items()
            },
            lights=lamps,
            nonBlocking=[
                "SM_Brut_" + k for k in ("Bruchsaum", "Befall", "Haut", "Harzfaeden", "Brutbelag", "Blasen")
            ],
        ),
    )
    scene.world = bpy.data.worlds.new("Schacht")
    scene.world.color = (0.055, 0.084, 0.093)
    from forms import Part

    fog = common.material("Feuchte Luft", (0.21, 0.23, 0.27))
    tree = fog.node_tree
    out = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
    tree.nodes.remove(next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED"))
    vapor = tree.nodes.new("ShaderNodeVolumeScatter")
    vapor.inputs["Density"].default_value = 0.0042
    vapor.inputs["Anisotropy"].default_value = 0.21
    tree.links.new(vapor.outputs[0], out.inputs["Volume"])
    air = Part(0)
    air.box("Luft", at(0, 0, 10), (43, 43, 21))
    air.object("Nebel", {"Luft": fog})
    common.camera(scene, at(196, 15.38, 1.26), at(0, 0, 5.04), 16.3)


def verify(scene):
    for frame in (1, 41, 97):
        scene.frame_set(frame)
        for obj in scene.objects:
            key = obj.name.split(".")[0]
            if key in MOTION:
                axis, period, amp = MOTION[key]
                expected = 1 + amp * sin(
                    (frame - 1) * math.tau / 24 / period + 0.11 * obj.location.x + 0.31 * obj.location.y
                )
                assert abs(obj.scale[axis] - expected) < 0.00001
    scene.frame_set(1)
