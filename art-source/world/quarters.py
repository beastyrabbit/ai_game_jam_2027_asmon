"""Small, reusable equipment for the occupied courtyard. Local X faces the worker."""

from math import cos, pi, sin

import cult
import folds
import mess
from forms import chamfer, polar, steps
from mathutils import Vector
from metal import A, F, O, R, S, T, U, block, fabric, nut, pipe

Y = "Ocker"
COLORS = {
    Y: ((0.89, 0.44, 0.036), 0.52, 0.32, 0),
    "Funke": ((1, 0.37, 0.075), 0.32, 0.08, 9),
    "Anzeige": ((0.043, 0.39, 0.45), 0.23, 0.12, 2.4),
}


def box(p, mat, pos, dims, collision=False):
    x, y, z = pos
    a, b, c = (v / 2 for v in dims)
    if p.lod:
        p.box(mat, pos, dims, collision=collision)
        return
    r = min(a, b, c, 0.061) * 0.79
    p.solid(
        [
            [(x + u, y + v, z + dz) for u, v in chamfer(a - d, b - d, r)]
            for dz, d in ((-c, 0.006), (c - r * 0.3, 0), (c, 0.011))
        ],
        mat,
    )
    if collision:
        cult.hull(p, (x - a, y - b, z - c), (x + a, y + b, z + c))


def cargo(p, w, d, h, mat):
    box(p, mat, (0, 0, h * 0.48), (w, d, 0.96 * h), True)
    box(p, S, (0, 0, h * 0.939), (w + 0.024, d + 0.024, h * 0.122))
    if p.lod < 2:
        for sign in (-1, 1):
            for y in (-d * 0.452, d * 0.452):
                block(p, S, (sign * w * 0.479, y, 0.47 * h), (0.073, 0.073, 0.86 * h), radius=0.009)
                for z in (0.117, 0.794):
                    nut(p, (sign * (w * 0.479 + 0.036), y, z * h), (sign, 0, 0), 0.014)
            for x in (-0.36 * w, 0.36 * w):
                block(p, R, (x, 0, h * 0.99), (0.063, d * 0.831, 0.024), radius=0.006)
    for sign in (-1, 1):
        for y in (-d * 0.356, d * 0.356):
            p.box(U, (0, y, h * 0.51), (w + 0.043, 0.067, h * 0.994))
            p.box(A, (sign * (w * 0.5 + 0.027), y, h * 0.69), (0.036, 0.103, 0.119))
        p.box(O, (w * 0.512 * sign, 0, h * 0.5), (0.048, d * 0.44, h * 0.29))
        pipe(p, A, [(sign * (w / 2 + 0.065), y, h * 0.52) for y in (-d * 0.186, d * 0.186)], 0.026, 6)
    if not p.lod:
        for i in range(5):
            p.box(S, (0, 0, h * (0.12 + i * 0.096)), (0.72 * w, d + 0.026, 0.027))


def sack(p):
    p.smooth_angle = 68
    q = steps(p.N + 4)[:-1]
    p.solid(
        [
            [
                (
                    x + w * cos(2 * pi * u) * (0.4 + 0.027 * sin(u * 39 + z)),
                    y + w * sin(2 * pi * u) * (0.31 + 0.051 * sin(u * 33 - z)),
                    z + 0.024 * sin(u * 31) * w,
                )
                for u in q
            ]
            for z, w, x, y in (
                (0.01, 0.71, 0, 0),
                (0.09, 1, 0, 0),
                (0.48, 0.97, 0.04, 0),
                (0.74, 0.72, 0, 0.03),
                (0.88, 0.16, -0.1, 0.04),
                (0.972, 0.39, -0.14, 0.064),
            )
        ],
        T,
    )
    pipe(p, U, [(-0.095, 0.04, 0.859), (-0.12, 0.052, 0.916)], 0.112, 9)
    cult.hull(p, (-0.37, -0.29, 0), (0.37, 0.29, 0.78))


