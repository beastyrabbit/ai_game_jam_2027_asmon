"""Repairable emplacements and portable supplies. Local forward is +X."""

import itertools
from math import cos, sin, tau

from corekit import Layout
from forms import steps
from metal import block, pipe

NAME = "service"
MILL = True
D, A, R, W, Y, Z, U, L = (
    "Plate",
    "Iron",
    "Primer",
    "Enamel",
    "Ochre",
    "Zinc",
    "Rubber",
    "Sodium",
)


def rod(p, m, a, b, r, n=12):
    pipe(
        p,
        m,
        [a, b],
        r,
        max(5, (n if n <= 8 else max(n, 16) if n < 20 else 32) >> p.lod),
    )


def bolts(p, x, y, z, w, h, r=0.012):
    if not p.lod:
        for i in (-1, 1):
            for j in (-1, 1):
                rod(
                    p,
                    Z,
                    (x - 0.007, y + i * w, z + j * h),
                    (x + 0.007, y + i * w, z + j * h),
                    r,
                    6,
                )


def strap(p, x, y, z, width):
    pipe(
        p,
        U,
        [
            (x, y - width, z),
            (x, y - width, z + 0.061),
            (x, y - width * 0.82, z + 0.085),
            (x, y + width * 0.82, z + 0.085),
            (x, y + width, z + 0.061),
            (x, y + width, z),
        ],
        0.016,
        8 - p.lod * 2,
    )


def breech(p):
    block(p, A, (0, 0, 0.181), (0.64, 0.42, 0.362), radius=0.052, collision=True)
    for s in (-1, 1):
        p.box(Y, (0.045, s * 0.211, 0.216), (0.49, 0.042, 0.148))
        p.box(D, (0.027, s * 0.222, 0.059), (0.55, 0.048, 0.077))
        if not p.lod:
            for j in range(5):
                p.box(
                    U,
                    (0.16 - 0.07 * j, s * 0.235, 0.217),
                    (0.034, 0.009, 0.114),
                    pitch=23,
                )
    for x, r, m in [
        (-0.33, 0.173, D),
        (-0.37, 0.153, Z),
        (-0.399, 0.119, U),
        (-0.409, 0.061, R),
    ]:
        rod(p, m, (x - 0.012, 0, 0.184), (x + 0.035, 0, 0.184), r, 20)
    strap(p, -0.12, 0, 0.35, 0.127)
    bolts(p, 0.32, 0, 0.181, 0.159, 0.124, 0.021)


def feed(p):
    block(p, R, (0, 0, 0.19), (0.41, 0.34, 0.38), radius=0.03, collision=True)
    for s in (-1, 1):
        p.box(D, (s * 0.143, 0, 0.2), (0.054, 0.37, 0.407))
    path = [
        (0.02, -0.16, 0.22),
        (0.02, -0.32, 0.205),
        (0.05, -0.434, 0.12),
        (0.23, -0.52, 0.092),
        (0.45, -0.49, 0.12),
        (0.55, -0.396, 0.24),
    ]
    pipe(p, U, path, 0.084, p.N + 4)
    for a, b in itertools.pairwise(path):
        for t in steps(3)[:-1] if not p.lod else [0]:
            c = [x + (y - x) * t for x, y in zip(a, b)]
            rod(
                p,
                A,
                c,
                [x + (y - x) * 0.14 for x, y in zip(c, b)],
                0.097,
                10,
            )
    rod(p, Y, (0.52, -0.43, 0.2), (0.58, -0.35, 0.3), 0.115)
    strap(p, 0, 0, 0.38, 0.12)
    bolts(p, 0.206, 0, 0.18, 0.13, 0.115)


def sight(p):
    block(p, D, (0, 0, 0.048), (0.51, 0.43, 0.096), collision=True)
    for y in (-0.166, 0.166):
        p.box(W, (0, y, 0.19), (0.17, 0.072, 0.28), pitch=-12)
        rod(p, Y, (0, y, 0.297), (0, y * 1.35, 0.297), 0.075)
    for m, x, r, w in [
        (A, -0.304, 0.159, 0.65),
        (W, -0.191, 0.175, 0.332),
        (D, 0.164, 0.183, 0.182),
        (Z, 0.334, 0.168, 0.042),
        (U, 0.372, 0.139, 0.009),
    ]:
        rod(p, m, (x, 0, 0.3), (x + w, 0, 0.3), r, 24)
    for y in (-0.056, 0.056):
        rod(p, Y, (0.38, y, 0.3), (0.391, y, 0.3), 0.043)
    if not p.lod:
        for x in [0.18, 0.214, 0.248, 0.282]:
            rod(p, A, (x, 0, 0.3), (x + 0.018, 0, 0.3), 0.191, 24)


