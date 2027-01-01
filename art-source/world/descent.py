"""From the abandoned workshops to the broken floor and the descent into Under Relief."""

from math import ceil, cos, pi, radians, sin
from random import Random

import cult
import landing
from forms import chamfer, polar, rect, steps
from hoch import B, C, D, G, L, M
from journey import GRAY, boxes, metres
from mathutils import Vector
from metal import A, F, P, R, S, T, W, block, pipe

HALL = "raum5_porter"
PLATE = "bodenplatte_porter"
QUARTERS = "raum6_quartier"
LOCK = "nest1_schleuse"
SHAFT = "nest2_wurzelschacht"
GATES = ("schleusentor_oben", "schleusentor_unten")
COLD = (0.44, 0.88, 1)
WARM = (1, 0.36, 0.096)


def pier(p):
    # The four graphite cheeks carry cracked ceramic armour. Chips expose the core at ram height.
    cult.hull(p, (-1.25, -1.25, 0), (1.25, 1.25, 9))
    rng = Random(486)
    p.solid([[(x, y, z) for x, y in chamfer(1.09, 1.09, 0.21)] for z in (0, 9)], G)
    for z, h, r, mat in (
        (0, 0.22, 1.25, D),
        (0.22, 0.047, 1.222, B),
        (0.27, 0.19, 1.199, C),
        (8.44, 0.19, 1.2, B),
        (8.63, 0.37, 1.25, D),
    ):
        p.solid(
            [
                [(x, y, z + dz) for x, y in chamfer(r - cut, r - cut, 0.24)]
                for cut, dz in ((0.02, 0), (0, h * 0.5), (0.02, h))
            ],
            mat,
        )
    for a in range(0, 360, 90):
        for s in (-1, 1):
            # Paired leaves fan apart into a vault at the top.
            rows = []
            for t in steps(p.N * 2):
                z = 0.45 + t * 8
                dx = 0.075 * cos(t * pi * 2)
                center = 0.63 + 0.088 * t**4
                rows.append(
                    [
                        polar(1.067 + dx + u, a, z, s * center + v)
                        for u, v in chamfer(0.107, 0.343 - 0.078 * t**5, 0.071)
                    ]
                )
            p.solid(rows, C)
            for x, y, mat, h in ((1.234, 0.227, B, 7.96), (1.238, 0.157, L, 3.8), (1.104, 0.157, B, 1.03)):
                p.box(
                    mat, polar(x, a, 8.43 - h / 2 if mat == L or h > 5 else 0.99, y * s), (0.035, 0.044, h), a
                )
        for z, h in ((0.5, 1.01), (1.54, 0.88), (2.455, 1.06), (3.55, 4.92)):
            if z >= 3 or p.lod == 2:
                p.box(C, polar(1.176, a, z + h * 0.5), (0.142, 0.57, h), a)
                continue
            rows = []
            for t in steps(p.N + 2):
                notch = max(0, 1 - abs(t - 0.46) * 2.1) * rng.uniform(0.28, 1) if z < 2.1 else 0
                rows.append(
                    [
                        polar(
                            1.165 + x - (0.142 * notch if x > 0 else 0), a, z + h * t, y * (1 - 0.66 * notch)
                        )
                        for x, y in chamfer(0.084, 0.277, 0.034)
                    ]
                )
            p.solid(rows, ["Bruchkern", B, "Bruchkern", "Bruchkern", C, C, C, B])
        if p.lod < 2:
            for i in range(6 if not p.lod else 2):
                sign = (-1) ** i
                path = []
                for u in steps(8):
                    z = 1.69 + (i - 2.5) * 0.084 + (i - 2.5) * u * 0.386 + rng.uniform(-0.061, 0.061)
                    x = 1.179 + 0.075 * cos((z - 0.45) / 8 * pi * 2)
                    path.append(polar(x, a, z, sign * (0.327 + 0.533 * u)))
                pipe(p, M, path, [0.028 * (1 - 0.89 * t) for t in steps(8)], 4)
            for i in range(9 if not p.lod else 3):
                y = rng.choice((-1, 1)) * rng.uniform(0.32, 0.68)
                z = rng.uniform(1, 2.3)
                path = [
                    polar(
                        1.175 + 0.075 * cos((z + u - 0.45) / 8 * pi * 2), a, z + u, y + 0.028 * rng.random()
                    )
                    for u in (-0.26, -0.1, 0.07, 0.095, 0.16)
                ]
                pipe(p, "Bruchkern", path, [0.005, 0.014, 0.026, 0.008, 0.003], 5)
        for z in (2.43, 3.526, 7.92):
            p.box(B, polar(1.208, a, z), (0.047, 0.63, 0.022), a)


