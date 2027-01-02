"""Six silhouette studies for selection. Render only, no game exports."""

import sys
from math import cos, pi, sin, tau
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(1, str(Path(__file__).resolve().parents[1] / "drone"))
import drive_set as drive
import forms_drone as geo
import hangar as h
from forge import D, G, I, O, T, cap, flank, gills, patch, pipe, plate
from forms_drone import B, C, L, P, R, S, block, link, loft, turn
from kit import mesh, reset, scene, shot
from mathutils import Matrix as M
from mathutils import Vector as V
from modules import antenna, bar, box, hull, polar, ring, sides


def insert(fn, centre, scale, angle=0):
    start = len(geo.pieces)
    fn()
    rot = M.Rotation(angle, 3, "Z")
    for j in range(start, len(geo.pieces)):
        k, m, pts, faces = geo.pieces[j]
        geo.pieces[j] = (
            k,
            m,
            [tuple(V(centre) + rot @ V(p) * scale) for p in pts],
            faces,
        )


def lamplighter():
    # A hanging lantern. Its tall pierced handle and illuminated slit are the face.
    turn(T, (0, 0, 0), [(6, -11), (11, -6), (11, 5), (8, 11), (4, 13)], n=12)
    turn(C, (0, 0, 0), [(11, 0), (12, 4), (12, 6), (8, 11), (4, 13)], n=12)
    for m, z, r, hgt in [
        (B, 11, 8.4, 1.3),
        (P, 6, 12.2, 1.5),
        (S, -5, 12, 2),
        (B, -8, 10, 1),
    ]:
        cap(m, 0, 0, z, r, hgt, n=12)
    ring(B, (0, 0, 19), 8.6, 1.9, 2.7, "X", 30)
    ring(I, (1.39, 0, 19), 7.99, 0.44, 0.22, "X", 30)
    cap(B, 0, 0, 27, 1.6, 3)
    for j in range(3):
        a = (j * 2 + 1) * pi / 3
        v = polar(1, a)
        bar(T, v * 7 + V((0, 0, 4)), v * 21 + V((0, 0, 3)), 4, 4)
        bar(B, v * 7 + V((0, 0, 10)), v * 21 + V((0, 0, 5)), 1.4)
        insert(drive.bell, v * 21 + V((0, 0, 1)), 0.41, a)
    for j in range(12):
        a = tau * j / 12
        if j:
            bar(B, polar(11.9, a, 4), polar(11.5, a, -5), 0.74)
        if j % 2 == 0:
            pipe(B, [polar(9, a, -8), polar(7.5, a, -20), polar(4.5, a, -23)], 0.68)
    cap(G, 11.4, 0, 0, 4.2, 1.7, "X", 12)
    for s in sides:
        bar(C, (12.3, 4 * s, 3), (13, 1.6 * s, 5.4), 1.2)
        bar(L, (12.4, 2 * s, 1.6), (12.4, 0, -1.7), 0.76)
    turn(L, (0, 0, -9), [(5, 0), (6, -3), (5.4, -9), (2, -14)], n=12)
    cap(B, 0, 0, -23, 5.5, 2)
    cap(T, 0, 0, -25, 3, 3)
    cap(L, 0, 0, -27, 1.24, 2.1)


