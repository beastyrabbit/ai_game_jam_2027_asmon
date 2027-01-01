"""One amber reservoir and one field-built revival staff."""

import numpy as np
from math import sin, cos, pi
from workshop import X, Y, Z, A, unit, sweep, oval, rod, interp
from armour02 import B, C, L, F, T, hoop, rim, stud, strap, spline
from anatomy02 import grip

capsule = A([-6.0, 38.0, 144.0])
axis = unit(A([0.105, 0.085, 1.0]))
tip = grip + axis * 78


def reservoir():
    k = "capsule"
    profile = [
        (-16, 4.7),
        (-14, 6.51),
        (-11, 8.48),
        (-7, 9.95),
        (-2, 10.51),
        (3, 10.59),
        (8, 9.68),
        (12, 8.16),
        (15, 5.51),
        (16, 4.23),
    ]
    rim(k, "Glass", capsule, Z, profile, 32)
    rim(k, "Amber", capsule, Z, [(z * 0.963, r * 0.894) for z, r in profile], 32)
    for s in (-1, 1):
        rim(
            k,
            C,
            capsule,
            Z * s,
            [
                (12.6, 8.05),
                (12.85, 8.88),
                (14.6, 8.29),
                (15.6, 6.85),
                (16.43, 5.75),
                (17, 5.75),
                (17.51, 6.49),
                (18.2, 6.47),
                (18.6, 4.85),
                (19.06, 4.42),
                (19.46, 2.1),
            ],
            24,
        )
        for z, r in [(12.85, 9.18), (14.41, 8.92), (17.44, 6.87)]:
            hoop(k, B, capsule + Z * s * z, s * Z, r, 0.78, 24)
        for a in np.linspace(0, 2 * pi, 15, endpoint=False):
            stud(k, capsule + [8.83 * cos(a), 8.83 * sin(a), s * 13.7], 0.5)
    oval(k, B, capsule + Z * 19.57, [1.78, 1.78, 0.87], 12, 5)
    for i in range(4):
        a = pi * 0.249 + i * pi * 0.5
        u = X * cos(a) + Y * sin(a)
        v = Y * cos(a) - X * sin(a)
        line = [capsule + Z * z + u * (r + 0.18) for z, r in profile]
        strap(k, C, line, 2.31, 0.91, v)
        for s in (-1, 1):
            spline(k, B, A(line) + s * 0.87 * v + 0.38 * u, 0.172, 14, 6, v)
        for z, r in [(-11.4, 8.4), (0.45, 10.72), (11.4, 8.4)]:
            rim(k, C, capsule + Z * z + u * r, u, [(-0.61, 1.48), (0.71, 1.38)], 8)
            stud(k, capsule + Z * z + u * (r + 0.93), 0.71)
    # The cradle and hose stay with the harness when the reservoir is destroyed.
    rim(
        T,
        L,
        capsule,
        -Z,
        [(19.3, 4.5), (20, 5.91), (22, 7), (27, 7.41), (31, 6.56)],
        20,
    )
    for z in [20, 23, 26.8]:
        hoop(T, B if z == 20 else C, capsule - Z * z, Z, 7.72 if z > 21 else 6.32, 1.56)
    for y in [32, 43]:
        line = A(
            [
                [-9, 15, 119],
                [-14, 21, 128],
                [-13, y, 126],
                [-6, y, 123],
                [0, y, 117],
                [5, y - 4, 114],
            ]
        )
        strap(T, C, line, 4, 2.2, Y)
        for p in line[1:-1]:
            stud(T, p + X * 1.2, 0.95)
    spine = [
        [-13, 14, 122],
        [-19, 21, 130],
        [-20, 28, 141],
        [-19, 32, 151],
        [-14.5, 35, 158],
    ]
    strap(T, C, spine, 4.89, 2.1, Y)
    for p in spine[1:-1]:
        stud(T, A(p) + X * 1.32, 0.82)