def hallwall(p, door=False):
    # Origin on the inner tangent of one of sixteen facets. Keep the 5 m gate cut straight.
    z = 4.6 if door else 0
    p.box(D, (0.5, 0, (9 + z) / 2), (1, 6.764, 9 - z), collision=True)
    for sign in (-1, 1):
        if door:
            p.box(C, (0.5, 2.941 * sign, 2.3), (1, 0.882, 4.6), collision=True)
            p.box(B, (0, 2.57 * sign, 2.3), (0.108, 0.113, 4.6))
        for y in (0.806, 2.397):
            for h, end in ((z, 6.58), (6.66, 8.99)):
                block(p, C, (0, y * sign, (h + end) / 2), (0.16, 1.56, end - h), radius=0.049)
        # Recessed flutes and a pointed arc of reflected light.
        for j in range(2 if p.lod < 2 else 1):
            path = [
                (-0.153 - 0.14 * t**5, sign * (3.01 - 0.18 * j) * (1 - t**4), 0.06 + 8.54 * t)
                for t in steps(2 * p.N)
            ]
            pipe(p, D if not j else B, path, 0.122 if not j else 0.038, p.N + 3)
        p.box(L, (-0.099, 2.51 * sign, 5.51), (0.029, 0.032, 1.85))
    for z0, h, m in ((6.61, 0.045, L), (8.8, 0.22, B), (0.24, 0.34, M), (0.472, 0.022, B)):
        if door and z0 < 4.6:
            continue
        p.box(m, (-0.091, 0, z0), (0.09, 6.364, h))
    if door:
        p.box(L, (-0.123, 0, 4.71), (0.045, 5.12, 0.071))


def slab(p):
    p.box(M, (0, 0, -0.294), (12, 5, 0.412), collision=True)
    for s in (-1, 1):
        for i in range(6):
            block(p, D, (i * 2 - 5, 1.23 * s, -0.053), (1.983, 2.422, 0.106), radius=0.024)
        for y, m in ((2.473, B), (2.422, G), (0.014, B)):
            p.box(m, (0, s * y, -0.013), (12, 0.022, 0.03))
        for i in range(4):
            p.arc(
                B if i != 1 else G,
                1.41 + 0.153 * i,
                1.46 + 0.153 * i,
                0,
                0.009,
                90 * s - 81,
                90 * s + 81,
                3 * p.N,
            )
        for i in range(5):
            p.box(B, (s * (2.2 + i * 0.85), 0, 0.003), (0.19, 0.27, 0.01), 45)
    p.hulls.clear()
    cult.hull(p, (-6, -2.5, -0.5), (6, 2.5, 0))


def fracture(p):
    rng = Random(48)
    for i in range(p.N):
        x = -1 + (2 * i + 1) / p.N
        r = rng.uniform(0.058, 0.184)
        p.solid(
            [
                [(x + dx + shift, y + dy, z) for dx, dy in chamfer(1.21 * k / p.N, k * r, 0.019 * k)]
                for k, shift, y, z in (
                    (0.77, 0, 0, -0.51),
                    (1, 0.012, 0.021, -0.11),
                    (
                        rng.uniform(0.32, 0.98),
                        rng.uniform(-0.09, 0.09),
                        rng.uniform(-0.064, 0.035),
                        rng.uniform(-0.084, 0.17),
                    ),
                )
            ],
            "Bruchkern" if i % 3 else C,
        )
    cult.hull(p, (-1, -0.092, -0.46), (1, 0.11, 0))