def turret(p):
    # The foot seats on the final 1.22 m bearing of Cult_Geschuetzsockel.
    rod(p, D, (0, 0, 0), (0, 0, 0.208), 0.85, 36)
    rod(p, Y, (0, 0, 0.07), (0, 0, 0.122), 0.862, 36)
    for s in (-1, 1):
        block(
            p,
            A,
            (-0.05, s * 0.525, 0.51),
            (0.77, 0.24, 0.89),
            pitch=-10,
            radius=0.085,
            collision=True,
        )
        block(
            p, W, (0.077, s * 0.67, 0.61), (0.54, 0.107, 0.727), pitch=14, radius=0.04
        )
        for m, r, y in [
            ("Grease", 0.248, 0.756),
            (R, 0.187, 0.812),
            ("Brass", 0.087, 0.854),
        ]:
            rod(p, m, (0, s * (y - 0.084), 0.79), (0, s * y, 0.79), r, 20)
        if not p.lod:
            for j in range(8):
                a = j * tau / 8
                rod(
                    p,
                    Z,
                    (0.21 * cos(a), s * 0.74, 0.79 + 0.21 * sin(a)),
                    (0.21 * cos(a), s * 0.766, 0.79 + 0.21 * sin(a)),
                    0.021,
                    6,
                )
        pipe(
            p,
            U,
            [
                (-0.56, s * 0.26, 0.16),
                (-0.8, s * 0.44, 0.2),
                (-0.84, s * 0.5, 0.515),
                (-0.527, s * 0.53, 0.639),
                (-0.32, s * 0.55, 0.71),
            ],
            0.044,
            p.N + 3,
        )

    block(p, D, (0.311, -0.526, 0.414), (0.13, 0.272, 0.273), radius=0.03)
    bolts(p, 0.379, -0.526, 0.414, 0.102, 0.107)
    for j in range(12 if p.lod < 2 else 0):
        a = j * tau / 12
        rod(
            p,
            Z,
            (0.75 * cos(a), 0.75 * sin(a), 0.202),
            (0.75 * cos(a), 0.75 * sin(a), 0.231),
            0.032,
            6,
        )


def barrel(p):
    # Trunnion origin. Four metal bands on an air-cooled twin tube.
    block(p, A, (0.06, 0, 0), (1.17, 0.82, 0.59), radius=0.081, collision=True)
    block(p, D, (-0.39, 0, -0.077), (0.714, 0.655, 0.309), radius=0.038)
    for s in (-1, 1):
        y = s * 0.203
        for x, end, r, m in [
            (0.5, 2.9, 0.104, D),
            (0.64, 1.35, 0.161, A),
            (0.72, 0.93, 0.174, R),
            (1.33, 1.4, 0.167, Z),
            (2.21, 2.31, 0.134, A),
            (2.54, 2.96, 0.144, "Burnt"),
            (2.949, 2.98, 0.119, "Grease"),
            (2.979, 2.982, 0.084, U),
        ]:
            rod(p, m, (x, y, 0), (end, y, 0), r, 20)
        if p.lod < 2:
            for i in range(5):
                x = 1 + i * 0.061
                rod(p, D, (x, y, 0), (x + 0.021, y, 0), 0.179, 16)
            for i in range(3):
                p.box(
                    U,
                    (2.634 + i * 0.1, y + s * 0.14, 0),
                    (0.049, 0.024, 0.094),
                    pitch=18,
                )
        p.box(W, (0.287, s * 0.419, 0.073), (0.523, 0.046, 0.289))
        p.box(Y, (0.26, s * 0.449, 0.073), (0.102, 0.02, 0.278), pitch=17)
    block(p, D, (0.195, 0, 0.295), (0.652, 0.5, 0.073))
    for s in (-1, 1):
        for x in (0.65, 1.38, 2.52):
            rod(
                p,
                "Grease",
                (x, 0.203 * s, 0),
                (x + 0.029, 0.203 * s, 0),
                0.165 if x < 1.4 else 0.144,
                32,
            )
        seam(p, (0.183, s * 0.432, -0.082), (0.455, s * 0.432, -0.082))
        for j in range(5):
            p.box(
                D,
                (-0.395 + 0.076 * j, s * 0.405, 0.178),
                (0.043, 0.029, 0.127),
                pitch=-24,
            )
        if p.lod < 2:
            for j in range(8):
                a = tau * j / 8
                rod(
                    p,
                    Z,
                    (0.63, 0.203 * s + 0.173 * cos(a), 0.173 * sin(a)),
                    (0.67, 0.203 * s + 0.173 * cos(a), 0.173 * sin(a)),
                    0.013,
                    6,
                )
    p.box("Badge", (-0.265, 0, 0.298), (0.223, 0.263, 0.015))
    bolts(p, 0.645, 0, 0, 0.36, 0.225, 0.027)


