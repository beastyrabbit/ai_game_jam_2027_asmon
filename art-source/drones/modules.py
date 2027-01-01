"""One local coordinate system per attachment. +X nose, +Z up. Centred prototypes."""

from math import cos, pi, sin, tau

import forms_drone as geo
from forms_drone import B, C, L, P, R, S, block, loft, pin, rod, turn
from mathutils import Matrix as M
from mathutils import Vector as V

sides = (-1, 1)


def box(m, p, s, b=0.32):
    block(m, p, s, min(b, min(s) * 0.24))


def disc(m, p, r, d, axis="Z", n=24):
    pin(m, p, r, d, axis, n, lip=min(r * 0.14, d * 0.22))


def ring(m, p, r, w, d, axis="Z", n=36, a=0, b=tau):
    h = d / 2
    turn(
        m,
        p,
        [
            (r - w, -h),
            (r - 0.14 * w, -h),
            (r, -0.69 * h),
            (r, 0.69 * h),
            (r - 0.2 * w, h),
            (r - w, h),
        ],
        axis,
        n,
        (a + 0.002, b - 0.002),
    )


def bar(m, a, b, w, h=None):
    rod(m, a, b, w, h or w, w * 0.13)


def polar(r, a, z=0):
    return V((r * cos(a), r * sin(a), z))


def hull(m, rows, bevel=0.12):
    loft(
        m,
        [
            [
                (x, y + w * j, z + h * k)
                for j, k in [
                    (-1, -0.48),
                    (-0.68, -1),
                    (0.68, -1),
                    (1, -0.48),
                    (1, 0.48),
                    (0.68, 1),
                    (-0.68, 1),
                    (-1, 0.48),
                ]
            ]
            for x, y, z, w, h in rows
        ],
        bev=bevel,
    )


def lens(x, y, z, r):
    disc(S, (x, y, z), r, 0.72 * r, "X")
    disc(B, (x + 0.39 * r, y, z), 0.87 * r, 0.23 * r, "X")
    disc(R, (x + 0.53 * r, y, z), 0.72 * r, 0.13 * r, "X")
    disc(L, (x + 0.61 * r, y, z), 0.54 * r, 0.12 * r, "X")


def face(n):
    if n == 1:
        box(C, (0, 0, 0), (3, 12, 5.7), 1)
        for s in sides:
            lens(2, s * 3, 0, 2.83)
        for z in (-1, 0, 1):
            box(S, (2.2, 0, z), (1, 1.3, 0.46))
    elif n == 2:
        box(S, (0, 0, 0), (3, 9, 4))
        for s in sides:
            bar(C, (0, s * 3, 0), (3, s * 6, -1), 3.2)
            disc(B, (3, s * 5.7, -0.85), 1.85, 4, "X")
            lens(5, s * 5.7, -0.85, 1.96)
            bar(P, (1, s * 2, 1.8), (2, s * 5.2, 1.3), 0.75)
    elif n == 3:
        hull(C, [(-1, 0, 0, 4, 3), (1.2, 0, 0, 7, 2.5), (3, 0, 0, 6, 2)])
        box(R, (3, 0, 0), (1.2, 11, 2.7))
        box(L, (3.66, 0, 0.1), (0.3, 10, 0.64))
        box(P, (2.2, 0, 2.25), (2, 8, 0.35))
    elif n == 4:
        disc(C, (0, 0, 0), 5, 3, "X", 6)
        for j in range(6):
            a = j * pi / 3
            lens(1.7, 3.1 * cos(a), 3.1 * sin(a), 1.35)
        lens(2, 0, 0, 1.56)
    elif n == 5:
        box(S, (0, 0, -1), (4, 7, 3))
        disc(B, (0, 0, 1), 2, 1.8)
        box(C, (0, 0, 3.8), (4, 5, 4.4))
        lens(2.3, 0, 4, 2.18)
        bar(B, (2, -2, -1), (4, -2, -3), 0.72)
        bar(B, (2, 2, -1), (4, 2, -3), 0.72)
    elif n == 6:
        hull(S, [(-1, 0, 0, 5, 3), (1, 0, 0, 7.3, 3), (3, 0, -0.8, 4, 2.2)])
        for s in sides:
            bar(L, (3.35, s * 0.65, -0.28), (2.28, s * 5.8, 1.12), 0.9)
            bar(C, (3.36, s * 0.34, 0.93), (1.75, s * 7, 2.57), 2, 1.55)
        box(P, (3.51, 0, -1.45), (1.5, 1.6, 3.4))
    elif n == 7:
        box(S, (0, 0, 0), (3.8, 10, 5.6))
        for i in range(-2, 3):
            lens(1.9, i * 2.7, 0, 1.37)
            box(C, (0.7, i * 2.7, 2.1), (3.7, 2.55, 1))
        box(P, (0.2, 0, -2.24), (4, 11, 1.55))
    elif n == 8:
        disc(C, (0, 0, 0), 4.8, 4, "X")
        lens(2.3, 0, 0, 4.55)
        ring(P, (3, 0, 0), 4.78, 0.57, 0.72, "X")
        for s in sides:
            box(B, (0.5, s * 4.8, 0), (3, 1.4, 2.8))
    elif n == 9:
        box(C, (0, 0, 0), (3, 12, 6))
        box(S, (1.8, 0, 0), (1.7, 11, 5.5))
        box(L, (2.7, 0, 0), (0.6, 9, 3.7))
        for s in sides:
            box(B, (3.4, 0, s * 2.3), (1, 12, 0.85))
        for i in range(-2, 3):
            box(R, (3.6, i * 2.4, 0), (0.85, 0.65, 5.1))
    else:
        hull(C, [(-2, 0, 0, 5, 3), (1, 0, 0, 5, 3), (7, 0, -1, 1.2, 1)])
        for s in sides:
            bar(B, (1, 4 * s, 0), (9, 2 * s, -2), 0.7)
            disc(S, (9, 2 * s, -2), 0.75, 1.8)
        box(P, (1, 0, 2.84), (2, 3, 0.54))


