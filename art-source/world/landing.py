"""Soft Landing. The capsule opens to the south over the original spawn point."""

from math import atan, degrees, hypot, sin
from random import Random

import cult
import impact
import weather
from forms import chamfer, polar
from journey import GRAY, boxes
from mathutils import Vector
from metal import A, O, R, S, T, U, block, fabric, nut, pipe
from preview_kit import light

G = "Altmetall"
L = "Schein"
Y = "Ocker"


def pod(p):
    # Faceted pressure vessel. Leave a three metre opening in the lower shell.
    n = 6 * p.N
    count = (4, 2, 1)[p.lod]
    p.arc(S, 0.01, 4.22, 0, 0.115, 0, 360, n)
    for r in (1.3, 2.1, 3.35):
        p.arc(A, r, r + 0.061, 0.115, 0.129, 0, 360, n)
    p.lathe(
        S,
        [
            (3.7, 3.1),
            (4.33, 3.1),
            (4.48, 4.4),
            (4.35, 6.45),
            (3.07, 9.3),
            (2.47, 9.91),
            (0.03, 10),
            (0.03, 9.39),
            (2.52, 8.94),
            (3.75, 6.16),
        ],
        0,
        360,
        n,
    )
    for i in range(16):
        a, b = -67.5 + 22.5 * i, -45 + 22.5 * i
        if i < 14:
            p.arc(S, 3.76, 4.3, 0.09, 3.12, a, b, count)
            p.wedge(3.76, 4.3, 0, 3.12, a, b)
            p.arc(R if i % 3 == 0 else A, 4.3, 4.39, 0.24, 2.93, a + 0.3, b - 0.3, count)
            for z in (0.3, 2.69, 2.88):
                p.arc(G if z > 2.8 else U, 3.62, 3.77, z, z + 0.104, a, b, count)
            p.box(S, polar(3.66, a, 1.58), (0.28, 0.147, 2.92), a)
            if p.lod < 2:
                p.box(L, polar(3.565, a + 11.25, 2.78), (0.065, 0.603, 0.091), a + 11.25)
                for z in (0.27, 0.51, 2.37, 2.68) if not p.lod else (0.27, 2.68):
                    nut(p, polar(3.504, a, z), polar(1, a + 180, 0), 0.066)
        p.lathe(
            R if i % 4 == 0 else S,
            [(4.29, 3.14), (4.42, 3.14), (4.5, 6.36), (3.07, 9.38), (2.89, 9.38), (4.2, 6.28)],
            a + 0.3,
            b - 0.3,
            count,
        )
        p.beam(A, polar(4.44, a, 6.34), polar(3.03, a, 9.42), 0.118)
        p.box(S, polar(4.417, a, 4.85), (0.144, 0.21, 3.39), a)
        if p.lod < 2:
            p.arc("Altweiss", 4.45, 4.495, 4.41, 4.85, a + 0.4, b - 0.4, 5)
            p.arc(U, 3.51, 3.71, 3.2, 3.64, a, b, count)
            p.beam(R, polar(3.56, a, 3.3), polar(2.07, a, 9.26), 0.125)
    for a in range(-60, 247, 30):
        for z in (0.17, 2.911, 4.104, 6.335):
            p.arc(G if z == 2.911 else S, 4.365, 4.5, z, z + 0.104, a - 7.5, min(247.5, a + 22.5), count)
        for j in range(3 if not p.lod else 1):
            angle = a + j * 8
            if angle > 247:
                continue
            for z in (0.79, 2.5, 3.8):
                nut(p, polar(4.391, angle, z), polar(1, angle, 0), 0.087)
        if a % 60 == 0:
            p.box(S, polar(4.355, a, 1.35), (0.283, 0.45, 2.55), a)
            for i in range(5):
                p.box(A, polar(4.482, a, 0.39 + i * 0.165), (0.03, 0.38, 0.064), a)
            p.box(Y, polar(4.485, a, 1.79), (0.021, 0.34, 0.612), a)
    for s in (-1, 1):
        block(p, R, (1.714 * s, -3.806, 1.59), (0.43, 0.58, 3.18), radius=0.085, collision=True)
        for z in (0.3, 1.14, 2.05, 2.9):
            block(p, S, (1.724 * s, -3.81, z), (0.46, 0.694, 0.23))
            nut(p, (1.73 * s, -3.452, z), (0, 1, 0), 0.078)
            nut(p, (1.73 * s, -4.155, z), (0, -1, 0), 0.078)
        pipe(p, G, [(1.52 * s, -3.47, z) for z in (0.21, 1.81, 2.77)], 0.053, 8)
        block(p, L, (1.503 * s, -3.438, 1.687), (0.067, 0.043, 0.762))
        p.beam(Y, (1.48 * s, -3.51, 2.72), (1.18 * s, -3.51, 3.071), 0.131)
    block(p, S, (0, -3.861, 3.34), (3.84, 0.77, 0.48), radius=0.075, collision=True)
    for x in (-1, 0, 1):
        block(p, L, (x, -4.264, 3.31), (0.63, 0.082, 0.084))
    cult.hull(p, (-3, -3, 3.4), (3, 3, 8.3))
    impact.scorch(p)


