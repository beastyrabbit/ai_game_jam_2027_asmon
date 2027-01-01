"""Propeller-free studies for the four existing airframes. Coordinates in centimetres."""

from math import pi, sin

from forge import D, E, G, I, O, T, cap, pipe, plate
from forms_drone import B, C, L, P, R, S, block, link, loft, turn
from mathutils import Matrix as M
from mathutils import Vector as V
from modules import bar, box, hull, polar, ring, sides


def vectors(s, *, flight=False):
    # A swept wing box carries four staggered, armoured exhaust jaws on each side.
    def wing(m, xy, z, h):
        plate(m, [(x, y * s) for x, y in xy], z, h, 0.47)

    wing(D, [(-60, 14), (-68, 54), (-48, 65), (32, 34), (50, 13)], 0, 7)
    wing(T, [(-58, 19), (-63, 41), (-43, 57), (24, 34), (42, 17)], 4, 3.8)
    wing(C, [(-45, 20), (-42, 45), (-18, 37), (-4, 20)], 6, 1.77)
    for j in range(4):
        x = -51 + 31 * j
        y = s * (62 - j * 8.6)
        z = 8 - j * 2.1
        link(f"Drive_{s}_{j}", (x, y, z), "chassis")

        # Each jet points out, down and aft. Heat shutters surround a buried emitter.
        def q(u, v, w, x=x, y=y, z=z, s=s):
            return V((x + u - 0.36 * v, y + s * v, z + w - 0.27 * max(v, 0)))

        def shell(m, sections, b=0.24, q=q):
            loft(
                m,
                [
                    [
                        q(u + dx * w, v, h + dz * t)
                        for dx, dz in [
                            (-1, -0.54),
                            (-0.56, -1),
                            (0.73, -1),
                            (1, -0.35),
                            (1, 0.54),
                            (0.65, 1),
                            (-0.62, 1),
                            (-1, 0.52),
                        ]
                    ]
                    for v, u, h, w, t in sections
                ],
                bev=b,
            )

        shell(
            D,
            [
                (-22, 0, -1, 9, 5),
                (-8, 0, 0, 13, 9),
                (11, 0, 0, 13, 10),
                (19, 0, -3, 10, 8),
            ],
        )
        shell(
            T,
            [
                (-18, 0, 3, 10, 4),
                (-6, 0, 6, 12.6, 7),
                (9, 0, 6, 11.2, 6),
                (26, 0, 3, 7, 2.4),
            ],
        )
        shell(
            C if j in (0, 3) else S,
            [
                (-13, 2, 9, 9, 2),
                (-5, 2, 12, 10, 3),
                (10, 2, 11, 8, 3),
                (23, 2, 7, 5, 1),
            ],
        )
        shell(P, [(-10, 2, 11, 9, 3), (-7, 2, 12, 10, 3.29)])
        shell(R, [(16, 0, -3, 11, 7), (21, 0, -4, 10, 6)])
        shell(B, [(19, 0, -4, 10.6, 6), (21.5, 0, -4, 10, 5.4)], 0.09)
        shell(R, [(20, 0, -4, 9.7, 5), (21.9, 0, -4, 9.2, 4.7)], 0)
        for k in (-1, 1):
            bar(L, q(-7, 22, -4 + 1.85 * k), q(7, 22, -4 + 1.85 * k), 1.42, 1.14)
            bar(S, q(10 * k, 11, -2), q(9 * k, 26, -6), 3.7, 10.4)
            cap(B, *q(11.9 * k, 14, -3), 2.7, 2.4, "X", 10)
            cap(D, *q(12.9 * k, 14, -3), 1.68, 1.11, "X", 8)
            bar(E, q(11 * k, 16, -6), q(10 * k, 24, -9), 1.2)
        if flight:
            shell(T, [(5, 0, -7, 11, 3), (16, 0, -11, 11, 2.6), (19, 0, -13, 9, 1.7)])
            pivot = q(0, 20, -13)
            cap(B, *pivot, 1.95, 17, "X", 10)
            link(f"flap_{s}_{j}", pivot, f"Drive_{s}_{j}")
            shell(S, [(22.09, 0, -13, 8, 1.12), (31, 0, -14, 7, 0.82)], 0)
            bar(C, q(-6, 29, -14.9), q(6, 29, -14.9), 1.78, 0.65)
            link(f"Drive_{s}_{j}", None)
        else:
            shell(T, [(5, 0, -7, 11, 3), (16, 0, -11, 11, 2.6), (24, 0, -14, 8, 1.7)])
        for v in (-5, 0, 5):
            bar(E, q(12.94, v, -3.6), q(12.94, v + 2, 4.71), 1.53, 0.84)
        bar(L, q(-6, 7, -10), q(6, 7, -10), 1.54)
        for k in range(3):
            bar(
                R,
                q(-3, k * 3, 13.82 + k * 0.077),
                q(8, k * 3, 13.82 + k * 0.077),
                1.65,
                1.52,
            )
        link("chassis", None)