def antenna(n):
    disc(S, (0, 0, 0.5), 2.6, 1)
    disc(B, (0, 0, 1.1), 1.72, 0.5)
    if n == 1:
        for s in sides:
            bar(S, (0, s, 1), (-2, s * 4, 8), 0.6)
            disc(B, (-2, 4 * s, 8), 0.9, 1.2)
            disc(L, (-2, 4 * s, 9), 0.77, 1)
    elif n == 2:
        box(C, (0, 0, 2), (2, 8, 2))
        for s in sides:
            bar(B, (0, 3 * s, 2), (0, 3 * s, 10), 1)
            box(P, (0, 3 * s, 9), (1.4, 1.4, 3))
        box(S, (0, 0, 5), (1, 1, 7))
    elif n == 3:
        ring(C, (0, 0, 5.6), 5.2, 1.2, 1.5, "X")
        ring(B, (0, 0, 5.6), 3.1, 0.5, 1, "X")
        box(S, (0, 0, 3), (1, 1.7, 4.5))
    elif n == 4:
        disc(S, (0, 0, 2.5), 1.1, 4)
        turn(C, (0, 0, 3), [(1, 0), (6, 2.4), (6, 3.4), (5.5, 3.4), (0.85, 0.8)], n=32)
        ring(P, (0, 0, 5.54), 6.1, 0.4, 0.6)
        disc(B, (0, 0, 6), 0.42, 5)
        disc(L, (0, 0, 9), 0.75, 1.7)
    elif n == 5:
        bar(S, (0, 0, 1), (-4, 0, 9), 0.75)
        for j in range(5):
            box(B, (-1 - 0.75 * j, 0, 3 + 1.5 * j), (0.58, 12 - j * 1.7, 0.45))
    elif n == 6:
        loft(
            C,
            [
                [(x, y, z) for x, y in [(a, -0.55), (b, -0.55), (b, 0.55), (a, 0.55)]]
                for z, a, b in [(1, -2, 2), (8, -6, -3), (12, -6, -5)]
            ],
        )
        box(P, (-4, 0, 8), (3, 1.22, 1))
    elif n == 7:
        disc(R, (0, 0, 2), 1.7, 2)
        turn(C, (0, 0, 2.4), [(2, 0), (5, 1), (5, 2.4), (3.6, 3.7), (1, 4)], n=32)
        ring(S, (0, 0, 4.1), 5.11, 0.48, 0.9)
    elif n == 8:
        disc(S, (0, 0, 6), 0.41, 11)
        for i in range(40):
            bar(
                B,
                polar(2.2, i * pi / 6, 1 + i * 0.24),
                polar(2.2, (i + 1) * pi / 6, 1 + (i + 1) * 0.24),
                0.48,
            )
        disc(P, (0, 0, 11), 2.5, 0.75)
    elif n == 9:
        box(S, (0, 0, 5), (1, 1, 9))
        box(C, (0, 0, 9), (2.2, 13, 2.2))
        for s in sides:
            box(P, (0, 6 * s, 9), (2.5, 1.3, 2.5))
    else:
        for s in sides:
            bar(C, (0, s, 1), (-6, 6 * s, 6), 2.6, 0.9)
            bar(P, (-6, 6 * s, 6), (-7, 7 * s, 7), 2.6, 0.9)


