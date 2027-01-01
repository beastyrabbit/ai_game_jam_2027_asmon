"""Outer defences, independent H1 sign and bolt, four stopped clocks on a common shaft."""

import itertools
import random
from math import ceil, degrees, radians

import cult
import landing
import weather
from forms import polar, steps
from journey import GRAY, boxes
from mathutils import Matrix, Vector
from metal import A, O, R, S, block, nut, pipe

G = "Altmetall"
L = "Licht"
C = "Keramik"


def sign(p):
    # In the local XZ plane, face north. Twelve long rays and twenty-four enamel inserts.
    def spoke(a, r, z=0):
        x, h, _ = polar(r, a, 0)
        return x, z, h

    def disc(mat, inner, outer, depth, h):
        pts = [(inner, depth), (outer, depth), (outer, depth + h), (inner, depth + h)]
        p.solid([[spoke(360 * t, r, d) for r, d in pts] for t in steps(4 * p.N)], mat)

    disc(S, 0.01, 1.08, -0.103, 0.194)
    disc(G, 0.97, 1.11, 0.087, 0.046)
    if not p.lod:
        for r in (0.985, 1.079):
            disc(A, r, r + 0.012, 0.129, 0.011)
        for a in range(5, 360, 10):
            x, y, z = spoke(a, 1.034, 0.137)
            pipe(p, S, [(x, y, z), (x, y + 0.01, z)], 0.016, 6)
    rng = random.Random(711)
    for i in range(36):
        a = i * 10
        end = 1.25 if i % 3 == 0 else 0.981
        if not p.lod:
            for r in (0.815, 1.168) if i % 3 == 0 else (0.871,):
                x, y, z = spoke(a, r, 0.215)
                # Oxide under the washer with a runoff trace below the screw.
                pipe(p, R, [(x, 0.215, z), (x, 0.219, z)], rng.uniform(0.026, 0.037), 9)
                if i % 4:
                    pipe(
                        p,
                        R,
                        [
                            (x + dx, 0.218, z - h)
                            for dx, h in ((0, 0.009), (0.004, 0.033), (0.002, rng.uniform(0.042, 0.083)))
                        ],
                        [0.012, 0.006, 0.001],
                        5,
                    )
                pipe(p, G, [(x, y, z), (x, y + 0.008, z)], 0.023, 8)
                pipe(p, S, [(x, y + 0.008, z), (x, y + 0.011, z)], 0.011, 6)
        for mat, y, t, width in [(G, 0.138, 0.059, 0.069), ("Altweiss", 0.199, 0.018, 0.041)]:
            rows = []
            profile = [(0.683, width * 0.69), (end, width)]
            if not p.lod and mat == "Altweiss":
                chip = rng.uniform(0.72, 0.93)
                profile = [
                    profile[0],
                    (chip - 0.013, width * 0.86),
                    (chip, width * rng.uniform(0.24, 0.68)),
                    (chip + 0.008, width * 0.68),
                    (chip + 0.023, width * 0.89),
                    (end - rng.uniform(0.001, 0.019), width * 0.93),
                ]
            for r, w in profile:
                ring = []
                for u, v in ((-w, 0), (w, 0), (w, t), (-w, t)):
                    x, z, _ = polar(r, a, 0, u)
                    ring.append((x, y + v, z))
                rows.append(ring)
            p.solid(rows, mat)
    for mat, r, y in ((G, 0.748, 0.17), (O, 0.683, 0.211)):
        pipe(p, mat, [(0, y - 0.084, 0), (0, y, 0)], r, (96, 48, 20)[p.lod])
    if not p.lod:
        for r in (0.644, 0.665):
            disc(G, r, r + 0.009, 0.211, 0.008)
        for a in range(0, 360, 30):
            x, y, z = spoke(a, 0.624, 0.21)
            pipe(p, A, [(x, y, z), (x, y + 0.01, z)], 0.011, 8)
    for s in (-1, 1):
        for j in (0, 1):
            path = (
                [(0.035, -0.594), (0.33, -0.377), (0.419, -0.293), (0.419, 0.016)]
                if j == 0
                else [(0.073, -0.466), (0.073, -0.286), (0.228, -0.191), (0.267, -0.092)]
            )
            pipe(p, G, [(s * x, 0.246, z) for x, z in path], 0.054, 7)
    # The flame fits inside the two cupped hands.
    for layer, mat in enumerate((G, R)):
        p.solid(
            [
                [
                    (x, y, z)
                    for x, z in [
                        (x0 * (1 - layer * 0.23), z0 * (1 - layer * 0.19))
                        for x0, z0 in (
                            (0, -0.25),
                            (0.16, -0.08),
                            (0.191, 0.153),
                            (0.091, 0.309),
                            (0.066, 0.551),
                            (-0.118, 0.32),
                            (-0.192, 0.04),
                            (-0.156, -0.091),
                        )
                    ]
                ]
                for y in (0.212 + 0.042 * layer, 0.254 + 0.042 * layer)
            ],
            mat,
        )
    for a in range(0, 360, 90):
        x, y, z = spoke(a, 0.856, 0.229)
        block(p, R, (x, y, z), (0.211, 0.087, 0.211), radius=0.026)
        if a != 270:
            nut(p, (x, 0.274, z), (0, 1, 0), 0.059)
        else:
            pipe(p, O, [(x, 0.266, z), (x, 0.275, z)], 0.067, 10)
    cult.hull(p, (-1, -0.101, -1), (1, 0.23, 1))


