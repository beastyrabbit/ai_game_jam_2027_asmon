"""Marsh folk. All fittings are authored in bind space."""

from workshop import (
    interp,
    A,
    X,
    Y,
    Z,
    unit,
    pi,
    cos,
    sin,
    grid,
    oval,
    rod,
    sweep,
    rng,
    np,
)

S = "Skin"
B = "Brass"
P = "Plate"
L = "Hide"
F = "Fold"
C = "chest"
H = "head"
G = "gear"
cap = A([-11.0, 37.0, 143.0])
handle = A([43.0, 46.0, 87.0])
eyes = {}


def face():
    # Flatten the muzzle, recess the eyes and crease the lower jaw.
    a, v = np.meshgrid(np.linspace(0, 2 * pi, 45), np.linspace(-1.51, 1.51, 22))
    y = np.sin(a) * np.cos(v)
    x = np.cos(a) * np.cos(v)
    z = np.sin(v)
    socket = np.exp(-(((abs(y) - 0.51) / 0.22) ** 2) - ((z - 0.11) / 0.285) ** 2) * (
        x > 0
    )
    mottled = 0.025 * np.sin(11 * a + 3 * v) * np.cos(8 * v - 4 * a) + 0.014 * np.cos(
        17 * a + 2 * v
    )
    w = 1 + mottled - 0.17 * socket
    p = np.stack(
        [
            20.5 + 17.6 * x * w + 1.6 * np.maximum(0, x) ** 3,
            20.2 * y * w,
            124 + 14.2 * z * w,
        ],
        -1,
    )
    grid(H, S, p, (0.87 + 0.13 * z - 0.58 * socket + 4 * mottled))
    oval("throat", S, [19, 0, 110], [14, 15, 8.2], 18, 9, 0.78, power=0.87)
    for i in range(3):
        sweep(
            "throat",
            S,
            [
                (27, -11, 110 - i * 1.65, 0.21),
                (30, -7, 109 - i * 1.65, 0.73),
                (32, 0, 108 - i * 1.65, 0.91),
                (30, 7, 109 - i * 1.65, 0.73),
                (27, 11, 110 - i * 1.65, 0.21),
            ],
            7,
            12,
            Z,
            0.68,
        )
    oval(H, S, [33, 0, 116], [6.5, 12.8, 4.75], 22, 9, 0.93, power=0.85, rough=0.037)
    for j in range(3):
        line = []
        for t in np.linspace(-1, 1, 17):
            line.append(
                (
                    40.2 - 10.2 * t * t,
                    14 * t,
                    119.2 - 4.25 * t * t + (j - 1) * 1.13,
                    (0.53 if j == 1 else 1.15) * (1 - 0.75 * t * t),
                )
            )
        sweep(
            H,
            F if j == 1 else S,
            line,
            9,
            guide=Z,
            shade=0.92 if j != 1 else 0.27,
            rough=0.045,
        )
    for s, tag in [(1, "r"), (-1, "l")]:
        eye = A([35.65, s * 10.15, 125.45])
        eyes[tag] = eye
        oval(H, F, eye - X * 0.83, [3.62, 4.21, 3.83], 16, 8, 0.35)
        oval(H, "Eye", eye, [3.22, 3.54, 3.34], 20, 11)
        oval(
            H,
            "Eye",
            eye + [2.94, s * 0.76, 0.03],
            [0.45, 1.98, 1.86],
            14,
            7,
            tint=(0.18, 0.076, 0.022),
        )
        oval(
            H,
            "Eye",
            eye + [3.24, s * 0.77, 0.04],
            [0.32, 1.68, 1.41],
            16,
            8,
            tint=(0.003, 0.002, 0.001),
        )
        # Eyelid is a rotating spherical sector around the eyeball.
        a, b = np.meshgrid(np.linspace(-1.42, 1.42, 17), np.linspace(0.37, 1.92, 6))
        field = np.stack((np.cos(a) * np.cos(b), np.sin(a), np.cos(a) * np.sin(b)), -1)
        # Thin closed shell with a rounded rim
        grid(
            "lid_" + tag,
            S,
            eye
            + np.concatenate((field * 4.42, field[::-1] * 4.22), axis=0).transpose(
                1, 0, 2
            )[:, [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0]],
            0.91,
        )

        def fold(pts, thick=1, tone=1):
            sweep(
                H,
                S,
                [(x, y * s, z, r * thick) for x, y, z, r in pts],
                10,
                13,
                Z,
                tone,
                rough=0.061,
            )

        fold(
            [
                (39, 3, 125, 0.8),
                (38.6, 6.6, 127.6, 2.1),
                (35.2, 11.4, 130, 3.3),
                (30, 16.3, 131.4, 2.8),
                (22, 18, 129, 1.3),
                (16, 17, 127, 0.23),
            ],
            1.02,
            1.12,
        )
        fold(
            [
                (38, 2, 127, 0.18),
                (36, 5, 130, 1.3),
                (32, 9, 132, 2.4),
                (27, 12, 134.1, 1.36),
                (16, 13, 132, 0.35),
            ],
            1,
            0.84,
        )
        for j in range(3):
            fold(
                [
                    (38 - j * 1.8, 5 + j * 1.7, 124 - j * 3, 0.35),
                    (37 - j * 1.6, 10 + j, 122 - j * 2.7, 1.2),
                    (32 - j * 1.4, 15 + j, 122.4 - j * 2.7, 1.54),
                    (26 - j, 18.5 + j * 0.35, 125 - j * 3, 1.7),
                    (19, 20 - j * 0.2, 127 - j * 3, 1.27),
                    (11, 16, 126 - j * 2, 0.24),
                ],
                1,
                0.98 - 0.09 * j,
            )
        oval(H, S, [39.1, s * 3.35, 123.2], [1.23, 1.41, 1.25], 11, 6)
        oval(H, F, [40.15, s * 3.6, 123.4], [0.33, 0.57, 0.29], 9, 5, 0.3)
        for j in range(29):
            a = rng.uniform(0.25, 2.25)
            v = rng.uniform(0.36, 1.34)
            pt = [
                20.5 + 17.5 * cos(a) * cos(v),
                s * 20.1 * sin(a) * cos(v),
                124 + 14.03 * sin(v),
            ]
            r = rng.uniform(0.44, 1.66)
            oval(H, S, pt, [r, r * 0.89, r * 0.69], 6, 4, rng.uniform(0.6, 1.18))


