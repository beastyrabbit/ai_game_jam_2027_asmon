"""From the abandoned workshops to the broken floor and the descent into Under Relief."""

from math import ceil, cos, pi, radians, sin
from random import Random

import bedding
import cult
import landing
from forms import chamfer, polar, rect, steps
from hoch import B, C, D, G, L, M
from journey import GRAY, boxes, metres
from mathutils import Vector
from metal import A, F, P, R, S, T, W, block, nut, pipe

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
                pipe(p, M, path, [0.039 * (1 - 0.89 * t) for t in steps(8)], 4)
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
        if not p.lod:
            for z in (0.59, 2.343, 3.451):
                p.box(M, polar(1.244, a, z), (0.022, 0.489, 0.119), a)
                p.box(B, polar(1.256, a, z), (0.011, 0.35, 0.032), a)
                for sign in (-1, 1):
                    pipe(p, B, [polar(r, a, z, sign * 0.204) for r in (1.25, 1.27)], 0.031, 8)
            for sign in (-1, 1):
                pipe(
                    p,
                    B,
                    [
                        polar(1.18 + 0.075 * cos((z - 0.45) / 8 * pi * 2), a, z, sign * 0.827)
                        for z in (0.515, 0.812, 1.219, 1.62, 2.1, 2.8, 3.54)
                    ],
                    0.013,
                    6,
                )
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
        if not p.lod:
            for j in range(3):
                # The old brass reveal follows the arch above the door opening.
                path = [
                    (-0.103, sign * (2.45 - 0.104 * j) * (1 - t**3), 4.86 + t * (1.53 - 0.11 * j))
                    for t in steps(16)
                ]
                pipe(p, B if j != 1 else M, path, 0.022, 6)
            if not door:
                for y in (0.31, 1.58, 2.47):
                    p.box(M, (-0.085, sign * y, 2.469), (0.024, 0.043, 3.825))
                    for h in (0.725, 4.217):
                        p.box(B, (-0.101, sign * y, h), (0.029, 0.095, 0.34))
                        p.box(G, (-0.117, sign * y, h), (0.009, 0.051, 0.23))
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


def fracture(p, seed):
    # A torn sheet has one continuous, slanted section with exposed rods underneath.
    rng = Random(seed)
    rows = []
    for t in steps(p.N + 2):
        x = 2 * t - 1
        reach = rng.uniform(0.016, 0.273) + 0.106 * sin(9 * t)
        rise = 0.071 * sin(7 * t + seed) + rng.uniform(-0.041, 0.048)
        rows.append(
            [
                (x, y, z)
                for y, z in (
                    (0.33, -0.29),
                    (-reach + 0.068, -0.215 + rise),
                    (-reach, rise - 0.07),
                    (-reach + 0.125, rise),
                    (0.36, -0.011),
                )
            ]
        )
    p.solid(rows, ["Bruchkern", "Bruchkern", "Bruchkern", D, M])
    for i in range(2 if seed % 2 else 4):
        x = rng.uniform(-0.89, 0.89)
        pipe(
            p,
            A,
            [
                (x, 0.18, -0.34),
                (x, -0.085, -0.33),
                (x + 0.098, -0.241, -0.49),
                (x + 0.33, -0.34, rng.uniform(-0.98, -0.52)),
            ],
            0.027,
            6,
        )
    for i in range(seed % 4 + 1):
        block(
            p,
            C if i % 2 else D,
            (rng.uniform(-0.74, 0.74), 0.069, 0.026),
            (0.49, 0.29, 0.082),
            rng.uniform(-41, 43),
            rng.uniform(-32, 22),
        )
    cult.hull(p, (-1, -0.092, -0.46), (1, 0.11, 0))