def bolt(p):
    pipe(p, A, [(0, y, 0) for y in (-0.127, 0, 0.014, 0.078)], [0.047, 0.047, 0.085, 0.081], 6)
    if p.lod < 2:
        for i in range(6):
            y = -0.119 + i * 0.016
            pipe(p, G, [(0, y, 0), (0, y + 0.008, 0)], 0.052, 10)
    p.box(O, (0, 0.079, 0), (0.1, 0.003, 0.017))
    cult.hull(p, (-0.05, -0.127, -0.05), (0.05, 0.078, 0.05))


def inscription(p):
    block(p, "Glas", (0, 0, 0), (4, 0.094, 0.72), radius=0.047, collision=True)
    # Left-to-right for a player looking south. Narrow incised ORISUNE.
    lines = [
        "100104154554514010",
        "00054554534202 2250",
        "0050 2025 0555",
        "551504031252514000",
        "050110405155",
        "00055055",
        "55050050 0343",
    ]
    for i, glyph in enumerate(lines):
        for path in glyph.split():
            points = [
                (1.626 - i * 0.542 - 0.058 * int(u), 0.061, 0.086 * (int(v) - 2.5))
                for u, v in zip(path[::2], path[1::2], strict=True)
            ]
            for a, b in itertools.pairwise(points):
                p.beam("Altweiss", a, b, 0.027)
    for z in (-0.306, 0.306):
        p.box(G, (0, 0.05, z), (3.91, 0.042, 0.022))


def frame(p):
    for a in range(0, 360, 90):
        p.box(S, polar(4.62, a, 2), (0.54, 9.37, 3.98), a, collision=True)
        for t in (-4.65, 4.65):
            p.box(G, polar(4.68, a, 2, t), (0.61, 0.55, 4), a)
            p.beam(R, polar(4.914, a, 0.27, t * 0.92), polar(4.914, a, 3.69, 0), 0.119)
        for z in (0.14, 3.86):
            p.box(A, polar(4.72, a, z), (0.53, 10, 0.21), a)
        if p.lod < 2:
            for i in range(9):
                p.box(R if i % 4 == 0 else A, polar(4.893, a, 2, i - 4), (0.032, 0.067, 3.63), a)
            p.box(O, polar(4.94, a, 2), (0.031, 1.9, 2.38), a)
            for i in range(8):
                p.box(S, polar(4.992, a, 1 + i * 0.271), (0.071, 1.81, 0.12), a)