def bed(p):
    for x in (-0.933, 0.933):
        for y in (-0.362, 0.362):
            p.box(S, (x, y, 0.265), (0.045, 0.044, 0.53))
        p.box(A, (x, 0, 0.431), (0.057, 0.8, 0.046))
    p.box(S, (0, 0, 0.342), (1.95, 0.782, 0.088), collision=True)
    block(p, T, (0, 0, 0.446), (2, 0.8, 0.135), radius=0.057)
    block(p, W, (-0.735, 0.02, 0.582), (0.43, 0.657, 0.151), -5, radius=0.068)
    rows = []
    for t in steps(2 * p.N):
        x = -0.41 + 1.372 * t
        z = 0.55 + 0.018 * cos(26 * t) + 0.024 * sin(7 * t)
        rows.append(
            [
                (x + 0.014 * cos(11 * y + 14 * t), y, z + dz)
                for y, dz in (
                    (-0.42, -0.22 - 0.044 * cos(11 * t)),
                    (-0.447, -0.21 - 0.044 * cos(11 * t)),
                    (-0.401, -0.016),
                    (-0.32, 0.006),
                    (0.356, 0),
                    (0.416, -0.045),
                    (0.382, -0.084),
                    (-0.361, -0.068),
                )
            ]
        )
    p.solid(rows, F)
    for x in (-0.346, 0.794, 0.85):
        p.box("Rotstoff", (x, 0, 0.611 if x < 0 else 0.569), (0.037, 0.76, 0.018), 0, 3)


def requests(p):
    rng = Random(864)
    p.box(S, (0, 0, 0), (0.081, 4, 2), collision=True)
    for z in (-0.966, 0.966):
        p.box(B, (0.066, 0, z), (0.058, 4, 0.041))
    for i in range(18):
        for j in range(7):
            y = (i - 8.5) * 0.216 + rng.uniform(-0.017, 0.017)
            z = (j - 3) * 0.255 + rng.uniform(-0.02, 0.02)
            x = 0.051 + 0.01 * ((i + j) % 3)
            tilt = rng.uniform(-0.018, 0.018)
            m = rng.choice((P, P, P, W, T))
            # The exposed bottom edge of each carbon copy curls away from the backboard.
            p.solid(
                [
                    [
                        (x + b + u, y + tilt * h + v, z + 0.15 * h)
                        for u, v in rect(-0.002, 0.002, -0.104, 0.104)
                    ]
                    for h, b in ((-1, 0.026), (-0.69, 0.004), (1, 0))
                ],
                m,
            )
            if p.lod == 2:
                continue
            p.box(R, (x + 0.004, y, 0.104 + z), (0.006, 0.126, 0.016))
            if not p.lod:
                for k in range(4):
                    width = 0.148 if k != 3 else rng.uniform(0.048, 0.125)
                    p.box(
                        M, (x + 0.0037, y - 0.073 + width * 0.5, z + 0.053 - 0.028 * k), (0.003, width, 0.005)
                    )
                p.box(R, (x + 0.01, y + 0.056, z - 0.084), (0.01, 0.033, 0.036), 0, 3)
                p.box(B, (x + 0.006, y, z + 0.13), (0.008, 0.015, 0.015))


def stack(p):
    for i in range(p.N):
        h = 0.137 / p.N
        p.box(P if i % 3 else W, (0.009 * sin(i), 0, h * (i + 0.5)), (0.281, 0.392, h * 0.96), 4 * sin(5 * i))
    for y in (-0.12, 0.12):
        p.box(R, (0, y, 0.072), (0.292, 0.014, 0.148))
    cult.hull(p, (-0.14, -0.196, 0), (0.14, 0.196, 0.14))


