"""Six further drive studies. Local socket at the origin, distances in cm."""

from math import pi, tau

from forge import D, E, G, I, O, T, cap, flank, gills, pipe
from forms_drone import B, C, L, P, S, block, link, loft, turn
from mathutils import Matrix as M
from modules import bar, box, hull, polar, ring, sides


def coil():
    cap(T, 0, 0, 0, 6, 17)
    cap(B, 0, 0, 9, 5, 2)
    cap(I, 0, 0, 10.15, 3, 0.6)
    turn(C, (0, 0, 0), [(4, -12), (6, -10), (8, -7), (7, -5)], n=16)
    for i in range(3):
        a, b = i * 0.67 + 1.14, i * 0.67 + 6.03
        z = 6 - i * 6
        r = 21 - 2 * i
        c = (0, 0, z)
        ring(T, c, r, 5, 3.8, n=18, a=a, b=b)
        ring(I, (0, 0, z - 0.46), r + 0.18, 1, 0.91, n=18, a=a, b=b)
        ring(C if i != 1 else B, (0, 0, z + 2), r - 0.64, 3, 0.67, n=18, a=a, b=b)
        for t in (a, b):
            block(
                B, polar(r - 2.45, t, z), (5.65, 1.42, 4.76), 0.2, M.Rotation(t, 3, "Z")
            )
        for t in (2.92, 4.57):
            bar(S, polar(5, t, z), polar(r - 3, t, z), 3.7, 2.4)
    cap(L, 0, 0, -12, 3, 1)


def relic():
    # The shards are deliberately suspended apart from the spindle.
    turn(B, (0, 0, 0), [(0.8, -19), (3, -12), (2, -9), (2, 9), (5, 13), (2, 21)], n=8)
    cap(I, 0, 0, 0, 2.4, 22, n=8)
    for i in range(3):
        a = i * tau / 3 + 0.26
        link(f"Shard{i}", polar(11, a), "chassis")
        for mat, outline in [
            (T, [(0.8, 10, -23), (4, 12, -9), (6, 11, 7), (3.8, 14, 16), (1, 12, 22)]),
            (C, [(2, 13, -12), (4.5, 15, -5), (4, 15, 9), (2, 16, 13)]),
            (B, [(3, 15, -5), (4.2, 15, -3), (4.5, 15, 0)]),
        ]:
            rows = []
            for w, r, z in outline:
                rows.append(
                    [
                        polar(r + x * w, a + z * 0.014, z + (i - 1) * 3)
                        + polar(y * w, a + z * 0.014 + pi / 2)
                        for x, y in [
                            (1, 0.18),
                            (0.4, 1),
                            (-0.83, 0.78),
                            (-0.96, -0.15),
                            (-0.18, -1),
                            (0.72, -0.65),
                        ]
                    ]
                )
            loft(mat, rows, bev=0.16)
        pipe(
            I,
            [
                polar(r, a + z * 0.014, z + (i - 1) * 3)
                for r, z in [(8, -12), (5.6, -4), (5.5, 6), (10, 15)]
            ],
            0.67,
        )
    link("chassis", None)


def bellows():
    for s in sides:
        x = 14 * s
        box(T, (x, 0, 0), (3.7, 11, 23), 0.53)
        cap(B, x, 0, 0, 2.45, 25, n=8)
        cap(S, x, 0, 0, 3.8, 8, n=8)
    for j in range(5):
        z = -8 + j * 4
        hull(
            T,
            [
                (-14, 0, z, 6, 1.7),
                (-8, 0, z, 9, 1.7),
                (9, 0, z, 9, 1.7),
                (14, 0, z, 6, 1.7),
            ],
            0.35,
        )
        box(L, (0, 0, z), (18.5, 18.43, 0.74), 0.12)
    for s in sides:
        box(O, (0, 0, s * 11), (34, 21, 4.75), 1.1)
        box(D, (0, 0, s * 14), (28, 17, 2.4), 0.6)
        for x in (-12, 12):
            cap(E, x, 0, s * 15, 1.55, 1.9, n=8)
    gills(0, 0, 15.2, 6, 10, 3.2)
    box(L, (0, 0, -15.3), (16, 10, 0.68))


