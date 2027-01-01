"""Lowe, gate watch. Oversize second-hand issue, provisional borrowed name."""

import sys
from math import cos, pi, sin
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "outpost"))
import tailor as t

X, Y, Z, V = t.X, t.Y, t.Z, t.V


def gorget():
    p = t.Piece("LooseCollar", "spine_05")
    angles = t.seq(0, 2 * pi, 54)
    heights = t.seq(0, 1, 13)

    def collar(a, h):
        b = a + (0.11 + 0.17 * h) * (1 - a / pi)
        r = (
            11.4
            + 1.77 * h
            + 0.69 * sin(2 * pi * h + sin(2 * a))
            + 0.31 * sin(7 * a + 0.32)
        )
        z = (
            153.6
            + 8.94 * h
            - (1.4 * cos(a) + 0.98 * cos(2 * a) - 0.97 * sin(3 * a)) * h
        )
        return V((r * cos(b), 1.05 * r * sin(b), z))

    p.grid(
        t.charcoal,
        [[collar(a, h) for a in angles] for h in heights],
        lambda i, j: (i / 8, j / 12),
    )
    p.tube(t.hide, [collar(a, 1) for a in angles], 0.41, 6)
    p.tube(t.drab, [collar(a, 0.968) for a in angles], 0.107, 5)
    for a in (0, 2 * pi):
        p.tube(t.hide, [collar(a, h) for h in heights], 0.35, 6)
    p.finish()


def armour():
    p = t.Piece("Breastplate", "spine_04")

    def coords(y, z, h=0):
        return V((20.55 - 0.018 * y * y - 0.011 * (z - 140) ** 2 + h, y, z))

    ys = [
        -18,
        -17,
        -15,
        -13,
        -10,
        -8,
        -6,
        -5,
        -4,
        -1,
        0,
        1,
        4,
        5,
        6,
        8,
        10,
        13,
        15,
        17,
        18,
    ]

    def ends(y):
        return t.profile(
            [
                (0, 137.35, 154),
                (5, 137.35, 154),
                (6, 136.8, 154),
                (10, 130.3, 154),
                (13, 129.36, 152.94),
                (15, 128.95, 151.8),
                (17, 131.65, 150.5),
                (18, 133.7, 149),
            ],
            abs(y),
        )

    def border(y):
        low, high = ends(y)
        return max(low + 0.31, min(high - 0.35, 147 + 0.52 * y))

    def skin(y, u, upper):
        low, high = ends(y)
        mid = border(y)
        z = t.blend(mid, high, u) if upper else t.blend(low, mid, u)
        return coords(y, z)

    for upper, mat in [(True, t.red), (False, t.cream)]:
        p.grid(mat, [[skin(y, u, upper) for y in ys] for u in t.seq(0, 1, 11)])
    outer = (
        [skin(y, 0, False) for y in ys]
        + [coords(18, z) for z in t.seq(134, 148, 5)]
        + [skin(y, 1, True) for y in reversed(ys)]
        + [coords(-18, z) for z in t.seq(148, 134, 5)]
    )
    outer.append(outer[0])
    p.grid(t.iron, [[q - X * h for q in outer] for h in (1.66, 0)])
    p.tube(t.lining, outer, 0.49, 7)
    p.tube(t.iron, [q - X * 1.35 for q in outer], 0.43, 6)
    for s in (-1, 1):
        for z in (136.5, 141):
            p.grid(
                t.hide,
                [
                    [
                        coords(s * y, z + h, -0.56) - X * 0.18 * (y - 16.5)
                        for y in t.seq(16.5, 20.5, 7)
                    ]
                    for h in (-1.42, 1.42)
                ],
                flip=s < 0,
            )
            t.stud(
                p,
                t.iron,
                coords(s * 17.03, z, 0.06),
                V((1, 0.53 * s, 0)),
                0.48,
                0.21,
                9,
            )
    for y, z in [
        (-15.9, 149),
        (-15.8, 133),
        (-11.8, 132.5),
        (-8, 137.4),
        (-4.3, 151.8),
        (4.3, 151.8),
        (8, 137.4),
        (11.8, 132.5),
        (15.8, 133),
        (15.9, 149),
    ]:
        q = coords(y, z)
        n = V((1, 0.036 * y, 0.022 * (z - 140))).normalized()
        t.stud(p, t.iron, q, n, 0.49, 0.21)
        t.stud(p, t.lining, q + n * 0.21, n, 0.232, 0.13, 7)
    for z in (126.8, 131.9):
        rows = t.seq(-15, 15, 22)
        p.grid(
            t.cream,
            [[coords(y, z + h, -0.61) for y in rows] for h in t.seq(-1, 6.6, 6)],
        )
        p.tube(t.iron, [coords(y, z - 1, -0.57) for y in rows], 0.314, 5)

    # A hand-cut brass tag. Geometry for the lettering, no external font.
    def tag(y, z):
        return coords(y + 7.86, z + 146.56, 1.05)

    for mat, w, h, x in [(t.iron, 5.51, 2.2, -0.25), (t.thread, 5.05, 1.79, 0)]:
        p.grid(mat, [[tag(y, z) + X * x for y in t.seq(-w, w, 12)] for z in (-h, h)])
    for y in (-4.65, 4.65):
        for z in (-1.2, 1.2):
            t.stud(p, t.iron, tag(y, z), X, 0.146, 0.11, 6)
    for i, letters in enumerate(
        [
            [(0, 1.08), (0.81, -0.98), (1.57, 1.08)],
            [
                (0.25, 1),
                (0.03, 0.78),
                (0.03, -0.74),
                (0.27, -1),
                (1.31, -1),
                (1.54, -0.74),
                (1.54, 0.75),
                (1.3, 1),
                (0.25, 1),
            ],
            *(
                [
                    [
                        (1.55, 0.8),
                        (1.28, 1),
                        (0.26, 1),
                        (0.04, 0.77),
                        (0.04, 0.27),
                        (0.29, 0.03),
                        (1.28, -0.04),
                        (1.54, -0.29),
                        (1.54, -0.74),
                        (1.26, -1),
                        (0.28, -1),
                        (0.04, -0.78),
                    ]
                ]
                * 2
            ),
        ]
    ):
        p.tube(
            t.iron,
            [tag(y - 3.98 + 2.126 * i, z) + X * 0.07 for y, z in letters],
            0.139,
            6,
        )
    p.finish()