def scrape(p):
    rng = Random(519)
    for i in range((14, 8, 4)[p.lod]):
        rows = []
        y = rng.uniform(-0.76, 0.76)
        end = rng.uniform(1.63, 4.14)
        r = rng.uniform(0.006, 0.034)
        for t in steps(p.N):
            x = 0.14 + t * end
            b = r * (1.21 - t) * rng.uniform(0.68, 1.31)
            rows.append(
                [
                    (x, y + u + 0.15 * t * t + 0.029 * sin(12 * t + i), z)
                    for u, z in rect(-b, b, -0.042, 0.004 + 0.00019 * i)
                ]
            )
        p.solid(rows, (M, "Bruchkern", "Wurzelholz", "Altmetall")[i % 4])
    cult.hull(p, (0.13, -0.78, -0.038), (4, 0.78, 0))


def locker(p):
    block(p, S, (0, 0, 0.94), (0.54, 1.36, 1.88), radius=0.038, collision=True)
    for y in (-0.439, 0, 0.439):
        block(p, F if y < 0 else R, (0.284, y, 0.94), (0.042, 0.414, 1.77))
        block(p, S, (0.311, y, 1.42), (0.017, 0.235, 0.127), radius=0.005)
        p.box(P, (0.321, y, 1.42), (0.005, 0.2, 0.103))
        if p.lod < 2:
            for i in range(3):
                p.box(M, (0.324, y, 1.44 - i * 0.021), (0.002, 0.13 - 0.024 * i, 0.005))
            for z in (0.29, 1.21, 1.61):
                pipe(p, A, [(0.307, y - 0.186, z), (0.307, y - 0.186, z + 0.092)], 0.016, 8)
            for z in (0.88, 1.06):
                nut(p, (0.308, y + 0.117, z), (1, 0, 0), 0.016)
            pipe(
                p,
                A,
                [
                    (0.315, y + 0.117, 0.902),
                    (0.378, y + 0.117, 0.917),
                    (0.378, y + 0.117, 1.02),
                    (0.315, y + 0.117, 1.035),
                ],
                0.013,
                9,
            )
        p.box(S, (0.313, y + 0.117, 0.97), (0.012, 0.075, 0.224))
        for z in (0.19, 1.56):
            for i in range(4):
                p.box(M, (0.312, y, z + 0.046 * i), (0.017, 0.244, 0.017))
                if not p.lod:
                    p.box(
                        R if y >= 0 else F, (0.321, y, z + 0.046 * i + 0.009), (0.022, 0.251, 0.009), 0, -31
                    )
    for j in range(4):
        p.box((T, W, F, "Rotstoff")[j], (0, 0.224, 1.92 + j * 0.082), (0.4, 0.461, 0.081), 4 * j)


def boots(p):
    for y in (-0.099, 0.099):
        block(p, "Gummi", (0.055, y, 0.027), (0.342, 0.141, 0.054), radius=0.021)
        block(p, "Leder", (0.063, y, 0.087), (0.311, 0.137, 0.107), radius=0.041)
        p.lathe(
            "Leder",
            [(0.079, 0.066), (0.084, 0.157), (0.092, 0.293), (0.073, 0.283), (0.068, 0.112)],
            0,
            360,
            p.N + 4,
        )
        for j in range(len(p.v) - 5 * (p.N + 5), len(p.v)):
            p.v[j] = Vector(p.v[j]) + Vector((-0.033, y, 0))
        if p.lod < 2:
            for i in range(5):
                h = 0.137 + i * 0.025
                for sign in (-1, 1):
                    pipe(
                        p,
                        T,
                        [
                            (0.043, y + 0.046 * sign, h),
                            (0.061, y, h + 0.011),
                            (0.043, y - 0.046 * sign, h + 0.024),
                        ],
                        0.004,
                        5,
                    )
            for i in range(7):
                p.box("Gummi", (-0.08 + 0.046 * i, y, 0.011), (0.024, 0.146, 0.021))
            pipe(p, "Gummi", [(-0.033, y, 0.264), (-0.033, y, 0.271)], 0.071, 12)
    cult.hull(p, (-0.13, -0.17, 0), (0.22, 0.17, 0.29))


