"""Cult fittings. X faces the threat, Z is up. Placement grid 0.25 m."""

import math
from math import sin, cos, pi
from forms import rect, polar, chamfer, steps
from build_graybox import FACES

S, R, T, U, W, P = "Panzerstahl", "Rostblech", "Segeltuch", "Gummi", "Wachs", "Papier"
PALETTE = {
    S: ((0.082, 0.106, 0.12), 0.43, 0.67, 0),
    R: ((0.44, 0.115, 0.049), 0.55, 0.51, 0),
    T: ((0.255, 0.185, 0.115), 0.83, 0.01, 0),
    U: ((0.025, 0.027, 0.025), 0.72, 0.1, 0),
    W: ((0.88, 0.5, 0.122), 0.4, 0.15, 0),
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
    slab(p, R, 0.083, 0, 0.7, 1.88, 1.16, 0.09, 0.16, 0.33)
    slab(p, P, 0.138, 0, 0.89, 1.62, 0.65, 0.048, 0.095, 0.33)
    for s in (-1, 1):
        p.box(S, (0.04, s * 0.77, 0.66), (0.14, 0.105, 1.16), 0, 18)
        p.box(U, (0.19, s * 0.7, 0.135), (0.4, 0.42, 0.25))
        if p.lod < 2:
            for z in (0.22, 0.62, 1.08):
                p.box(W, (0.17 - 0.33 * (z - 0.68), s * 0.77, z), (0.042, 0.072, 0.062), 0, 18)
            p.box(S, (-0.22, s * 0.56, 0.65), (0.095, 0.12, 0.87), 0, 18)
    p.box(S, (-0.16, 0, 1.27), (0.17, 1.57, 0.1))
    if not p.lod:
        for i in range(6):
            p.box(S, (0.266, -0.28 + i * 0.115, 0.33), (0.028, 0.062, 0.157), 0, 18)
    hull(p, (-0.25, -1, 0), (0.28, 1, 1.33))


def leg(p):
    p.box(S, (-0.43, 0, 0.06), (1.5, 0.28, 0.12), collision=True)
    p.beam(S, (-1, 0, 0.1), (-0.16, 0, 0.93), 0.135)
    p.beam(R, (-0.92, 0, 0.15), (-0.53, 0, 0.53), 0.19)
    for x, z in ((-0.98, 0.16), (-0.16, 0.91)):
        p.box(U, (x, 0, z), (0.23, 0.31, 0.23))
        for s in (-1, 1):
            p.box(W, (x, s * 0.16, z), (0.095, 0.025, 0.095))
    hull(p, (-1.06, -0.12, 0.1), (-0.14, 0.12, 0.82))


def scaffold(p):
    for s in (-1, 1):
        p.box(S, (0, s * 1.94, 2), (0.14, 0.12, 4), collision=True)
        p.box(R, (0, s * 1.94, 0.2), (0.26, 0.26, 0.4))
        p.beam(S, (s * 0.06, s * 1.88, 0.22), (s * 0.06, -s * 1.88, 3.8), 0.085)
        if p.lod < 2:
            for z in (0.44, 2.1, 3.59):
                p.box(R, (0, s * 1.94, z), (0.19, 0.21, 0.15))
    for z in (0.16, 3.86):
        p.box(S, (0, 0, z), (0.14, 4, 0.16))
    hull(p, (-0.05, -1.89, 0.2), (0.05, 1.89, 3.88))


def tarp(p):
    # Draped roof with a tensioned ridge, sag between ties and a stitched field repair.
    def sheet(u, v, dz=0):
        return (u * 2, v * 2.5, 0.61 * (1 - u * u) - 0.28 * (1 - v * v) + 0.037 * sin(15 * v + 3 * u) + dz)

    for a, b, mat, h in ((-1, -0.94, R, 0.01), (-0.94, 0.94, T, 0), (0.94, 1, R, 0.01)):
        edge = [(v, -0.035) for v in steps(p.N * 2)] + [(v, 0) for v in steps(p.N * 2)[::-1]]
        p.solid([[sheet(a + (b - a) * t, 2 * v - 1, h + z) for v, z in edge] for t in steps(p.N)], mat)
    for u in (-1, 1):
        for v in (-1, 1):
            p.beam(S, (2 * u, 2.5 * v, -3), sheet(u, v), 0.078)
            hull(p, (2 * u - 0.05, 2.5 * v - 0.05, -3), (2 * u + 0.05, 2.5 * v + 0.05, 0))
    if p.lod < 2:
        for a, b in ((-0.62, 0.36), (0.44, -0.69)):
            p.solid(
                [[sheet(a + t * 0.3, b + v, z) for v, z in rect(-0.14, 0.14, 0.014, 0.032)] for t in steps(4)], R
            )


def dial(p):
    for r0, r1, z, h, mat in (
        (0.04, 3.5, -0.32, 0.32, S),
        (3.1, 3.46, 0, 0.18, R),
        (0.05, 2.97, 0, 0.056, T),
        (0.09, 0.44, 0.05, 0.22, S),
        (0.035, 0.16, 0.2, 0.17, W),
    ):
        p.arc(mat, r0, r1, z, z + h, 0, 360, p.N * 5)
    for i in range(60 if p.lod < 2 else 12):
        a = i * (6 if p.lod < 2 else 30)
        major = a % 30 == 0
        p.box(
            P if major else S,
            polar(2.65 if major else 2.85, a, 0.09),
            (0.63, 0.14, 0.09) if major else (0.19, 0.068, 0.07),
            a,
        )
    hull(p, (-3.3, -3.3, -0.32), (3.3, 3.3, 0.18))


def hand(p, length):
    p.solid(
        [
            [(x, y, z) for y, z in rect(-w, w, 0, 0.083)]
            for x, w in ((-0.55, 0.11), (0, 0.155), (length - 0.32, 0.084), (length, 0.022))
        ],
        W,
    )
    hull(p, (-0.55, -0.12, 0), (length, 0.12, 0.083))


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
    p.box(S, (-0.025, 0, 0), (0.17, 0.38, 0.38))
    p.box(R, (0.38, 0, -0.26), (0.14, 0.17, 0.36))
    hull(p, (-0.1, -0.23, -0.27), (1.5, 0.23, 0.27))


def mount(p):
    for r0, r1, z0, z1, mat in (
        (0.09, 1.58, 0, 0.24, S),
        (1.17, 1.51, 0.24, 0.31, R),
        (0.13, 1.07, 0.24, 0.61, U),
        (0.12, 1.19, 0.6, 0.77, S),
        (0.09, 0.87, 0.76, 1.12, R),
        (0.06, 0.91, 1.11, 1.22, S),
    ):
        p.arc(mat, r0, r1, z0, z1, 0, 360, p.N * 4)
    for a in range(0, 360, 60):
        p.box(S, polar(1.95, a, 0.2), (1.81, 0.42, 0.31), a)
        p.box(R, polar(2.64, a, 0.15), (0.66, 0.62, 0.3), a)
        p.beam(S, polar(2.6, a, 0.24), polar(0.67, a, 0.92), 0.195)
        if p.lod < 2:
            p.box(W, polar(2.65, a, 0.32), (0.19, 0.48, 0.06), a)
    hull(p, (-1.31, -1.31, 0), (1.31, 1.31, 1.22))
    hull(p, (-2.44, -2.44, 0), (2.44, 2.44, 0.32))


def shrine(p):
    p.box(S, (-0.5, 0, 0.19), (1.94, 3, 0.38), collision=True)
    slab(p, S, -1.22, 0, 1.53, 2.92, 2.55, 0.24, 0.53)
    slab(p, R, -1.067, 0, 1.69, 2.32, 2.12, 0.14, 0.23)
    slab(p, P, -0.966, 0, 1.74, 2.02, 1.75, 0.075, 0.18)
    p.box(T, (-0.12, 0, 0.72), (0.91, 2.78, 0.24))
    for s in (-1, 1):
        p.box(S, (-0.53, s * 1.32, 1.29), (0.28, 0.18, 2.3))
        p.beam(R, (-0.55, s * 1.31, 2.37), (-0.55, s * 0.68, 2.91), 0.22)
        p.box(S, (-0.18, s * 0.74, 1), (0.12, 0.15, 0.41))
    p.box(S, (-0.55, 0, 2.91), (0.25, 1.4, 0.18))
    hull(p, (-1.36, -1.42, 0.38), (-0.95, 1.42, 2.77))
    hull(p, (-0.6, -1.41, 0.38), (0.42, 1.41, 0.85))


def candles(p):
    p.box(T, (0, 0, 0.04), (0.35, 1, 0.08), collision=True)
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
            p.box(U, (x, y, h + 0.09), (0.012, 0.012, 0.05))


def case(p, energy=False):
    p.box(U, (0, 0, 0.41), (0.84, 1.2, 0.82), collision=True)
    for s in (-1, 1):
        slab(p, R if energy else T, s * 0.428, 0, 0.42, 1.1, 0.69, 0.085)
        for t in (-1, 1):
            p.box(S, (s * 0.39, t * 0.535, 0.415), (0.18, 0.17, 0.83))
        p.box(S, (0, s * 0.33, 0.84), (0.94, 0.115, 0.1))
        p.box(S, (0, s * 0.57, 0.76), (0.94, 0.115, 0.14))
        if p.lod < 2:
            p.box(P, (s * 0.49, 0.22, 0.52), (0.015, 0.31, 0.18))
            p.box(S, (s * 0.5, 0, 0.71), (0.045, 0.38, 0.076))
    if energy:
        for i in range(5):
            p.box(W, (0.49, -0.41 + i * 0.09, 0.36), (0.052, 0.049, 0.26))


def cable(p):
    for v in (-0.075, 0.075):
        p.solid(
            [
                [
                    (t * 4, v + 0.38 * sin(2 * pi * t) + dy, 0.045 + dz)
                    for dy, dz in rect(-0.043, 0.043, -0.043, 0.043)
                ]
                for t in steps(3 * p.N)
            ],
            U,
        )
    for x in (0, 4):
        p.box(R, (x, 0, 0.066), (0.2, 0.34, 0.132), collision=True)


def table(p):
    for r0, r1, z, h, m in (
        (0.04, 1.7, 0, 0.23, S),
        (0.02, 1.35, 0.2, 0.78, R),
        (0.04, 2.45, 0.96, 0.16, S),
        (0.04, 2.2, 1.11, 0.04, P),
    ):
        p.arc(m, r0, r1, z, z + h, 0, 360, 4 * p.N)
    for a in range(0, 360, 45):
        p.box(T, polar(2.26, a, 1.18), (0.33, 0.9, 0.085), a)
        p.box(S, polar(2.27, a, 1.26), (0.21, 0.62, 0.12), a)
    hull(p, (-2.18, -2.18, 0), (2.18, 2.18, 1.21))


def bench(p):
    p.box(T, (0, 0, 0.52), (0.53, 2, 0.13), collision=True)
    for y in (-0.79, 0.79):
        p.box(S, (0, y, 0.25), (0.44, 0.16, 0.5), collision=True)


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