def rails():
    hull(
        T,
        [(-12, 0, 0, 7, 3), (-7, 0, 0, 12, 6), (8, 0, 0, 12, 6), (21, 0, -1, 4, 2)],
        0.5,
    )
    hull(C, [(-10, 0, 4, 4, 1), (2, 0, 6, 7, 3), (20, 0, 1, 4, 1)], 0.39)
    for side in sides:
        y = side * 12
        hull(
            S,
            [(-37, y, 0, 2, 2), (-27, y, 0, 4, 5), (21, y, 0, 4, 5), (37, y, -2, 2, 1)],
            0.47,
        )
        for z in (-1, 1):
            box(I, (0, y + 3.99 * side, z * 1.72), (44, 0.64, 0.97))
        for x in (-22, -16, -10, -4):
            box(B, (x, y, 5.08), (3, 6, 0.45))
        hull(C, [(10, y, 3, 4, 2), (22, y, 3, 4, 3), (32, y, 0, 2, 2)], 0.25)
        bar(P, (16, y - 3, 5.71), (16, y + 3, 5.71), 2.88, 0.85)
        box(T, (-29, y, 1), (7, 10, 8))
        bar(L, (-36, y, 0), (-32, y, 0), 4)


def bell():
    turn(T, (0, 0, 0), [(17, -16), (16, -11), (10, -4), (7, 6), (6, 11), (3, 17)], n=20)
    turn(
        C,
        (0, 0, 0),
        [(6, 12), (8, 9), (9, 2), (12, -4), (17, -9), (18, -12), (17, -13), (5, 6)],
        n=20,
    )
    for z, r in [(-14, 17.96), (-10, 17.6), (5, 9), (11, 7)]:
        ring(B, (0, 0, z), r, 1.64, 1.76, n=20)
    for j in range(8):
        a = j * pi / 4
        pipe(
            B, [polar(r, a, z) for r, z in [(7, 10), (9, 1), (12, -4), (17, -10)]], 0.61
        )
    cap(D, 0, 0, -16, 17, 2, n=20)
    ring(L, (0, 0, -17.02), 15, 1.92, 0.76, n=24)
    turn(B, (0, 0, -16), [(7, 1), (6, -3), (2, -7)], n=12)
    cap(L, 0, 0, -23, 2.18, 1.46)
    cap(B, 0, 0, 16, 4, 3.2)
    ring(B, (0, 0, 20), 5, 1.61, 2.62, "Y", 16)


def prism():
    hull(D, [(-21, 0, 0, 6, 4), (-11, 0, 0, 10, 8), (10, 0, 0, 2, 2)], 0.5)
    hull(I, [(-11, 0, 0, 3, 3), (1, 0, 1, 4, 4), (24, 0, 0, 0.4, 0.4)])
    for s in sides:
        outline = [(-18, 0), (-9, 6), (13, 9), (35, 15), (12, 17), (-17, 11), (-24, 4)]
        flank(T, [(x, s * z) for x, z in outline], 0, 12, 0.48)
        flank(
            C,
            [
                (x, s * z)
                for x, z in [(-21, 7), (-4, 10), (26, 16), (11, 18), (-12, 16)]
            ],
            0,
            10,
            0.44,
        )
        bar(I, (-9, 6 * s, 6 * s), (24, 6 * s, 12 * s), 1.25)
        for side in sides:
            cap(B, -14, side * 6.4, 7 * s, 4, 1.71, "Y", 10)
            cap(G, -14, side * 7.31, 7 * s, 2.5, 1.05, "Y", 10)
            bar(P, (-9, side * 6, 10 * s), (-6, side * 6, 14 * s), 2.1, 1.1)


studies = {
    "Coil": (coil, 26, 28, None),
    "Relic": (relic, 41, 16, None),
    "Bellows": (bellows, 60, 14, None),
    "Rails": (rails, 52, 32, None),
    "Bell": (bell, 29, -18, None),
    "Prism": (prism, 65, 21, None),
}