def ladder(p):
    for s in (-1, 1):
        p.box(S, (0, s * 0.644, 2), (0.127, 0.12, 4), collision=True)
        for z in (0.25, 3.75):
            p.box(R, (0.084, s * 0.644, z), (0.225, 0.174, 0.209))
            nut(p, (-0.079, s * 0.642, z), (-1, 0, 0), 0.045)
    for j in range(12):
        z = 0.152 + j / 3
        pipe(p, A, [(0, -0.65, z), (0, 0.65, z)], 0.038, 8)
        if j == 11:
            p.box("Ocker", (-0.036, 0, z), (0.021, 0.53, 0.067))


def bell(p):
    p.lathe(
        G,
        [
            (1.41, 0.03),
            (1.5, 0.11),
            (1.5, 0.19),
            (1.23, 0.38),
            (0.98, 0.79),
            (0.79, 1.83),
            (0.78, 2.01),
            (0.65, 2.18),
            (0.4, 2.34),
            (0.03, 2.41),
            (0.03, 2.09),
            (0.49, 1.96),
            (0.66, 1.72),
            (0.82, 0.74),
            (1.13, 0.19),
        ],
        0,
        360,
        4 * p.N,
    )
    for r, z in ((1.24, 0.311), (0.82, 1.755), (0.8, 2)):
        p.arc(A, r - 0.089, r + 0.033, z, z + 0.064, 0, 360, 4 * p.N)
    pipe(p, S, [(0, 0, z) for z in (2.31, 2.54, 2.85)], [0.181, 0.119, 0.23], 12)
    p.box(S, (0, 0, 2.915), (2.87, 0.36, 0.17), collision=True)
    for a in range(0, 360, 30):
        p.box(R, polar(0.91, a, 1.36), (0.086, 0.193, 0.421), a, 10)


def clapper(p):
    pipe(
        p,
        A,
        [(0, 0, z) for z in (0, -1.69, -1.81, -2.08, -2.2, -2.41)],
        [0.071, 0.074, 0.223, 0.238, 0.116, 0.088],
        p.N + 4,
    )
    cult.hull(p, (-0.09, -0.09, -2.36), (0.09, 0.09, 0))


def wall(p):
    p.box(S, (0, 0, 0), (0.92, 4, 4), collision=True)
    for s in (-1, 1):
        for t in (-1, 1):
            p.box(R, (s * 0.467, t * 0.986, 0.029), (0.043, 1.933, 3.73))
            p.box(A, (s * 0.492, t * 1.954, 0), (0.027, 0.085, 3.96))
            if not p.lod:
                for z in (-0.96, -0.84, 0.94, 1.06):
                    p.box(S, (s * 0.494, t * 0.986, z), (0.021, 1.573, 0.049))
                for z in (-1.71, 1.71):
                    nut(p, (s * 0.485, 1.76 * t, z), (s, 0, 0), 0.039)
        p.box(G, (s * 0.492, 0, -1.22), (0.025, 3.94, 0.054))
        p.box(O, (s * 0.492, 0, 1.84), (0.033, 3.94, 0.091))


def wing(p):
    block(p, S, (0, 0, 2.5), (6, 0.38, 5), radius=0.061, collision=True)
    for i in range(4):
        x = -2.24 + i * 1.49
        for s in (-1, 1):
            p.box(R if i != 2 else A, (x, s * 0.208, 2.51), (1.41, 0.04, 4.51))
            for z in (0.531, 4.479):
                nut(p, (x, 0.237 * s, z), (0, s, 0), 0.066)
            p.beam(S, (x - 0.69, s * 0.24, 0.34), (x + 0.69, s * 0.24, 4.67), 0.116)
    for z in (0.17, 1.7, 4.83):
        p.box(G, (0, 0, z), (6, 0.51, 0.156))


def rail(p):
    p.box(S, (0, 0, 0), (1, 1, 1), collision=True)


