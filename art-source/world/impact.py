"""Surface damage on contact, without displacing the gameplay floor."""

from math import pi, sin
from random import Random

import cult
from forms import polar, steps
from mathutils import Vector
from metal import A, O, S, T, U, pipe


def scorch(p):
    # A canted upper shell, with the sill, weapon fittings and hatch frame still level.
    for i, pt in enumerate(p.v):
        x, y, z = pt
        tilt = max(0, z - 2.95)
        p.v[i] = (x - 0.116 * tilt, y + 0.037 * tilt, z)
    rng = Random(72)
    for i in range(35):
        a = -66 + i * 9
        height = rng.uniform(0.36, 1.04)
        p.lathe(
            O,
            [(4.26, 0.04), (4.59, 0.015), (4.56, 0.36), (4.445, height), (4.33, height + 0.12)],
            a,
            a + 8.9,
            3,
        )
        if p.lod < 2:
            for j in range(4 if not p.lod else 1):
                angle = a + j * 2
                p.lathe(
                    U if j % 2 else O,
                    [(4.34, 0.31), (4.479, 0.34), (4.412, height * rng.uniform(1.05, 1.85)), (4.344, 0.47)],
                    angle,
                    angle + 1.57,
                    2,
                )
            p.arc("Altmetall", 4.53, 4.59, 0.195, 0.227, a, a + rng.uniform(1, 6), 2)
        if i % 4 == 0:
            p.beam(S, polar(4.55, a, 0.71), polar(4.92, a, 0.06), 0.17)
    for a in (-60, -49, 203, 229):
        for i in range(2):
            pts = [
                polar(r, a, z, t)
                for r, z, t in (
                    (4.34, 2.4, 0.15 * i),
                    (4.63, 1.4, 0.16 * i),
                    (4.78, 0.42, 0.21 * i),
                    (5.09, 0.064, 0.31 * i),
                    (5.74, 0.061, 0.55 * i - 0.26),
                    (6.37, 0.065, 0.66 * i - 0.29),
                    (6.66, 0.19, 0.68 * i - 0.49),
                )
            ]
            pipe(p, U, pts, 0.052, p.N + 3)
            for j in (-1, 1):
                pipe(
                    p,
                    "Altmetall",
                    [
                        pts[-1],
                        polar(6.78, a, 0.22 + j * 0.027, 0.68 * i - 0.56),
                        polar(6.91, a, 0.16 + j * 0.05, 0.68 * i - 0.63 + j * 0.059),
                    ],
                    0.019,
                    5,
                )


def buckle(p, missing=False):
    p.box(O, (0, 0, -0.196), (4, 4, 0.236), collision=True)
    for i in range(10):
        p.box(S, (-1.81 + i * 0.4, 0, -0.057), (0.06, 3.98, 0.088))
    for j in range(2):
        for i in range(2):
            if missing and i == j == 1:
                continue
            rows = []
            for t in steps(p.N + 1):
                x = -1.98 + 2 * i + 1.95 * t
                dent = (sin(t * pi) * (0.11 * sin(t * 4.7 + 3 * j + i) + 0.034) - 0.012) if not missing else 0
                rows.append(
                    [
                        (x, -1.98 + 2 * j + dy, dent + z)
                        for dy, z in ((0, -0.04), (1.94, -0.04), (1.94, 0), (0, 0))
                    ]
                )
            p.solid(rows, S if missing else (O if i == j else U))
    if not missing:
        for i in range(3):
            p.beam(A, (-1.9, -1.81 + i * 0.51, 0.012), (-0.86, -1.76 + i * 0.48, 0.163), 0.046)
            p.beam(A, (-0.86, -1.76 + i * 0.48, 0.163), (-0.12, -1.83 + i * 0.5, 0.014), 0.049)


def litter(p):
    rng = Random(326)
    for i in range((34, 15, 4)[p.lod]):
        a = rng.uniform(0, 360)
        center = Vector((rng.uniform(-1, 1), rng.uniform(-0.51, 0.51), 0.019))
        length = rng.uniform(0.135, 0.353)
        p.solid(
            [
                [
                    center + Vector(polar(length * t, a, h + z, b * w))
                    for b, z in ((-1, 0), (1, 0), (1, 0.008), (-1, 0.008))
                ]
                for t, h, w in ((0, 0, 0.014), (0.34, 0.014, 0.084), (0.77, 0.03, 0.044), (1, 0.076, 0.008))
            ],
            (T, "Rotstoff", "Flicken")[i % 3],
        )
    cult.hull(p, (-0.7, -0.29, 0), (0.7, 0.29, 0.03))


KIT = {"Delle": buckle, "Gitter": lambda p: buckle(p, True), "Laub": litter}


def aftermath(w):
    rng = Random(991)
    w.zone = "aussen_deck"
    w.data["effects"] = []
    for a in (-62, -41, 33, 96, 152, 214, 238):
        for name, r, h in (("steam", 4.56, 0.17), ("soot", 4.41, 0.7)):
            x, y, z = polar(r, a, h)
            w.data["effects"].append(
                {
                    "type": name,
                    "cm": [round((-38 + x) * 100, 2), round((-220 - y) * 100, 2), round((8 + z) * 100, 2)],
                    "yaw": -a,
                    "trigger": "impact",
                    "persistent": name == "soot",
                }
            )
    for s in (-1, 1):
        for j in range(7):
            x = -38 + s * (10 + 4 * j)
            for i in range(3):
                w.put(
                    "SM_P_UferRanke",
                    (x + rng.uniform(-1.85, 1.85), 190.64, 10.87),
                    90,
                    (rng.uniform(1.5, 2.9), 1.46, 1.3),
                    pitch=-83,
                )
            w.put("SM_P_Moos", (x, 190.44, 10.9), 0, (1.59, 1.17, 0.54))
        for i in range(42):
            x = -38 + s * rng.randint(2, 8) * 4
            y = rng.uniform(191.4, 228)
            w.put("SM_P_Kriecher", (x, y, 8.014), 90, (rng.uniform(0.53, 1.73), 0.52, 0.62))
            w.put("Laub", (x + s * 0.21, y, 8.007), rng.uniform(0, 360))
        for i in range(8):
            w.put("Laub", (-38 + s * rng.uniform(2.6, 6), rng.uniform(191, 211), 8.013), rng.uniform(-90, 90))
        w.put("Quartier_Schubkarre", (-38 + s * 16, 202, 8.52), s * 36, roll=90 * s)
        w.put("Quartier_Fass", (-38 + s * 13.7, 200, 8.44), s * 25, roll=s * 90)
    w.put("Lager_Feldlicht", (-45.8, 215.4, 8.214), -36, roll=90)
    w.area((-38, 219, 10.38), (-38, 223, 9.21), 712, 2.34, (1, 0.68, 0.39))
    w.view("einschlag", (-30.8, 212.1, 9.65), (-35.55, 216.37, 8.91), 28)
    w.view("wildwuchs", (-43.98, 208, 9.65), (-55.3, 190, 10.72), 21)