def straps(s):
    p = t.Piece("Harness_" + str(s), "clavicle_" + ("l" if s > 0 else "r"))
    path = t.spline(
        [
            (-12, 17, 144),
            (-9, 18, 155),
            (-3, 19, 159),
            (5, 18.3, 158),
            (11.6, 16.9, 155.8),
            (13.5, 14.7, 151),
            (14.6, 13, 147),
        ],
        4,
    )

    def strip(v, i, d=0):
        q = path[i]
        n = V((q.x, 0, (q.z - 145))).normalized()
        return V((q.x, s * (q.y + v), q.z)) + d * n

    p.grid(
        t.hide,
        [[strip(x, i) for x in t.seq(-3.23, 3.23, 5)] for i in range(len(path))],
        lambda i, j: (i / 8, j / 7),
        s > 0,
    )
    for x in (-3.15, 3.15):
        p.tube(t.lining, [strip(x, i) for i in range(len(path))], 0.22, 5)
    for i1, i2 in [(7, 14), (16, 19)]:
        p.grid(
            t.cream if i1 == 7 else t.iron,
            [
                [strip(x, i, 0.7) for x in t.seq(-3.56, 3.56, 4)]
                for i in range(i1, i2 + 1)
            ],
            flip=s > 0,
        )
        for x in (-3.56, 3.56):
            p.grid(
                t.iron,
                [[strip(x, i, h) for i in range(i1, i2 + 1)] for h in (-0.39, 0.7)],
                flip=s * x < 0,
            )
        for i in (i1, i2):
            p.tube(t.lining, [strip(x, i, 0.65) for x in (-3.56, 3.56)], 0.32, 6)
        for x in (-3.56, 3.56):
            p.tube(t.lining, [strip(x, i, 0.62) for i in range(i1, i2 + 1)], 0.32, 6)
            t.stud(p, t.iron, strip(x * 0.7, i1 + 1, 0.78), Z, 0.38, 0.16, 8)
    p.finish()