def rings(k, mat, c, axis, profile, m=14, **kw):
    sweep(
        k,
        mat,
        [(*(A(c) + axis * d), r) for d, r in profile],
        m,
        guide=Y if abs(axis[1]) < 0.9 else Z,
        **kw,
    )


def capsule():
    k = "capsule"
    oval(k, "Amber", cap, [10.4, 10.4, 17.2], 26, 16, power=0.85)
    for s in (-1, 1):
        rings(
            k,
            B,
            cap,
            Z * s,
            [
                (12, 8.2),
                (12.3, 8.75),
                (13.9, 8.6),
                (14.2, 7.93),
                (16.6, 5.78),
                (17, 5.8),
                (17.3, 6.22),
                (18, 6),
                (18.3, 4.34),
                (19.2, 3.97),
                (19.9, 1.2),
            ],
            20,
        )
        rings(k, L, cap, Z * s, [(14.31, 7.92), (14.95, 7.49)], 20)
        for j in range(10):
            a = pi * j / 5
            oval(k, B, cap + [8.57 * cos(a), 8.57 * sin(a), 13.1 * s], [0.44] * 3, 6, 4)
    for i in range(4):
        a = (i + 0.5) * pi / 2
        q = A([cos(a), sin(a), 0])
        for offset, mat, r in [(0, L, 1.04), (0.68, B, 0.53)]:
            sweep(
                k,
                mat,
                [
                    (*(cap + q * (rad + offset) + Z * z), r)
                    for z, rad in [
                        (-13, 7.6),
                        (-9, 9.3),
                        (-4, 10.3),
                        (0, 10.45),
                        (4, 10.3),
                        (9, 9.3),
                        (13, 7.6),
                    ]
                ],
                8,
                12,
            )
    rings(C, L, cap, -Z, [(19.6, 5), (21, 6), (22, 8), (25, 9), (30, 7)], 16)
    for s in (-1, 1):
        sweep(
            C,
            B,
            [(-6, 24, 112, 3), (-12, 30, 119, 2), (-13, 37 + 6 * s, 122, 1.5)],
            10,
            6,
        )