def votives(j, a, *, flight=False):
    # Tall lanterns are locked into the perimeter of a single, scalloped brass crown.
    v = polar(1, a)
    u = polar(1, a + pi / 2)
    if j == 0:
        ring(T, (0, 0, -5), 36, 4, 4, n=36)
        ring(B, (0, 0, -2.8), 35, 1.6, 1, n=36)
        ring(I, (0, 0, -7), 35, 1.9, 0.7, n=36)
    bar(T, v * 19 + V((0, 0, -6)), v * 46 + V((0, 0, -4 - v.x * 7)), 10, 4)
    for side in sides:
        bar(
            B,
            v * 23 + u * 4 * side + V((0, 0, -3)),
            v * 46 + u * 4 * side + V((0, 0, -1 - v.x * 7)),
            1.23,
        )
    c = v * 54 + V((0, 0, -v.x * 7))
    link(f"Drive_{j}", c, "chassis")

    def at(rad, z, t=0):
        return c + V((0, 0, z)) + v * rad + u * t

    # Needle, two open arch ribs and an enamel drum with raised tally marks.
    turn(B, c, [(0.75, -28), (3, -24), (5, -17), (9, -14), (9, -12), (6, -11)], n=10)
    turn(C, c, [(8.4, -12), (10, -13), (10, -16), (6, -18), (2.6, -25), (2, -22)], n=10)
    turn(B, c, [(8, 10), (11, 12), (11, 14), (7, 17), (2, 19), (1, 20)], n=10)
    turn(C, c, [(10.7, 14), (10.7, 16), (8, 19), (5, 20), (3, 20), (4, 16)], n=10)
    for k in range(4):
        w = polar(1, a + k * pi / 2 + pi / 4)
        pipe(
            B,
            [
                c + w * 10.43 + V((0, 0, 15)),
                c + w * 10.43 + V((0, 0, 16)),
                c + w * 7.86 + V((0, 0, 19)),
                c + w * 4 + V((0, 0, 20.36)),
            ],
            0.51,
            6,
        )
        bar(B, c + w * 9.63 + V((0, 0, -16)), c + w * 2.18 + V((0, 0, -25)), 0.93)
    cap(B, *at(0, 20), 4.6, 2, n=10)
    cap(G, *at(0, 21.5), 3.7, 1.3, n=10)
    cap(I, *at(0, 22.2), 2.3, 0.57, n=10)
    cap(L, *at(0, -27), 1.42, 3.1, n=8)
    if flight:
        import forms_drone as geo

        start = len(geo.pieces)
        link(f"drum_{j}", c, f"Drive_{j}")
    cap(G, *c, 7.53, 23.5, n=16)
    for dz in (-10, -7.8, 7.8, 10):
        cap(I if abs(dz) == 10 else B, *at(0, dz), 8.06, 1.36, n=16)
    for k in range(12):
        angle = a + k * pi / 6
        block(
            B,
            c + polar(7.5, angle),
            (0.63, 1.2, 7 if k % 2 else 11),
            0.1,
            M.Rotation(angle, 3, "Z"),
        )
        block(
            L,
            c + polar(7.61, angle, 4 if k % 2 else 1),
            (0.6, 2.38, 0.71),
            0,
            M.Rotation(angle, 3, "Z"),
        )
    if flight:
        # Keep the turning enamel inside the fixed crown, arches and radial arm.
        for idx in range(start, len(geo.pieces)):
            key, mat, pts, faces = geo.pieces[idx]
            geo.pieces[idx] = (
                key,
                mat,
                [tuple(c + (V(p) - c) * V((0.71, 0.71, 0.8))) for p in pts],
                faces,
            )
        link(f"Drive_{j}", None)
    for t in sides:
        pipe(
            B,
            [at(0, -15, 7 * t), at(0, -9, 11 * t), at(0, 7, 11 * t), at(0, 15, 8 * t)],
            1.25,
            8,
        )
        bar(C, at(0, -8, 11 * t), at(0, 7, 11 * t), 3.1, 2.92)
    bar(S, at(-9, -12), at(-9, 12), 3, 3)
    link("chassis", None)