def roll(p):
    p.smooth_angle = 45
    pipe(p, F, [(0, y, 0.252) for y in (-0.58, -0.54, 0.56, 0.58)], [0.214, 0.252, 0.252, 0.23], p.N + 6)
    for s in (-1, 1):
        pipe(p, U, [(0, y * s, 0.252) for y in (0.31, 0.394)], 0.264, p.N + 5)
        p.box(R, (0.251, 0.35 * s, 0.262), (0.049, 0.13, 0.146))
        if not p.lod:
            pipe(
                p,
                T,
                [(t * 0.215 * cos(t * 17), s * 0.582, 0.252 + t * 0.215 * sin(t * 17)) for t in steps(39)],
                0.017,
                5,
            )
    cult.hull(p, (-0.24, -0.58, 0), (0.24, 0.58, 0.49))


def bundle(p):
    for i in range(3):
        box(p, ("Rotstoff", T, F)[i], (0.021 * i, 0.014 * i, 0.109 + 0.207 * i), (0.835, 1.14, 0.208))
    for s in (-1, 1):
        p.box(U, (0, 0.38 * s, 0.32), (0.942, 0.084, 0.646))
        p.box(A, (0.47, 0.38 * s, 0.41), (0.041, 0.15, 0.131))
        pipe(
            p,
            T,
            [(x, s * 0.59, z) for x, z in ((-0.23, 0.48), (-0.21, 0.36), (0.21, 0.36), (0.23, 0.48))],
            0.027,
            6,
        )
    cult.hull(p, (-0.45, -0.57, 0), (0.45, 0.57, 0.64))


def drum(p):
    p.smooth_angle = 49
    pipe(p, R, [(0, 0, z) for z in (0.016, 0.106, 0.937, 1.027)], [0.386, 0.424, 0.424, 0.389], 2 * p.N + 2)
    for z in (0.028, 0.28, 0.753, 1.013):
        pipe(p, S, [(0, 0, z - 0.028), (0, 0, z + 0.028)], 0.438, 2 * p.N + 2)
    pipe(p, "Altweiss", [(0, 0, 0.519), (0, 0, 0.682)], 0.428, 2 * p.N + 2)
    pipe(p, A, [(0.246, 0, 1.032), (0.246, 0, 1.121)], 0.092, 8)
    if not p.lod:
        for z in (0.065, 0.319, 0.713, 0.977):
            p.arc(A, 0.413, 0.434, z, z + 0.016, 0, 360, 32)
        for x in (-0.246, 0.246):
            pipe(p, U, [(x, 0, 1.04), (x, 0, 1.062)], 0.105, 16)
            nut(p, (x, 0, 1.062), (0, 0, 1), 0.049)
    cult.hull(p, (-0.39, -0.39, 0), (0.39, 0.39, 1.04))


def cart(p):
    for s in (-1, 1):
        pipe(
            p,
            S,
            [
                (-0.84, 0.32 * s, 0.29),
                (-0.48, 0.326 * s, 0.51),
                (0.77, s * 0.411, 0.72),
                (1.19, s * 0.44, 0.82),
            ],
            0.047,
            7,
        )
        pipe(p, U, [(0.913, s * 0.419, 0.76), (1.23, s * 0.442, 0.832)], 0.058, 7)
        pipe(
            p,
            A,
            [
                (0.16, 0.31 * s, 0.59),
                (0.32, 0.33 * s, 0.045),
                (0.53, 0.34 * s, 0.045),
                (0.611, 0.39 * s, 0.69),
            ],
            0.039,
            6,
        )
    pipe(p, U, [(-0.829, y, 0.314) for y in (-0.103, 0.103)], 0.314, p.N + 6)
    pipe(p, R, [(-0.829, y, 0.314) for y in (-0.12, 0.12)], 0.19, p.N + 6)
    p.solid(
        [
            [(x - 0.13 * z, y, z + 0.12 * x) for x, y in chamfer(w, d, 0.092)]
            for z, w, d in (
                (0.54, 0.44, 0.294),
                (1.07, 0.786, 0.54),
                (1.082, 0.748, 0.502),
                (0.589, 0.414, 0.273),
            )
        ],
        S,
    )
    cult.hull(p, (-0.86, -0.41, 0.2), (0.63, 0.41, 1.06))