def segment(p):
    dz = -20 / 54
    for m, r0, r1, z, h in (
        (D, 5.92, 12.08, -0.43, 0.43),
        (M, 5.9, 12.14, 5, 0.35),
        ("Nassstein", 5.2, 6, -0.41, 5.6),
        ("Nassstein", 12, 12.81, -0.41, 5.6),
    ):
        p.arc(m, r0, r1, z, z + h, 0, 10, dz=dz)
        p.wedge(r0, r1, z, z + h, 0, 10, dz)
    for r, s in ((6, 1), (12, -1)):
        for z, h, thick, m in (
            (0.04, 0.21, 0.148, B),
            (0.285, 0.034, 0.15, "Restlicht"),
            (3.96, 0.14, 0.089, M),
            (4.59, 0.41, 0.19, C),
        ):
            p.arc(m, min(r, r + s * thick), max(r, r + s * thick), z, z + h, 0, 10, dz=dz)
        for t in (0.91, 1.05):
            p.arc(B, r + s * t - 0.023, r + s * t + 0.023, -0.01, 0.009, 0, 10, dz=dz)
        p.box(C, polar(r, 0.39, 2.37), (0.21, 0.105, 4.34), 0.39)
    for j in range(4):
        r = 6 + 1.5 * j
        p.arc("Nassstein", r + 0.021, r + 1.478, -0.047, 0.015, 0.09, 9.91, dz=dz)


def crown(p):
    for r, h, m in ((4.31, 0.27, C), (4.61, 0.14, B), (3.22, 0.19, G), (3.01, 0.087, L), (1.39, 0.31, B)):
        p.arc(m, r - 0.08, r + 0.08, -h, 0, 0, 360, 8 * p.N)
    cult.hull(p, (-4, -4, -0.31), (4, 4, 0))


KIT = {
    "Deckenkranz": crown,
    "Rammstuetze": pier,
    "Hallenbogen": hallwall,
    "Torbogen": lambda p: hallwall(p, True),
    "Bodenplatte": slab,
    "Bruchrand": fracture,
    "Bett": bed,
    "Gesuche": requests,
    "Briefstapel": stack,
    "Schacht": segment,
}


def surface(w, c, d, a, t=0):
    """Fill a tilted gray box from its top plane, including edge tiles."""
    nx, ny = ceil(d.x / 4), ceil(d.y / 4)
    ct, st = cos(radians(t)), sin(radians(t))
    for i in range(nx):
        for j in range(ny):
            u, v = d.x * ((i + 0.5) / nx - 0.5), d.y * ((j + 0.5) / ny - 0.5)
            pos = c + Vector(polar(ct * u - st * d.z / 2, a, st * u + ct * d.z / 2, v))
            w.put("Hoch_Boden", pos, a, (d.x / nx / 4, d.y / ny / 4, d.z / 0.3), pitch=t)


def hall(w):
    w.zone = HALL
    for _, kind, c, d, a, t in boxes(HALL):
        if kind == "floor":
            surface(w, c, d, a)
        if kind == "ceiling":
            w.put("Landing_Band", c + Vector((0, 0, d.z / 2)), a, d)
        if kind == "wall" and c.x > -29:
            w.put("Landing_Schale", c, 90, (d.y, d.x, d.z))
        if kind == "cover":
            w.put("Rammstuetze", (c.x, c.y, 0), a)
            w.area((c.x + (-2.2 if c.x > -46 else 2.2), c.y * 0.63, 2.93), (c.x, c.y, 1.56), 164, 1.43, WARM)
    w.put("Deckenkranz", (-46, 0, 9))
    for i in range(16):
        a = 22.5 * i
        w.put(
            "Torbogen" if i in (0, 8, 12) else "Hallenbogen", Vector((-46, 0, 0)) + Vector(polar(16, a, 0)), a
        )
        w.put(
            "Landing_Kante",
            Vector((-46, 0, 0)) + Vector(polar(10.3, a + 11.25, 8.99)),
            a + 11.25,
            (11.43, 0.133, 0.146),
        )
        if i % 2:
            w.put("Hoch_Harz", Vector((-46, 0, 0)) + Vector(polar(15.33, a, 0.025)), a, (0.51, 0.56, 0.63))
            w.area(
                Vector((-46, 0, 0)) + Vector(polar(13.9, a, 6.32)),
                Vector((-46, 0, 0)) + Vector(polar(16, a, 2.42)),
                322,
                2.5,
                COLD,
            )
    w.area((-46, 0, 8.51), (-46, 0, 0), 2821, 6, COLD)
    w.area((-59.34, 0.4, 4.36), (-62, 0, 1.1), 826, 2.5, WARM)
    w.zone = PLATE
    w.put("Bodenplatte", (-46, 0, 0))
    w.zone = HALL
    for side in (-1, 1):
        for i in range(6):
            w.put(
                "Bruchrand",
                (-51 + i * 2, 2.53 * side, 0),
                90 - 90 * side,
                (1, 1 + 0.17 * sin(i), 1 + 0.22 * cos(i)),
                hidden=True,
                switch="bruch",
            )
    for z in ("letzte_tuer", "tuer_rueckweg", "porter_sperre", *GATES):
        w.zone = z
        _, _, c, d, _, _ = next(boxes(z))
        w.put(
            "Hoch_Tuer",
            (c.x, c.y, c.z - d.z / 2),
            -90 if z == "porter_sperre" else 180,
            (1, max(d.x, d.y) / 5, 1),
            hidden=z in GATES,
        )
    w.data["collapse"] = {"hide": [PLATE], "show": ["bruch"], "disableCollision": [PLATE]}
    w.view("rammspur", (-41.23, 2.71, 1.65), (-39.5, 6.5, 2.04), 33)
    w.view("porter", (-31.9, 0, 1.65), (-50, 0.25, 3.09), 15.5)
    w.view("bruch", (-37.92, -1.7, 1.65), (-47.9, 0.26, -1.74), 19, bodenplatte_porter=True, bruch=False)