KIT = {
    **weather.BASTION,
    "Zeichen": sign,
    "Bolzen": bolt,
    "Schrift": inscription,
    "Turm": frame,
    "Leiter": ladder,
    "Glocke": bell,
    "Kloeppel": clapper,
    "Mauer": wall,
    "Fluegel": wing,
    "Tragwerk": rail,
}


def clock(w):
    w.zone = "aussen_uhrturm"
    for i in range(17):
        w.put("Turm", (42, 12, 4 * i), 90 * (i % 4))
    for i in range(14):
        w.put("Leiter", (32.35, 12, 4 * i))
    for _, kind, c, d, a, _ in boxes("aussen_uhrturm"):
        if kind in ("floor", "rail"):
            if kind == "floor":
                w.put("Tragwerk", c, a, d)
                w.put("Landing_Kante", c + Vector((0, 0, d.z / 2 + 0.006)), a, (d.x, d.y, 0.012))
            else:
                for dz in (-0.41, 0.4) if d.z > 0.9 else (0,):
                    w.put("Tragwerk", c + Vector((0, 0, dz)), a, (d.x, d.y, min(0.145, d.z)))
                if d.z > 0.9:
                    for side in (-0.46, 0, 0.46):
                        w.put("Tragwerk", c + Vector(polar(0, a, 0, d.y * side)), a, (d.x, 0.118, d.z))
    for z in range(4, 56, 4):
        for s in (-1, 1):
            w.put("Tragwerk", (34.7, 12 + s * 0.644, z), 0, (4.61, 0.12, 0.15))
            w.put("Tragwerk", (34.7, 12 + s * 0.644, z - 0.934), 0, (4.85, 0.106, 0.133), pitch=-22)
    # Front normal +Z of dial becomes the radial outward direction. Set all faces to 04:10.
    faces = []
    for a in range(0, 360, 90):
        face = []
        for key, distance, angle in (("Zifferblatt", 0, 0), ("Minute", 0.28, 30), ("Stunde", 0.38, -35)):
            mat = (
                Matrix.Rotation(radians(a + 90), 3, "Z")
                @ Matrix.Rotation(radians(90), 3, "X")
                @ Matrix.Rotation(radians(angle), 3, "Z")
            )
            x, y, z = map(degrees, mat.to_euler())
            pos = Vector((42, 12, 0)) + Vector(polar(5.14 + distance, a, 63))
            face.append(len(w.rows))
            w.put("Cult_" + key, pos, z, pitch=-y, roll=x)
        faces.append(face)
    w.data["clock"] = {
        "stopped": "04:10",
        "faces": faces,
        "localAxis": "Z",
        "rateDegreesPerSecond": [0, 0.1, 1 / 120],
        "repairCm": [3600, -1200, 5600],
        "bellSignals": [1, 2, 3],
        "ladder": GRAY["outside"]["ladder"],
    }
    w.put("Glocke", (42, 19.1, 58.52))
    w.put("Kloeppel", (42, 19.1, 60.57), switch="glocke")
    w.data["clock"]["clapper"] = {"switch": "glocke", "amplitudeDegrees": 24, "cycleSeconds": 1.68}
    for x in (40.36, 43.64):
        w.put("Tragwerk", (x, 19.1, 58.81), 0, (0.224, 0.3, 5.62))
    w.put("Tragwerk", (42, 19.1, 61.63), 0, (3.7, 0.45, 0.31))
    for a in (0, 90, 180, 270):
        for t in (-3.81, 3.81):
            w.put(
                "Lager_Feldlicht",
                Vector((42, 12, 56)) + Vector(polar(5.61, a, 0, t)),
                switch="uhrlicht",
                hidden=True,
            )