def seal(p):
    # Back face at x=0, origin at wax centre. Two torn tails.
    for i in (-1, 1):
        p.box(W, (0.006, i * 0.015, -0.076), (0.01, 0.026, 0.13), pitch=i * 3)
        for h in range(3 if not p.lod else 1):
            p.box(D, (0.012, i * 0.015, -0.073 - 0.012 * h), (0.003, 0.019, 0.004))
    rod(p, R, (0, 0, 0), (0.023, 0, 0), 0.048, 20)
    rod(p, Y, (0.022, 0, 0), (0.025, 0, 0), 0.031)
    rod(p, R, (0.024, 0, 0), (0.027, 0, 0), 0.024)
    p.box(Y, (0.028, 0, 0), (0.003, 0.009, 0.038))


def bulb(p):
    rod(p, D, (0, 0, 0), (0.045, 0, 0), 0.115, 16)
    rod(p, Y, (0.04, 0, 0), (0.062, 0, 0), 0.097, 16)
    rod(p, L, (0.059, 0, 0), (0.098, 0, 0), 0.079, 16)
    if not p.lod:
        for z in (-0.04, 0, 0.04):
            rod(p, A, (0.1, -0.091, z), (0.1, 0.091, z), 0.005, 6)


def clock(p):
    block(p, D, (-0.22, 0, 0.66), (0.44, 1, 1.32), radius=0.046, collision=True)
    block(p, W, (-0.03, 0, 0.74), (0.12, 0.915, 0.995), radius=0.036)
    bolts(p, 0.033, 0, 0.74, 0.412, 0.45, 0.022)
    for x, m, r in [
        (0.03, A, 0.315),
        (0.053, Y, 0.269),
        (0.078, U, 0.218),
        (0.091, D, 0.177),
        (0.103, Z, 0.025),
    ]:
        rod(p, m, (x, 0, 0.81), (x + (0.103 if r < 0.03 else 0.026), 0, 0.81), r, 32)
    for j in range(12 if p.lod < 2 else 4):
        a = j * tau / (12 if p.lod < 2 else 4)
        rod(
            p,
            Z,
            (0.048, 0.29 * sin(a), 0.81 + 0.29 * cos(a)),
            (0.074, 0.29 * sin(a), 0.81 + 0.29 * cos(a)),
            0.014,
            6,
        )
    for i in range(-3, 4):
        p.box(U, (0.034, 0.072 * i, 0.39), (0.022, 0.038, 0.113))