def shell(k, c, r, lo, hi, mat=P, trim=True):
    # overlapping forged bands with turned lips
    def band(a, b, add, metal):
        ring = np.linspace(0, pi * 2, 19)
        p = []
        sh = []
        for t, offset, val in [
            (a, -0.54, 0.48),
            (a, 0.34, 0.92),
            (a + 0.05, 0.68, 1),
            (b - 0.04, 0.38, 0.82),
            (b, 0, 0.54),
            (b, -0.72, 0.38),
        ]:
            rad = sin(t) * (r + offset + add)
            p.append(
                np.stack(
                    [
                        np.cos(ring) * rad,
                        np.sin(ring) * rad,
                        np.full_like(ring, cos(t) * (r + offset + add)),
                    ],
                    -1,
                )
                + c
            )
            sh.append([val])
        grid(k, metal, A(p), A(sh))

    band(lo, hi, 0, mat)
    if trim:
        band(hi - 0.13, hi + 0.012, 0.82, B)


def shoulder(s, slim=False):
    base = A([0, 31 * s, 106])
    for j in range(3 if not slim else 2):
        shell(
            C,
            base,
            (13 if slim else 15.1) - j * 0.8,
            0.07 + j * 0.414,
            0.57 + j * 0.414,
            L if slim and j == 0 else P,
            j != 1,
        )
    for a in np.linspace(-1.12, 1.32, 7):
        oval(C, B, base + [14.7 * cos(a), 14.7 * sin(a), 3.37], [0.61] * 3, 7, 4)
    for j in range(2 if not slim else 1):
        radius = (13 if slim else 15.1) - 0.8 * (j + 1)
        for a in np.linspace(-1.51, 1.51, 9):
            q = A([cos(a), sin(a), 0])
            d = A([-sin(a), cos(a), 0])
            start = 0.562 + 0.414 * j
            line = [
                (*(base + (radius + 0.28) * (sin(t) * q + cos(t) * Z)), 0.145)
                for t in np.linspace(start, start + 0.34, 4)
            ]
            sweep(C, F, line, 5, guide=d)
            point = (
                base
                + (radius + 0.34) * (sin(start + 0.24) * q + cos(start + 0.24) * Z)
                + d * 0.74
            )
            oval(C, B, point, [0.31] * 3, 5, 3)


def grip(k, c, s):
    # Four curved digits and opposing thumb around a 4.2 cm shaft.
    oval(k, S, c + [-2.2, 3.9 * s, 0], [6.6, 3.95, 7.34], 14, 8, power=0.78)
    for j in range(4):
        z = 4.7 - j * 3.1
        sweep(
            k,
            S,
            [
                (*(c + [x, y * s, z + dz]), r)
                for x, y, dz, r in [
                    (-3, 4, 0, 2.14),
                    (1, 5, 0, 1.96),
                    (4, 3.1, 0, 1.67),
                    (4.33, 0, 0, 1.59),
                    (3.34, -2.43, 0.04, 1.58),
                    (1, -3.96, 0.28, 1.42),
                    (-0.54, -3.9, 0.35, 0.53),
                ]
            ],
            9,
            11,
            Z,
            rough=0.04,
        )
    sweep(
        k,
        S,
        [
            (*(c + [x, y * s, z]), r)
            for x, y, z, r in [
                (-6, 3, 1, 2.1),
                (-6, -1, 3, 2.6),
                (-4, -4, 4, 2.3),
                (-1, -5.7, 4.2, 1.86),
                (2, -5.6, 3, 1.37),
                (3, -5.1, 2.4, 0.46),
            ]
        ],
        10,
        10,
        Z,
    )