def rotor(n, phase=0, spin=1):
    # Blade roots turn with their cap. Stationary guards are outside the swept radius.
    disc(S, (0, 0, -1.74), 2.22, 1.84)
    disc(B, (0, 0, -2.68), 1.63, 0.4)
    if n in (1, 4, 6, 8):
        if n == 1:
            ring(S, (0, 0, 0), 9.62, 1.33, 4.05)
            for i in range(4):
                a = i * pi / 2
                ring(C, (0, 0, 0), 10, 1.5, 4.35, n=12, a=a, b=a + 1.32)
                ring(P, (0, 0, 0), 10, 1.5, 4.35, n=3, a=a + 1.32, b=a + pi / 2)
        if n == 4:
            turn(
                S,
                (0, 0, 0),
                [(8, -3), (9, -3), (10, 1), (10, 2.7), (8, 2.7)],
                "Z",
                36,
                (0, tau - 0.001),
            )
            ring(B, (0, 0, 2), 10.18, 1.13, 1.6)
            ring(C, (0, 0, -1), 9.64, 1.2, 2.3)

        if n == 6:
            for a in (0, pi):
                ring(C, (0, 0, 0), 10, 1.6, 3.2, n=14, a=a + 0.32, b=a + 2.42)
                ring(P, (0, 0, 0), 10, 1.6, 3.2, n=3, a=a + 2.42, b=a + 2.8)
        if n == 8:
            ring(C, (0, 0, 0), 10.5, 1.4, 3, n=6)
            ring(S, (0, 0, -1.2), 10.75, 1.4, 1.36, n=6)
        for j in range(4 if n != 6 else 2):
            a = (pi / 2 if n == 6 else 0.7) + j * tau / (2 if n == 6 else 4)
            bar(S, (0, 0, -1.7), polar(9, a, -1.7), 1.18, 0.74)
    if n in (3, 9):
        for s in sides:
            box(C, (s * 9, 0, 0), (1.45, 19.5, 3))
            box(S, (0, s * 9, 0), (19.5, 1.45, 3.2))
            bar(S, (0, 0, -1.7), (0, s * 9, -1.7), 1, 0.86)
            if n == 9:
                for t in sides:
                    box(P, (8.9 * s, 8 * t, 0), (2, 3.5, 3.7))
        if n == 3:
            for i in range(-2, 3):
                box(B, (i * 3.4, 0, 1.84), (0.46, 19, 0.47))
    if n == 10:
        turn(
            C,
            (0, 0, -1),
            [(8.6, -4), (9.8, -3), (10, 2), (9.6, 3), (7.7, 3), (7.4, -3)],
            "Z",
            36,
            (0, tau - 0.001),
        )
        ring(P, (0, 0, -2), 10.1, 0.62, 1.1)
        ring(B, (0, 0, 2), 8.2, 1.25, 1.4)
        disc(R, (0, 0, -1.74), 7.65, 1)
        ring(L, (0, 0, 1), 6.72, 0.52, 0.43)
        owner = geo.owner
        geo.link(f"{owner}_spin_{spin}", (0, 0, 0), owner)
        turn(B, (0, 0, 0), [(2.4, -0.79), (2.6, 0.6), (1.72, 1.98), (0.64, 2.64)], n=24)
        for j in range(6):
            rot = M.Rotation(j * tau / 6, 3, "Z")
            loft(
                S,
                [
                    [
                        rot @ V((x, y + a * w, a * 0.48 + z))
                        for a, z in [(-1, -0.14), (-1, 0.14), (1, 0.14), (1, -0.14)]
                    ]
                    for x, y, w in [
                        (2.1, 0, 0.7),
                        (4.1, 0.54, 1.5),
                        (5.63, -0.72, 0.94),
                    ]
                ],
            )
        geo.link(owner, None)
        return
    levels = [(0, spin)] if n != 7 else [(0, spin), (3.2, -spin)]
    if n == 7:
        disc(B, (0, 0, 1.93), 0.76, 1.14)
    owner = geo.owner
    for z, sign in levels:
        key = f"{owner}_spin_{sign}"
        geo.link(key, (0, 0, z), owner)
        count = [0, 5, 3, 4, 7, 2, 4, 3, 5, 4][n]
        end = [0, 6.8, 10, 7.4, 7.2, 11, 7.6, 9.7, 6.92, 7.55][n]
        wide = [0, 1.12, 1.56, 1.32, 1.25, 0.78, 1.06, 1.18, 0.85, 1.78][n]
        disc(S, (0, 0, z), 2.24, 1.35)
        disc(B, (0, 0, z + 0.75), 1.67, 0.42)
        disc(R, (0, 0, z + 1.08), 0.86, 0.52, n=12)
        if n == 4:
            turn(B, (0, 0, 1.25), [(1.48, 0), (1.2, 1.43), (0.48, 2.8)], n=24)
        for j in range(count):
            rot = M.Rotation(phase + j * tau / count + 0.32725 * z, 3, "Z")

            def layer(t, w, k, rot=rot, z=z, sign=sign, end=end):
                return [
                    V((0, 0, z))
                    + rot @ V((t * end, sign * (dy * w + k), dy * 0.28 + dz))
                    for dy, dz in [(-1, -0.12), (-1, 0.12), (1, 0.12), (1, -0.12)]
                ]

            a = layer(0.24, 0.56, 0)
            b = layer(0.57, wide, 0.42)
            c = layer(0.83, wide * 0.85, -0.16)
            d = layer(0.97, wide * 0.63, -0.44 if n != 6 else -1.32)
            loft(C if n in (2, 7) else S, [a, b, c])
            loft(P if n in (2, 5, 6, 7, 9) else S, [c, d])
        geo.link(owner, None)