def staff():
    k = "gear"

    # Offset raw crook, tapering ferrule, spliced pipe and a pair of uneven ivory tines.
    def pos(h, x=0, y=0):
        return grip + axis * h + X * x + Y * (y + max(0, -h - 9) * 0.088)

    trunk = [
        (-61, 0.31, -1, 1.7),
        (-55, 0.12, -0.7, 2.04),
        (-45, -1, -1.23, 2.45),
        (-32, -0.4, 0.15, 2.14),
        (-21, 0.61, 0.26, 2.84),
        (-13, 0.4, 0, 2.54),
        (-8, 0, 0, 2.33),
        (0, 0, 0, 2.31),
        (10, 0, 0, 2.26),
        (24, 1.17, 0, 2.64),
        (34, 1.43, 0.41, 3.54),
        (42, 0.6, 0.81, 2.92),
        (49, 0, 0, 3.34),
    ]
    sweep(
        k,
        "Wood",
        [(*pos(h, x, y), r, r * 0.86) for h, x, y, r in trunk],
        15,
        34,
        rough=0.15,
    )
    for i in range(4):
        a = i * pi / 2
        spline(
            k,
            "Wood",
            [
                pos(
                    h,
                    x + 0.81 * r * cos(a + 0.071 * h),
                    y + 0.85 * r * sin(a + 0.071 * h),
                )
                for h, x, y, r in trunk[:6]
            ],
            0.52,
            13,
            6,
            Y,
            0.64,
            0.18,
        )
    rim(
        k,
        C,
        pos(-60, 0.3, -1),
        axis,
        [(-4, 0.88), (-2, 1.77), (1, 2.45), (6, 2.55)],
        12,
    )
    for h in [-54, -24, -20, -11, 11, 15, 29, 43, 47]:
        y = -0.82 if h < -40 else 0
        hoop(
            k,
            C,
            pos(h, 0.81 if h > 20 else 0, y),
            axis,
            3.79 if h > 20 else 3.06,
            2.13,
            13,
        )
        hoop(
            k,
            B,
            pos(h + 0.74, 0.81 if h > 20 else 0, y),
            axis,
            3.97 if h > 20 else 3.17,
            0.54,
            13,
        )
    for a, h, run in [(0, -21, 8), (2, 16, 10), (4, 37, 8)]:
        line = [
            pos(
                h + t * 0.8,
                0.64 + (3.23 if h > 30 else 2.81) * cos(a + t * 2 * pi),
                0.23 + (3.15 if h > 30 else 2.77) * sin(a + t * 2 * pi),
            )
            for t in np.linspace(0, run, run * 9)
        ]
        spline(k, "Cord", line, 0.496, len(line), 6, Z)
    spline(
        k,
        C,
        [
            pos(14, 0, 1.2),
            pos(20, 1, 3.71),
            pos(27, 1, 4.12),
            pos(33, 1.14, 4.62),
            pos(45, 1.1, 3.61),
            pos(54, 0.7, 1.64),
        ],
        1.21,
        17,
        10,
    )
    rim(
        k,
        C,
        pos(43),
        axis,
        [
            (0, 2.47),
            (4.5, 3.83),
            (7, 5.11),
            (9.7, 4.85),
            (11, 3.54),
            (15, 2.95),
            (19, 3.46),
            (21, 4.17),
            (21.5, 3.37),
            (20.3, 2.63),
        ],
        16,
    )
    for h, r in [(49, 5.22), (52, 5.09), (57, 3.71), (63, 4.21)]:
        hoop(k, B, pos(h), axis, r, 0.95, 16)
    rim(k, F, pos(63.9), axis, [(-0.3, 2.45), (0.4, 2.94)], 14)
    for s in (-1, 1):
        reach = 73 if s > 0 else 78
        line = [
            (42, 1.27, 1.32, 2.06),
            (49, 2.8, 1.14, 3.1),
            (54, 5.51, 0.1, 3.28),
            (60, 7.34, -0.67, 2.89),
            (65, 7.89, -0.39, 2.34),
            (reach - 4, 6.63, 1.4, 1.27),
            (reach, 4.18, 2.47, 0.085),
        ]
        sweep(
            k,
            "Bone",
            [(*pos(h, x, y * s), r, r * 0.74) for h, y, x, r in line],
            12,
            17,
            X,
            rough=0.078,
        )
        for h, y, r in [(54.5, 5.66, 3.49), (56.4, 6.25, 3.27)]:
            hoop(k, C, pos(h, 0, s * y), unit(Z + Y * 0.36 * s), r, 1.03, 12)
        spline(
            k,
            L,
            [pos(h, x + r * 0.91, y * s) for h, y, x, r in line[1:-1]],
            0.21,
            9,
            5,
            Y,
        )
    # Knurled stopcock, short neck and pipe union facing away from the fingers.
    h = 14
    rim(k, C, pos(h), Y, [(0, 2.8), (3, 3.22), (6, 2.63), (8, 2.73), (10, 2.44)], 12)
    hub = pos(h, 4.1, 4.24)
    rod(k, B, pos(h, 0, 4.24), hub, 1.14)
    ring = [hub + 3.69 * (Y * cos(a) + Z * sin(a)) for a in np.linspace(0, 2 * pi, 21)]
    spline(k, C, ring, 0.66, 21, 7, X)
    for a in np.arange(0, pi, 0.333333 * pi):
        rod(
            k,
            B,
            hub - 3.52 * (Y * cos(a) + Z * sin(a)),
            hub + 3.52 * (Y * cos(a) + Z * sin(a)),
            0.35,
            6,
        )
    stud(k, hub + X * 0.42, 1.17)
    end = pos(h, 0, 9.7)
    hoop(k, B, end, Y, 2.99, 2.1, 10)
    return end


def build():
    reservoir()
    end = staff()
    start = capsule - Z * 22.3
    hoop(T, B, start + Y * 7.7, Y, 3.44, 3.9, 12)
    # The elbow runs inside the wide bend. Keep the hose off the palm and knuckles.
    route = [
        start + Y * 9,
        [-4, 53, 119],
        [9, 57, 110],
        [25, 60, 96],
        [43, 62, 81],
        [58, 65, 73],
        [67, 65, 76],
        end + Y * 5,
        end,
    ]
    line = interp(route, np.linspace(0, 1, 65))
    for j in range(16):
        k = "hose" + str(j)
        q = line[j * 4 : j * 4 + 5]
        spline(k, "Rubber", q, 1.76, 5, 11, X if j < 3 or j > 12 else Y)
        if j in [0, 5, 10, 15]:
            d = unit(q[-1] - q[0])
            hoop(k, C, q[2], d, 2.38, 2.7, 12)
            for s in [-1, 1]:
                hoop(k, B, q[2] + s * d * 1.14, d, 2.5, 0.57, 12)