def hatch(p):
    block(p, S, (0, 0, 1.5), (3, 0.16, 3), radius=0.077, collision=True)
    for s in (-1, 1):
        for i in range(3):
            block(
                p,
                R if i == 1 else A,
                (s * 0.706, -0.105, 0.56 + i * 0.946),
                (1.32, 0.08, 0.917),
                radius=0.036,
            )
            for x in (0.17, 1.25):
                nut(p, (s * x, -0.146, 0.23 + i * 0.946), (0, -1, 0), 0.042)
        p.box(Y, (s * 1.396, 0.09, 1.5), (0.103, 0.023, 2.82))
        p.box(R, (s * 1.24, 0.104, 1.5), (0.13, 0.041, 2.93))
        for i in range(3):
            block(p, G, (s * 1.43, -0.097, 0.41 + i * 1.09), (0.132, 0.178, 0.256))
    for j in range(13):
        p.box(A, (0, 0.091, 0.18 + j * 0.22), (2.23, 0.03, 0.046))
    block(p, U, (0, -0.165, 1.5), (0.296, 0.09, 2.88))
    for z in (0.39, 1.5, 2.61):
        block(p, G, (0, -0.233, z), (0.65, 0.117, 0.24))
        for x in (-0.22, 0.22):
            nut(p, (x, -0.29, z), (0, -1, 0), 0.068)


def holder(p):
    block(p, R, (0, 0, 0.7), (0.16, 0.42, 1.4), collision=True)
    for z in (0.14, 1.22):
        block(p, A, (0.17, 0, z), (0.35, 0.404, 0.051))
        for s in (-1, 1):
            block(p, U, (0.19, s * 0.145, z + 0.091), (0.32, 0.08, 0.164))
            nut(p, (0.35, s * 0.14, z + 0.09), (1, 0, 0), 0.033)
    p.box(Y, (0.09, 0, 0.697), (0.041, 0.15, 0.61))


def censer(p):
    p.lathe(
        G,
        [
            (0.01, 0),
            (0.16, 0),
            (0.16, 0.04),
            (0.069, 0.08),
            (0.19, 0.21),
            (0.18, 0.28),
            (0.08, 0.38),
            (0.03, 0.4),
            (0.02, 0.25),
            (0.01, 0.17),
        ],
        0,
        360,
        3 * p.N,
    )
    for a in range(0, 360, 30):
        pipe(p, A, [polar(0.19, a, 0.21), polar(0.176, a, 0.29), polar(0.074, a, 0.38)], 0.012, 5)
        p.box(L, polar(0.182, a + 15, 0.254), (0.018, 0.021, 0.029), a)
    cult.hull(p, (-0.16, -0.16, 0), (0.16, 0.16, 0.35))


def panel(p, patch=False):
    p.box(O, (0, 0, -0.19), (4, 4, 0.32), collision=True)
    for x in (-0.99, 0.99):
        for y in (-0.99, 0.99):
            p.box(R if patch and x < 0 < y else S, (x, y, -0.031), (1.957, 1.961, 0.062))
            if not p.lod:
                for s in (-1, 1):
                    p.box(A, (x + s * 0.93, y, 0.001), (0.013, 1.873, 0.003))
                    for t in (-1, 1):
                        pipe(
                            p,
                            A,
                            [(x + s * 0.86, y + t * 0.88, 0), (x + s * 0.86, y + t * 0.88, 0.008)],
                            0.038,
                            6,
                        )
    if patch:
        block(p, R, (0.17, -0.43, 0.017), (1.31, 1.88, 0.037), 11)
        for i in range(6):
            nut(p, (-0.27 - i * 0.052, -1.23 + 0.307 * i, 0.038), (0, 0, 1), 0.027)