def body(n):
    if n == 1:
        turn(
            C,
            (0, 0, 0),
            [
                (4.8, -10),
                (6.3, -8),
                (7.22, -4),
                (7.16, 2),
                (6.68, 6),
                (5, 9),
                (3.8, 10),
            ],
            "X",
            24,
        )
        for x in (-5.4, 4.7):
            ring(P, (x, 0, 0), 7.25, 1.1, 1.43, "X")
        box(S, (0, 0, -5), (17, 9, 4), 1)
    if n == 2:
        hull(
            C,
            [
                (-12, 0, 1, 1.8, 2),
                (-2, 0, 1, 5, 4.7),
                (6, 0, 0, 6, 4),
                (10, 0, -1, 4, 3),
            ],
        )
        for s in sides:
            bar(B, (-9, 2 * s, 2), (7, s * 5, 1), 1.2)
            bar(P, (-5, s * 2, 4), (8, s * 2, 3.8), 1)
    if n == 3:
        box(S, (0, 0, 0), (19, 13, 9), 1)
        for s in sides:
            box(C, (0, s * 7, 0), (21, 4, 12), 0.9)
            box(P, (3, s * 7, 0), (3, 4.2, 12.25))
            for i in range(3):
                box(B, (-7 + 2 * i, s * 9, 0), (1, 0.6, 6))
    if n == 4:
        turn(C, (0, 0, 0), [(6, -4), (10, -2.5), (10, 0), (8.2, 2), (5, 3.6)], n=32)
        ring(P, (0, 0, 0), 10.12, 0.8, 1.28)
        disc(S, (0, 0, 3.5), 4.5, 1)
    if n == 5:
        for s in sides:
            box(S, (0, 2.4 * s, 0), (34, 2, 3.7))
            for j in range(4):
                box(C, (-12 + 8 * j, 2.4 * s, 1.9), (7.6, 2.7, 1))
        for x in (-16, 0, 16):
            box(B, (x, 0, 0), (1.2, 7.8, 4))
    if n == 6:
        hull(
            S,
            [(-14, 0, 1, 5, 3), (-7, 0, 1, 8, 5), (5, 0, 0, 6, 4), (13, 0, -1, 3.6, 2)],
        )
        for s in sides:
            hull(
                C,
                [
                    (-13, 5 * s, 3, 2, 2.8),
                    (-7, 5 * s, 3, 3.7, 3.15),
                    (11, 3 * s, 0, 2.1, 2.4),
                ],
            )
            for j in range(3):
                box(R, (-10 + 2 * j, 5 * s, 6.1), (1.1, 4.4, 0.48))
        box(P, (-1, 0, 4), (15, 2, 1.5))
    if n == 7:
        box(S, (0, 0, 0), (17, 18, 8), 1.2)
        for j in (-1, 0, 1):
            box(C, (0, 6.6 * j, 2), (21, 6.25, 10), 1)
            box(P, (-5, 6.6 * j, 7), (2.8, 5.6, 0.38))
        for s in sides:
            box(B, (0, s * 10, -1), (15, 1.1, 3))
    if n == 8:
        for s in sides:
            hull(
                C,
                [(-15, 6 * s, 0, 1.6, 1.8), (1, 6 * s, 0, 2, 3), (12, 4 * s, 0, 2, 3)],
            )
        for x in (-12, 10):
            disc(S, (x, 0, 0), 1.86, 14, "Y")
        box(P, (11, 0, 1), (4, 7, 3))
    if n == 9:
        box(S, (0, 0, -1), (24, 10, 5), 0.7)
        for x in (-8, 0, 8):
            box(C, (x, 0, 1), (7.6, 14, 7), 1)
        for s in sides:
            bar(B, (-10, 7 * s, -1), (10, 7 * s, -1), 1.55)
            box(P, (0, s * 6, 1), (2, 2.6, 7.4))
    if n == 10:
        hull(
            C,
            [
                (-17, 0, 0, 1.8, 1.5),
                (-1, 0, 0, 4.4, 3.4),
                (7, 0, 0, 4.2, 3.1),
                (16, 0, -1, 2.4, 1.7),
            ],
        )
        hull(S, [(-4, 0, 2, 1.8, 1), (3, 0, 3, 3, 1.6), (11, 0, 1, 2, 1)])
        for s in sides:
            bar(P, (-8, s * 3, 0), (11, s * 3, 0), 1)