def bell(p):
    n = 56 >> p.lod
    rows = []
    for t in steps(n):
        a = t * tau
        rows.append(
            [
                (x, r * cos(a), r * sin(a))
                for x, r in [
                    (0, 0.157),
                    (0.43, 0.19),
                    (0.94, 0.294),
                    (1.3, 0.5),
                    (1.44, 0.613),
                    (1.49, 0.63),
                    (1.52, 0.593),
                    (1.46, 0.548),
                    (0.92, 0.228),
                    (0.3, 0.112),
                    (0, 0.1),
                ]
            ]
        )
    p.solid(rows, [A, A, R, R, W, W, W, D, D, U, A])
    for i in range(6 if p.lod < 2 else 0):
        a = tau * i / 6
        pipe(
            p,
            "Bright",
            [
                (x, r * cos(a), r * sin(a))
                for x, r in ((0.42, 0.19), (0.94, 0.294), (1.3, 0.5), (1.44, 0.613))
            ],
            0.006,
            5,
        )
    for x, r in [(0.127, 0.188), (0.395, 0.196), (0.924, 0.303)]:
        rod(p, "Brass", (x, 0, 0), (x + 0.022, 0, 0), r, 32)
    # Driver and slim protective cage.
    pipe(
        p,
        D,
        [(0.912, 0, 0), (1.2, 0, 0), (1.315, 0, 0)],
        [0.085, 0.121, 0.073],
        p.N * 2,
    )
    rod(p, "Brass", (1.31, 0, 0), (1.337, 0, 0), 0.074, 20)
    if p.lod < 2:
        for i in range(-4, 5):
            z = i * 0.11
            y = (0.56**2 - z**2) ** 0.5
            rod(p, "Grease", (1.475, -y, z), (1.475, y, z), 0.009, 8)
        for i in (-1, 1):
            rod(p, A, (1.478, 0.197 * i, -0.529), (1.478, 0.197 * i, 0.529), 0.014, 8)
    rod(p, U, (-0.06, 0, 0), (0.253, 0, 0), 0.097)
    rod(p, Y, (0.247, 0, 0), (0.27, 0, 0), 0.076)
    for i in range(8 if p.lod < 2 else 0):
        a = tau * i / 8
        rod(
            p,
            Z,
            (1.484, 0.608 * cos(a), 0.608 * sin(a)),
            (1.528, 0.608 * cos(a), 0.608 * sin(a)),
            0.015,
            6,
        )


def pole(p):
    p.box(D, (-0.13, 0, 1.57), (0.205, 0.205, 3.14), collision=True)
    block(p, A, (-0.13, 0, 0.104), (0.53, 0.56, 0.208))
    rod(p, A, (-0.13, -1.36, 3.06), (-0.13, 1.36, 3.06), 0.047)
    for s in (-1, 1):
        p.beam(R, (-0.13, 0, 2.51), (-0.13, s * 0.72, 3.06), 0.06)
        p.box(Y, (-0.13, 0, 2 + s * 0.18), (0.23, 0.23, 0.05))
    for s in (-1, 1):
        pipe(
            p,
            U,
            [
                (-0.12, 0.46 * s, 3.06),
                (-0.13, 0.37 * s, 2.85),
                (-0.117, 0.18 * s, 2.75),
                (-0.123, 0, 2.81),
            ],
            0.016,
            10,
        )
        for t in (0.78, 1.22):
            p.box("Brass", (-0.11, s * t, 3.039), (0.107, 0.054, 0.096))
        seam(p, (-0.22, s * 0.106, 0.206), (-0.039, s * 0.106, 0.206))
        for z in (0.31, 1.59, 2.41):
            p.box("Locker", (-0.13, 0, z), (0.224, 0.244, 0.079))
            bolts(p, -0.012, 0, z, 0.074, 0.019)
    p.box("Badge", (-0.021, 0, 0.846), (0.019, 0.181, 0.172))
    block(p, W, (0.016, 0, 1.21), (0.16, 0.388, 0.485), radius=0.024)
    bolts(p, 0.097, 0, 1.21, 0.16, 0.209)
    rod(p, D, (0.09, 0, 1.21), (0.153, 0, 1.21), 0.106)


def lever(p):
    rod(p, Z, (0, -0.08, 0), (0, 0.08, 0), 0.051)
    rod(p, A, (0, 0, 0), (0.237, 0, 0), 0.024)
    rod(p, R, (0.236, -0.127, 0), (0.236, 0.127, 0), 0.041)


def fault(p):
    for s in (-1, 1):
        pipe(
            p,
            U,
            [
                (-0.062, 0.087 * s, 0.01),
                (0.043, 0.165 * s, -0.141),
                (0.121, 0.173 * s, -0.219),
                (0.126, 0.119 * s, -0.321),
            ],
            0.017,
            8,
        )
        rod(p, Y, (0.126, 0.119 * s, -0.321), (0.131, 0.089 * s, -0.383), 0.009, 6)


def banner(p):
    for low, high, mat in [
        (0, 0.09, "Lint"),
        (0.09, 0.12, Y),
        (0.12, 0.69, "Duck"),
        (0.69, 0.75, "Lint"),
        (0.75, 1, "Duck"),
    ]:
        rows = []
        for t in steps(16 >> p.lod):
            dy = (t - 0.5) * 0.62
            dx = 0.045 * sin(11 * t) + 0.014 * sin(21 * t)
            rows.append(
                [
                    (
                        dx + side + 0.06 * sin(5 * h + 2 * t) * h,
                        dy,
                        -h * (2.35 + 0.27 * abs(2 * t - 1) + 0.025 * sin(37 * t)),
                    )
                    for side, h in [
                        (-0.006, low),
                        (0.006, low),
                        (0.006, high),
                        (-0.006, high),
                    ]
                ]
            )
        p.solid(rows, mat)