def quarters(w):
    landing.cladding(w, QUARTERS, "rueckweg")
    w.zone = QUARTERS
    for i in range(9):
        x, y, a = (-77.79, -5.27 + 2.01 * i, 0) if i < 4 else (-66.14, 3.91 + 2.03 * (i - 4), 180)
        w.put("Bett", (x, y, 0), a, useUCX=True)
        w.put("Quartier_Koffer", (x, y + 0.738, 0), a + i * 3, (0.76, 0.66, 0.71))
        if i % 2 == 0:
            w.put("Quartier_Bettrolle", (x, y - 0.044, 0.564), a + 90, (0.47, 0.65, 0.56))
    for i in range(3):
        y = 2.76 + 4.04 * i
        w.put("Gesuche", (-78.93, y, 1.96))
        w.put("Landing_Band", (-78.46, y, 0.94), 0, (0.96, 4, 0.119))
        for dy in (-1.71, 1.71):
            w.put("Landing_Kante", (-78.4, y + dy, 0.86), 0, (0.092, 0.094, 0.86))
        w.put("Briefstapel", (-78.29, y, 0.942), 14 * i)
        w.put("Quartier_Kerzen", (-78.35, y + 1.01, 0.944))
        w.area((-78.29, y + 1.01, 1.44), (-78.9, y, 1.94), 48, 0.63, WARM)
        x = -75.38 if i == 0 else -68.56
        yy = -3.68 if i == 0 else 5.35 + (i - 1) * 5.02
        w.put("Quartier_Waesche", (x, yy, 3.29), 0, (1, 5 / 4.32, 1))
        for end in (-2.51, 2.51):
            w.put("Landing_Kante", (x, yy + end, 5), 0, (0.043, 0.043, 1.8))
    for x, y, a in ((-77.11, 12.41, -5), (-74.2, -6.14, 10), (-66.41, -6.1, 83), (-76.11, 10.22, -13)):
        w.put("Quartier_Depot", (x, y, 0), a, useUCX=True)
        w.put("Quartier_Buendel", (x, y, 1.29), a + 6)
        w.put("Quartier_Sack", (x + 0.73, y - 0.73, 0), a)
    for i in range(3):
        w.put("Quartier_Koffer", (-77.51, 2.1 + 4 * i, 0), 8 * i)
    w.put("Quartier_Kessel", (-67.2, -4.75, 0), 70)
    w.put("Briefstapel", (-78.31, 6.22, 0.943), -8)
    w.put("Quartier_Esstisch", (-72, -4.76, 0), 90, useUCX=True)
    for x in (-76.87, -67.14):
        w.put("Quartier_Vorhang", (x, -7.59, 0), 90)
    for x, y in ((-73.2, -4.7), (-75.9, 6.36), (-67.4, 8.37)):
        w.put("Lager_Feldlicht", (x, y, 3.49))
        w.put("Landing_Kante", (x, y, 5), 0, (0.025, 0.025, 1.49))
        w.area((x, y, 3.36), (x, y, 0), 491, 2.52, (1, 0.57, 0.29))
    w.area((-75.26, -1.69, 2.38), (-77.91, -3.47, 0.42), 161, 1.71, (1, 0.59, 0.32))
    w.area((-73.72, 4.1, 3.51), (-78.8, 5.4, 2), 574, 2.92, (1, 0.66, 0.38))
    w.area((-71, 15.2, 3.63), (-71, 12.2, 1.2), 299, 2.73, COLD)
    for j in range(4):
        x, y = -69 + j * 7, 15.61 + j * 5.625
        w.area((x, y, 4.34), (x, y, 0), 228, 1.74, COLD)
    w.view("bett", (-74.81, -2.11, 1.65), (-77.82, -3.04, 0.64), 23)
    w.view("gesuche", (-77.42, 3.03, 1.65), (-78.94, 3.96, 1.71), 27, letzte_tuer=True)
    w.view("quartier", (-69.94, -6.85, 1.65), (-72.67, 5.54, 1.73), 14, letzte_tuer=True)