def foot(n):
    for s in sides:
        if n == 1:
            for a in sides:
                bar(S, (a * 4, s * 3, 0), (a * 7, s * 5, -5), 1)
            bar(B, (-8, s * 5, -5), (8, s * 5, -5), 1.2)
            bar(S, (8, s * 5, -5), (10, s * 5, -4), 1.1)
        elif n == 2:
            for a in sides:
                bar(S, (a * 3, s * 3, 0), (a * 7, s * 6, -6), 1.25)
                disc(C, (a * 7, s * 6, -6), 2, 1.6)
            box(B, (0, s * 3, -0.25), (7, 1.7, 1))
        elif n == 3:
            box(S, (0, s * 5, -2), (7, 1.3, 4))
            disc(R, (0, s * 6, -5), 4, 2.6, "Y")
            disc(B, (0, s * 7.4, -5), 2, 1, "Y")
        elif n == 4:
            bar(S, (0, s * 3, 0), (0, 5 * s, -4), 1.3)
            ring(
                B,
                (0, 0, -4),
                6.1,
                1.2,
                1.2,
                n=16,
                a=0 if s == 1 else pi,
                b=pi if s == 1 else tau,
            )
        elif n == 5:
            bar(S, (0, s * 3, 0), (0, s * 5, -3), 1.5)
            hull(
                C,
                [
                    (-9, s * 5, -3, 1.4, 1),
                    (1, s * 5, -4, 2.26, 2),
                    (6, s * 5, -4, 2.24, 2),
                    (10, s * 5, -2, 1, 0.75),
                ],
            )
        elif n == 6:
            for a in sides:
                bar(B, (a * 4, s * 3, 0), (a * 6, s * 6, -4), 1.5)
                bar(S, (a * 6, s * 6, -4), (a * 9, s * 4, -7), 1)
                box(R, (a * 9, s * 4, -7), (4, 3, 1))
        elif n == 7:
            box(S, (0, s * 5, -3), (15, 2, 5))
            for j in (-1, 0, 1):
                disc(R, (5 * j, s * 6, -5), 2.42, 3, "Y")
                disc(B, (5 * j, s * 7.55, -5), 1.62, 0.75, "Y")
        elif n == 8:
            bar(C, (-6, s * 5, 0), (0, s * 5, -6), 1.6)
            bar(C, (6, s * 5, 0), (0, s * 5, -6), 1.6)
            box(S, (0, s * 5, -6), (5, 1.7, 1))
        elif n == 9:
            for a in sides:
                bar(S, (a * 6, s * 5, 0), (a * 7, s * 9, -14), 1.4)
                box(C, (a * 7, s * 9, -14), (5, 3, 2))
                box(P, (a * 7, s * 9, -13), (2, 3, 1))
            box(B, (0, s * 5, 0), (14, 2, 1))
        else:
            box(B, (0, s * 4, -1.2), (11, 3, 2.4))
            for j in (-1, 1):
                disc(R, (j * 3, s * 4, -2.8), 1.6, 1.65)