def radio(p):
    block(p, D, (0, 0, 0.148), (0.104, 0.163, 0.296), radius=0.019, collision=True)
    p.box(Y, (0.052, 0, 0.207), (0.014, 0.125, 0.061))
    p.box(U, (0.062, 0, 0.207), (0.011, 0.108, 0.042))
    for j in range(7 if not p.lod else 3):
        p.box(A, (0.055, 0, 0.047 + 0.016 * j), (0.023, 0.126, 0.008))
    for s in (-1, 1):
        rod(p, U, (0, 0.044 * s, 0.275), (0, 0.044 * s, 0.335), 0.022)
        p.box(A, (0, 0.083 * s, 0.131), (0.086, 0.015, 0.166))
    rod(p, U, (0, 0.044, 0.33), (0.022, 0.044, 0.537), 0.008)
    p.box(R, (0, -0.091, 0.192), (0.051, 0.023, 0.052))


def seam(p, a, b):
    if p.lod:
        return
    path = [tuple(x + (y - x) * t for x, y in zip(a, b)) for t in steps(16)]
    pipe(
        p, "Bright", path, [0.0058 + 0.0016 * sin(i * 2.7) for i in range(len(path))], 5
    )


def supplies(p, med=False):
    import cult

    if med:
        for i, (x, y, z, angle) in enumerate(
            [
                (-0.097, -0.119, 0.064, 0.03),
                (-0.075, 0.01, 0.066, -0.05),
                (-0.104, 0.133, 0.066, 0.08),
                (-0.042, -0.067, 0.169, 0.07),
                (-0.072, 0.075, 0.174, -0.11),
            ]
        ):

            def at(t, x=x, y=y, z=z, angle=angle, i=i):
                return (x + t, y + t * angle, z + t * 0.073 * sin(i))

            rod(p, "Lint", at(0), at(0.176), 0.061, 24)
            rod(p, "Duck", at(0.047), at(0.074), 0.063, 20)
            rod(p, "Lint", at(0.173), at(0.181), 0.057, 20)
            rod(p, "Parker", at(0.18), at(0.183), 0.014, 12)
            if not p.lod:
                for r in (0.021, 0.033, 0.048):
                    pipe(
                        p,
                        "Bone",
                        [
                            (
                                at(0.183)[0],
                                at(0.183)[1] + r * cos(t * tau),
                                at(0.183)[2] + r * sin(t * tau),
                            )
                            for t in steps(20)
                        ],
                        0.0024,
                        4,
                    )
        p.box("Lint", (0.065, 0.037, 0.103), (0.185, 0.046, 0.026), yaw=24, pitch=-43)
    else:
        # Two loose folds of a belt. Grip links sit between the brass bodies.
        for level in range(2):
            for j in range(9):
                y = (j - 4) * 0.042 + 0.007 * level
                x = 0.024 * sin(j * 0.92) + 0.014 * level
                z = (
                    0.023
                    + level * 0.045
                    + 0.016 * abs(sin(j * 0.75))
                    + 0.031 * level * sin(0.83 * j) ** 2
                )

                def at(t, x=x, y=y, z=z, j=j):
                    return (
                        x + t,
                        y + 0.052 * t * cos(j * 0.81),
                        z + 0.083 * t * sin(j),
                    )

                rod(p, "Brass", at(-0.108), at(0.026), 0.019, 16)
                rod(p, "Bright", at(-0.109), at(-0.095), 0.02, 12)
                pipe(
                    p,
                    "Brass",
                    [at(0.024), at(0.043), at(0.056)],
                    [0.019, 0.013, 0.013],
                    p.N + 4,
                )
                pipe(
                    p,
                    "Vermilion",
                    [at(0.055), at(0.075), at(0.102)],
                    [0.012, 0.011, 0.002],
                    p.N + 4,
                )
                if p.lod < 2:
                    rod(p, "Parker", at(-0.069), at(-0.047), 0.021, 12)
                    rod(p, "Casting", at(-0.024), at(-0.011), 0.021, 12)
                if j < 8:
                    p.box("Parker", (x - 0.041, y + 0.02, z), (0.047, 0.036, 0.012))
    cult.hull(p, (-0.114, -0.194, 0), (0.123, 0.194, 0.23 if med else 0.112))