def airlock(w):
    w.zone = LOCK
    for _, kind, c, d, a, t in boxes(LOCK):
        if kind in ("floor", "ramp"):
            surface(w, c, d, a, t)
        elif kind == "ceiling":
            w.put("Landing_Band", c + Vector((0, 0, d.z / 2)), 0, d)
        elif d.x > 17:
            for i in range(6):
                w.put("Landing_Schale", (c.x - 7.5 + i * 3, c.y, c.z), 90, (1, 3, d.z))
        elif d.x > d.y:
            w.put("Landing_Schale", c, 90, (d.y, d.x, d.z))
        else:
            w.put("Landing_Schale", c, 0, d)
    for x in (-54, -66):
        for s in (-1, 1):
            w.put("Landing_Kante", (x + 0.51, 2.341 * s, -1.4), 0, (0.09, 0.22, 4.6))
            for z in (-5.85, -3.3):
                w.put("Hoch_Leuchte", (x + 0.55, 2.51 * s, z), 0, (0.5, 0.51, 1.43))
        w.area((x + 1.73, 0, -1.89), (x, 0, -5.17), 264, 2.17, COLD)
    w.put("Brut_Wurzelbogen", (-65.13, 0, -6), 0, (1, 1.045, 1.06))
    w.put("Brut_Wandwulst", (-64.27, -2.86, -6), 0, (0.74, 1, 1.51))
    w.area((-62.93, -1.21, -4.68), (-65, -2.85, -4.54), 126, 1.28, WARM)
    w.area((-49, 0, -1.41), (-52, 0, -6), 592, 2.5, COLD)
    w.view("lichtkante", (-61.25, 0.66, -4.35), (-65.69, -1.67, -3.42), 26, schleusentor_unten=False)
    w.view("schleuse", (-51.18, 0.18, -3.94), (-66, 0, -3.88), 19, bodenplatte_porter=True, bruch=False)


def spiral(a, r=9, h=0):
    return Vector((-70, -9, -6)) + Vector(polar(r, a, h - (a - 90) / 27))