def mattress(p):
    block(p, T, (0, 0, 0.09), (1.97, 0.821, 0.18), radius=0.071, collision=True)
    bedding.pillow(p, -0.717, 0.25)
    bedding.blanket(p, 0.19, False)


def damp(p):
    rng = Random(142)
    for i in range(4):
        x = rng.uniform(-0.7, 0.7)
        y = rng.uniform(-0.76, 0.76)
        edge = []
        for j in range(4 * p.N):
            a = 2 * pi * j / (4 * p.N)
            r = (0.89 if not i else 0.39) + 0.078 * sin(7 * a) + rng.uniform(-0.07, 0.08)
            edge.append((x + 1.51 * r * cos(a), y + r * sin(a)))
        p.solid([[(x, y, h) for x, y in edge] for h in (-0.052, 0.014 + i * 0.002)], "Wasser")
    cult.hull(p, (-1, -0.54, -0.038), (1, 0.54, 0))


def bed(p):
    for x in (-0.933, 0.933):
        for y in (-0.362, 0.362):
            p.box(S, (x, y, 0.265), (0.045, 0.044, 0.53))
        p.box(A, (x, 0, 0.431), (0.057, 0.8, 0.046))
    p.box(S, (0, 0, 0.342), (1.95, 0.782, 0.088), collision=True)
    bedding.spring_mat(p, 0.446, 2)
    bedding.pillow(p, -0.735, 0.582)
    bedding.blanket(p, 0.527, True)
    if p.lod < 2:
        for x in (-0.933, 0.933):
            for y in (-0.362, 0.362):
                block(p, "Gummi", (x, y, 0.027), (0.072, 0.072, 0.054), radius=0.008)
                nut(p, (x, y * 1.08, 0.343), (0, 1 if y > 0 else -1, 0), 0.017)
        for y in (-0.368, 0.368):
            pipe(p, A, [(-0.93, y, 0.269), (0.93, y, 0.269)], 0.013, 8)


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


