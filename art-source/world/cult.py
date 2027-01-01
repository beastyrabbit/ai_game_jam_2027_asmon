"""Cult fittings. X faces the threat, Z is up. Placement grid 0.25 m."""

from math import cos, pi, sin

import fixtures
import mess
from build_graybox import FACES
from forms import chamfer, polar, rect, steps
from metal import block, case, dial, hand, mount, nut, pipe, tarp

S, R, T, U, W, P = "Panzerstahl", "Rostblech", "Segeltuch", "Gummi", "Wachs", "Papier"
PALETTE = {
    **mess.COLORS,
    "Glut": ((1, 0.52, 0.157), 0.41, 0.03, 8),
    "Schreinblech": ((0.64, 0.58, 0.47), 0.81, 0.06, 0),
    "Hubwerk": ((0.68, 0.37, 0.036), 0.68, 0.31, 0),
    "Altweiss": ((0.67, 0.57, 0.44), 0.76, 0.12, 0),
    "Blank": ((0.22, 0.22, 0.21), 0.61, 0.79, 0),
    "Oel": ((0.019, 0.01, 0.01), 0.2, 0.51, 0),
    "Rotstoff": ((0.157, 0.048, 0.039), 0.82, 0, 0),
    "Flicken": ((0.08, 0.085, 0.064), 0.83, 0, 0),
    S: ((0.082, 0.106, 0.12), 0.43, 0.67, 0),
    R: ((0.17, 0.034, 0.025), 0.55, 0.51, 0),
    T: ((0.255, 0.185, 0.115), 0.83, 0.01, 0),
    U: ((0.025, 0.027, 0.025), 0.72, 0.1, 0),
    W: ((0.52, 0.44, 0.29), 0.62, 0.0, 0),
    P: ((0.68, 0.56, 0.4), 0.71, 0.12, 0),
}


def hull(p, lo, hi):
    p.hulls.append(([(x, y, z) for z in (lo[2], hi[2]) for x, y in rect(lo[0], hi[0], lo[1], hi[1])], FACES))


def slab(p, mat, x, y, z, width, height, thick, clip=0.06, lean=0):
    p.solid(
        [
            [(x + dx - lean * b, y + a, z + b) for a, b in chamfer(width / 2 - sh, height / 2 - sh, clip)]
            for dx, sh in ((-thick / 2, 0.016), (-thick * 0.3, 0), (thick * 0.33, 0), (thick / 2, 0.016))
        ],
        mat,
    )


def plate(p):
    slab(p, S, 0, 0, 0.68, 2, 1.3, 0.14, 0.19, 0.33)
    slab(p, S, 0.083, 0, 0.7, 1.88, 1.16, 0.09, 0.16, 0.33)
    slab(p, "Altweiss", 0.138, 0, 0.89, 1.62, 0.65, 0.048, 0.095, 0.33)
    for s in (-1, 1):
        block(p, S, (0.04, s * 0.77, 0.66), (0.14, 0.105, 1.16), 0, 18)
        block(p, U, (0.19, s * 0.7, 0.135), (0.4, 0.42, 0.25))
        if p.lod < 2:
            for z in (0.22, 0.62, 1.08):
                block(p, W, (0.17 - 0.33 * (z - 0.68), s * 0.77, z), (0.042, 0.072, 0.062), 0, 18)
            block(p, S, (-0.22, s * 0.56, 0.65), (0.095, 0.12, 0.87), 0, 18)
    block(p, S, (-0.16, 0, 1.27), (0.17, 1.57, 0.1))
    if not p.lod:
        for i in range(6):
            block(p, S, (0.266, -0.28 + i * 0.115, 0.33), (0.028, 0.062, 0.157), 0, 18)
    hull(p, (-0.25, -1, 0), (0.28, 1, 1.33))


def leg(p):
    block(p, S, (-0.43, 0, 0.06), (1.5, 0.28, 0.12), collision=True)
    p.beam(S, (-1, 0, 0.1), (-0.16, 0, 0.93), 0.135)
    p.beam(R, (-0.92, 0, 0.15), (-0.53, 0, 0.53), 0.19)
    for x, z in ((-0.98, 0.16), (-0.16, 0.91)):
        block(p, U, (x, 0, z), (0.23, 0.31, 0.23))
        for s in (-1, 1):
            block(p, W, (x, s * 0.16, z), (0.095, 0.025, 0.095))
    hull(p, (-1.06, -0.12, 0.1), (-0.14, 0.12, 0.82))