def perimeter(w):
    w.zone = "aussen_mauer"
    for _, _, c, d, _, _ in boxes(w.zone):
        if c.y > 88 and c.z > 5:
            continue
        x, y = d.x, d.y
        a = 0
        if x > y:
            x, y = y, x
            a = 90
        if d.z > 5:
            w.put("Tragwerk", (c.x, c.y, 0.07), a, (1.27, y, 0.24))
        n = round(y / 4)
        for i in range(n):
            pos = c + Vector(polar(0, a, 0, y * ((i + 0.5) / n - 0.5)))
            for dz in (-2, 2) if d.z > 5 else (0,):
                style = ("Mauer", "Flicken", "Mauer", "Wellblech", "Mauer", "Mauer", "Wellblech")[
                    (i * 3 + int(dz) + int(c.y)) % 7
                ]
                if c.x > 65 and dz < 0 and 27 < pos.y < 31:
                    style = "Delle"
                w.put(
                    style,
                    pos + Vector((0, 0, dz)),
                    a + 180 if style == "Delle" else a,
                    (x, y / n / 4, min(1, d.z / 4)),
                )
    for s in (-1, 1):
        for i in range(6):
            x = -38 + s * (8.1 + i * 4)
            for z in (0, 4):
                w.put("Cult_Geruest", (x, 89.27, z), 90)
            w.put("Tragwerk", (x, 89.36, 4.07), 0, (4, 1.05, 0.14))
            w.put("Tragwerk", (x, 89.36, 8.07), 0, (4, 1.05, 0.14))
        for i in range(15):
            x = -38 + s * (7.33 + 2.55 * i)
            w.put("Cult_Panzerplatte", (x, 88.78, 8.14), 90)
            for off in (-0.77, 0.77):
                w.put("Cult_Gelenkfuss", (x + off, 88.78, 8.14), 90)
        for i in range(3):
            x = -38 + s * (6.36 + i * 0.38)
            w.put("Tragwerk", (x, 89.14, 4.53), 0, (0.35, 0.76, 9.06))
        for z in (2.14, 5.66, 8.57):
            w.put("Landing_Bodenlicht", (-38 + s * 6.79, 89.57, z), scale=(2, 2, 2), roll=-90)
        w.zone = "tor_nord"
        w.put("Fluegel", (-38 + s * 3, 88.3, 0), hidden=True, openCm=[-3800 + s * 911, -8760, 0])
        w.zone = "aussen_mauer"
    for z, _, c, d, a, _ in boxes("tor_sued", "tor_ost", "sperre_vorplatz"):
        w.zone = z
        x, y = d.x, d.y
        if y > x:
            x, y = y, x
            a += 90
        n = ceil(x / 6)
        for i in range(n):
            w.put(
                "Fluegel", c + Vector(polar(x * ((i + 0.5) / n - 0.5), a, -2.5)), a, (x / n / 6, y / 0.5, 1)
            )
    w.zone = "aussen_hof"
    for _, kind, c, d, a, _ in boxes(w.zone):
        if kind in ("wall", "ceiling", "rail", "floor", "cover"):
            w.put(
                "Tragwerk" if kind != "floor" else "Landing_Ufer",
                c if kind != "floor" else c + Vector((0, 0, d.z / 2)),
                a,
                d,
            )
    for x, y, a in ((-46, 87, 180), (-7, -65, 90)):
        w.put("Cult_Horn", (x, y, 2), a)
    w.data["outside"] = GRAY["outside"]


def ritual(w):
    w.zone = "raum1_eingangshalle"
    w.put("Landing_Schale", (-43.13, 63.74, 2.38), 90, (1.39, 4.07, 4.76))
    w.put("Schrift", (-43.13, 64.49, 2.12))
    w.put("Zeichen", (-43.13, 64.66, 2.12), switch="zeichen", hidden=True)
    w.put("Bolzen", (-43.13, 64.94, 1.264), switch="bolzen", hidden=True)
    w.data["ritual"] = {
        "order": ["zeichen", "bolzen"],
        "standCm": [-4313, -6567, 0],
        "yaw": 90,
        "gripCm": [-4313, -6502, 126.4],
        "caption": "ORISUNE",
    }
    w.area((-45, 67.1, 4.1), (-43, 64.54, 2), 326, 1.27)
    for x in (-43.7, -32.3):
        w.put("Tragwerk", (x, 63.83, 5.69), 0, (0.55, 1.99, 0.22))
        w.put("Hoch_Leuchte", (x, 64.51, 5.8), 90)
    w.area((-38, 71, 7), (-38, 62, 7), 1426, 6, (0.71, 0.89, 1))