def weapon(n):
    disc(S, (0, 0, 1), 3, 2)
    if n in (1, 2, 3, 4, 5):
        box(C, (0, 0, -2), (10, 9, 5), 0.78)
        count = [0, 1, 2, 4, 1, 2][n]
        for j in range(count):
            y = (j - (count - 1) / 2) * (5.6 if n == 5 else 2.65)
            length = [0, 15, 12, 6, 8, 17][n]
            r = [0, 1.14, 0.91, 0.85, 2.7, 0.76][n]
            disc(S, (4 + length / 2, y, -2), r, length, "X")
            disc(B, (3 + length, y, -2), r * 1.22, 2.2, "X")
            disc(R, (4.22 + length, y, -2), r * 0.85, 0.35, "X")
        if n == 1:
            disc(B, (-2, 4, -3), 3.7, 4, "Y")
        if n == 5:
            box(S, (13, 0, -2), (2, 8, 2.4))
            for s in sides:
                disc(B, (-2, 4.2 * s, -2), 3.12, 2.8, "Y")
                box(P, (1, 0, 0.5), (2, 8, 0.35))
    elif n == 6:
        box(C, (0, 0, -2), (8, 7, 5))
        for s in sides:
            bar(B, (0, s * 2, -3), (7, s * 6, -4), 2)
            disc(S, (8, s * 6, -4), 1.56, 6, "X")
            disc(L, (11, s * 6, -4), 0.84, 0.5, "X")
    elif n == 7:
        box(S, (0, 0, -2), (7, 8, 5))
        turn(C, (7, 0, -2), [(2, -5), (2, -2), (6, 5), (5, 5), (1, -3)], "X")
        ring(B, (12, 0, -2), 6.1, 1.1, 0.9, "X")
    elif n == 8:
        for s in sides:
            box(C, (0, s * 4, -2), (13, 6, 6))
            for j in (-1, 0, 1):
                disc(B, (6.4, s * 4 + j * 1.8, -2), 0.84, 1, "X")
        box(P, (0, 0, -2), (4, 3, 4))
    elif n == 9:
        box(S, (0, 0, -1), (6, 8, 3))
        for j in (-1, 0, 1):
            disc(B, (0, j * 3, -4), 1.4, 5)
            disc(C, (0, j * 3, -7), 2, 1)
    else:
        box(C, (0, 0, -1.5), (5, 9, 3))
        disc(S, (0, 0, -4), 3, 3)
        for j in range(4):
            bar(B, polar(2, j * pi / 2, -5), polar(7, j * pi / 2, -9), 1.45)