def staff():
    rod(G, "Wood", handle - 17 * Z, handle + 59 * Z, 2.03, 14)
    for z in [-17, -12, 9, 24, 47, 55]:
        rings(
            G,
            B,
            handle + Z * z,
            Z,
            [
                (0, 2.25),
                (0.25, 2.71),
                (0.75, 2.7),
                (0.94, 2.47),
                (2.7, 2.4),
                (3.1, 2.65),
                (3.5, 2.44),
            ],
        )
    rings(G, L, handle, Z, [(33, 2.12), (48, 2.2)])
    rings(
        G,
        B,
        handle,
        Z,
        [(55, 2.4), (57, 3.9), (59, 4.1), (60, 3.66), (64, 1.4), (70, 0.32)],
    )
    for s in [-1, 1]:
        sweep(
            G,
            B,
            [
                (*(handle + [0, s * y, z]), r, r * 0.67)
                for z, y, r in [
                    (57, 2, 1.7),
                    (61, 4.7, 2.4),
                    (66, 6.2, 2),
                    (71, 5, 1.2),
                    (75, 2, 0.12),
                ]
            ],
            10,
            13,
            X,
        )
    oval(G, B, handle + Z * 67, [2.1, 2.1, 3.7], 12, 7)
    rod(G, B, handle + Z * 11, handle + Z * 11 + Y * 5, 1.95)


def route(grip):
    return interp(
        [
            (-11, 45.4, 121),
            (-12, 54, 117),
            (-6, 59, 103),
            (11, 67, 87),
            (28, 78, 79),
            (grip[0], grip[1] + 16, grip[2] - 5),
            grip,
        ],
        np.linspace(0, 1, 17),
    )


def hose():
    path = route(handle + 11 * Z + Y * 5)
    for j, (a, b) in enumerate(zip(path, path[1:])):
        k = "hose" + str(j)
        d = unit(b - a)
        rod(k, "Rubber", a - d * 0.26, b + d * 0.26, 1.46, 10)
        oval(k, "Rubber", a, [1.49] * 3, 8, 5)
        if j in [0, 4, 10, 14]:
            rings(
                k,
                B,
                (a + b) * 0.5,
                d,
                [(-1.62, 1.52), (-1.4, 1.89), (1.4, 1.89), (1.62, 1.52)],
                10,
            )


def upper(slim=False):
    face()
    shoulder(1, slim)
    shoulder(-1, slim)
    if not slim:
        capsule()
        staff()
        grip("hand_r", handle, 1)
        hose()


def scales(k, z, rx, ry, count, mat=P, height=7.6):
    for i in range(count):
        a = 2 * pi * i / count
        line = []
        for u, w, h, depth in [
            (-0.52, 0.62, 0.35, 1.25),
            (-0.39, 0.96, 0.89, 1.15),
            (0.39, 0.98, 0.79, 0.3),
            (0.48, 0.86, 0.27, 0.12),
        ]:
            row = []
            for v, t in [
                (-0.97, 0),
                (-0.79, 1),
                (0, 1.23),
                (0.79, 1),
                (0.97, 0),
                (0, -0.8),
                (-0.97, 0),
            ]:
                phi = a + v * w * pi / count
                d = depth + h * t
                row.append(
                    [
                        (rx + d) * cos(phi),
                        (ry + d) * sin(phi),
                        z + u * height + 0.74 * abs(v),
                    ]
                )
            line.append(row)
        shade = rng.uniform(0.72, 1.09) * A([[0.62], [0.99], [0.86], [0.52]])
        grid(k, mat, A(line), shade)
        if cos(a) > 0.16:
            oval(
                k,
                B,
                [(rx + 2.35) * cos(a), (ry + 2.35) * sin(a), z - 1.6],
                [0.39] * 3,
                5,
                3,
            )


