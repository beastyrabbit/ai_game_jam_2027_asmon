"""Single-shot long gun B. Ornamentation follows the project weapon sheet."""

from workshop import A, X, Y, Z, sweep, oval, grid, sin, cos, pi, np
from folk import rings
from armour02 import B, C, F, P, L, stud, spline, hoop

G = "gear"


def rifle(long=False):
    from workshop import parts

    start = len(parts)
    bore = A([0, -16, 96])
    # Swollen walnut stock and cheek comb. The forward hand wraps under the fore-end.
    sweep(
        G,
        "Wood",
        [
            (x, -16, z, h, w)
            for x, z, h, w in [
                (17, 92, 6, 3.8),
                (19, 92, 6.6, 4),
                (25, 93, 5.3, 3.6),
                (32, 93, 3.3, 2.7),
                (39, 93, 4.4, 3.2),
                (50, 92.4, 2.5, 2.68),
                (71, 92.4, 1.8, 2.4),
                (84, 92.7, 0.76, 1.25),
            ]
        ],
        14,
        21,
    )
    sweep(
        G,
        B,
        [
            (16.6, -16, 92, 6.3, 4),
            (17.65, -16, 92, 6.56, 4.25),
            (18.2, -16, 92, 6.53, 4.16),
        ],
        14,
    )
    sweep(
        G,
        "Wood",
        [
            (32, -16, 93, 3),
            (33, -16, 88, 2.18),
            (34, -16, 82, 2.09),
            (35, -16, 75, 2.08),
        ],
        12,
        9,
    )
    rings(G, B, [35, -16, 74], Z, [(0, 1.9), (0.56, 2.66), (1.6, 2.48)])
    rings(
        G,
        P,
        bore,
        X,
        [(32, 3.55), (42, 3.55), (63, 3.16), (103, 2.9), (118, 3.32)],
        10,
        tint=(0.105, 0.09, 0.092),
    )
    for x, r in [(36, 4.21), (46, 3.85), (72, 3.43), (109, 3.63), (116, 3.94)]:
        rings(
            G,
            B,
            bore,
            X,
            [(x, r), (x + 0.27, r + 0.26), (x + 1.53, r + 0.26), (x + 1.96, r)],
            14,
        )
    flared = [
        (116.8, 3.89),
        (119, 4.15),
        (121, 4.17),
        (125, 5.45),
        (129, 7.53),
        (129.45, 7.92),
        (130.2, 7.86),
        (130.3, 6.86),
        (127, 5.48),
        (124, 4.21),
        (118, 2.7),
    ]
    a = np.linspace(0, 2 * pi, 25)
    grid(
        G,
        "Bone" if long else B,
        A(
            [
                bore + x * X + r * (np.cos(a[:, None]) * Y + np.sin(a[:, None]) * Z)
                for x, r in flared
            ]
        ),
    )
    rings(G, F, bore, X, [(118, 2.58), (121.1, 3.33)], 18, shade=0.18)
    for i in range(10):
        a = pi * i / 5
        d = Y * cos(a) + Z * sin(a)
        sweep(
            G,
            B,
            [
                (*(bore + X * x + d * r), w)
                for x, r, w in [
                    (118, 3.87, 0.17),
                    (121, 4.08, 0.46),
                    (125, 5.4, 0.51),
                    (128, 7, 0.17),
                ]
            ],
            7,
            guide=Y,
        )
    for s in (-1, 1):
        for r, y, mat in [
            (5.9, 3.2, B),
            (4.97, 4.11, L),
            (4.43, 4.37, B),
            (3.67, 4.6, P),
            (2.81, 5.08, B),
        ]:
            rings(
                G,
                mat,
                bore + X * 42,
                Y * s,
                [(y - 0.73, r * 0.91), (y - 0.38, r), (y, r * 0.93)],
                16,
            )
        for j in range(8):
            a = pi * j / 4
            oval(
                G,
                B,
                bore + [42 + 4.41 * cos(a), s * 4.32, 4.41 * sin(a)],
                [0.44] * 3,
                6,
                4,
            )
        for z in [91.2, 95.3]:
            sweep(
                G,
                B,
                [
                    (x, -16 + s * d, z + off, r)
                    for x, d, off, r in [
                        (18, 3.69, -1, 0.37),
                        (23, 3.64, -0.6, 0.47),
                        (30, 2.63, 0.67, 0.4),
                        (36, 3.1, -0.38, 0.57),
                        (42, 3.14, 0.42, 0.71),
                    ]
                ],
                7,
                13,
                Z,
            )
        sweep(
            G,
            B,
            [
                (x, -16 + s * 3, 96 + 1.1 * sin((x - 53) * 0.39), 0.28)
                for x in np.linspace(53, 76, 15)
            ],
            6,
            guide=Z,
        )
    oval(G, L, [34, -16, 99.89], [1.84, 1.5, 1.39], 10, 6)
    sweep(
        "breech",
        B,
        [
            (34, -16, 100.27, 0.85),
            (34, -16, 101.7, 1.21),
            (31, -16, 103, 1.18),
            (30, -16, 104, 0.82),
        ],
        10,
        8,
    )
    oval("breech", B, [30, -16, 104], [1.84, 1.25, 1.42], 12, 6)
    rings(G, F, bore, X, [(124, 4.18), (127.5, 5.75)], 24, shade=0.04)
    spline(
        G,
        B,
        [(34, -16, 88), (39, -16, 81), (44, -16, 81), (46, -16, 85), (47, -16, 90)],
        0.64,
        17,
        8,
        Y,
    )
    spline(G, P, [(40, -16, 90), (39, -16, 87), (40, -16, 85)], 0.52, 10, 7, Y)
    for s in (-1, 1):

        def stroke(x, z, y=3.14):
            return bore + [x, s * y, z]

        for x, r in [(42, 2.1), (42, 1.87), (42, 1.38)]:
            hoop(G, C if r == 1.87 else B, stroke(x, 0, 5.21), s * Y, r, 0.51, 18)
        for t in range(12):
            a = pi * t / 6
            stud(G, stroke(42 + 1.94 * cos(a), 1.94 * sin(a), 5.46), 0.18)
        spline(
            G,
            P,
            [stroke(41.8, -1.4, 5.55), stroke(42, 0, 5.65), stroke(42.97, 0.91, 5.66)],
            0.2,
            6,
            6,
            Y,
        )
        stud(G, stroke(42, 0, 5.81), 0.41, C)
        for x in [30, 34, 73, 82, 91, 112]:
            line = [
                stroke(
                    x + 0.84 * t + 0.18 * t * cos(t),
                    1 + 0.2 * t * sin(t),
                    3.12 if x > 45 else 3.75,
                )
                for t in np.linspace(0, 7, 17)
            ]
            spline(G, B, line, 0.184, 19, 6, Y)
        for h in [-2.46, 2.44]:
            spline(
                G,
                B,
                [
                    stroke(x, h, 2.23 if x > 62 else 2.71)
                    for x in [47, 60, 74, 89, 102, 114]
                ],
                0.21,
                17,
                6,
                Y,
            )
        spline(
            G,
            B,
            [
                stroke(x, z, 3.8)
                for x, z in [
                    (17, -4),
                    (22, -2),
                    (26, -2),
                    (31, -1),
                    (33, 1),
                    (32, 2),
                    (31, 1.8),
                ]
            ],
            0.48,
            21,
            7,
            Y,
        )
        spline(
            "breech",
            B,
            [
                stroke(x, z, 0.81)
                for x, z in [(32, 6), (35, 8), (39, 7.63), (42, 8), (44, 9), (45, 8.5)]
            ],
            0.59,
            17,
            7,
            Y,
        )
        for a in range(4):
            x = 118 + a * 0.6
            stud(G, stroke(x, (-1) ** a * 1.41, 4.08), 0.45, C)
    for k, m, p, fs, uv, colors in parts[start:]:
        if long:
            r = np.clip((p[:, 0] - 118) / 11, 0, 1)
            p[:, 1:] = bore[1:] + (p[:, 1:] - bore[1:]) * (1 + 0.46 * r[:, None])
            p[:, 0] += np.clip((p[:, 0] - 80) / 35, 0, 1) * 19 + 5 * r
            if m == "Bone":
                colors[:] *= [1.58, 1.71, 1.97]
        p[:] += [10, -8, 0]
        if m == "Wood":
            colors[:] *= [0.56, 0.43, 0.45]
        elif m == "Plate":
            colors[:] *= [0.68, 0.78, 0.86]