def gleaner():
    # Low, open harvesting basket with an off-centre dish and two hinged pincers.
    box(T, (-6, 0, -11), (48, 48, 9), 1.4)
    for s in sides:
        for x in (-25, 16):
            box(S, (x, s * 27, 1), (8, 28, 8), 0.7)
            insert(drive.bellows, (x, s * 39, 1), 0.89)
        hull(
            C,
            [
                (-34, 23 * s, 2, 4, 7),
                (-22, 25 * s, 6, 6, 12),
                (21, 25 * s, 6, 5, 12),
                (28, 22 * s, 3, 3, 6),
            ],
            1,
        )
        box(P, (2, s * 25, 6), (5, 10.6, 24.6))
        for j in range(5):
            box(B, (-21 + 8 * j, s * 19.7, 1), (1.2, 2, 25))
        box(T, (-4, 19 * s, 15), (49, 3, 4))
        for j in range(5):
            box(B, (-4, 19 * s, -7 + 4 * j), (47, 1.2, 0.84))
        bar(S, (19, 17 * s, 4), (33, 29 * s, -13), 6, 7)
        cap(B, 32, 28 * s, -11, 6, 8, "Y", 12)
        cap(D, 32, 32 * s, -11, 3.4, 2, "Y", 8)
        cap(S, 32, 33.3 * s, -11, 1.8, 0.83, "Y", 6)
        rod_a = V((36, s * 30.2, -15))
        rod_b = V((45, s * 30.2, -22))
        bar(D, rod_a, rod_b, 3.3)
        for t in (0.25, 0.56, 0.87):
            cap(B, *rod_a.lerp(rod_b, t), 0.92, 4, "Y", 8)
        flank(
            O,
            [(28, -14), (37, -9), (49, -21), (49, -32), (44, -29), (41, -22)],
            s * 26,
            8,
            0.85,
        )
        bar(T, (45, s * 26, -24), (55, s * 13, -31), 5)
        for j in range(3):
            bar(
                S,
                (48 + j * 2.9, s * (21 - j * 4), -27 - j * 2),
                (48 + j * 2.9, s * (13 - j * 4), -33 - j * 1),
                2.6,
            )
    box(D, (-27, 0, 4), (7, 44, 28))
    for j in range(6):
        box(B, (-15 + 6 * j, 0, -5), (2, 40, 1.5))
    box(C, (20, 0, 4), (9, 40, 21), 1.6)
    box(R, (25, 0, 6), (3, 35, 13), 1.1)
    for j in range(7):
        box(L, (26.7, (j - 3) * 4.4, 6), (1, 2.7, 9 - abs(j - 3) * 1.6))
    insert(lambda: antenna(4), (-22, 23, 17), 2.4)
    gills(13, -25, 18.3, 5, 6, 1.9)
    patch(-10, 25, 18.3, 1.8)


def longhand():
    # A beam with a sighting comb and a single luminous plumb weight.
    hull(
        T,
        [
            (-118, 0, 1, 6, 5),
            (-92, 0, 2, 11, 11),
            (68, 0, 2, 10, 8),
            (112, 0, -1, 4, 3),
        ],
        1,
    )
    for x in (-84, 83):
        box(S, (x, 0, 2), (18, 72, 8), 1)
        for s in sides:
            # Twin induction windings encircle a horizontal suspended lug.
            for shift in (-4, 4):
                ring(T, (x + shift, s * 38, 4), 16, 5.2, 6, "X", 24)
                ring(B, (x + shift + 3, s * 38, 4), 15, 3.8, 1.3, "X", 24)
                ring(I, (x + shift + 3.7, s * 38, 4), 12, 1.1, 1.2, "X", 24)
            for k in (-1, 1):
                box(C, (x, s * 38, 4 + k * 14), (22, 18, 6), 1.2)
                box(P, (x, s * 38, 4 + k * 17), (5, 18, 1))
            bar(B, (x - 16, s * 38, 4), (x + 18, s * 38, 4), 4)
            cap(L, x + 18, s * 38, 4, 2.4, 2.3, "X")
            bar(T, (x - 13, s * 38, 3), (x - 6, s * 25, 2), 3.7)
            bar(B, (x + 15, s * 7, 4), (x, s * 30, 7), 2)
            box(C, (x, s * 21, 5), (12, 13, 6), 0.8)
    for s in sides:
        box(C, (-6, s * 9, 8), (122, 6, 7), 0.65)
        box(B, (-9, s * 10, -6), (156, 3, 3))
        for j in range(20):
            x = -62 + 6 * j
            box(B if j % 5 else P, (x, s * 10, 11.8), (1.1 if j % 5 else 3.2, 4, 1.2))
            if j % 2 == 0:
                bar(S, (x, s * 10, -5), (x + 8, s * 10, 7), 1.9)
    box(C, (-87, 0, 10), (28, 22, 9), 1)
    box(P, (-85, 0, 10), (6, 23, 10))
    insert(lambda: antenna(5), (-48, 0, 10), 3.7)
    hull(C, [(52, 0, 8, 10, 6), (85, 0, 6, 15, 7), (109, 0, 4, 7, 5)], 0.9)
    hull(D, [(88, 0, 0, 11, 5), (113, 0, 1, 10, 7), (119, 0, -1, 5, 4)], 0.9)
    bar(I, (117, -4, 4), (119, 4, 1), 1.7)
    for j in range(3):
        box(L, (111 - j * 6, 10.1, 2), (2.6, 1.3, 2 + j * 1.1))
    cap(B, 92, 0, -7, 7, 6)
    cap(S, 92, 0, -15, 2.5, 14)
    turn(B, (92, 0, -20), [(6, 1), (7, -4), (1, -15)], n=10)
    cap(L, 92, 0, -33, 1.7, 5)
    patch(74, 0, 13.43, 2.7)