def helmet():
    p = t.Piece("HeldHelmet", "hand_r")
    angles = t.seq(-pi, pi, 56)

    def dome(a, u, h=0):
        r = 12.78 * cos(u * pi / 2) + h
        return V(
            (
                33.18 + 1.07 * r * cos(a),
                r * sin(a),
                120.1 + 12.9 * sin(u * pi / 2) + 0.91 * cos(a),
            )
        )

    p.grid(t.cream, [[dome(a, u) for a in angles] for u in t.seq(0, 0.997, 17)])
    centre = t.seq(-0.394, 0.394, 12)
    p.grid(t.red, [[dome(a, u, 0.19) for a in centre] for u in t.seq(0, 0.965, 17)])
    for a in (-0.394, 0.394):
        p.tube(t.iron, [dome(a, u, 0.21) for u in t.seq(0, 0.97, 17)], 0.155, 5)
    for h in (0, 0.23):
        p.tube(t.iron, [dome(a, h, 0.165) for a in angles], 0.26, 6)

    def base(a, u, h=0):
        r = 12.23 + 0.82 * sin(pi * u) + h
        return V(
            (33.18 + 1.05 * r * cos(a), r * sin(a), 107.2 + 12.9 * u + 0.91 * cos(a))
        )

    p.grid(t.iron, [[base(a, u) for a in angles] for u in t.seq(0, 1, 10)])
    mask = t.seq(-1.27, 1.27, 32)
    p.grid(t.lens, [[base(a, u, 0.49) for a in mask] for u in t.seq(0.236, 0.92, 9)])
    for u in (0.236, 0.92):
        p.tube(t.iron, [base(a, u, 0.51) for a in mask], 0.38, 6)
    for a in (-1.27, 1.27):
        p.tube(t.red, [base(a, u, 0.58) for u in t.seq(0.24, 0.91, 9)], 0.67, 7)
    p.grid(t.cream, [[base(a, u, 0.72) for a in angles] for u in (0.01, 0.14, 0.245)])
    p.tube(t.iron, [base(a, 0, 0.68) for a in angles], 0.55, 7)
    for a in t.seq(-1.4, 1.4, 6):
        t.stud(p, t.iron, base(a, 0.13, 0.8), V((cos(a), sin(a), 0)), 0.245, 0.164, 8)
    for s in (-1, 1):
        a = s * 1.25
        n = V((cos(a), sin(a), 0.04))
        t.stud(p, t.iron, dome(a, 0.19, 0.21), n, 1.08, 0.32, 16)
        t.stud(p, t.brass, dome(a, 0.19, 0.55), n, 0.43, 0.21, 10)
    p.finish()