def device(n):
    box(S, (0, 0, -0.8), (8, 6, 1.6))
    if n == 1:
        for s in sides:
            disc(B, (0, s * 2, -2), 2, 4, "X")
            disc(L, (2, s * 2, -2), 1.6, 0.65, "X")
    elif n == 2:
        for s in sides:
            bar(B, (0, s * 2, -1), (9, s * 4, -5), 1)
            disc(S, (9, 4 * s, -5), 1.51, 3)
    elif n == 3:
        for s in sides:
            bar(C, (0, s * 2, -1), (3, s * 7, -6), 2.5)
            bar(S, (3, s * 7, -6), (4, s * 6, -11), 1.7)
            bar(B, (4, s * 6, -11), (4, s * 2, -13), 1.42)
            disc(P, (3, s * 7, -6), 1.84, 3, "Y")
    elif n == 4:
        disc(B, (0, 0, -3), 3, 4)
        ring(C, (0, 0, -5), 6, 1.6, 1)
        for j in range(4):
            bar(S, (0, 0, -5), polar(5, j * pi / 2, -5), 1)
    elif n == 5:
        box(C, (0, 0, -2), (5, 18, 2))
        for i in range(-3, 4):
            disc(B, (0, i * 2.6, -4), 0.7, 3)
    elif n == 6:
        disc(C, (0, 0, -4), 3.9, 6)
        for j in range(5):
            disc(S, (0, 0, -7 - j), 3.4 - j * 0.6, 1)
    elif n == 7:
        for s in sides:
            box(C, (0, s * 3, -4), (6, 1.5, 7))
        disc(B, (0, 0, -4), 2.8, 6, "Y")
        disc(S, (0, 0, -9), 0.29, 6)
        ring(B, (0, 0, -13), 1.9, 0.68, 1, "Y")
    elif n == 8:
        for s in sides:
            disc(C, (0, 4 * s, -3), 2.6, 14, "X")
        for x in (-5, 0, 5):
            bar(B, (x, -4, -4), (x, 4, -4), 0.67)
        for x in (-5, 5):
            box(S, (x, 0, -3), (1, 9, 2))
    elif n == 9:
        box(C, (0, 0, -3), (7, 9, 4))
        for s in sides:
            bar(S, (0, s * 4, -3), (0, s * 6, -8), 1.44)
            box(B, (6, s * 6, -8), (14, 2, 1))
    else:
        bar(S, (0, 0, -1), (4, 0, -4), 2)
        disc(B, (4, 0, -5), 4, 2.4)
        disc(L, (4, 0, -6), 3, 1)


def cargo(n):
    if n in (1, 2, 3, 4):
        count = [0, 1, 3, 4, 2][n]
        for j in range(count):
            y = (j - (count - 1) / 2) * 5
            if n == 1:
                box(C, (0, 0, 0), (12, 9, 9), 0.85)
                for x in (-4, 4):
                    box(B, (x, 0, 0), (1.6, 9.3, 9.3))
            if n == 2:
                disc(C, (0, y, 0), 2.4, 13, "X")
                for x in (-4, 4):
                    ring(P, (x, y, 0), 2.52, 0.52, 1, "X")
            if n == 3:
                ring(S, (0, y, 0), 2.3, 0.77, 23, "X", 16)
            if n == 4:
                disc(B, (0, y, 0), 2.44, 12)
                disc(S, (0, y, 6), 1.55, 1.5)
                ring(C, (0, y, 0), 2.61, 0.64, 4)
        if n > 1:
            box(S, (0, 0, 1.67), (2, count * 5, 1.2))
    elif n == 5:
        hull(C, [(-8, 0, 1, 4, 2), (-3, 0, 0, 6, 4), (8, 0, 1, 4, 2)])
        for j in range(5):
            box(S, (-4 + 2 * j, 0, 2.6), (1.7, 7, 2.4 + (j % 3)))
    elif n == 6:
        for j in range(3):
            box(C, (j * 1.3, 0, j * 2), (16 - j * 3, 10, 1.9))
        box(P, (0, 0, 2), (2, 10.4, 6))
    elif n == 7:
        for s in sides:
            ring(B, (0, s * 3, 0), 5, 2.1, 5.7, "Y")
        disc(S, (0, 0, 0), 3, 13, "Y")
    elif n == 8:
        box(S, (0, 0, 0), (16, 9, 6))
        for i in range(5):
            box(C, (-6 + i * 3, 0, 0), (2.6, 11, 8))
        for s in sides:
            box(B, (0, s * 5, 0), (17, 2, 2))
    elif n == 9:
        box(B, (0, 0, 0), (15, 10, 10), 0.54)
        for s in sides:
            for x in (-5, 5):
                box(S, (x, 0, 0), (1, 10.44, 10.44))
            box(C, (7.55 * s, 0, 0), (0.62, 8, 7))
            box(P, (7.92 * s, 0, 0), (0.33, 8, 1.1))
    else:
        disc(C, (0, 0, 0), 5, 10)
        for z in (-4, 4):
            ring(S, (0, 0, z), 5.24, 0.78, 1.5)
        disc(B, (0, 0, 5), 3.4, 1)