def scaffold(p):
    for s in (-1, 1):
        block(p, S, (0, s * 1.94, 2), (0.14, 0.12, 4), collision=True)
        block(p, R, (0, s * 1.94, 0.2), (0.26, 0.26, 0.4))
        p.beam(S, (s * 0.06, s * 1.88, 0.22), (s * 0.06, -s * 1.88, 3.8), 0.085)
        if p.lod < 2:
            for z in (0.44, 2.1, 3.59):
                block(p, R, (0, s * 1.94, z), (0.19, 0.21, 0.15))
        for z in (0.22, 2.1, 3.8):
            nut(p, (0.098, 1.94 * s, z), (1, 0, 0), 0.049)
    for z in (0.16, 3.86):
        block(p, S, (0, 0, z), (0.14, 4, 0.16))
    hull(p, (-0.05, -1.89, 0.2), (0.05, 1.89, 3.88))


def horn(p):
    n = p.N * 3
    # Open bell with a rolled metal rim and a dark throat.
    profile = [
        (0, 0.15),
        (0.47, 0.185),
        (0.91, 0.28),
        (1.29, 0.49),
        (1.45, 0.64),
        (1.5, 0.64),
        (1.5, 0.565),
        (0.92, 0.207),
        (0.45, 0.088),
        (0, 0.085),
    ]
    p.solid(
        [[(x, r * cos(t * 2 * pi), r * sin(t * 2 * pi)) for x, r in profile] for t in steps(n)],
        [S, S, R, R, W, R, U, U, U, S],
    )
    if not p.lod:
        for i in range(12):
            a = i * pi / 6
            nut(p, (1.5, 0.6 * cos(a), 0.6 * sin(a)), (1, 0, 0), 0.023)
    block(p, S, (-0.025, 0, 0), (0.17, 0.38, 0.38))
    block(p, R, (0.38, 0, -0.26), (0.14, 0.17, 0.36))
    hull(p, (-0.1, -0.23, -0.27), (1.5, 0.23, 0.27))