def shaft(w):
    w.zone = SHAFT
    for i in range(54):
        a = 90 + i * 10
        w.put("Schacht", spiral(a, 0), a)
    for i in range(32):
        a = 96 + 16.9 * i
        w.put(
            "Brut_Wurzelbogen", spiral(a, 9, -0.08), a + 90 + 180 * (i % 2), (1 + 0.15 * sin(i), 1.08, 1.08)
        )
    for i in range(22):
        a = 100 + 24 * i
        r = 6.06 if i % 2 else 11.94
        w.put("Brut_Wandwulst", spiral(a, r, -0.09), a, (0.93, 1.08, 1.33 + 0.36 * sin(i)))
        w.put("Brut_Brutbelag", spiral(a, r, 0.042), a, (0.41, 0.7, 0.84))
        w.area(spiral(a, 7.56 if i % 2 else 10.44, 2.1), spiral(a, r, 1.37), 109, 1.56, WARM)
        if i % 2 == 0:
            w.area(spiral(a, 9, 4.49), spiral(a + 8, 9, 0.04), 198, 2, COLD)
    for i in range(45):
        a = 98 + 11.87 * i
        w.put(
            "Brut_Harzfaeden",
            spiral(a, 6.38 if i % 2 else 11.62, 3.98 + 0.73 * sin(i)),
            a,
            (1, 0.46, 1.26),
            roll=-12,
        )
    for i in range(36):
        a = 96 + 14.76 * i
        w.put("Brut_Blasen", spiral(a, 6.59 if i % 3 else 11.41, 0.039), a + 111 * i, (1.1, 1.1, 1.42))
    w.view("wandwulst", spiral(132, 8.86, 1.65), spiral(148, 11.42, 1.67), 24)
    w.view("schacht", spiral(102, 9, 1.65), spiral(149, 9, 2.21), 16)


def build(w):
    w.scene.world.color = (0.012, 0.018, 0.021)
    hall(w)
    quarters(w)
    airlock(w)
    shaft(w)


def check(w):
    zones = [
        HALL,
        PLATE,
        QUARTERS,
        "rueckweg",
        "raum1_eingangshalle",
        "letzte_tuer",
        "tuer_rueckweg",
        "porter_sperre",
        LOCK,
        *GATES,
        SHAFT,
        "nest5_wandbild",
    ]
    sealed = w.walker(zones)
    assert sealed.path((-25, 0, 0), (-61, 0, 0))
    assert sealed.sees((-31, 0, 1.65), (-62, 0, 1.65))
    assert not sealed.sees((-61, 0, 1.65), (-67, 0, 1.65))
    for y in (-2, 2):
        assert sealed.sees((-30, y, 2), (-62, y, 2))
    home = w.walker(zones, ("letzte_tuer", "tuer_rueckweg"))
    assert home.path((-58, 0, 0), (-71, 1, 0))
    assert home.path((-71, 1, 0), (-40, 37, 0))
    down = w.walker(zones, (PLATE, *GATES))
    assert down.path((-36, 0, 0), (-60, 0, -6))
    assert down.path((-60, 0, -6), (-58, -18, -26))
    spots = [metres(v["pos"]) for v in GRAY["markers"] if v["kind"] == "enemy" and v["pos"][2] < -600]
    from collections import Counter
    from itertools import combinations

    groups = Counter(v["name"] for v in GRAY["markers"] if v["kind"] == "enemy" and v["pos"][2] < -600)
    assert groups == {"runner": 12, "spitter": 2, "shepherd": 1}
    assert all(down.fits(*v) and down.snap(v) and min(down.clearance(v)) >= 4 for v in spots)
    assert min((a - b).length for a, b in combinations(spots, 2)) > 3
    limits = [down.clearance(spiral(a)) for a in range(90, 631)]
    print("WALK descent OK", len(spots), [min(v) for v in zip(*limits, strict=True)])
    assert all(min(pair) >= 4 for pair in limits)

    # Check the artwork as well as gameplay collision. Probe a four-metre square along the spiral.
    from mathutils.bvhtree import BVHTree

    points, faces = [], []
    for obj, row in zip(w.objects, w.rows, strict=True):
        if row["zone"] not in (SHAFT, LOCK):
            continue
        base = len(points)
        points.extend(obj.matrix_world @ v.co for v in obj.data.vertices)
        faces.extend(tuple(base + i for i in face.vertices) for face in obj.data.polygons)
    surface_tree = BVHTree.FromPolygons(points, faces)
    for step in range(1081):
        a = 90 + step * 0.5
        for offset in range(-8, 9):
            pt = spiral(a, 9 + offset * 0.25, 0.095)
            hit = surface_tree.ray_cast(pt, Vector((0, 0, 1)), 3.905)
            assert hit[0] is None, (a, offset, hit)
    print("Shaft artwork clearance OK")