def trunk(slim):
    size = 0.89 if slim else 1
    sweep(
        C,
        L,
        [
            (0, 0, z, rx * size, ry * size)
            for z, rx, ry in [
                (59, 13, 16),
                (70, 15.7, 20),
                (82, 17.1, 22.4),
                (94, 20.4, 26.8),
                (102, 19, 25),
                (110, 13, 18),
                (114, 10, 14),
            ]
        ],
        24,
        12,
    )
    for i, (rx, ry) in enumerate(
        [(16, 20.6), (17.2, 22.7), (19.3, 25.3), (20.3, 26.5), (19.4, 25.2)]
    ):
        scales(
            C,
            73 + i * 6.48,
            rx * size,
            ry * size,
            17 if slim else 21,
            L if slim and i % 2 else P,
        )
    sweep(
        C,
        L,
        [
            (0, 0, z, x * size, y * size)
            for z, x, y in [(61, 16, 20), (62, 17.8, 22), (69, 17.8, 22), (70, 16, 20)]
        ],
        22,
    )
    for h in (62, 69):
        sweep(C, B, [(0, 0, z, 18 * size, 22.3 * size) for z in [h, h + 0.54]], 24)

    def buckle(c, a, b):
        for s in [-1, 1]:
            rod(C, B, c + a * s - b, c + a * s + b, 0.62, 7)
            rod(C, B, c + b * s - a, c + b * s + a, 0.62, 7)
        rod(C, B, c - a, c + a * 0.3, 0.43, 6)

    buckle(A([18 * size, 0, 65.6]), Y * 5, Z * 3.48)
    belt = [
        (19, -13, 70),
        (21, -9, 76),
        (22.9, -4, 82),
        (23.6, 3, 88),
        (23, 11, 94),
        (18, 20, 102),
        (12, 23, 110),
        (5, 23, 117),
        (-4, 22, 116),
        (-14, 17, 107),
        (-20, 11, 96),
        (-22, 1, 86),
        (-19, -8, 76),
        (-15, -12, 69),
    ]
    for off in [0, -1.7, 1.7]:
        sweep(
            C,
            L if not off else B,
            [
                (
                    x * size,
                    (y + off) * size,
                    z - off,
                    0.94 if not off else 0.19,
                    3 if not off else 0.19,
                )
                for x, y, z in belt
            ],
            8,
            22,
            guide=(0, 1, -1),
            shade=1 if not off else 0.62,
        )
    buckle(A([24.4 * size, 6.6, 91]), A([-0.64, 2.9, -2.61]), A([-0.4, 2.7, 2.87]))
    for s in (-1, 1):
        oval(C, L, [-8, 21 * s, 63], [6, 4.6, 7.8], 10, 7, power=0.46)
        oval(C, L, [-8, 22 * s, 66], [6.43, 4.64, 4.1], 10, 6, 1.48, power=0.48)
        oval(C, B, [-8, 26.8 * s, 64], [1.2, 0.52, 1.31], 7, 4)
        sweep(
            "strap_" + ("r" if s > 0 else "l"),
            L,
            [
                (18, 9 * s, 62, 0.91, 2),
                (20, 6 * s, 56, 0.82, 2),
                (23, 5 * s, 48, 0.81, 2),
                (24, 5 * s, 43, 0.75, 1.76),
            ],
            7,
        )
    oval("pelvis", L, [0, 0, 57], [16, 21, 12], 18, 8, power=0.74)


def leg(s, tag, slim):
    a, b, c = joints(s)
    thigh = "thigh_" + tag
    shin = "shin_" + tag
    foot = "foot_" + tag
    f = 0.89 if slim else 1
    for k, i, j, r in [(thigh, a, b, 10 * f), (shin, b, c, 8.8 * f)]:
        sweep(
            k,
            S,
            [
                (*(i + (j - i) * t), r * w)
                for t, w in [
                    (-0.05, 0.57),
                    (0.14, 0.99),
                    (0.36, 1.08),
                    (0.81, 0.8),
                    (1, 0.81),
                    (1.11, 0.45),
                ]
            ],
            12,
            9,
            rough=0.052,
        )
        u = unit(j - i)
        if k == thigh:
            rings(
                k,
                P,
                i,
                u,
                [(11, 9 * f), (12, 11.6 * f), (13, 11.9 * f), (16, 11.6 * f)],
                13,
            )
            for h in (12, 15):
                rings(k, B, i, u, [(h, 12 * f), (h + 1.24, 12.13 * f)], 14)
        else:
            rings(
                k,
                P,
                i,
                u,
                [(6, 10 * f), (9, 10.6 * f), (10, 9.3 * f), (11, 8.7 * f), (12, 8 * f)],
                14,
            )
            for h, r2 in [(6, 10.7), (10, 9.88)]:
                rings(k, B, i, u, [(h, r2 * f), (h + 1.23, r2 * f)], 14)
            for j in range(7):
                q = np.cross(Y, u) * cos(j * 0.48 - 1.44) + Y * sin(j * 0.48 - 1.44)
                rod(k, F, i + 8 * u + q * 10.4 * f, i + 11 * u + q * 8.9 * f, 0.17, 5)
    oval(foot, L, c + [3, 0, -0.6], [13.2, 10.4 * f, 6.28], 16, 8, power=0.66)
    oval(foot, P, c + [4, 0, -4.88], [14.5, 11.1 * f, 2.122], 16, 6, power=0.52)
    for j in (-1, 0, 1):
        pt = c + [14 - j * j, j * 7 * f, -3]
        oval(foot, P, pt, [7, 3.54 * f, 3.96], 10, 6, power=0.76)
        oval(foot, B, pt + [5.1, 0, -0.39], [2.12, 3.12 * f, 2.6], 9, 5)
        oval(foot, S, pt + [6, 0, -0.57], [1.83, 2.63 * f, 2.02], 8, 5)