def sails(s, *, flight=False):
    # Three swept field sails spread from one armoured wingtip clamp.
    link(f"Drive_{s}", (-58, 147 * s, 0), "chassis")
    hull(
        T,
        [
            (-109, 147 * s, 3, 7, 5),
            (-74, 146 * s, 5, 12, 9),
            (-43, 143 * s, 3, 8, 6),
            (-28, 141 * s, 1, 1, 1),
        ],
        0.5,
    )
    hull(
        C,
        [(-86, 146 * s, 12, 7, 3), (-64, 146 * s, 12, 9, 4), (-39, 144 * s, 7, 5, 2)],
        0.4,
    )
    for k in (-1, 0, 1):
        if flight:
            link(f"Drive_{s}", None)
            cap(B, -46, 168 * s, 4 + 13 * k, 4.2, 9, "Y", 10)
            bar(T, (-44, 146 * s, 5), (-46, 168 * s, 4 + 13 * k), 5, 6)
            link(f"sail_{s}_{k}", (-52, 168 * s, 4 + 13 * k), f"Drive_{s}")
        else:
            cap(B, -61, 155 * s, 5 + k * 6, 3.8, 5, "Y", 10)
        # Three separate blades curve aft around a luminous leading edge.
        path = []
        for i in range(13):
            t = i / 12
            x = -52 - t * (119 - 16 * abs(k))
            y = s * (151 + 17 * sin(t * 2.38) + (1 - abs(k)) * 13 * t)
            z = 4 + k * (5 + 32 * sin(t * 1.76)) + 7 * t
            if flight:
                y = s * (168 + 6 * sin(t * pi) + (1 - abs(k)) * 5 * t)
                z = 4 + k * (13 + 25 * sin(t * 1.76)) + 7 * t
            w = 6 + 8 * sin(t * pi) - 5 * t**6
            path.append((V((x, y, z)), w))

        def leaf(m, scale, shift, depth, path=path, s=s, k=k):
            rows = []
            for p, w in path:
                across = V((0, s, 0.6 * k)).normalized()
                normal = V((0, -0.6 * s * k, 1)).normalized()
                rows.append(
                    [
                        p
                        + across * w * (dy * scale + shift)
                        + normal * dz * min(1, w / 6) * depth
                        for dy, dz in [
                            (-1, 0),
                            (-0.49, -1),
                            (0.72, -0.62),
                            (1, 0),
                            (0.72, 0.62),
                            (-0.49, 1),
                        ]
                    ]
                )
            loft(m, rows, bev=0.16)

        leaf(T, 1, 0, 2.4)
        leaf(C if k else S, 0.46, -0.39, 3.15)
        for side in (-1, 1):
            rail = [
                p + V((0, side * s, 0.6 * side * k)).normalized() * w * 0.94
                for p, w in path
            ]
            pipe(I if side > 0 else B, rail, 1.33 if side > 0 else 0.82, 7)
        for i in (3, 4, 5):
            p, w = path[i]
            direction = V((0, s, k * 0.6)).normalized()
            bar(
                P if i == 3 else D,
                p - direction * w * 0.78,
                p + direction * w * 0.56,
                3,
                6.65,
            )
    link(f"Drive_{s}", None)
    for j in range(4):
        x = -81 + j * 5.2
        bar(R, (x, 141 * s, 15.46), (x, 150 * s, 15.46), 2.16, 1.74)
    link("chassis", None)