def loom():
    # A wide central void threaded with light. Each rail ends in a spool and reed.
    for s in sides:
        hull(
            T,
            [
                (-149, s * 51, 0, 7, 5),
                (-129, s * 51, 0, 15, 16),
                (111, s * 51, 0, 16, 15),
                (150, s * 51, 0, 8, 7),
            ],
            2,
        )
        for j in range(6):
            x = -130 + 52 * j
            box(S, (x, s * 66, 0), (22, 32, 12), 1.2)
            insert(drive.coil, (x, s * 82, 2), 0.96, s * pi / 2)
            box(C, (x, s * 49, 15), (34, 22, 8), 1.1)
            box(B, (x, s * 38, 4), (12, 9, 16), 1)
            cap(D, x, 32 * s, 4, 5, 15, n=10)
            cap(I, x, 32 * s, 12, 4, 2)
            if j in (1, 4):
                box(P, (x, s * 49, 15), (9, 23, 9))
            if j < 5:
                bar(I, (x, s * 32, 7), (x + 52, -s * 32, 7), 1.16)
        box(C, (131 * s, 0, 0), (23, 98, 17), 2)
    box(D, (142, 0, 1), (15, 68, 16), 1)
    for j in range(5):
        box(L, (150, (j - 2) * 12, 2), (2, 8, 3))
    for j in range(7):
        x = -132
        y = (j - 3) * 8
        cap(B, x, y, 14, 2.6, 19)
        cap(C, x, y, 23 + 3 * (3 - abs(j - 3)), 2, 8 + 6 * (3 - abs(j - 3)))
        cap(I, x, y, 28 + 6 * (3 - abs(j - 3)), 1.2, 3)


def warden():
    # A ribbed processional shield. Slit under a heavy brow, stepped crown behind.
    def shield(mat, outline, x, w):
        loft(
            mat,
            [
                [(x - abs(y) * 0.41 + d, y, z) for y, z in outline]
                for d in (-w / 2, w / 2)
            ],
            bev=1.5,
        )

    box(T, (-21, 0, 9), (64, 74, 142), 4)
    for s in sides:
        for i in range(4):
            z = -59 + i * 45
            y = (57 + 9 * i) * s
            bar(S, (-31, 0, z), (-39, y, z + 6), 11, 9)
            insert(drive.prism, (-42, y, z + 5), 0.94, pi)
        shield(
            D, [(0, 100), (s * 74, 72), (s * 67, -22), (s * 48, -64), (0, -116)], 38, 16
        )
        shield(
            C,
            [(s * 4, 89), (s * 67, 64), (s * 60, -17), (s * 38, -58), (s * 4, -97)],
            49,
            9,
        )
        shield(P, [(s * 48, 71), (s * 58, 68), (s * 52, -34), (s * 40, -52)], 55, 3)
        shield(T, [(0, 53), (s * 59, 42), (s * 54, 17), (0, 21)], 56, 7)
        bar(L, (62, 0, 38), (42, s * 44, 33), 4, 3)
        bar(B, (56, 4 * s, 12), (56, 4 * s, -89), 4)
        for j in range(6):
            z = 11 - 10 * j
            bar(T, (51, 13 * s, z), (41, 37 * s, z - 6), 3.7)
        bar(B, (12, 73 * s, 70), (16, 69 * s, -25), 6)
        for y in (22, 48):
            x = -7 if y == 22 else -18
            bar(T, (x, y * s, 56), (x - 10, y * s, 126 - y * 0.52), 9)
            cap(B, x - 10, y * s, 126 - y * 0.52, 6, 6)
            cap(I, x - 10, y * s, 130 - y * 0.52, 3.8, 4)
        for j in range(3):
            y = (j * 9 + 17) * s
            bar(P if j == 1 else T, (3, y, -48), (-12 - j * 6, y, -127 + j * 14), 6, 1)
    cap(B, 35, 0, 92, 15, 10, "X", 10)
    cap(T, 42, 0, 92, 10, 7, "X", 8)
    block(C, (47, 0, 93), (6, 3, 14), 0.6)