def verge(w):
    from random import Random

    rng = Random(830)
    w.zone = "aussen_hof"
    # Clear north and east approaches, west ladder, repair marker and tower sight lines.
    trees = [(-81, y) for y in range(-57, 79, 12)] + [(x, 81) for x in (-65, 3, 16, 30, 44, 59)]
    trees += [(59, y) for y in (16, 54, 64, 74, -20, -34, -48)]
    trees += [(x, -58) for x in (-62, -48, -36, -23, 18, 33, 48)]
    for i, (x, y) in enumerate(trees):
        mesh = ("Schirmbaum_1200", "Schleierbaum_Gabel", "Windtreppe_700", "Hohlstamm_1600", "Netzbogen_600")[
            i % 5
        ]
        key = "SM_" + mesh
        w.put(key, (x, y, -0.061), rng.random() * 360, minLOD=1)
        w.data.setdefault("lodDistanceCm", {})[key] = [600, 1600, 3700]
        for j in range(3):
            off = Vector(polar(3.41, 125 * j + i * 11, 0))
            pos = Vector((x, y, -0.018)) + off
            w.put("SM_P_Moos", pos, i * 99, (2.3, 1.3, 1))
            if j < 2:
                w.put("SM_Rosette", pos, i * 191, minLOD=1)
            if j == 2 or i % 2 == 0 and j == 1:
                w.put("SM_Segelstaude_300", pos, i * 111, minLOD=1)
        if i % 2:
            w.put("SM_Blasenbusch", (x + 1.86, y - 1.54, 0), i * 151, minLOD=1)
    for i in range(18):
        w.put("Hoch_Bruch", (-86.52, -56 + i * 7.37, 0), 17 * i, (0.46, 0.46, 0.54))
    for s in (-1, 1):
        for i in range(8):
            x = -38 + s * (8.4 + 3.1 * i)
            w.put("SM_P_UferRanke", (x, 89.48, 8.15), 90, (2.49, 1.39, 1.41), pitch=-84)
            w.put("SM_P_Moos", (x, 89.86, 0.084), 0, (2.12, 1.12, 1.04))
            w.put("SM_Segelstaude_300", (x, 90.34, 0.14), i * 138, (0.58, 0.58, 0.58), minLOD=1)
        for i in range(5):
            x = -38 + s * (8 + 2.03 * i)
            w.put("SM_P_Moos", (x, 64.4, 0.023), 0, (2.11, 2.1, 1.04))
            w.put("SM_Kriechwurzel", (x, 64.4, 0.042), i * 117, (2.04, 2.04, 1.54), minLOD=1)
            w.put("SM_Segelstaude_300", (x, 65, 0.14), i * 138, (0.56, 0.56, 0.63), minLOD=1)
    w.zone = "aussen_uhrturm"
    w.put("Tragwerk", (42, 12, 67.84), 0, (10, 10, 0.32))
    for a in range(0, 360, 90):
        for t in (-3.81, 3.81):
            for h in range(5, 54, 13):
                w.put("Tragwerk", Vector((42, 12, h)) + Vector(polar(5.17, a, 1.5, t)), a, (0.45, 0.49, 13))
            w.put(
                "Tragwerk",
                Vector((42, 12, 53.6)) + Vector(polar(6.7, a, 0, t)),
                a,
                (5.22, 0.44, 0.53),
                pitch=46,
            )
        for h in (8, 28, 44, 55):
            w.put("Landing_Blech", Vector((42, 12, h)) + Vector(polar(5.13, a, 0)), a, (0.81, 10.66, 0.58))
        for s in (-1, 1):
            w.put(
                "Tragwerk",
                Vector((42, 12, 67.35)) + Vector(polar(5.67, a, 0, 2.94 * s)),
                a,
                (2.1, 4.87, 0.25),
            )
    w.area((42, 21.5, 58.4), (42, 19.1, 60), 186, 1.39, (1, 0.57, 0.29))
    w.area((-49, 94, 5), (-46, 88, 3), 918, 3.2)
    w.area((-27, 94, 5), (-30, 88, 3), 818, 3.2)