def bin_base(p):
    p.box(U, (0, 0, 0.178), (0.602, 0.863, 0.165))
    for side in (-1, 1):
        p.box(A, (side * 0.227, 0, 0.263), (0.038, 0.855, 0.017))
        p.box(
            "Locker", (0.0, side * 0.468, 0.287), (0.616, 0.064, 0.48), collision=True
        )
        for z in (0.12, 0.48):
            p.box(D, (0, side * 0.495, z), (0.646, 0.033, 0.045))
        # Folded side grip.
        pipe(
            p,
            A,
            [
                (-0.162, 0.49 * side, 0.384),
                (-0.162, 0.548 * side, 0.322),
                (-0.12, 0.564 * side, 0.27),
                (0.12, 0.564 * side, 0.27),
                (0.162, 0.548 * side, 0.322),
                (0.162, 0.49 * side, 0.384),
            ],
            0.014,
            p.N + 3,
        )
        rod(p, U, (-0.121, 0.564 * side, 0.27), (0.121, 0.564 * side, 0.27), 0.027)
        block(
            p,
            "Locker",
            (side * 0.314, 0, 0.287),
            (0.057, 1, 0.48),
            radius=0.009,
            collision=True,
        )
        for y in (-0.401, 0.401):
            p.box(Y, (0.322 * side, y, 0.274), (0.062, 0.066, 0.519))
            bolts(p, 0.356 * side, y, 0.269, 0.017, 0.19)
        for z in (0.105, 0.498):
            p.box(A, (0.336 * side, 0, z), (0.043, 1.027, 0.047))
        p.box("Bright", (0.331 * side, 0, 0.523), (0.048, 0.986, 0.012))
        p.box("Bright", (0, side * 0.473, 0.523), (0.621, 0.065, 0.012))
        p.box(U, (0.298 * side, 0, 0.525), (0.012, 0.868, 0.014))
        p.box(U, (0, 0.439 * side, 0.525), (0.58, 0.015, 0.014))
        # Individual hinge barrels, catch, hook and compressed toggle.
        y = side * 0.241
        for i in (-1, 1):
            rod(
                p,
                "Grease",
                (-0.333, y + i * 0.07 - 0.027, 0.535),
                (-0.333, y + i * 0.07 + 0.027, 0.535),
                0.027,
            )
            p.box(A, (-0.354, y + i * 0.07, 0.446), (0.029, 0.049, 0.153))
        block(p, A, (0.358, y, 0.39), (0.038, 0.123, 0.226), radius=0.009)
        bolts(p, 0.38, y, 0.393, 0.042, 0.084, 0.009)
        for i in (-1, 1):
            rod(
                p,
                Z,
                (0.382, y + i * 0.038, 0.343),
                (0.406, y + i * 0.038, 0.492),
                0.008,
                8,
            )
        rod(p, Z, (0.407, y - 0.043, 0.493), (0.407, y + 0.043, 0.493), 0.009)
        p.box(R, (0.4, y, 0.331), (0.04, 0.051, 0.172), pitch=7)
        rod(p, D, (0.396, y - 0.049, 0.392), (0.396, y + 0.049, 0.392), 0.017, 10)
        seam(p, (0.354, y - 0.063, 0.279), (0.354, y + 0.063, 0.279))
    block(p, D, (0, 0, 0.049), (0.698, 1.03, 0.099), radius=0.022, collision=True)
    for i in (-1, 1):
        for j in (-1, 1):
            p.box(U, (i * 0.272, j * 0.42, 0.026), (0.181, 0.166, 0.052))
    p.box("Badge", (0.352, 0, 0.315), (0.023, 0.274, 0.193))
    for j in range(3):
        p.box("Locker", (0.347, 0, 0.169 + j * 0.029), (0.022, 0.31, 0.017))