def fingers(s):
    side = "l" if s > 0 else "r"
    p = t.Piece("Glove_" + side, "hand_" + side)
    _, _, wrist = t.arm_axis(s)

    def hand(x, y, z):
        return V((x + 1.48, (y + 0.63) * s, z))

    def loft(points, rad):
        path = t.spline(points, 3)
        rows = []
        for i, q in enumerate(path):
            d = (path[min(len(path) - 1, i + 1)] - path[max(0, i - 1)]).normalized()
            u = Z.cross(d).normalized()
            v = d.cross(u)
            j = min(len(rad) - 2, i // 3)
            r, w = [t.blend(a, b, i / 3 - j) for a, b in zip(rad[j], rad[j + 1])]
            rows.append(
                [q + u * r * cos(a) + v * w * sin(a) for a in t.seq(0, 2 * pi, 12)]
            )
        p.grid(t.hide, rows)

    loft(
        [
            wrist,
            hand(27.5, 15.46, 114.4),
            hand(32.4, 14.35, 112.3),
            hand(35.6, 14.05, 111.4),
            hand(36.83, 13.63, 111.45),
        ],
        [(3.7, 4.7), (3.36, 4.51), (2.15, 4.26), (1.53, 3.79), (0.52, 3.42)],
    )
    for i in range(4):
        z = 114.4 - i * 1.99
        loft(
            [
                hand(34.1, 14.28, z),
                hand(37.1, 13.2, z - 0.5),
                hand(40.2 - i * 0.37, 11.44 + i * 0.22, z - 0.87),
                hand(42.15 - i * 0.68, 9.25 + i * 0.61, z - 0.78),
                hand(42.6 - i * 0.68, 8.48 + i * 0.68, z - 0.74),
            ],
            [(1.21, 1.19), (1.17, 1.1), (1.07, 0.965), (0.77, 0.85), (0.026, 0.026)],
        )
    loft(
        [
            hand(26.5, 15.83, 114.1),
            hand(30.42, 14.8, 117.64),
            hand(35.5, 13.24, 119.7),
            hand(37.44, 12.58, 119.24),
            hand(37.69, 12.48, 119.12),
        ],
        [(2.35, 2.52), (1.83, 1.86), (1.35, 1.24), (1, 1), (0.025, 0.025)],
    )
    for i in range(3):
        q = hand(30.1 + i * 1.9, 17.4 - i * 0.38, 112.3)
        p.tube(
            t.lining,
            t.spline([q + Z * z - Y * s * 0.079 * z * z for z in (-2.05, 0, 2.05)], 4),
            0.107,
            5,
        )
    # Fit the leather to the bowl, visor and lower seal. Move the inside
    # towards the exterior only where the bent glove would enter the shell.
    for q in p.v:
        dy = q.y
        dx = (q.x - 33.18) / 1.05
        distance = (dy * dy + dx * dx) ** 0.5
        if q.z < 106.4 or q.x < 25.1:
            continue
        a = t.clamp((q.z - 107.2 - 0.91 * dx / distance) / 12.9)
        r = 12.23 + 0.82 * sin(pi * a) + (0.87 if a < 0.29 else 0.69)
        if a > 0.895:
            r = 13.42
        # Smooth the contact shell over the helmet side studs.
        r += 0.87 * t.smooth((q.z - 116) / 3) * t.smooth((5.68 - abs(dx - 4.1)) / 4.24)
        r += (
            0.62
            * t.smooth((1.95 - abs(dx - 4.0)) / 1.34)
            * t.smooth((118.5 - q.z) / 2.5)
        )
        if distance < r + 0.33:
            q.x = 33.18 + dx * (r + 0.33) / distance * 1.05
            q.y = dy * (r + 0.33) / distance
    p.finish()


def pockets():
    p = t.Piece("FieldPouch", "spine_01")
    for s, centre in [(-1, -1.13), (1, 1.31)]:

        def bag(u, v, h=0, centre=centre, s=s):
            a = centre + u * 0.318 + 0.058 * v * s
            z = 92.5 + 17.1 * v + 0.49 * u * s
            q = t.shell(a, z, True)
            n = V((cos(a), sin(a), 0))
            return q + n * (1.71 + 2.18 * cos(u * 1.29) + 0.85 * sin(pi * v) + h)

        us = t.seq(-1, 1, 16)
        vs = t.seq(0, 1, 14)
        p.grid(
            t.olive if s < 0 else t.drab,
            [[bag(u, v) for u in us] for v in vs],
            lambda i, j: (i / 9, j / 9),
        )
        p.grid(
            t.hide,
            [[bag(u, v, 0.69) for u in us] for v in t.seq(0.58, 1.08, 7)],
            lambda i, j: (i / 9, j / 10),
        )
        for u in (-1, 1):
            p.grid(
                t.hide, [[bag(u, v, h) for h in (-2.72, 0.1)] for v in vs], flip=u > 0
            )
            p.tube(t.lining, [bag(u, v, 0.26) for v in vs], 0.212, 5)
        for v in (0.58, 1.08):
            p.tube(t.lining, [bag(u, v, 0.69) for u in us], 0.238, 6)
        p.grid(
            t.lining,
            [[bag(u, v, 1.1) for u in (-0.194, 0.194)] for v in t.seq(0.22, 0.91, 12)],
        )
        n = V((cos(centre), sin(centre), 0))
        t.stud(p, t.brass, bag(0, 0.39, 1.23), n, 0.64, 0.357, 12)
        t.frame(p, bag(0, 0.59, 1.44), 3.24, 2.38, t.brass, 0.206, n)
    for s in (-1, 1):
        for a in (0.18, 0.72):
            p.tube(
                t.hide,
                [t.shell(s * a, z, True) + X * 0.23 for z in t.seq(90, 112, 17)],
                0.21,
                6,
            )
    p.finish()


pockets()
t.jacket(True)
gorget()
armour()
t.belt(115)
for side in (-1, 1):
    t.sleeve(side, True)
    t.shoulder(side, True)
    straps(side)
    fingers(side)
helmet()
t.complete()