def build(w):
    perimeter(w)
    clock(w)
    ritual(w)
    verge(w)
    weather.portal(w)
    weather.field(w)
    w.view("fugen", (39, -4.1, 1.65), (41, -7.2, 0.36), 24)
    w.view("osthof", (30.08, -17, 1.65), (44.3, 12, 5.15), 19)
    w.view("schlamm", (51, 29, 1.65), (53, 25, 0.14), 22)
    w.view("westhof", (-74, 54, 1.65), (-66, 22, 1.71), 22)
    w.view("delle", (59, 27, 1.65), (66, 29, 2.1), 23)
    w.view("geruest", (54, 30, 1.65), (65, 39, 3.71), 21)
    w.view("wetter", (-35, 71, 1.65), (-31.71, 64, 5.3), 19)
    w.view("spitzen", (-38, 86, 1.65), (-38, 63, 15.11), 14, zeichen=False, bolzen=False)
    w.view("suedhof", (1, -28, 1.65), (-4, -56, 1.51), 22)
    w.view("marsch", (30, 51, 1.65), (43, 12, 15), 17)
    w.view("bolzen", (-42.53, 68.12, 1.65), (-43.13, 64.62, 2.11), 24, zeichen=False, bolzen=False)
    w.view("schrift", (-42.53, 68.12, 1.65), (-43.13, 64.62, 2.11), 24)
    w.view("nordtor", (-38, 120, 4.16), (-38, 66, 13.8), 21)
    w.view("eingang", (-37.92, 86.5, 1.65), (-38, 63, 14.18), 14.9, zeichen=False, bolzen=False)
    w.view("turm", (14.3, 58, 1.65), (42, 12, 25), 15)
    w.view("uhr", (32.68, 13.07, 57.65), (37, 12, 62.66), 15)
    w.view("glocke", (45.71, 20.24, 57.65), (42, 19.1, 59.81), 21)
    w.view("ankunft", (-38, 218.59, 9.77), (-38, 87, 12.4), 20)
    landing.sky(w)


def check(w):
    weather.routes(w)
    walk = w.walker(
        [
            "aussen_mauer",
            "aussen_hof",
            "aussen_uhrturm",
            "vorplatz",
            "aussen_zufahrt",
            "raum1_eingangshalle",
            "sperre_vorplatz",
        ]
    )
    assert walk.path((-38, 103, 1.18), (-43.13, 65.67, 0))
    assert walk.path((-38, 75, 0), (-38, 60, 0))
    assert walk.path((33.5, 12, 56), (49, 12, 56))
    assert walk.path((32, 35, 0), (31.6, 12, 0))
    for x in (-43.97, -38, -32.03):
        assert walk.sees((x, 89.2, 0.35), (x, 66, 0.35))
    for face in w.data["clock"]["faces"]:
        normal = w.objects[face[0]].matrix_world.to_3x3() @ Vector((0, 0, 1))
        assert abs(normal.z) < 1e-4
        for index, h in zip(face[1:], (0.5, -0.573576), strict=True):
            direction = w.objects[index].matrix_world.to_3x3() @ Vector((1, 0, 0))
            assert abs(direction.z - h) < 0.0001 and abs(direction.dot(normal)) < 0.0001
    print("WALK bastion OK")
