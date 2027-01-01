"""Cult fittings. X faces the threat, Z is up. Placement grid 0.25 m."""

from math import sin, cos, pi
from forms import rect, polar, chamfer, steps
from metal import case, dial, hand, tarp, mount, block, nut, pipe
from build_graybox import FACES

S, R, T, U, W, P = "Panzerstahl", "Rostblech", "Segeltuch", "Gummi", "Wachs", "Papier"
PALETTE = {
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
    slab(p, P, 0.138, 0, 0.89, 1.62, 0.65, 0.048, 0.095, 0.33)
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
    slab(p, P, -0.966, 0, 1.74, 2.02, 1.75, 0.075, 0.18)
    for s in (-1, 1):
        for i in range(4):
            nut(p, (-0.922, s * 0.907, 1.035 + i * 0.47), (1, 0, 0), 0.037)
    block(p, T, (-0.12, 0, 0.72), (0.91, 2.78, 0.24))
    for s in (-1, 1):
        block(p, S, (-0.53, s * 1.32, 1.29), (0.28, 0.18, 2.3))
        p.beam(R, (-0.55, s * 1.31, 2.37), (-0.55, s * 0.68, 2.91), 0.22)
        block(p, S, (-0.18, s * 0.74, 1), (0.12, 0.15, 0.41))
    block(p, S, (-0.55, 0, 2.91), (0.25, 1.4, 0.18))
    hull(p, (-1.36, -1.42, 0.38), (-0.95, 1.42, 2.77))
    hull(p, (-0.6, -1.41, 0.38), (0.42, 1.41, 0.85))


def candles(p):
    block(p, T, (0, 0, 0.04), (0.35, 1, 0.08), collision=True)
    for i in range(7):
        x, y, h = 0.08 * (-1) ** i, i * 0.136 - 0.4, 0.13 + (i * 79 % 17) * 0.011
        p.solid(
            [
                [(x + 0.053 * cos(t * 2 * pi), y + 0.053 * sin(t * 2 * pi), z) for t in steps(p.N + 3)[:-1]]
                for z in (0.08, h + 0.08)
            ],
            W,
        )
        if p.lod < 2:
            block(p, U, (x, y, h + 0.09), (0.012, 0.012, 0.05))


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
        (0.04, 2.2, 1.11, 0.04, P),
    ):
        p.arc(m, r0, r1, z, z + h, 0, 360, 4 * p.N)
    for a in range(0, 360, 15):
        nut(p, polar(2.352, a, 1.124), (0, 0, 1), 0.044)
    for a in range(0, 360, 45):
        block(p, T, polar(2.26, a, 1.18), (0.33, 0.9, 0.085), a)
        block(p, S, polar(2.27, a, 1.26), (0.21, 0.62, 0.12), a)
    hull(p, (-2.18, -2.18, 0), (2.18, 2.18, 1.21))


def bench(p):
    block(p, T, (0, 0, 0.52), (0.53, 2, 0.13), collision=True)
    for y in (-0.79, 0.79):
        block(p, S, (0, y, 0.25), (0.44, 0.16, 0.5), collision=True)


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
    "Bank": bench,
    "Kiste": case,
    "Kabel": cable,
}