def lining(p):
    # A rib over the ceramic wall, with a sealed waist-high service channel.
    for h, width, material in ((0.29, 0.145, D), (0.392, 0.032, B), (1.19, 0.107, M), (1.26, 0.022, B)):
        p.box(material, (0, 0.037, h), (2.987, 0.052, width))
    for sign in (-1, 1):
        path = [(sign * (1.39 - 0.463 * t**4), 0.064 + 0.074 * t**3, 0.054 + 3.625 * t) for t in steps(p.N)]
        pipe(p, C, path, 0.073, 8)
        if p.lod < 2:
            pipe(p, B, [(x - sign * 0.064, y + 0.041, z) for x, y, z in path], 0.016, 6)
            for h in (0.293, 1.22, 2.875):
                block(p, B, (sign * (1.39 - 0.463 * (h / 3.68) ** 4), 0.072, h), (0.198, 0.146, 0.119))
        if not p.lod:
            for i in range(3):
                p.box("Restlicht", (sign * (0.88 + 0.102 * i), 0.071, 1.193), (0.061, 0.018, 0.036))
    block(p, D, (0, 0.054, 0.78), (0.987, 0.076, 0.624), radius=0.034)
    block(p, M, (0, 0.098, 0.78), (0.845, 0.034, 0.446), radius=0.014)
    for i in range(7 if not p.lod else 4):
        p.box(B, (0, 0.121, 0.618 + i * (0.054 if not p.lod else 0.108)), (0.807, 0.026, 0.023))
    if not p.lod:
        for x in (-0.446, 0.446):
            for h in (0.521, 1.041):
                nut(p, (x, 0.091, h), (0, 1, 0), 0.021)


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
        if p.lod < 2:
            # Mineral water channels, their collars and a covered guide light along the descent.
            for z in (0.52, 3.667):
                p.arc(B, r + s * 0.071 - 0.038, r + s * 0.071 + 0.038, z, z + 0.09, 0, 10, dz=dz)
                for angle in (1.14, 8.7):
                    p.box(
                        M,
                        polar(r + s * 0.076, angle, z + 0.045 + angle * dz / 10),
                        (0.132, 0.126, 0.182),
                        angle,
                    )
            p.box(M, polar(r + s * 0.098, 0.39, 1.582), (0.096, 0.183, 0.825), 0.39)
            p.box("Restlicht", polar(r + s * 0.153, 0.39, 1.58), (0.019, 0.052, 0.628), 0.39)
            for h in (1.243, 1.921):
                p.box(B, polar(r + s * 0.144, 0.39, h), (0.054, 0.152, 0.051), 0.39)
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
    "Bruchrand": lambda p: fracture(p, 41),
    "Bruchlippe": lambda p: fracture(p, 92),
    "Bruchsteg": lambda p: fracture(p, 55),
    "Schrammen": scrape,
    "Spind": locker,
    "Stiefel": boots,
    "Matratze": mattress,
    "Feuchte": damp,
    "Bett": bed,
    "Gesuche": requests,
    "Briefstapel": stack,
    "Schacht": segment,
    "Schleusenrippe": lining,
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
                ("Bruchrand", "Bruchlippe", "Bruchsteg")[(i + side) % 3],
                (-51 + i * 2, 2.53 * side, 0),
                90 - 90 * side,
                (1, 1 + 0.17 * sin(i), 1 + 0.22 * cos(i)),
                hidden=True,
                switch="bruch",
            )
    for i in range(8):
        x = -51.71 + i * 1.39
        y = (-1) ** i * 2.28
        w.put(
            "Hoch_Bruch",
            (x, y, (x + 40) / 2 + 0.008),
            17 * i,
            (0.241, 0.183, 0.47),
            pitch=24,
            hidden=True,
            switch="bruch",
        )
    for x in (-52.5, -39.5):
        for y in (-6.5, 6.5):
            angle = 45 if x < -46 else 135
            if y > 0:
                angle = -angle
            for offset in (-11, 8):
                w.put(
                    "Schrammen",
                    Vector((x, y, 0.007)) + Vector(polar(1.214, angle + offset, 0)),
                    angle + offset,
                    (0.73, 0.86, 1),
                )
            w.put(
                "Hoch_Bruch", Vector((x, y, 0.024)) + Vector(polar(1.26, angle, 0)), angle, (0.35, 0.49, 0.5)
            )
    for a in (147, 159, 201, 217, 243, 292, 328):
        pos = Vector((-46, 0, 0.026)) + Vector(polar(14.86, a, 0))
        w.put("Brut_Wandwulst", pos, a, (0.61, 0.71, 1.54))
        w.put("Brut_Brutbelag", pos, a, (1.02, 1.18, 1))
        w.put("Feuchte", Vector((-46, 0, 0.017)) + Vector(polar(12.98, a, 0)), a, (1.45, 1.57, 1))
        w.put("Brut_Harzfaeden", Vector((-46, 0, 4.11)) + Vector(polar(15.49, a, 0)), a, (1, 0.76, 1.64))
    for s in (-1, 1):
        w.put("Brut_Wurzelbogen", (-56.29, 11.8 * s, 0), 129 * s, (0.94, 1.56, 1.43))
        w.put("Feuchte", (-51.27, s * 3.86, 0.014), -17 * s, (1.59, 1.14, 1))
        w.put("Feuchte", (-34.78, s * 3.39, 0.014), 39 * s, (1.16, 1.27, 1))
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
    w.view("anlauf", (-43.18, 2.48, 1.65), (-39.5, 6.5, 1.04), 23)
    w.view("kante", (-42.12, -0.67, 0.59), (-46, 2.4, -0.23), 27, bodenplatte_porter=True, bruch=False)
    w.view("rammspur", (-41.23, 2.71, 1.65), (-39.5, 6.5, 2.04), 33)
    w.view("porter", (-31.9, 0, 1.65), (-50, 0.25, 3.09), 15.5)
    w.view("bruch", (-37.92, -1.7, 1.65), (-47.9, 0.26, -1.74), 19, bodenplatte_porter=True, bruch=False)