def pistons(s, *, flight=False):
    # Vertical freight presses carried in an open truss with a common return pipe.
    hull(
        T,
        [
            (-147, s * 88, 1, 9, 9),
            (-109, s * 88, 1, 18, 14),
            (109, s * 88, 1, 18, 14),
            (147, s * 88, 1, 9, 9),
        ],
        1.08,
    )
    for index, x in enumerate((-103, 0, 103)):
        y = 131 * s
        box(D, (x, s * 84, 0), (46, 57, 23), 2)
        for dx in (-15, 15):
            bar(E, (x + dx, s * 62, 10), (x + dx, s * 108, 21), 5, 5)
        link(f"Drive_{s}_{index}", (x, y, 5), "chassis")

        def chamber(m, outline, z, h, b=0.63, x=x, y=y, s=s):
            plate(m, [(x + dx, y + s * dy) for dx, dy in outline], z, h, b)

        def octagon(a, b, c):
            return [
                (a - c, b),
                (-a + c, b),
                (-a, b - c),
                (-a, -b + c),
                (-a + c, -b),
                (a - c, -b),
                (a, -b + c),
                (a, b - c),
            ]

        # Exposed layers conduct the field down to the broad, armoured foot.
        chamber(D, octagon(34, 32, 12), 11, 32)
        chamber(O, octagon(38, 35, 16), 22, 14, 1.5)
        chamber(T, octagon(34, 31, 17), 30, 5)
        chamber(C, octagon(30, 26, 13), 34, 5)
        chamber(D, octagon(22, 18, 8), 36.7, 3)
        cap(B, x, y, 40, 13, 6, n=12)
        cap(E, x, y, 43, 9, 10, n=12)
        cap(D, x, y, 48, 10, 5, n=12)
        cap(R, x, y, 51, 7.3, 1.6, n=12)
        for side in sides:
            pipe(
                S,
                [
                    (x + side * 25, y, 29),
                    (x + side * 25, y, 43),
                    (x + side * 19, y, 47),
                    (x + side * 9, y, 47),
                ],
                2.61,
                8,
            )
            box(O, (x + side * 25, y, 36), (9, 14, 9))

        for j in range(3):
            z = -7 - 11 * j
            chamber(L, octagon(28, 27, 12), z, 7, 0.54)
            chamber(
                S,
                octagon(33 - j, 31 - j, 14),
                z - (4 if flight and j == 2 else 5.3),
                4 if flight and j == 2 else 5.6,
            )
        if flight:
            link(f"press_{s}_{index}", (x, y, -43), f"Drive_{s}_{index}")
        chamber(T, octagon(28, 25, 12), -39, 7)
        chamber(O, octagon(24, 22, 10), -44, 5)
        chamber(R, octagon(19, 16, 7), -47, 3)
        chamber(L, octagon(15, 13, 6), -49, 1.5)
        link(f"Drive_{s}_{index}", None)
        for side in sides:
            for dy in (-14, 14):
                cap(E, x + side * 32, y + dy, 0, 3.8, 56, n=8)
                cap(B, x + side * 32, y + dy, -24, 5, 8, n=8)
            box(T, (x + side * 35, y, 2), (9, 29, 44), 0.76)
            box(O, (x + side * 39, y, 10), (6, 23, 29), 0.9)
            # Stepped links return over the shoulders, on each face.
            box(R, (x + side * 16, y + 34 * s, 16), (10, 5, 33), 0.41)
            for k in range(6):
                box(
                    E if k % 2 else D,
                    (x + side * 16, y + s * 37, 2 + 5.4 * k),
                    (9, 6, 4.1),
                    0.29,
                )
            cap(B, x + side * 16, y + s * 39, 24, 2.21, 3, "Y", 8)
        box(D, (x, y + 35 * s, 21), (18, 3, 10), 0.3)
        for dx in (-5, 0, 5):
            bar(
                O,
                (x + dx - 2, y + 36.7 * s, 17),
                (x + dx + 2, y + 36.7 * s, 25),
                2.86,
                1,
            )
        link("chassis", None)
    for x in (-52, 52):
        pipe(
            B,
            [
                (x - 18, s * 127, 5),
                (x - 12, s * 126, 17),
                (x + 12, s * 126, 17),
                (x + 18, s * 127, 5),
            ],
            3.3,
            8,
        )
        bar(S, (x, s * 91, -3), (x, s * 130, 5), 9)
        box(T, (x, s * 130, 8), (22, 18, 14), 1)


drives = {"watchbill": vectors, "sextant": votives, "skim": sails, "towline": pistons}
stations = {"watchbill": 8, "sextant": 6, "skim": 2, "towline": 6}
angles = {
    "watchbill": ((59, 12), (27, -25)),
    "sextant": ((10, 20), (154, 1)),
    "skim": ((39, 32), (148, 18)),
    "towline": ((47, 18), (22, -12)),
}


# Only complete modules go into the detail shots.
details = {
    "watchbill": ("Drive_1_3", 69, -8),
    "sextant": ("Drive_0", 56, 7),
    "skim": ("Drive_1", 63, 14),
    "towline": ("Drive_1_0", 51, -16),
}