def lid(p):
    p.box(U, (0.336, 0, -0.015), (0.529, 0.829, 0.024))
    for s in (-1, 1):
        p.box(
            "Order" if s > 0 else "Tag",
            (0.336, s * 0.227, -0.03),
            (0.307, 0.268, 0.004),
            yaw=2 * s,
        )
        p.box("Brass", (0.492, s * 0.217, -0.037), (0.027, 0.142, 0.016))
        rod(p, A, (0, s * 0.241 - 0.043, 0), (0, s * 0.241 + 0.043, 0), 0.029, 16)
        rod(p, "Brass", (0, s * 0.241 - 0.11, 0), (0, s * 0.241 + 0.11, 0), 0.012, 10)
        p.box("Parker", (0.08, s * 0.241, 0.006), (0.168, 0.078, 0.035))
        p.box(Y, (0.334, 0.405 * s, 0.075), (0.712, 0.081, 0.044))
        p.box(A, (0.702, s * 0.241, -0.006), (0.056, 0.118, 0.114))
        p.box("Bright", (0.731, s * 0.241, -0.041), (0.025, 0.079, 0.025))
        seam(p, (0.12, 0.426 * s, -0.003), (0.421, 0.426 * s, -0.003))
        for j in range(3):
            p.box(
                "Locker", (0.325, s * (0.064 + j * 0.108), 0.087), (0.485, 0.056, 0.032)
            )
    p.box(R, (0.336, 0, -0.037), (0.389, 0.061, 0.027))
    block(
        p,
        "Locker",
        (0.336, 0, 0.041),
        (0.718, 1.053, 0.091),
        radius=0.024,
        collision=True,
    )
    strap(p, 0.52, 0, 0.097, 0.161)


KIT = {
    "Verschluss": breech,
    "Zufuhr": feed,
    "Zielkopf": sight,
    "Drehkranz": turret,
    "Wiege": barrel,
    "Siegel": seal,
    "Leuchte": bulb,
    "Federhaus": clock,
    "Trichter": bell,
    "Mast": pole,
    "Hebel": lever,
    "Kabelbruch": fault,
    "Fahne": banner,
    "Handfunk": radio,
    "Munition": supplies,
    "Verband": lambda p: supplies(p, True),
    "Nachschub": bin_base,
    "Deckel": lid,
}


