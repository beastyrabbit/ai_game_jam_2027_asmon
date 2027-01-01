"""Keeper Hobday. High posture, parade coat spliced into two field uniforms."""

import sys
from math import cos, pi, sin
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "outpost"))
import tailor as t

V, X, Y, Z = t.V, t.X, t.Y, t.Z


def tunic():
    p = t.Piece("Front", t.torso)

    def front(u, z, offset=0.9):
        left, right = t.profile(
            [
                (89, -0.32, 0.68),
                (116, -0.43, 0.67),
                (134, -0.5, 0.76),
                (149, -0.758, 0.91),
                (152, -0.72, 0.88),
                (156, -0.33, 0.75),
                (158, 0.13, 0.5),
            ],
            z,
        )
        a = t.blend(left, right, u)
        q = t.shell(a, z)
        return q + V((cos(a), sin(a), 0.22)) * offset

    us = t.seq(0, 1, 18)
    zs = t.seq(90, 148, 34) + t.seq(149, 157.5, 9)
    p.grid(
        t.navy,
        [[front(u, z) for u in us] for z in zs],
        lambda i, j: (us[i] * 2, zs[j] / 11),
    )
    for u in (0, 1):
        p.tube(t.hide, t.spline([front(u, z) for z in zs], 2), 0.42, 7)
        p.tube(t.edge, t.spline([front(u, z, 1.31) for z in zs], 2), 0.216, 6)
    for u in (0.096, 0.879):
        for z in [94, 102, 110, 124, 132, 140, 148]:
            q = front(u, z, 1.14)
            n = V((1, q.y / 24, 0.03)).normalized()
            t.stud(p, t.hide, q, n, 1.46, 0.33, 16)
            t.stud(p, t.brass, q + 0.26 * n, n, 1.21, 0.77, 20)
            t.stud(p, t.edge, q + n * 0.98, n, 0.456, 0.15, 10)
            p.tube(
                t.brass,
                [
                    q + n * 0.846 + 0.737 * (Z * cos(a) + Z.cross(n) * sin(a))
                    for a in t.seq(0, 2 * pi, 16)
                ],
                0.069,
                4,
            )

    def flap(a, b):
        z = 134.4 + 22.4 * b - 6.42 * a * b
        u = 0.024 + 0.427 * b + 0.451 * a * b
        return front(u, z, 1.68 + 0.72 * a + 0.57 * sin(pi * b))

    grid = t.seq(0, 1, 13)
    p.grid(
        t.oxblood,
        [[flap(a, b) for a in grid] for b in grid],
        lambda i, j: (i / 19, j / 9),
        True,
    )
    p.tube(t.edge, [flap(1, b) for b in grid], 0.24, 6)
    p.tube(t.lining, [flap(0, b) for b in grid], 0.184, 6)
    p.grid(t.oxblood, [[flap(0, b) - X * h for b in grid] for h in (0, 1.52)])
    p.tube(t.lining, [flap(a, 1) for a in grid], 0.19, 6)
    t.sew(p, [flap(0.87, b) for b in grid], Y, 0.085, 0.86, 0.62)
    for u in (0.13, 0.7):
        t.stud(p, t.brass, flap(u, 0.84), X, 0.38, 0.26, 10)
    p.finish()


def stock():
    p = t.Piece("Stand", "neck_01")
    angles = t.seq(0, 2 * pi, 54)

    def place(a, h):
        angle = a + (0.116 + 0.056 * h) * (1 - a / pi)
        r = 9.81 - 0.64 * sin(h * pi) + 0.4 * h
        return V((r * cos(angle), r * sin(angle), 155.2 + h * (8.66 - 1.08 * cos(a))))

    p.grid(
        t.navy,
        [[place(a, h) for a in angles] for h in t.seq(0, 1, 9)],
        lambda i, j: (i / 9, j / 12),
    )
    for h in (0, 0.94, 1):
        t.piping(p, [place(a, h) for a in angles], 0.216 if h != 0.94 else 0.084)
    for a in (0, 2 * pi):
        t.piping(p, [place(a, h) for h in t.seq(0, 1, 9)], 0.275)
    for i in range(2):
        t.stud(p, t.brass, place(2 * pi - 0.29, 0.38 + i * 0.206), X, 0.476, 0.32, 10)
    p.finish()


def repairs():
    p = t.Piece("Repaired", t.torso)

    def patch(a0, a1, z0, z1, lift, mat, lean):
        def spot(u, v):
            angle = t.blend(a0, a1, u) + lean * (v - 0.5) + 0.013 * sin(9 * v + 2 * u)
            z = t.blend(z0, z1, v) + 0.95 * u + 0.22 * sin(8 * u + 0.3)
            return t.shell(angle, z) + V((cos(angle), sin(angle), 0)) * (
                lift + 0.096 * cos(24 * u + v)
            )

        us = t.seq(0, 1, 14)
        vs = t.seq(0, 1, 14)
        p.grid(
            mat, [[spot(u, v) for u in us] for v in vs], lambda i, j: (i / 11, j / 8)
        )
        for v in (0, 1):
            path = [spot(u, v) for u in us]
            p.tube(t.lining, path, 0.136, 5)
            t.sew(p, path, Z, 0.116, 1.75, 1.73)
        for u in (0, 1):
            path = [spot(u, v) for v in vs]
            p.tube(t.hide, path, 0.13, 5)
            t.sew(p, path, Y - X * a1, 0.104, 1.77, 1.27)

    patch(-1.28, -0.584, 113.1, 135.2, 0.705, t.drab, -0.212)
    patch(-1.68, -0.54, 88.85, 109.7, 0.58, t.drab, 0.184)
    patch(-1.64, -0.83, 96, 103.4, 1.12, t.olive, 0.049)
    patch(0.819, 1.46, 112.7, 140.8, 0.52, t.olive, 0.14)
    p.finish()


def board(s):
    p = t.Piece("Rank_" + str(s), "clavicle_" + ("l" if s > 0 else "r"))

    def rail(u, v):
        return V(
            (
                u * 4.26,
                s * (10 + 14.5 * v),
                159.1 + 1.05 * v - 0.98 * u * u + 0.34 * sin(v * pi),
            )
        )

    us = t.seq(-1, 1, 10)
    vs = t.seq(0, 1, 14)
    p.grid(
        t.navy,
        [[rail(u, v) for u in us] for v in vs],
        lambda i, j: (i / 9, j / 10),
        s < 0,
    )
    for u in (-1, 1):
        p.grid(
            t.hide,
            [[rail(u, v) - Z * h for v in vs] for h in (0, 1.14)],
            flip=u * s < 0,
        )
        p.tube(t.edge, [rail(u, v) for v in vs], 0.34, 6)
    for v in (0, 0.74, 0.829, 0.923, 1):
        p.tube(t.brass, [rail(u, v) for u in us], 0.238, 6)
    t.stud(p, t.brass, rail(0.0, 0.14), Z, 0.98, 0.53, 14)
    p.grid(t.hide, [[rail(u, 1) - Z * h for u in us] for h in (0, 1.22)], flip=s < 0)
    p.tube(t.edge, [rail(u, 0.56) for u in us], 0.201, 6)
    p.finish()


t.jacket()
tunic()
stock()
repairs()
t.belt(117)
for side in (-1, 1):
    t.sleeve(side, False)
    t.shoulder(side, False)
    board(side)
t.complete()