def generator(p):
    box(p, S, (0, 0, 0.246), (1.37, 1.86, 0.36), True)
    box(p, Y, (0, 0.412, 0.81), (1.26, 0.887, 1.02), True)
    box(p, O, (0, -0.469, 0.77), (1.07, 0.76, 0.79), True)
    for i in range(7):
        box(p, S, (0, -0.781 + i * 0.103, 0.79), (1.149, 0.056, 0.89))
    for s in (-1, 1):
        x = s * 0.682
        pipe(
            p,
            R,
            [
                (x, y, z)
                for y, z in (
                    (-0.907, 0.16),
                    (-0.907, 1.33),
                    (-0.76, 1.49),
                    (0.77, 1.49),
                    (0.917, 1.33),
                    (0.917, 0.16),
                )
            ],
            0.059,
            8,
        )
        for y in (-0.616, 0.616):
            pipe(p, U, [(s * d, y, 0.23) for d in (0.55, 0.78)], 0.23, 12)
            pipe(p, A, [(s * d, y, 0.23) for d in (0.78, 0.79)], 0.117, 10)
    p.box(S, (0.641, 0.42, 0.889), (0.065, 0.654, 0.538))
    for y in (0.227, 0.42, 0.613):
        p.box("Anzeige", (0.678, y, 1.02), (0.032, 0.114, 0.159))
        nut(p, (0.68, y, 0.781), (1, 0, 0), 0.059)
    for i in range(2):
        pipe(
            p,
            U,
            [
                (-0.65, 0.21 + i * 0.149, 0.77),
                (-0.8, 0.179 + i * 0.12, 0.391),
                (-0.861, 0.28 + i * 0.106, 0.043),
                (-1.39, 0.31 + i * 0.121, 0.043),
                (-2.01, -0.08 + i * 0.101, 0.049),
            ],
            0.037,
            7,
        )