def ferry():
    # Thick swept crescent with three shuttered lantern bays and a dorsal harp.
    for s in sides:
        for j in range(10):
            a = pi * 0.485 * j / 10
            b = pi * 0.485 * (j + 1) / 10

            def span(t, inner=0, xoff=0, s=s):
                return (
                    235 * cos(t) - 123 - ((142 - 83 * t) * (inner)) + xoff,
                    s * 270 * sin(t),
                )

            outline = [span(a), span(b), span(b, 1), span(a, 1)]
            plate(T, outline, 3, 24 - 10 * a, 1.7)
            plate(
                P if j == 7 else C,
                [
                    span(a, 0.07),
                    span(b - 0.01, 0.07),
                    span(b - 0.01, 0.64),
                    span(a, 0.64),
                ],
                16 - 4 * a,
                10 - 4 * a,
                0.85,
            )
            if j in (2, 4, 6):
                for v in (0.22, 0.41, 0.6, 0.79):
                    t = a + (b - a) * v
                    bar(
                        T,
                        (*span(t, 0.27), 21 - 4 * a),
                        (*span(t, 0.51), 21 - 4 * a),
                        2.7,
                    )
            bar(B, (*span(a, 0.79), 14 - 6 * a), (*span(b, 0.79), 14 - 6 * b), 4)
            bar(I, (*span(a, 0.02), -1), (*span(b, 0.02), -1), 4.3, 5)
        for j in range(3):
            y = s * (211 + j * 22)
            x = -12 - 36 * j
            hull(
                D,
                [(x - 78, y, -4, 4, 4), (x - 12, y, 2, 11, 11), (x + 18, y, 4, 6, 7)],
                0.66,
            )
            hull(B, [(x - 72, y, 1, 3, 1), (x - 13, y, 9, 5, 4)], 0.23)
            cap(I, x - 79, y, -4, 4, 4, "X")
    hull(
        D,
        [
            (-94, 0, 1, 8, 7),
            (-35, 0, 5, 47, 19),
            (58, 0, 6, 46, 22),
            (138, 0, 2, 13, 9),
        ],
        1.9,
    )
    hull(C, [(-48, 0, 18, 17, 5), (21, 0, 23, 26, 10), (123, 0, 12, 17, 4)], 0.92)
    hull(G, [(43, 0, 26, 19, 3), (67, 0, 23, 23, 9), (114, 0, 13, 12, 4)], 1)
    for s in sides:
        bar(B, (47, 22 * s, 30), (112, 13 * s, 17), 2.6)
        bar(I, (75, 23 * s, 25), (110, 13 * s, 17), 2.1)
        bar(P, (16, 24 * s, 32), (25, 4 * s, 33), 5.2)
    for y in (-83, 0, 83):
        x = 34 if y else 57
        hull(
            T,
            [(x - 64, y, -14, 8, 7), (x - 21, y, -19, 21, 16), (x + 39, y, -12, 14, 9)],
            1.4,
        )
        cap(B, x, y, -29, 16, 8, n=12)
        cap(L, x, y, -41, 12, 19, n=12)
        cap(B, x, y, -51, 12.5, 4, n=12)
        for s in sides:
            block(C, (x, s * 17 + y, -27), (47, 5, 12), 1.1)
    for j in range(5):
        bar(
            L,
            (135 - abs(j - 2) * 5, (j - 2) * 10, -4),
            (137 - abs(j - 2) * 5, (j - 2) * 10, 6 - abs(2 - j)),
            3.3,
        )
    for s in sides:
        pipe(
            B,
            [(21, s * 8, 31), (-12, s * 7, 60), (-42, s * 8, 57), (-58, s * 7, 14)],
            3,
        )
        for j in range(5):
            x = -30 + j * 8
            bar(S, (x, s * 7, 28), (x, s * 7, 58 - max(0, x + 10) * 0.89), 1.5)


models = [
    ("Lamplighter", lamplighter, 56, 24, 9),
    ("Gleaner", gleaner, 108, 38, 25),
    ("Longhand", longhand, 240, 54, 23),
    ("Loom", loom, 308, 46, 40),
    ("Warden", warden, 254, 31, 9),
    ("NightFerry", ferry, 540, 27, 24),
]
for name, build, size, az, el in models:
    if "only" in sys.argv and name not in sys.argv:
        continue
    reset()
    link("chassis", (0, 0, 0), "root")
    build()
    pts, info = mesh(name, size, 0)
    print("STUDY", name, info, flush=True)
    if "check" not in sys.argv:
        h.lights(size, (pts.max(0) + pts.min(0)) / 2)
        shot(
            scene,
            pts,
            az,
            el,
            name,
            *((610, 468, 4) if "quick" in sys.argv else (1072, 820, 12)),
        )