def layout():
    w = Layout(NAME)
    w.sockets = {"Leuchte": [((0.109, 0, 0), 14, 215, 14)]}
    d = w.data
    d["replace"] = [
        {"mesh": "SM_Cult_Horn", "cm": q}
        for q in [[-4600, -8700, 200], [-700, 6500, 200], [1439.598, 1439.598, 315]]
    ]
    # Base is already dressed in bastion. Only the rotating assembly is new.
    w.put("SM_Cult_Geschuetzsockel", (61, 7, 1.2), state="east_mount", useUCX=True)
    d["phases"] = {
        "vorposten": {"show": ["centre", "east_mount"], "hide": ["south"]},
        "fertig": {"hide": ["centre", "east_mount"], "show": ["south"]},
    }
    parts = [
        ("gun_breech", "Verschluss", (-23, 44, 0), (-0.935, 0, -0.116)),
        ("gun_feed", "Zufuhr", (23, 33, 0), (-0.77, -0.382, -0.107)),
        ("gun_sight", "Zielkopf", (55, 37, 0), (0.206, 0, 0.331)),
    ]
    for event, key, loc, offset in parts:
        w.zone = "raum2_licht" if event == "gun_breech" else "aussen_hof"
        w.put(key, loc, -25, state=event)
        d["events"][event] = {"hide": [event], "show": []}
    d["articulation"] = []
    for station, pos, yaw in [
        ("east", (61, 7, 2.42), 0),
        ("centre", (0, 0, 1.22), 90),
        ("south", (-7, -60, 1.22), -90),
    ]:
        w.zone = "raum4_innenhof" if station == "centre" else "aussen_hof"
        state = None if station == "east" else station
        base = w.put("Drehkranz", pos, yaw, state=state, visible=station != "south")
        top = w.child(
            base, "Wiege", (0, 0, 0.79), state=state, visible=station != "south"
        )
        d["articulation"].append(
            {
                "station": station,
                "yawIndex": base,
                "pitchIndex": top,
                "pitchLimits": [-8, 20],
                "yawLimits": [-65, 65],
                "unlock": "h2b_gun_defend" if not state else station,
            }
        )
        for key, offset in [(b, xyz) for _, b, _, xyz in parts] + [
            ("Siegel", (0.13, 0.726, 0.476)),
            ("Leuchte", (0.375, -0.526, 0.414)),
        ]:
            pin = key in ("Leuchte", "Siegel")
            w.child(
                base if pin else top,
                key,
                offset,
                90 if key == "Siegel" else 0,
                state=state or ("east_live" if pin else "east_parts"),
                visible=station == "centre",
            )
    d["events"]["h2b_gun_parts_install"] = {"show": ["east_parts"], "hide": []}
    d["events"]["h2b_gun_defend"] = {"show": ["east_live"], "hide": []}
    w.zone = "aussen_uhrturm"
    w.put("Federhaus", (36.4, 12, 56), 180, useUCX=True)
    w.put(
        "SM_Landing_Feder",
        (36.277, 12, 56.81),
        180,
        pitch=-90,
        state="spring_in",
        visible=False,
    )
    d["events"]["h2b_clock_spring"] = {
        "show": ["spring_in"],
        "hide": [],
        "externalHide": ["uhrfeder"],
        "externalShow": ["uhrlicht"],
    }
    d["fallbackCm"] = [3160, -1200, 0]
    for key, pos, yaw in [
        ("north", (-46, 87, 0), 180),
        ("south", (-7, -65, 0), 90),
        ("shrine", (12.41, -15.59, 0), 135),
    ]:
        w.zone = "raum4_innenhof" if key == "shrine" else "aussen_hof"
        event = "h2b_speaker_" + key
        on, off = event + "_on", event + "_off"
        mast = w.put("Mast", pos, yaw)
        w.pair(event, off, on)
        for yes in (False, True):
            kw = {"state": on if yes else off, "visible": not yes}
            w.child(mast, "Trichter", (0, 0, 2.14), pitch=5 if yes else -26, **kw)
            w.child(mast, "Hebel", (0.151, 0, 1.21), pitch=50 if yes else -50, **kw)
        w.child(mast, "Kabelbruch", (0, 0, 2.08), state=off)
        for side in (-1, 1):
            for name, y, z in [("Fahne", 1, 3.04), ("Leuchte", 0.52, 3.05)]:
                w.child(
                    mast,
                    name,
                    (-0.082, side * y, z),
                    state=on,
                    visible=False,
                    oscillateRollDeg=6 if name == "Fahne" else 3,
                )
    w.zone = "aussen_hof"
    for j, (pos, a, zone) in enumerate(
        [
            ((-37, 65, 0), -90, "vorplatz"),
            ((56, 10, 0), 180, "aussen_hof"),
            ((-10, -55, 0), 90, "aussen_hof"),
            ((-50, -15.51, -26), -90, "nest5_wandbild"),
        ]
    ):
        w.zone = zone
        tag = "supply_" + str(j)
        box = w.put("Nachschub", pos, a, useUCX=True)
        for yes in (False, True):
            w.child(
                box,
                "Deckel",
                (-0.333, 0, 0.535),
                pitch=110 if yes else 0,
                state=tag + ("_open" if yes else "_closed"),
                visible=not yes,
            )
        w.pair(tag, tag + "_closed", tag + "_open")
        for i, name in enumerate(("Munition", "Verband")):
            flag = tag + "_" + name
            w.child(box, name, (0, i * 0.426 - 0.213, 0.265), state=flag)
            d["events"][flag] = {"hide": [flag], "show": []}
    d["attachments"]["hand_radio"] = {
        "mesh": "SM_Service_Handfunk",
        "gripCm": [0, 0, 13],
        "speakerCm": [6, 0, 21],
        "characters": ["Tully", "Garrity"],
    }
    d["attachments"]["drops"] = ["SM_Service_Munition", "SM_Service_Verband"]
    return w


views = {
    "parts": ((-21.82, 42.66, 1.08), (-23, 44, 0.18), 58, [], "raum2_licht"),
    "east": (
        (65.48, 0.16, 5.19),
        (61.68, 7, 2.79),
        48,
        ["east_live", "east_parts"],
        "aussen_hof",
    ),
    "horn": (
        (-53.15, 81.15, 2.35),
        (-46.5, 87, 1.56),
        53,
        ["h2b_speaker_north_off", "h2b_speaker_north_on"],
        "aussen_hof",
    ),
    "box": (
        (-35.87, 62.75, 2.44),
        (-37, 65, 0.57),
        39,
        ["supply_0_open", "supply_0_closed"],
        "vorplatz",
    ),
}