def shrine(p):
    block(p, S, (-0.5, 0, 0.19), (1.94, 3, 0.38), collision=True)
    slab(p, S, -1.22, 0, 1.53, 2.92, 2.55, 0.24, 0.53)
    slab(p, R, -1.067, 0, 1.69, 2.32, 2.12, 0.14, 0.23)
    slab(p, "Schreinblech", -0.966, 0, 1.74, 2.02, 1.75, 0.075, 0.18)
    for s in (-1, 1):
        for i in range(4):
            nut(p, (-0.922, s * 0.907, 1.035 + i * 0.47), (1, 0, 0), 0.037)
    # Rust blooms follow distinct fasteners. The field for the sign stays blank.
    if not p.lod:
        for i in range(8):
            side = (-1) ** i
            z = 1.035 + 0.47 * (i // 2)
            y = side * 0.907
            if i in (0, 3, 7):
                continue
            for j in range(3 if i % 2 else 1):
                h = min(z - 0.887, 0.071 + 0.185 * abs(sin(i * 49 + j * 27)))
                pts = [
                    (-0.927, y + 0.033 * cos(i + j * 5) + 0.004 * sin(21 * t + i), z - h * t)
                    for t in steps(6)
                ]
                pipe(p, R, pts, [0.001 + 0.009 * (1 - t) ** 2 for t in steps(6)], 4)
        for side in (-1, 1):
            for z in (0.934, 2.528):
                p.box(S, (-0.914, 0.768 * side, z), (0.031, 0.307, 0.041))
                pipe(p, "Blank", [(-0.906, 0.662 * side, z), (-0.887, 0.662 * side, z)], 0.017, 6)
            pipe(p, "Blank", [(-0.394, side * 1.315, 1.04), (-0.394, side * 1.315, 2.31)], 0.033, 8)
            for i in range(3):
                p.box(R, (-0.398, 1.312 * side, 1.16 + i * 0.503), (0.107, 0.215, 0.059))
    block(p, T, (-0.12, 0, 0.72), (0.91, 2.78, 0.24))
    for s in (-1, 1):
        block(p, S, (-0.53, s * 1.32, 1.29), (0.28, 0.18, 2.3))
        p.beam(R, (-0.55, s * 1.31, 2.37), (-0.55, s * 0.68, 2.91), 0.22)
        block(p, S, (-0.18, s * 0.74, 1), (0.12, 0.15, 0.41))
    block(p, S, (-0.55, 0, 2.91), (0.25, 1.4, 0.18))
    p.box(S, (-0.441, 0, 2.793), (0.228, 0.832, 0.084))
    p.box("Glut", (-0.403, 0, 2.729), (0.116, 0.736, 0.057))
    p.box(R, (-0.334, 0, 2.724), (0.026, 0.812, 0.114))
    hull(p, (-1.36, -1.42, 0.38), (-0.95, 1.42, 2.77))
    hull(p, (-0.6, -1.41, 0.38), (0.42, 1.41, 0.85))


def candles(p, lit=False):
    # The raised wick sits in a concave pool. Wax collects under the lowest lip.
    block(p, S, (0, 0, 0.04), (0.35, 1, 0.08), collision=True)
    p.smooth_angle = 42
    for side in (-1, 1):
        p.box(R, (side * 0.166, 0, 0.083), (0.017, 0.99, 0.032))
    for i in range(7):
        x, y, h = fixtures.wick(i)
        w = 0.045 + 0.009 * sin(18 * i)
        n = (22, 12, 7)[p.lod]

        def rim(phase, height, radius, sag, i=i, x=x, y=y, w=w):
            a = phase * 2 * pi
            r = w * radius * (1 + 0.029 * cos(i + 5 * a))
            return (
                x + r * cos(a),
                y + r * sin(a),
                height + sag * (0.009 * cos(a * 3 + i) + 0.006 * sin(4 * a - 3 * i)),
            )

        profile = (
            (0.077, 1.26, 0),
            (0.09, 1, 0),
            (h - 0.022, 1, 0.6),
            (h, 1, 1),
            (h + 0.004, 0.831, 1),
            (h - 0.013, 0.64, 0.26),
            (h - 0.018, 0.24, 0),
        )
        if p.lod == 2:
            profile = profile[::3]
        p.solid([[rim(j / n, z, r, sag) for j in range(n)] for z, r, sag in profile], W)
        if not p.lod:
            for j in range(4):
                t = (i * 0.333 + j * 0.243) % 1
                end = max(0.096, h - 0.047 - 0.096 * cos(i * 4 + j * 9) ** 2)
                v = rim(t, h - 0.004, 1, 1)
                path = [
                    v,
                    rim(t, h - 0.026, 1.06, 0),
                    rim(t + 0.014, end + 0.014, 1, 0),
                    rim(t + 0.015, end, 1, 0),
                ]
                pipe(p, W, path, [0.007, 0.008, 0.006, 0.003], 6)
            pipe(p, U, [(x, y, h - 0.018), (x, y, h + 0.011), (x + 0.005, y, h + 0.027)], 0.0037, 6)
        if lit:
            tilt = 0.012 * sin(3 * i + 0.71)
            length = 0.063 + 0.018 * cos(7 * i)
            times = steps((8, 5, 3)[p.lod])
            pipe(
                p,
                "Funke",
                [
                    (
                        x + tilt * t * t + 0.004 * sin(6 * t),
                        y + 0.005 * cos(i + 4 * t),
                        h + 0.009 + length * t,
                    )
                    for t in times
                ],
                [0.0013 + 0.022 * sin(pi * t) ** 0.64 * (1 - t) ** 0.81 for t in times],
                (10, 6, 4)[p.lod],
            )


def cable(p):
    for v in (-0.075, 0.075):
        pipe(p, U, [(t * 4, v + 0.38 * sin(2 * pi * t), 0.046) for t in steps(p.N * 4)], 0.043, p.N + 3)
    for x in (0, 4):
        block(p, R, (x, 0, 0.066), (0.2, 0.34, 0.132), collision=True)


def table(p):
    for r0, r1, z, h, m in (
        (0.04, 1.7, 0, 0.23, S),
        (0.02, 1.35, 0.2, 0.78, R),
        (0.04, 2.45, 0.96, 0.16, S),
        (0.04, 2.2, 1.11, 0.04, "Altweiss"),
    ):
        p.arc(m, r0, r1, z, z + h, 0, 360, 4 * p.N)
    for a in range(0, 360, 15):
        nut(p, polar(2.352, a, 1.124), (0, 0, 1), 0.044)
    for a in range(0, 360, 45):
        block(p, T, polar(2.26, a, 1.18), (0.33, 0.9, 0.085), a)
        block(p, S, polar(2.27, a, 1.26), (0.21, 0.62, 0.12), a)
    hull(p, (-2.18, -2.18, 0), (2.18, 2.18, 1.21))


KIT = {
    "Panzerplatte": plate,
    "Gelenkfuss": leg,
    "Geruest": scaffold,
    "Plane": tarp,
    "Zifferblatt": dial,
    "Minute": lambda p: hand(p, 2.69),
    "Stunde": lambda p: hand(p, 1.92),
    "Horn": horn,
    "Geschuetzsockel": mount,
    "Schrein": shrine,
    "Kerzenbrett": candles,
    "Energieblock": lambda p: case(p, True),
    "Kartentisch": table,
    "Bank": mess.bench,
    "Kiste": case,
    "Kabel": cable,
}