def foil(m, rows):
    loft(
        m,
        [
            [
                (x + dx * w, y, z + dz * h)
                for dx, dz in [
                    (-0.5, 0),
                    (0.13, -0.55),
                    (0.46, -0.36),
                    (0.5, 0.18),
                    (0.27, 0.61),
                    (-0.06, 0.54),
                ]
            ]
            for x, y, z, w, h in rows
        ],
    )


def tail(n):
    box(S, (0, 0, 0), (7, 4, 1.6))
    if n in (1, 2, 3, 4, 5):
        for s in sides:
            tip = [0, 0, 6, -5, 2, 0][n]
            foil(C, [(0, 0, 0, 6, 1), (-2, s * 10, tip, 4, 0.85)])
            if n in (1, 4):
                bar(P, (-2, s * 10, tip), (-4, s * 10, tip + 6), 1, 3.5)
            if n == 5:
                bar(S, (-2, 10 * s, 0), (-2, 10 * s, -4), 1, 3.5)
        if n in (3, 4, 5):
            bar(C, (0, 0, 0), (-4, 0, 9), 1.46, 5.5)
    elif n == 6:
        for s in sides:
            bar(C, (0, s, 0), (-6, 4 * s, 10), 1.37, 5)
    elif n == 7:
        ring(C, (0, 0, 4), 6, 1.7, 3, "X")
        box(B, (0, 0, 4), (3, 12, 1))
    elif n == 8:
        bar(C, (0, 0, 0), (-3, 0, 8), 2, 5)
        box(P, (-3, 0, 8), (5, 15, 1.3))
    elif n == 9:
        for s in sides:
            bar(S, (0, 0, 0), (-3, 6 * s, 7), 1.7, 2.9)
            bar(B, (0, 0, 0), (-3, 6 * s, -4), 1.35, 2.6)
    else:
        hull(C, [(-7, 0, 8, 1, 2), (-5, 0, 6, 1, 5), (2, 0, 1, 1, 1)])


def wing(n):
    # Planform stations: sweep, semi-span, rise, chord.
    stations = [
        [(0, 2, 0, 9), (0, 20, 1, 8)],
        [(0, 2, 0, 14), (-10, 20, 2, 3)],
        [(0, 2, 0, 12), (8, 19, 1, 4)],
        [(0, 2, 0, 18), (-12, 16, 0, 2)],
        [(0, 2, 0, 8), (2, 9, 4, 9), (-5, 19, -1, 5)],
        [(0, 2, 0, 9), (-2, 10, -4, 8), (-4, 19, 2, 5)],
        [(0, 2, 0, 7), (-1, 16, 0, 6), (-1, 17, 6, 3)],
        [(0, 2, 0, 11), (-7, 10, 1, 9), (-5, 18, 2, 4)],
        [(0, 2, 0, 13), (0, 12, 0, 8), (-1, 16, 2, 6)],
        [(0, 2, 0, 16), (-5, 13, 1, 8), (-11, 21, 3, 3)],
    ][n - 1]
    box(S, (0, 0, 0), (6, 6, 1.8))
    for s in sides:
        foil(C, [(x, y * s, z, w, 1.44) for x, y, z, w in stations])
        x, y, z, w = stations[-1]
        foil(P, [(x, y * s, z, w, 1.44), (x - 1, (y + 2) * s, z + 0.6, w * 0.83, 1.3)])
        if n == 9:
            disc(S, (0, s * 12, 0), 2.4, 12, "X")


PARTS = {
    "F": face,
    "A": antenna,
    "R": rotor,
    "K": body,
    "B": foot,
    "W": weapon,
    "G": device,
    "L": cargo,
    "H": tail,
    "T": wing,
}