def screen(p):
    block(p, S, (0, 0, 1.43), (4, 0.376, 2.86), radius=0.082, collision=True)
    for s in (-1, 1):
        for x in (-0.94, 0.94):
            p.box(R, (x, 0.212 * s, 1.43), (1.81, 0.062, 2.59))
            p.box(S, (x, s * 0.256, 0.22), (1.81, 0.036, 0.16))
            if not p.lod:
                for t in (-0.76, 0.76):
                    for z in (0.49, 1.34, 2.57):
                        nut(p, (x + t, s * 0.247, z), (0, s, 0), 0.048)
        p.box(S, (s * 1.898, 0, 1.5), (0.19, 0.515, 3))
        p.box(Y, (s * 1.89, 0.268, 2.57), (0.18, 0.024, 0.17))
    p.box(A, (0, 0, 2.869), (3.84, 0.395, 0.054))


def shelter(p):
    for x in (-3.7, 3.7):
        for y in (-5.7, 5.7):
            p.box(S, (x, y, 2.5), (0.6, 0.6, 5), collision=True)
            for z in (0.42, 3.91, 4.73):
                p.box(R, (x, y, z), (0.68, 0.68, 0.193))
            p.beam(A, (x, y, 3.42), (0.57 * x, y, 4.98), 0.179)
            p.beam(A, (x, y, 3.42), (x, 0.66 * y, 4.98), 0.17)
        p.box(S, (x, 0, 5.18), (0.4, 12, 0.36))
    for y in range(-5, 6, 2):
        p.box(R, (0, y, 5.17), (8, 0.16, 0.33))
        p.box(T, (0, y, 5.405), (8, 1.98, 0.082))
        for s in (-1, 1):
            p.box(R if y != 3 else A, (3.964 * s, y, 5.19), (0.072, 1.951, 0.553))

    import folds

    def flap(u, v):
        from math import sin

        return Vector(
            (
                3.91 + folds.hang(u, v) * 1.58 + 0.143 * v,
                11.44 * (u - 0.5),
                5.24 - v * (1.08 + 0.22 * sin(29 * u) + 0.19 * sin(6 * u)),
            )
        )

    fabric(p, T, flap, p.N * 4, p.N // 2, Vector((1, 0, 0)))
    cult.hull(p, (-4, -6, 5), (4, 6, 5.5))


def mast(p):
    for s in (-1, 1):
        for t in (-1, 1):
            p.box(S, (s * 0.428, t * 0.428, 7.36), (0.142, 0.142, 14.72))
            for i in range(7):
                p.beam(A, (s * 0.424, t * 0.424, i * 2.08), (s * 0.424, -t * 0.424, (i + 1) * 2.08), 0.068)
        for i in range(7):
            p.beam(R, (-0.433, s * 0.434, i * 2.08), (0.433, s * 0.434, (i + 1) * 2.08), 0.111)
        block(p, S, (s * 1.035, 0, 15.26), (1.93, 0.62, 1.48), radius=0.085)
        for i in range(3):
            for j in range(2):
                block(p, L, (s * (0.419 + 0.611 * i), 0.324, 14.95 + 0.63 * j), (0.5, 0.08, 0.504))
        p.box(R, (1.035 * s, 0.17, 15.96), (1.975, 0.94, 0.096))
    for i in range(8):
        p.box(S, (0, 0, i * 2.08), (1.03, 1.03, 0.099))
    cult.hull(p, (-0.5, -0.5, 0), (0.5, 0.5, 14.8))
    cult.hull(p, (-2, -0.33, 14.5), (2, 0.33, 16))


def road(p):
    p.box("Stein", (0, 0, -0.18), (8, 6, 0.36), collision=True)
    for s in (-1, 1):
        p.box("Altweiss", (3.81 * s, 0, 0.005), (0.113, 6, 0.01))
        p.box(S, (s * 3.97, 0, 0.008), (0.057, 6, 0.022))
        for k in range(2):
            p.box(Y, (s * 0.13, k * 3 - 1.6, 0.005), (0.042, 1.76, 0.01))
        if p.lod < 2:
            for j in range(15):
                p.box("Rille", (s * 1.27, j * 0.4 - 2.81, 0.003), (0.326, 0.109, 0.006), 14 * s)


def drain(p):
    p.box("Nassstein", (0, 0, -0.16), (1, 6, 0.32), collision=True)
    for s in (-1, 1):
        p.box(A, (0.45 * s, 0, 0.013), (0.095, 6, 0.04))
    for i in range(32 if not p.lod else 12):
        p.box(S, (0, i * 6 / (32 if not p.lod else 12) - 2.91, 0.013), (0.83, 0.069, 0.038))


def lamp(p):
    p.box(S, (0, 0, 0.05), (0.49, 0.31, 0.1), collision=True)
    p.box(L, (0, 0, 0.14), (0.37, 0.21, 0.115))
    for x in (-0.216, 0, 0.216):
        p.box(A, (x, 0, 0.155), (0.034, 0.256, 0.09))


def plain(p, mat):
    p.box(mat, (0, 0, -0.5), (1, 1, 1), collision=True)


def spire(p):
    p.solid(
        [
            [(x, y, h + (2 - x) * slope) for x, y in chamfer(rx, ry, 0.14)]
            for rx, ry, h, slope in [
                (1, 1.5, 0, 0),
                (1, 1.5, 19, 0),
                (0.86, 1.37, 29, 0),
                (0.78, 1.21, 29.05, 2.5),
            ]
        ],
        "Keramik",
    )
    for s in (-1, 1):
        p.box("Kante", (s * 0.83, 1.398, 17), (0.093, 0.14, 24))
        p.beam("Keramik", (s * 1.74, 0, 0), (s * 0.79, 0, 19), 0.54)
    p.box("Glas", (0, 1.484, 15), (0.72, 0.111, 21))
    p.box("Licht", (0, 1.55, 20), (0.053, 0.038, 9))
    cult.hull(p, (-1, -1.5, 0), (1, 1.5, 36))


def slab(p):
    p.box("Rille", (0, 0, 0), (0.95, 1, 1), collision=True)
    for s in (-1, 1):
        p.box("Keramik", (s * 0.486, 0, 0), (0.028, 0.993, 0.988))
        p.box("Kante", (s * 0.501, -0.467, 0), (0.004, 0.012, 0.984))
        p.box("Glas", (s * 0.501, 0, 0.382), (0.005, 0.981, 0.041))
        p.box("Licht", (s * 0.504, 0, 0.382), (0.003, 0.394, 0.007))
        if not p.lod:
            p.box("Kante", (s * 0.501, 0, -0.441), (0.005, 0.96, 0.022))
            for t in (-1, 1):
                p.box("Kante", (s * 0.504, 0.282 * t, 0.382), (0.006, 0.069, 0.018))


def toolbox(p):
    block(p, S, (0, 0, 0.063), (1.2, 0.72, 0.126), collision=True)
    for s in (-1, 1):
        block(p, R, (s * 0.574, 0, 0.21), (0.052, 0.72, 0.42))
        block(p, S, (0, s * 0.331, 0.217), (1.1, 0.058, 0.4))
        block(p, G, (s * 0.41, -0.371, 0.37), (0.132, 0.052, 0.17))
    block(p, R, (0, 0.369, 0.728), (1.2, 0.081, 0.66), radius=0.038)
    for x in (-0.43, -0.21, 0, 0.21, 0.43):
        p.box(S, (x, 0.298, 0.69), (0.036, 0.073, 0.384))
    block(p, A, (0, -0.394, 0.25), (0.419, 0.082, 0.046))


def spring(p):
    for i in range(10):
        p.arc(G, 0.029 + i * 0.013, 0.038 + i * 0.013, 0, 0.085, 3, 358, p.N * 3)
    p.box(A, (0, 0, 0.03), (0.02, 0.312, 0.06), collision=True)


def oil(p):
    pipe(p, R, [(0, 0, z) for z in (0, 0.149, 0.21, 0.23)], [0.085, 0.08, 0.037, 0.021], p.N + 4)
    pipe(p, G, [(0, 0, 0.21), (0, 0, 0.275), (0.081, 0, 0.3)], 0.012, 7)
    cult.hull(p, (-0.08, -0.08, 0), (0.08, 0.08, 0.22))


def cladding(w, *zones):
    from math import ceil

    for z, kind, c, d, a, t in boxes(*zones):
        w.zone = z
        if kind in ("floor", "ceiling"):
            nx, ny = ceil(d.x / 4), ceil(d.y / 4)
            for i in range(nx):
                for j in range(ny):
                    pos = c + Vector(
                        polar(d.x * ((i + 0.5) / nx - 0.5), a, d.z * 0.5, d.y * ((j + 0.5) / ny - 0.5))
                    )
                    w.put("Hoch_Boden", pos, a, (d.x / nx / 4, d.y / ny / 4, d.z / 0.3))
        elif kind in ("wall", "cover", "door"):
            x, y = d.x, d.y
            if x > y:
                x, y = y, x
                a += 90
            n, m = ceil(y / 4.01), ceil(d.z / 4.01)
            for i in range(n):
                for j in range(m):
                    pos = c + Vector(polar(0, a, d.z * ((j + 0.5) / m - 0.5), y * ((i + 0.5) / n - 0.5)))
                    w.put("Landing_Schale", pos, a, (x, y / n, d.z / m))


def opening(w):
    cladding(w, "vorplatz", "raum1_eingangshalle")
    w.zone = "raum1_eingangshalle"
    for s in (-1, 1):
        for i in range(3):
            x = -38 + s * (3.25 + 0.607 * i)
            w.put("Kante", (x, 63.15, 8.35 + i * 0.51), scale=(0.15, 0.22, 8.35 + i * 0.51))
        w.put("SM_P_UferRanke", (-38 + s * 4.5, 63.33, 17.92), 90, (3.4, 1.52, 1.41), pitch=-84)
        for y in range(35, 62, 5):
            w.put("SM_P_UferRanke", (-38 + s * 4.8, y, 17.93), 90, (4.71, 2.7, 1.41), pitch=-84)
    w.put("Band", (-38, 63.11, 9.12), scale=(6, 0.24, 1.12))
    w.area((-38, 57, 9), (-38, 61, 0), 1810, 5, (0.63, 0.98, 1))
    w.area((-38, 37, 5), (-34, 37, 0), 872, 3, (0.45, 1, 0.86))


def release():
    # The lower latches blow clear, the upper edge falls, rebounds and settles.
    from math import pi

    keys = []
    for i in range(39):
        t = i / 60
        f = min(1, t / 0.57)
        tilt = 90 * (0.17 * f + 0.83 * f**2)
        if t > 0.57:
            tilt = 90 - 2 * sin(pi * (t - 0.57) / (0.6333333333333333 - 0.57))
        keys.append(
            {
                "seconds": round(t, 5),
                "cm": [-3800, round(-21584 + 17 * min(1, t / 0.09), 3), round(812 + 23.3 * f, 3)],
                "roll": round(tilt, 3),
            }
        )
    return keys


KIT = {
    **impact.KIT,
    **weather.LANDING,
    "Schale": slab,
    "Feder": spring,
    "Werkzeugkasten": toolbox,
    "Oelkanne": oil,
    "Kapsel": pod,
    "Luke": hatch,
    "Halter": holder,
    "Rauchfass": censer,
    "Deck": panel,
    "Flicken": lambda p: panel(p, True),
    "Schutzwand": screen,
    "Unterstand": shelter,
    "Mast": mast,
    "Strasse": road,
    "Rinne": drain,
    "Bodenlicht": lamp,
    "Blech": lambda p: plain(p, R),
    "Ufer": lambda p: plain(p, "Erde"),
    "Wasser": lambda p: plain(p, "Wasser"),
    "Spitze": spire,
    "Band": lambda p: plain(p, "Glas"),
    "Kante": lambda p: plain(p, "Kante"),
}

SLOPE = 8 / 102
TILT = degrees(atan(SLOPE))


def ground(y):
    return min(8, (y - 88) * SLOPE)


def wetland(w):
    rng = Random(348)
    w.zone = "aussen_zufahrt"
    for s in (-1, 1):
        for i in range(17):
            y = 91 + 6 * i
            if s == -1 and y in (121, 127):
                if y == 121:
                    x0, y0 = weather.PIT
                    w.put("Grubenrand", (x0, y0, ground(y0) - 0.028))
                continue
            w.put(
                "Ufer",
                (-38 + s * 20.5, y, ground(y) - 0.028),
                scale=(31, 6 * hypot(1, SLOPE), 0.5),
                roll=TILT,
            )
        for i in range(15):
            y = 91.4 + i * 6.79
            x = -38 + s * (22 + 1.5 * sin(i))
            if s < 0 and 118 < y < 130:
                x = -58.2
            w.put("Wasser", (x, y, ground(y) + 0.002), scale=(2.65, 7.97, 0.048), roll=TILT)
            for t in (-1, 1):
                w.put(
                    "SM_P_Ried",
                    (x + t * 1.29, y, ground(y)),
                    rng.uniform(0, 360),
                    (1.2, 2, 0.8),
                    assembly="parts",
                )
                w.put("Ufer", (x + t * 1.71, y, ground(y) + 0.048), scale=(1, 4, 0.07), roll=TILT)
    for i in range(38):
        s = (-1) ** i
        y = 94 + (i // 2) * 5.1 + rng.uniform(-1.9, 1.9)
        dx = rng.uniform(12.3, 34)
        if abs(y - 113) < 12:
            dx = 33 if s > 0 else 22
            if s < 0:
                y += 25
        if s > 0 and abs(dx - (212 - y) * 0.4) < 7:
            dx = 34 if y > 160 else 13
        key = ("1200", "1800", "2600", "1800", "2600")[i % 5]
        if s > 0 and (y < 103 or 149 < y < 156):
            key = "1800"
        if i in (3, 6, 11, 16, 19, 22, 27, 32, 35):
            model = "Schirmbaum_" + key
        else:
            model = (
                "Schleierbaum",
                "Netzbogen",
                "Windtreppe_1200",
                "Hohlstamm_1600",
                "Schleierbaum_Gabel",
                "Hohlstamm",
                "Windtreppe",
                "Netzbogen_1000",
            )[(i + i // 4) % 8]
        w.put("SM_" + model, (-38 + s * dx, y, ground(y) - 0.07), rng.random() * 360)
        w.data["lodDistanceCm"]["SM_" + model] = [550, 1350, 3900]
    for key, count, mn, mx in [
        ("Segelstaude_300", 27, 0.97, 1.32),
        ("Segelstaude_540", 28, 0.81, 1.27),
        ("Rosette", 90, 0.59, 1.47),
        ("Blasenbusch", 60, 0.38, 1.01),
        ("P_Moos", 110, 1, 3.8),
        ("Schieferbruch", 45, 1.34, 2.4),
        ("Kriechwurzel", 12, 3, 5),
    ]:
        for i in range(count):
            y = rng.uniform(89.4, 189)
            dx = rng.uniform(6.6, 35)
            if abs(y - 113) < 13:
                y += 27
            if key == "P_Moos" and i < 28:
                y = rng.uniform(191, 225)
                dx = rng.uniform(20, 33)
            f = rng.uniform(mn, mx)
            w.put(
                "SM_" + key,
                (-38 + (-1) ** i * dx, y, ground(y)),
                rng.random() * 360,
                (f, f, f),
                roll=TILT if y < 190 else 0,
            )
    for i in range(24):
        y = 95 + i * 3.86
        if abs(y - 113) < 13:
            y += 26
        w.put(
            "Brut_Deckungsfels",
            (-38 + (-1) ** i * rng.uniform(15, 35), y, ground(y) - 0.74),
            rng.random() * 360,
            (1, 1, rng.uniform(0.65, 1.65)),
        )
    for i in range(30):
        w.put(
            "SM_P_UferRanke",
            (-38 + (-1) ** i * rng.uniform(9.4, 35), 190.31, 10.81),
            -90,
            (2.3, 1.4, 1.1),
            pitch=-84,
        )


def skyline(w):
    w.zone = "aussen_spitzen"
    for s in (-1, 1):
        w.put("Spitze" if s < 0 else "Bruchspitze", (-38 + s * 8, 64, 0), 0 if s < 0 else 180)
    w.put("Band", (-38, 64, 23.5), scale=(14.5, 1.14, 2.1))
    w.put("Kante", (-38, 64.63, 22.64), scale=(13.21, 0.16, 0.29))


def sky(w):
    world = w.scene.world
    world.use_nodes = True
    tree = world.node_tree

    def node(t):
        return tree.nodes.new("ShaderNode" + t)

    link = tree.links.new
    bg = tree.nodes.get("Background")
    tc = node("TexCoord")
    sep = node("SeparateXYZ")
    link(tc.outputs["Generated"], sep.inputs[0])
    noise = node("TexNoise")
    noise.inputs["Scale"].default_value = 5.8
    noise.inputs["Detail"].default_value = 6
    link(tc.outputs["Generated"], noise.inputs[0])
    math = node("Math")
    math.operation = "MULTIPLY_ADD"
    link(noise.outputs[0], math.inputs[0])
    math.inputs[1].default_value = 0.31
    link(sep.outputs[2], math.inputs[2])
    ramp = node("ValToRGB")
    link(math.outputs[0], ramp.inputs[0])
    cr = ramp.color_ramp
    cr.elements[0].color = (0.42, 0.51, 0.69, 1)
    cr.elements[1].color = (0.07, 0.15, 0.32, 1)
    for a, c in (
        (0.126, (1, 0.61, 0.38)),
        (0.217, (1, 0.434, 0.19)),
        (0.302, (0.54, 0.254, 0.251)),
        (0.38, (0.22, 0.132, 0.206)),
        (0.6, (0.09, 0.075, 0.146)),
    ):
        cr.elements.new(a).color = (*c, 1)
    link(ramp.outputs[0], bg.inputs[0])
    bg.inputs[1].default_value = 1.28
    light("SUN", (-53, -100, 36), (0, 0, 0), (1, 0.57, 0.287), 7, 0.055)
    light("SUN", (58, 87, 54), (0, 0, 0), (0.46, 0.61, 1), 1.72, 0.4)
    w.data["sun"] = {"direction": [53, -100, -36], "colorLinear": [1, 0.57, 0.287], "strength": 7}
    # A thin scattering layer for depth, only in the proof images.
    import common
    from forms import Part

    fog = common.material("Luft", (0.7, 0.74, 0.8))
    nodes = fog.node_tree.nodes
    out = next(n for n in nodes if n.type == "OUTPUT_MATERIAL")
    nodes.remove(next(n for n in nodes if n.type == "BSDF_PRINCIPLED"))
    scatter = nodes.new("ShaderNodeVolumeScatter")
    scatter.inputs["Density"].default_value = 0.0029
    scatter.inputs["Color"].default_value = (0.85, 0.72, 0.68, 1)
    scatter.inputs["Anisotropy"].default_value = 0.47
    fog.node_tree.links.new(scatter.outputs[0], out.inputs["Volume"])
    p = Part(0)
    p.box("fog", (-28, 105, 24), (300, 296, 88))
    p.object("Dunst", {"fog": fog})


def build(w):
    w.zone = "aussen_kapsel"
    w.put("Kapsel", (-38, 220, 8), useUCX=True)
    # Pivot at bottom centre. Local +Z swings towards the road.
    w.put("Luke", (-38, 215.67, 8.353), roll=90, switch="luke", useUCX=True)
    for a in (28, 90, 152):
        w.put("Halter", Vector((-38, 220, 8.126)) + Vector(polar(3.43, a, 0)), a + 180)
    w.put("Rauchfass", (-40.04, 217.92, 8.13))
    w.area((-38, 219, 11), (-38, 216, 9), 475, 2)
    w.zone = "aussen_deck"
    for i in range(18):
        for j in range(10):
            key = "Flicken" if (i, j) in ((6, 4), (9, 2), (6, 6), (10, 5), (12, 4), (8, 4)) else "Deck"
            if i in (0, 17) and j in (2, 4, 8) or j == 9 and i in (4, 13):
                key = "Gitter"
            if i in (7, 8, 9, 10) and j in (6, 7, 8):
                key = "Delle"
            w.put(key, (-72 + 4 * i, 192 + 4 * j, 8), 90 * ((i + 3 * j) % 4))
    for s in (-1, 1):
        w.put("Mast", (-38 + 18 * s, 196, 8))
        w.area((-38 + 18 * s, 196.61, 23), (-38 + s * 8, 211, 8), 6900, 3)
        w.put("Blech", (-38 + s * 35.8, 210, 9.2), scale=(0.4, 40, 1.2))
        for t in (-1, 1):
            w.put("Unterstand", (-38 + s * 30, 210 + t * 11, 8), 180 if s > 0 else 0)
        for j in range(7):
            x = -38 + s * (10 + 4 * j)
            w.put("Schutzwand", (x, 190.31, 8))
            for d in (-1.53, 1.53):
                w.put("Cult_Gelenkfuss", (x + d, 190.57, 8), -90)
            w.put("Blech", (-38 + s * (13 + j * 2.7), 193.4 + j % 3, 8.046), j * 27, (2, 1, 0.046))
        for j in range(10):
            w.put("Bodenlicht", (-38 + s * 5.34, 191.2 + 2.32 * j, 8))
        for j in range(9):
            x = -38 + s * (8.76 + (j % 3) * 1.245)
            y = 212.32
            w.put("Cult_Kiste", (x, y, 8 + 0.85 * (j // 3)), s * (j % 3) * 2)
            if j < 3:
                w.put("Quartier_Depot", (x, 213.72, 8), 0, (0.94, 0.76, 1.8))
        for j in range(4):
            w.put("Quartier_Fass", (-38 + s * (11 + 1.12 * j), 211, 8))
        for j in range(6):
            w.put("Cult_Kabel", (-38 + s * (9.4 + 1.2 * (j % 2)), 194 + 4 * (j // 2), 8), 90)
    w.put("Blech", (-38, 229.8, 9.2), scale=(72, 0.4, 1.2))
    w.zone = "aussen_zufahrt"
    for j in range(17):
        y = 91 + 6 * j
        for dx, key in ((0, "Strasse"), (-4.5, "Rinne"), (4.5, "Rinne")):
            w.put(key, (-38 + dx, y, ground(y)), scale=(1, hypot(1, SLOPE), 1), roll=TILT)
    for s in (-1, 1):
        w.put("Blech", (-38 + s * 35.8, 139, 5.2), scale=(0.4, hypot(102, 8), 1.2), roll=TILT)
    w.data["assemblies"] = [
        {"source": p, "cm": m["pos"], "yaw": m["yaw"]}
        for name, p in (
            ("A1 Räumer", "../raeumer/raeumer.json"),
            ("A1 Hindernis", "../../plants/A1/A1.json"),
        )
        for m in GRAY["markers"]
        if m["name"] == name
    ]
    w.data["a1Fixed"] = {
        "mesh": "SM_A1_Grube",
        "cm": [-6388, -12320, round(ground(weather.PIT[1]) * 100, 3)],
        "roll": TILT,
        "cutRadiusCm": 220,
    }
    w.data["a1PushCm"] = [-350, 0, 0]
    w.data["plantLibrary"] = "../../plants/plants.json"
    w.data["replaceCollision"] = ["aussen_kapsel"]
    w.data["lodDistanceCm"] = {
        "SM_Cult_Kiste": [300, 700],
        "SM_Landing_Deck": [750, 1950],
        "SM_Schirmbaum_2600": [950, 2900, 6800],
        "SM_Segelstaude_540": [450, 1100, 2400],
    }
    w.put("Werkzeugkasten", (-21, 113, ground(113)), roll=TILT)
    w.put("Feder", (-21.22, 113, ground(113) + 0.126), switch="uhrfeder")
    w.put("Oelkanne", (-20.74, 113, ground(113) + 0.126))
    w.data["hatch"] = {"switch": "luke", "unlockAfter": "impact", "keys": release()}
    wetland(w)
    for row in w.rows:
        if row["mesh"].startswith(
            (
                "SM_Schleierbaum",
                "SM_Hohlstamm",
                "SM_Netzbogen",
                "SM_Windtreppe",
                "SM_Blasenbusch",
                "SM_Rosette",
                "SM_Segelstaude",
            )
        ):
            row["minLOD"] = 1
    opening(w)
    skyline(w)
    sky(w)
    import fittings
    from journey import ROOT

    if (ROOT / "beschlaege").is_dir():
        fittings.place(w.data)
    w.view("kapsel", (-31.8, 203.65, 10.14), (-38, 220, 12.83), 27)
    impact.aftermath(w)
    w.view("innenring", (-38, 217.2, 9.79), (-38, 222, 10.12), 18)
    w.view("luke", (-38, 218.59, 9.77), (-38, 87, 12.4), 20)
    w.view("deck", (-38, 212, 9.65), (-38, 63, 18), 24)
    w.view("zufahrt", (-38, 183, ground(183) + 1.65), (-38, 64, 10), 28)


def check(w):
    weather.bank_check(w)
    walk = w.walker(["aussen_deck", "aussen_zufahrt", "vorplatz", "aussen_spitzen"])
    assert walk.path((-38, 220, 8.12), (-38, 212, 8))
    for a, b in [((-38, 212, 8), (-38, 88, 0)), ((-38, 88, 0), (-38, 64, 0)), ((-55, 113, 2), (-21, 113, 2))]:
        assert walk.path(a, b), (a, b)
    for x in (-41.98, -38, -34.02):
        assert walk.sees((x, 189.99, 8.12), (x, 88, 0.12))
    for pos in ((-38, 218.59, 9.77), (-38, 212, 9.65)):
        assert walk.sees(pos, (-38, 63, 18))
    assert walk.sees((-38, 212, 9.65), (42, 12, 63))
    import bpy

    graph = bpy.context.evaluated_depsgraph_get()
    for origin in ((-38, 218.59, 9.77), (-38, 212, 9.65)):
        for end in ((-38, 64, 16), (-46, 66, 29), (-30, 66, 29), (42, 12, 63)):
            if origin[1] > 218 and end[0] == 42:
                continue
            ray = Vector(end) - Vector(origin)
            hit, where, _, _, obj, _ = w.scene.ray_cast(
                graph, Vector(origin), ray.normalized(), distance=ray.length
            )
            assert not hit, (origin, end, where, obj.name)
    hatch = next(o for o, r in zip(w.objects, w.rows, strict=True) if r.get("switch") == "luke")
    for key in release():
        from math import radians

        from journey import metres

        hatch.location = metres(key["cm"])
        hatch.rotation_euler.x = radians(key["roll"])
        bpy.context.view_layer.update()
        low = min((hatch.matrix_world @ v.co).z for v in hatch.data.vertices)
        assert low >= 7.997, (key, low)
    print("WALK landing OK", flush=True)