def rail(p, net):
    p.smooth_angle = 65
    pipe(p, U, [(0, -2.16 + 4.32 * t, -0.26 * sin(pi * t)) for t in steps(12)], 0.024, 5)
    if net:
        for i in range(15):
            u = i / 14
            pipe(
                p,
                F,
                [(0.087 * sin(t * pi), 4.32 * (u - 0.5), -0.26 * sin(pi * u) - 1.98 * t) for t in steps(5)],
                0.019,
                4,
            )
        for j in range(8):
            pipe(
                p,
                T,
                [
                    (0.087 * sin(j * pi / 7), 4.32 * (u - 0.5), -0.26 * sin(pi * u) - 1.98 * j / 7)
                    for u in steps(14)
                ],
                0.015,
                4,
            )
    else:
        for i in range(5):

            def sheet(u, v, i=i):
                y = -1.98 + i * 0.795 + 0.71 * u
                return Vector(
                    (
                        0.54 * folds.hang(0.05 + 0.071 * i + 0.58 * u, v) + 0.063 * v,
                        y,
                        -0.26 * cos(y * pi / 4.32)
                        - 0.123 * (1 - v) * sin((u - 0.11) * pi / 0.78) ** 2
                        - v * (1.15 + 0.34 * sin(i * 8) + 0.06 * sin(9 * u + i)),
                    )
                )

            fabric(p, (T, "Rotstoff", F, "Leinen", T)[i], sheet, p.N * 2 + 2, p.N // 2 + 2, Vector((1, 0, 0)))
            if not p.lod:
                pipe(p, T, [sheet(t, 1) for t in steps(26)], 0.008, 5)
            for u in (0.11, 0.89):
                p.box(A, sheet(u, 0), (0.055, 0.033, 0.171))
    cult.hull(p, (-0.01, -2.15, -0.26), (0.01, 2.15, 0.01))


def crane(p):
    # Downlight on the fixed flange, clear of the travelling hoist.
    p.box(S, (0.15, 0.67, 4.267), (0.45, 1.18, 0.128))
    p.box("Glut", (0.18, 0.67, 4.164), (0.329, 1.027, 0.088))
    for sign in (-1, 1):
        p.box(A, (0.18 + sign * 0.188, 0.67, 4.185), (0.033, 1.116, 0.147))
    if not p.lod:
        for dy in (-0.48, -0.24, 0, 0.24, 0.48):
            p.box(S, (0.18, 0.67 + dy, 4.106), (0.411, 0.015, 0.016))
    for s in (-1, 1):
        box(p, S, (0, 2.61 * s, 0.14), (1.49, 0.57, 0.28), True)
        box(p, "Hubwerk", (0, 2.61 * s, 2.31), (0.326, 0.38, 4.54), True)
        for k in (-1, 1):
            p.beam(S, (k * 0.613, s * 2.61, 0.26), (0, s * 2.61, 1.51), 0.111)
        p.beam("Hubwerk", (0, s * 2.61, 3.01), (0, s * 1.47, 4.57), 0.22)
        for i in range(8):
            p.box(S, (0.168, 2.61 * s, 0.51 + i * 0.147), (0.018, 0.39, 0.052))
    for z in (4.38, 4.86):
        box(p, "Hubwerk", (0, 0, z), (0.64, 5.92, 0.109))
    box(p, "Hubwerk", (0, 0, 4.62), (0.233, 5.93, 0.435))
    box(p, S, (0, -0.71, 4.29), (0.749, 1.01, 0.54))
    for y in (-0.91, -0.51):
        pipe(p, U, [(0, y, 4.11), (0, y, 2.91)], 0.024, 6)
    box(p, "Hubwerk", (0, -0.71, 2.86), (0.28, 0.612, 0.33))
    hook = [(0, -0.71 + 0.21 * sin(5 * t), 2.48 + 0.21 * cos(5 * t)) for t in steps(2 * p.N)]
    pipe(p, O, [(0, -0.71, 2.77), *hook], [0.062] + [0.057 - 0.037 * t**5 for t in steps(2 * p.N)], 9)
    if p.lod < 2:
        for sign in (-1, 1):
            for z, y, r in ((2.859, -0.71, 0.12), (4.238, -0.91, 0.22), (4.238, -0.51, 0.22)):
                x = (0.145 if z < 3 else 0.375) * sign
                pipe(p, S, [(x, y, z), (x + 0.021 * sign, y, z)], r, 16)
                nut(p, (x + 0.022 * sign, y, z), (sign, 0, 0), r * 0.47)
            for i in range(6):
                p.box(S, (sign * 0.146, -0.951 + i * 0.094, 2.86), (0.019, 0.043, 0.236), 0, -24)
        pipe(p, A, [(0, -0.729, 2.67), (0, -0.908, 2.53)], 0.014)
        for i in range(12):
            y = (i - 5.5) * 0.454
            for z in (4.39, 4.84):
                nut(p, (0.319, y, z), (1, 0, 0), 0.033)

    if p.lod < 2:
        for side in (-1, 1):
            y = side * 2.61
            for z in (0.391, 1.43, 3.012, 4.27):
                p.box(S, (0, y, z), (0.39, 0.454, 0.113))
                for dy in (-0.123, 0.123):
                    pipe(p, A, [(0.18, y + dy, z), (0.219, y + dy, z)], 0.031, 6)
            for sign in (-1, 1):
                p.box(R, (0.159, y + sign * 0.17, 2.259), (0.021, 0.036, 3.945))
                for z in (0.308, 2.971):
                    p.box(S, (0.191, y + sign * 0.146, z), (0.054, 0.092, 0.335))
        for j in range(8):
            y = -2.51 + 0.72 * j
            p.box(S, (0.172, y, 4.617), (0.208, 0.055, 0.368))
        pipe(p, S, [(0.148, -2.61, 4.71), (0.148, 2.61, 4.71)], 0.034, 7)
        for j in range(4):
            path = [
                (0.096 + 0.012 * sin(t * 9), -2.37 + 0.413 * j + 0.413 * t, 4.39 - 0.22 * sin(pi * t))
                for t in steps(12)
            ]
            pipe(p, U, path, 0.018, 6)
        if not p.lod:
            for i in range(72):
                y = 2.61 * (-1) ** i + (0.16 if i % 3 else -0.157)
                z = 0.35 + 3.89 * ((i * 0.618) % 1)
                size = 0.019 + 0.085 * sin(i * 1.47) ** 2
                p.solid(
                    [
                        [
                            (x, y + u, z + s * size)
                            for u, s in (
                                (-0.019, -0.47),
                                (-0.013, 0.55),
                                (0.006, 1),
                                (0.021, 0.17),
                                (0.009, -0.8),
                            )
                        ]
                        for x in (0.159, 0.166)
                    ],
                    R if i % 4 else A,
                )
            for i in range(32):
                y = 2.92 * sin(i * 2.47)
                z = 4.344 if i % 2 else 4.904
                p.solid(
                    [
                        [
                            (x, y + u, z + v)
                            for u, v in (
                                (-0.086, 0.002),
                                (-0.051, 0.012),
                                (0.021, 0.021),
                                (0.093, -0.003),
                                (0.031, -0.017),
                            )
                        ]
                        for x in (0.313, 0.323)
                    ],
                    S if i % 3 else R,
                )


def kettle(p):
    p.smooth_angle = 56
    pipe(p, S, [(0, 0, 0), (0, 0, 0.503)], 0.552, 2 * p.N + 4)
    p.lathe(
        O,
        [(0.27, 0.46), (0.49, 0.53), (0.661, 0.83), (0.67, 1.16), (0.61, 1.16), (0.58, 0.82), (0.31, 0.52)],
        0,
        360,
        2 * p.N + 5,
    )
    p.arc(A, 0.596, 0.693, 1.14, 1.205, 0, 360, 2 * p.N + 5)
    pipe(p, T, [(0, 0, 0.97), (0, 0, 1.041)], 0.619, p.N + 8)
    for i in range(9):
        x, y, _ = polar(0.553, 40 * i, 0.24)
        p.box("Funke", (x, y, 0.23), (0.04, 0.211, 0.075), 40 * i)
    for s in (-1, 1):
        pipe(
            p,
            A,
            [(0, s * y, z) for y, z in ((0.63, 0.88), (0.85, 0.89), (0.85, 1.06), (0.63, 1.06))],
            0.036,
            6,
        )
    pipe(p, A, [(0, 0, 0.89), (0.57, 0.214, 1.526)], 0.026, 7)
    if p.lod < 2:
        for z, r, h, m in (
            (0.09, 0.568, 0.035, A),
            (0.393, 0.568, 0.045, S),
            (0.856, 0.684, 0.029, S),
            (1.095, 0.69, 0.035, R),
        ):
            p.arc(m, r - 0.042, r, z, z + h, 0, 360, 3 * p.N)
        for i in range(16):
            a = 22.5 * i
            nut(p, polar(0.689, a, 0.87), (cos(a * pi / 180), sin(a * pi / 180), 0), 0.022)
        for sign in (-1, 1):
            pipe(p, U, [(0, sign * 0.85, z) for z in (0.906, 1.036)], 0.048, 10)
        pipe(p, "Bohle", [(0.41, 0.154, 1.347), (0.581, 0.218, 1.538)], 0.039, 10)
    cult.hull(p, (-0.59, -0.59, 0), (0.59, 0.59, 1.19))


def radio(p):
    box(p, S, (0, 0, 0.51), (1.13, 2.21, 1.02), True)
    for i, y in enumerate((-0.71, 0, 0.71)):
        box(p, R if i else S, (-0.14, y, 1.36), (0.741, 0.652, 0.67))
        box(p, "Anzeige", (0.238, y, 1.436), (0.029, 0.491, 0.261))
        for k in range(4):
            nut(p, (0.243, y - 0.192 + 0.128 * k, 1.196), (1, 0, 0), 0.047)
    for s in (-1, 1):
        pipe(p, S, [(-0.42, s * 0.92, 1.5), (-0.42, s * 0.92, 4.67)], [0.067, 0.016], 7)
        for j in range(4):
            pipe(p, A, [(-0.42, s * 0.92 + t, 3.14 + j * 0.41) for t in (-0.36, 0.36)], 0.019, 5)
    pipe(p, U, [(0.41, 0.42, 1.06), (0.63, 0.61, 0.94), (0.58, 0.941, 0.97), (0.31, 0.94, 1.16)], 0.021, 6)


def votive(p):
    cult.candles(p, lit=True)


KIT = {
    "Sack": sack,
    "Bettrolle": roll,
    "Buendel": bundle,
    "Fass": drum,
    "Schubkarre": cart,
    "Aggregat": generator,
    "Waesche": lambda p: rail(p, False),
    "Netz": lambda p: rail(p, True),
    "Kran": crane,
    "Vorhang": folds.curtain,
    "Funk": radio,
    "Kessel": kettle,
    "Esstisch": mess.table,
    "Kerzen": votive,
    "Depot": lambda p: cargo(p, 1.13, 1.71, 1.29, S),
    "Koffer": lambda p: cargo(p, 0.61, 0.84, 0.42, "Leder"),
    "Vorrat": lambda p: cargo(p, 0.77, 1.02, 0.751, R),
}