def joints(s):
    return A([[0, 13 * s, 57], [14, 23 * s, 33], [0, 26 * s, 7]], float)


def arm_points(s, slim):
    if slim:
        return A(
            [
                [0, 31 * s, 106],
                [20, 38 * s, 82],
                [46, 7, 85] if s > 0 else [31, -19, 84],
            ],
            float,
        )
    return A(
        [[0, 31 * s, 106], [14, 38 * s, 78], handle if s > 0 else [35, -42, 70]], float
    )


def arm(s, tag, slim):
    a, b, c = arm_points(s, slim)
    f = 0.88 if slim else 1
    k = "arm_" + tag
    sweep(
        k,
        S,
        [
            (*(a + (b - a) * t), r * f)
            for t, r in [
                (-0.08, 7),
                (0.1, 10.82),
                (0.32, 11.39),
                (0.55, 10.7),
                (0.8, 8.3),
                (1, 8.03),
                (1.15, 5),
            ]
        ],
        16,
        12,
        rough=0.055,
    )
    k = "wrist_" + tag
    d = unit(c - b)
    l = np.linalg.norm(c - b)
    rings(
        k,
        S,
        b,
        d,
        [
            (-3, 6 * f),
            (2, 8.88 * f),
            (l * 0.4, 8 * f),
            (l - (5.8 if s > 0 else 3.8), 4.3 * f),
        ],
        14,
        rough=0.046,
    )
    rings(
        k,
        P,
        b,
        d,
        [(3, 9 * f), (6, 9.4 * f), (l * 0.55, 8.6 * f), (l - 11.2, 6.95 * f)],
        14,
    )
    for h, r in [(3, 9.5), (7, 9.55), (l - 14.4, 8.4), (l - 12.6, 7.74)]:
        rings(k, B, b, d, [(h, r * f), (h + 1.2, r * f)], 14)
    for j in range(11):
        q = unit(np.cross(d, Z))
        u = q * cos(j * pi * 2 / 11) + np.cross(d, q) * sin(j * pi * 2 / 11)
        rod(k, F, b + d * 4 + u * 9.3 * f, c - d * 11.35 + u * 7.1 * f, 0.18, 5)
    if not slim and s > 0:
        oval("hand_r", S, c + [-6.3, 1.9, 0], [4.42, 4.47, 5.6], 10, 7)
    if s < 0 and not slim:
        oval("hand_l", S, c, [6.7, 5.3, 7.63], 13, 8, power=0.77)
        for j in range(4):
            sweep(
                "finger_l",
                S,
                [
                    (*(c + [x, (j - 1.5) * 2.65, z]), r)
                    for x, z, r in [
                        (1, -2, 1.89),
                        (3, -5, 1.72),
                        (3.1, -9, 1.47),
                        (1, -12, 1.28),
                        (-1, -12.7, 0.5),
                    ]
                ],
                8,
                8,
            )
        sweep(
            "hand_l",
            S,
            [
                (*(c + off), r)
                for off, r in [
                    ([1, 3, 2], 2.65),
                    ([5, 5, -2], 2.16),
                    ([6, 5, -5], 1.7),
                    ([5, 5, -7], 0.52),
                ]
            ],
            9,
            8,
        )


def body(slim):
    trunk(slim)
    for s, t in [(1, "r"), (-1, "l")]:
        leg(s, t, slim)
        arm(s, t, slim)