def quarters(w):
    landing.cladding(w, QUARTERS, "rueckweg")
    w.zone = QUARTERS
    for i in range(9):
        x, y, a = (-76.48, -5.24 + 1.46 * i, 0) if i < 4 else (-68.11, 4.29 + 1.58 * (i - 4), 180)
        w.put("Bett", (x, y, 0), a, useUCX=True)
        w.put("Quartier_Koffer", (x - 0.359, y + 0.585, 0), a + i * 3, (0.51, 0.39, 0.61))
        sign = 1 if i < 4 else -1
        w.put("Stiefel", (x + 1.24 * sign, y - 0.269, 0), a + 17 * i)
        if i % 2 == 0:
            w.put("Quartier_Bettrolle", (x + 0.425 * sign, y - 0.044, 0.536), a, (0.47, 0.65, 0.56))
        else:
            w.put("Briefstapel", (x + 0.23 * sign, y, 0.552), a + 21, (0.59, 0.48, 0.21))
    for x, y, a in (
        (-78.42, -4.47, 0),
        (-78.42, -2.36, 0),
        (-65.52, 4.92, 180),
        (-65.52, 7.23, 180),
        (-65.52, 10.18, 180),
        (-74.59, 6.11, 0),
    ):
        w.put("Spind", (x, y, 0), a, useUCX=True)
    for x, y, a in (
        (-76.46, -6.18, 90),
        (-76.46, -3.067, 90),
        (-68.01, 3.39, 90),
        (-68.01, 6.65, 90),
        (-68.01, 11.86, 90),
        (-74.39, 7.86, 0),
    ):
        w.put("Quartier_Vorhang", (x, y, 0.03), a, (1, 0.82, 1))
        for side in (-1, 1):
            w.put(
                "Landing_Kante",
                Vector((x, y, 5)) + Vector(polar(0, a, 0, side * 1.98)),
                0,
                (0.033, 0.033, 2.44),
            )
    for i in range(3):
        w.put("Matratze", (-75.82, 3.17 + i * 1.17, 0), -5 + i * 4)
        w.put("Quartier_Buendel", (-77.23, 3.32 + i * 1.17, 0), i * 31, (0.55, 0.57, 0.53))
    for x, y in ((-72, -5.84), (-72, -3.68)):
        w.put("Cult_Bank", (x, y, 0), 90, (1, 0.78, 1))
    w.put("Quartier_Esstisch", (-75.24, 8.39, 0), 0, useUCX=True)
    w.put("Quartier_Kerzen", (-75.21, 8.39, 0.935), 0, (0.56, 0.54, 0.73))
    w.area((-75.24, 8.39, 1.41), (-75.24, 8.39, 0), 52, 0.6, WARM)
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
    w.view("spinde", (-70.19, 7.56, 1.65), (-66.5, 8.71, 0.97), 19, letzte_tuer=True)
    w.view("gedeck", (-70.56, -5.86, 1.65), (-72, -4.48, 0.93), 31, letzte_tuer=True)
    w.view("bett", (-73.73, -4.08, 1.65), (-76.84, -4.73, 0.88), 21)
    w.view("gesuche", (-77.42, 3.03, 1.65), (-78.94, 3.96, 1.71), 27, letzte_tuer=True)
    w.view("quartier", (-70.24, -6.86, 1.65), (-72.67, 5.54, 1.48), 14, letzte_tuer=True)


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
    import fittings

    fittings.sluice(w.data)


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
