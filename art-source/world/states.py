"""One courtyard, three mutually exclusive sets of furnishings."""

import json
import math
import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import brood
import common
import cult
import finish
import hoch
import kit
import machine
import quarters
from build_kit import export
from check_graybox import Walker
from forms import polar
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from metal import block, nut, pipe
from preview_kit import light, lighting, render


def lamp(p):
    for z in (0.044, 0.51):
        block(p, "Panzerstahl", (0, 0, z), (0.39, 0.39, 0.088), radius=0.028)
    block(p, "Glut", (0, 0, 0.28), (0.284, 0.284, 0.41), radius=0.038)
    for x in (-0.148, 0.148):
        for y in (-0.148, 0.148):
            pipe(p, "Blank", [(x, y, 0.071), (x, y, 0.51)], 0.019, 7)
            nut(p, (x, y, 0.55), (0, 0, 1), 0.027)
    pipe(p, "Gummi", [(0, -0.116, 0.54), (0, -0.086, 0.69), (0, 0.086, 0.69), (0, 0.116, 0.54)], 0.019, 7)
    p.box("Panzerstahl", (0, 0, 0.071), (0.3, 0.3, 0.06), collision=True)


COLORS = {
    **quarters.COLORS,
    "Glut": ((1, 0.52, 0.157), 0.41, 0.03, 8),
    "Markierung": ((0.71, 0.42, 0.09), 0.74, 0.01, 0.04),
    "Karte": ((0.04, 0.39, 0.46), 0.46, 0.01, 0.42),
}


def campmats():
    mats = kit.materials({**cult.PALETTE, **COLORS})
    finish.apply(mats)
    return mats


FURNITURE = cult.KIT


def station():
    yield "Plane", (0, 0, 3), (0, 0, 0)
    for i in range(3):
        yield "Kiste", (-1.37, -1.45 + i * 1.41, 0), (0, 0, -3 + i * 2)
    for i in range(2):
        yield "Kiste", (-1.37, -1.39 + i * 1.43, 0.86), (0, 0, i * 3)
    yield "Energieblock", (-1.37, 1.42, 0.86), (0, 0, -2)
    yield "Bank", (0.74, 0.87, 0), (0, 0, 0)
    yield "Kerzenbrett", (-1.37, 0.06, 1.72), (0, 0, 0)
    yield "Kiste", (0.39, -1.29, 0), (0, 0, -24)
    yield "Feldlicht", (-1.29, -1.34, 1.72), (0, 0, 14)


def near(out):
    scene = common.reset()
    mats = campmats()
    layout = list(station())
    kit.place(kit.create({k: {**FURNITURE, **EXTRA}[k] for k, _, _ in layout}, mats), layout)
    ground = kit.create({"Boden": hoch.KIT["Boden"]}, kit.materials())
    kit.place(ground, [("Boden", (4 * x, 4 * y, 0), (0, 0, 0)) for x in range(-4, 5) for y in range(-4, 5)])
    scene.world = bpy.data.worlds.new("Sky")
    scene.world.color = (0.18, 0.24, 0.31)
    light("AREA", (3, -3, 6), (0, 0, 1.25), (1, 0.81, 0.62), 837, 4)
    light("AREA", (-4, 2, 4), (0, 0, 1.25), (0.58, 0.78, 1), 1441, 4)
    light("AREA", (-0.97, -1.34, 2), (0, 0, 0.5), (1, 0.52, 0.157), 101, 0.39)
    light("AREA", (5, 1, 2), (0, 0, 1.05), (0.95, 0.83, 0.68), 248, 4)
    common.camera(scene, (6.32, -3.69, 1.54), (0, 0, 1.58), 26)
    render(scene, out, 1200, 16)


def stove(p):
    block(p, "Panzerstahl", (0, 0, 0.43), (1.04, 2.38, 0.86), radius=0.084, collision=True)
    for y in (-0.69, 0, 0.69):
        block(p, "Rostblech", (0.53, y, 0.41), (0.041, 0.61, 0.59))
        block(p, "Blank", (0.56, y, 0.58), (0.045, 0.29, 0.041))
        for j in range(5):
            block(p, "Oel", (0.554, y, 0.27 + j * 0.041), (0.018, 0.39, 0.021))
        for z, r, h in ((0.86, 0.34, 0.033), (0.89, 0.294, 0.31), (1.2, 0.33, 0.041), (1.241, 0.08, 0.046)):
            pipe(p, "Blank" if z > 0.89 else "Panzerstahl", [(0, y, z), (0, y, z + h)], r, p.N * 2)
        for side in (-1, 1):
            pipe(
                p,
                "Blank",
                [(side * k, y, z) for k, z in ((0.271, 1.08), (0.413, 1.08), (0.413, 1.14), (0.271, 1.14))],
                0.018,
                6,
            )
    pipe(p, "Panzerstahl", [(-0.36, 0.98, 0.79), (-0.36, 0.98, 2.27), (-0.81, 0.98, 2.49)], 0.096, 10)


def bed(p):
    for y in (-0.85, 0.85):
        for s in (-1, 1):
            p.beam("Blank", (-s * 0.4, y, 0), (s * 0.4, y, 0.69), 0.056)
    block(p, "Segeltuch", (0, 0, 0.7), (0.94, 2.23, 0.19), radius=0.082, collision=True)
    block(p, "Flicken", (0, 0.78, 0.85), (0.69, 0.46, 0.17), radius=0.072)
    block(p, "Rotstoff", (0, -0.59, 0.809), (1, 0.81, 0.053))
    for x in (-0.48, 0.48):
        block(p, "Rotstoff", (x, -0.59, 0.71), (0.043, 0.81, 0.23))
        pipe(p, "Blank", [(x, y, 0.61) for y in (-1.24, 1.24)], 0.029, 7)
    for i in range(4):
        pipe(p, "Blank", [(0.54, 0.87, 1.79 + i * 0.074), (0.54, 0.87, 1.82 + i * 0.074)], 0.103, 9)
    pipe(p, "Panzerstahl", [(0.54, 0.87, 0), (0.54, 0.87, 2.14)], 0.026, 7)
    pipe(
        p, "Gummi", [(0.54, 0.87, 1.8), (0.61, 0.86, 1.39), (0.49, 0.74, 0.91), (0.27, 0.29, 0.81)], 0.011, 6
    )


def map_sheet(p):
    block(p, "Karte", (0, 0, 0.017), (2.57, 2.27, 0.034), radius=0.01, collision=True)
    for i in range(-5, 6):
        for angle in (0, 90):
            block(p, "Flicken", polar(i * 0.2, angle, 0.036), (0.009, 2.15, 0.004), angle)
    for i in range(3):
        q = [(-1 + j * 0.2, 0.36 * math.sin(j * 0.68 + i) + 0.52 * (i - 1), 0.05) for j in range(11)]
        pipe(p, "Papier", q, 0.012, 5)
        for pos in q[::4]:
            pipe(p, "Rostblech", [pos, (*pos[:2], 0.151)], 0.046, 6)


def stripes(p):
    for r in (6.22, 10.48):
        p.arc("Markierung", r, r + 0.069, 0.004, 0.009, -7.3, 7.3)
        p.arc("Markierung", r + 0.13, r + 0.174, 0.004, 0.009, -6, 5)
    p.wedge(6.22, 6.42, 0, 0.01, -7, 7)


def rigging(p):
    from forms import steps
    from metal import fabric

    for i in range(3):
        q = steps(p.N * 2)
        pipe(
            p,
            "Gummi",
            [
                (0.12 + 0.05 * i, 4.27 * (t - 0.5), 1.08 - (0.96 + i * 0.28) * math.sin(t * math.pi) ** 0.72)
                for t in q
            ],
            0.043,
            7,
        )
    for i in range(2):

        def cloth(t, v, i=i):
            y = (t - 0.5) * 1.03 - 1.11 + i * 2.39
            return Vector(
                (
                    0.21 + 0.068 * math.sin(22 * t + v * i) + 0.053 * v,
                    y,
                    1.14 - v * (1.16 + 0.2 * math.cos(5 * t + i) + 0.046 * math.sin(24 * t)),
                )
            )

        fabric(p, "Rotstoff" if i else "Flicken", cloth, p.N * 2, p.N, Vector((1, 0, 0)))
        block(p, "Blank", (0.08, -1.11 + i * 2.39, 1.117), (0.28, 1.04, 0.04), collision=True)


def bench_tools(p):
    for side in (-1, 1):
        block(p, "Panzerstahl", (0, side * 0.92, 0.47), (0.92, 0.33, 0.94), collision=True)
        for z in (0.19, 0.48, 0.77):
            block(p, "Rostblech", (0.48, side * 0.92, z), (0.054, 0.29, 0.26))
            block(p, "Blank", (0.51, side * 0.92, z + 0.06), (0.041, 0.15, 0.035))
    block(p, "Panzerstahl", (0, 0, 0.98), (1.19, 2.77, 0.16), collision=True)
    if not p.lod:
        for side in (-1, 1):
            for z in (0.19, 0.48, 0.77):
                for dy in (-0.09, 0.09):
                    nut(p, (0.509, side * 0.92 + dy, z - 0.079), (1, 0, 0), 0.018)
            block(p, "Blank", (0.599, side * 1.28, 0.986), (0.017, 0.194, 0.115))
        # Fixed vice, sliding jaw and the cross handle at the free end of the bench.
        block(p, "Panzerstahl", (0.36, 0.94, 1.103), (0.43, 0.31, 0.094))
        for x in (0.207, 0.54):
            block(p, "Rostblech", (x, 0.94, 1.205), (0.103, 0.262, 0.202))
            block(p, "Blank", (x, 0.94, 1.313), (0.117, 0.337, 0.05))
        pipe(p, "Oel", [(x, 0.94, 1.201) for x in (0.191, 0.729)], 0.042, 12)
        pipe(p,"Blank",[(0.697,0.94+u,1.201+u*.36) for u in (-.185,.151)],.016,8)
    for y in (-0.81, -0.44, -0.07, 0.3):
        pipe(p, "Oel", [(x, y, 1.21) for x in (-0.27, 0.33)], 0.15, 12)
        for x in (-0.27, 0.32):
            pipe(p, "Blank", [(x, y, 1.21), (x + 0.046, y, 1.21)], 0.165, 14)
            nut(p, (x + 0.046, y, 1.21), (1, 0, 0), 0.074)
    for i in range(5):
        pipe(
            p,
            "Gummi",
            [
                (0.25, -0.83, 1.22),
                (0.31, -0.46, 1.59 + i * 0.049),
                (0.29, 0.44, 1.42 + i * 0.04),
                (-0.19, 0.47, 1.06),
            ],
            0.028,
            6,
        )


def repair():
    yield item("Plane", 0, 0, 3)
    yield item("Werkbank", -0.97, 0.51)
    yield item("Feldlicht", -0.87, 1.47, 1.06)
    yield item("Energieblock", -1.19, -1.63)
    yield item("Kiste", 0.29, -1.58, 0, -12)
    yield item("Bank", 0.87, 0.74)


EXTRA = {
    "Leitungen": rigging,
    "Werkbank": bench_tools,
    "Feldlicht": lamp,
    "Feldherd": stove,
    "Trage": bed,
    "Karte": map_sheet,
    "Spur": stripes,
}
PLANTS = ("Schirmbaum_1200", "Segelstaude_300", "Segelstaude_540")
DEBRIS = {"Absturz", "Bruch", "Schale", "Harz"}
ROOT = Path(common.EXPORT)


def item(key, x, y, z=0, a=0):
    return key, (x, y, z), (0, 0, a)


def cluster(items, origin, yaw):
    pose = kit.pose(origin, (0, 0, yaw))
    for key, pos, rot in items:
        yield key, tuple(pose @ Vector(pos)), (0, 0, yaw + rot[2])


def defense():
    yield item("Panzerplatte", 0, 0)
    for y in (-0.77, 0.77):
        yield item("Gelenkfuss", 0, y)


def ruin():
    for x, y, a in ((-7, 12.5, 140), (13, 9, 180), (12.5, -9.5, 164), (-4, -15, 55)):
        yield item(PLANTS[0], x, y, 0, a)
    for a in (27, 46, 99, 116, 137, 156, 214, 318):
        yield "Segelstaude_300", polar(20.37, a, 6), (0, 0, a + 93)
    for j, (x, y) in enumerate(
        (
            (11, 6),
            (15, 8),
            (-12, 10),
            (-13, 6),
            (-16, 4),
            (-4, 14),
            (4, 15),
            (1, 16),
            (7, -14),
            (13, -8),
            (15, -5),
            (-15, -12),
        )
    ):
        yield item(PLANTS[1 + j % 2], x, y, 0, j * 137)
        for i in range(6):
            yield item("Brutbelag", x + math.cos(i) * 1.6, y + math.sin(i) * 1.6, 0, i * 71)
    for x, y in ((-3.9, 2.3), (-3, -3), (4, 2), (3.4, -2.7)):
        yield item("Segelstaude_300", x, y, 0, x * 44)
        yield item("Bruch", x, y, 0, y * 47)
        for i in range(5):
            yield item("Brutbelag", x + 0.92 * math.cos(i), y + 0.92 * math.sin(i), 0, 74 * i)
    for a in (21, 40, 90, 116, 132, 161, 205, 320, 341):
        yield "Brutbelag", polar(17.6, a, 6), (0, 0, a + 90)
        yield "Harzfaeden", polar(17.06, a, 5.94), (0, 0, a)


def outpost():
    yield item("Geschuetzsockel", 0, 0)
    for a in (4, 28, 51, 129, 153, 177, 199, 222, 309, 333):
        yield from cluster(defense(), polar(5.36, a, 0), a)
    yield item("Energieblock", -3.61, -1.05, 0, 44)
    yield item("Kabel", -3.39, -0.82, 0, 14)
    for a in (13, 35, 147, 306):
        yield "Kiste", polar(3.75, a, 0), (0, 0, a + 180)


def treatment():
    yield item("Plane", 0, 0, 3)
    yield item("Vorhang", 1.94, 0)
    for y in (-1.24, 1.24):
        yield item("Trage", 0.27, y, 0, 90)
        yield item("Koffer", -1.38, y)
        yield item("Buendel", -1.38, y, 0.42)
    yield item("Feldlicht", -1.38, 1.24, 1.07)
    yield item("Bettrolle", 0.1, -2.07, 0, 90)


def kitchen():
    yield item("Plane", 0, 0, 3)
    yield item("Feldherd", -1.26, 0.79)
    yield item("Kessel", 0.73, -1.3)
    yield item("Sack", -1.31, -1.96)
    yield item("Vorrat", -1.21, -0.94)
    yield item("Feldlicht", -1.21, -0.94, 0.751)
    yield item("Esstisch", 0.58, 1.37)
    yield item("Bank", 1.59, 1.31)


def yard():
    yield item("Werkbank", -0.49, 0.04)
    yield item("Kran", 1.17, 0)
    yield item("Feldlicht", -0.41, 1.04, 1.06)
    yield item("Fass", -1.45, -1.92)
    yield item("Vorrat", -1.36, -0.79)
    yield item("Koffer", -1.36, -0.79, 0.751)
    yield item("Schubkarre", -0.31, 1.96)


def altar():
    yield item("Schrein", 0, 0)
    yield item("Horn", -0.56, 0, 3.15)
    for y in (-0.62, 0.62):
        yield item("Kerzen", 0.137, y, 0.84)
        yield item("Kerzen", -0.32, y, 0.84)
        yield item("Feldlicht", -0.34, y * 2.85)


def supply():
    yield item("Plane", 0, 0, 3)
    yield item("Depot", -1.29, -1.18)
    yield item("Buendel", -1.29, -1.18, 1.29)
    yield item("Buendel", -1.29, -1.18, 1.94)
    yield item("Fass", 0.06, -1.68)
    yield item("Fass", 1, -1.48)
    yield item("Schubkarre", 0.47, 0.05, 0, 17)
    yield item("Sack", -0.91, 1.05)
    yield item("Sack", -0.78, 1.83)
    yield item("Kiste", 0.46, 1.46)
    yield item("Feldlicht", 0.46, 1.46, 0.86)


def jobs():
    # Coordinates are local to the same groups as the equipment. +X faces the worker.
    for name, origin, a, foot, left, right in (
        ("Kueche", polar(14.03, 149, 0), 329, (0.79, -0.215, 0), (0.97, -0.66, 1.22), (0.64, -0.66, 1.23)),
        ("Lazarett", polar(14.03, 29, 0), 209, (0.44, 0.09, 0), (0.21, 0.72, 0.867), (0.68, 0.72, 0.87)),
        ("Werkstatt", polar(14.03, 120, 0), 300, (0.62, -0.54, 0), (0.05, -0.76, 1.16), (0.05, -0.35, 1.15)),
        ("Mott", polar(14.03, 120, 0), 300, (0.62, 0.63, 0), (0.06, 0.47, 1.13), (0.06, 0.81, 1.12)),
        ("Funk", polar(20.24, 36, 6), 216, (1.13, 0, 0), (0.54, -0.22, 1.07), (0.54, 0.18, 1.08)),
        ("Schrein", (14, -14, 0), 135, (1.04, 0, 0), (0.35, -0.18, 1.07), (0.35, 0.18, 1.07)),
        ("Karte", (0, 0, 0), 0, (0.063, 2.96, 0), (0.24, 2.35, 1.31), (-0.12, 2.35, 1.31)),
    ):
        pose = kit.pose(origin, (0, 0, a))
        yield name, *(pose @ Vector(pt) for pt in (foot, left, right))


def finished():
    yield item("Esstisch", -14.1, 3.92, 0, 90)
    for y in (2.91, 4.93):
        yield item("Bank", -14.1, y, 0, 90)
    yield item("Vorrat", -15.78, 3.86)
    yield item("Feldlicht", -15.78, 3.86, 0.751)
    yield item("Kartentisch", 0, 0)
    yield item("Karte", 0, 0, 1.151, 19)
    yield item("Aggregat", 3.55, -0.19, 0, -12)
    for a, k in (
        (29, "Bettrolle"),
        (53, "Koffer"),
        (112, "Buendel"),
        (159, "Kiste"),
        (187, "Kiste"),
        (226, "Fass"),
        (303, "Sack"),
        (327, "Vorrat"),
    ):
        yield k, polar(3.43, a, 0), (0, 0, a)
        if k == "Kiste" and a == 159:
            yield "Feldlicht", polar(3.43, a, 0.86), (0, 0, a)
    yield item("Bank", 0, -3.39, 0, 90)
    yield "Fass", polar(4.85, 5, 0), (0, 0, 5)
    yield "Buendel", polar(3.43, 187, 0.86), (0, 0, 187)
    yield "Koffer", polar(3.43, 327, 0.751), (0, 0, 327)
    for a, key in ((73, "Sack"), (131, "Vorrat")):
        yield key, polar(3.65, a, 0), (0, 0, a)
        if key == "Vorrat":
            yield "Koffer", polar(3.65, a, 0.751), (0, 0, a)
    for a, k in (
        (19, "Buendel"),
        (42, "Vorrat"),
        (118, "Sack"),
        (136, "Fass"),
        (157, "Depot"),
        (179, "Koffer"),
        (199, "Sack"),
        (215, "Buendel"),
        (325, "Kiste"),
        (342, "Fass"),
    ):
        yield k, polar(5.04, a, 0), (0, 0, a)
        if k in ("Vorrat", "Kiste", "Depot", "Buendel"):
            h = {"Vorrat": 0.751, "Kiste": 0.86, "Depot": 1.29, "Buendel": 0.65}[k]
            yield "Bettrolle" if k == "Depot" else "Feldlicht", polar(5.04, a, h), (0, 0, a)
    for a, setup in (
        (29, treatment),
        (90, supply),
        (120, yard),
        (149, kitchen),
        (303, station),
        (332, repair),
    ):
        yield from cluster(setup(), polar(14.03, a, 0), a + 180)
        yield "Geruest", polar(16.42, a, 0), (0, 0, a + 180)
        yield "Netz" if a in (120, 149, 332) else "Waesche", polar(16.35, a, 3.94), (0, 0, a + 180)
        for t in (-1.93, 1.93):
            yield "Feldlicht", polar(16.42, a, 4, t), (0, 0, a)
    yield from cluster(altar(), (14, -14, 0), 135)
    for a in (22, 38, 83, 104, 135, 159, 293, 316, 337):
        for i in range(3):
            if (a in (22, 135) and i == 2) or (a in (38, 159) and i == 0):
                continue
            key = ("Sack", "Fass", "Vorrat", "Buendel")[(a + i) % 4]
            t = (i - 1) * 1.19
            yield key, polar(11.38, a, 0, t), (0, 0, a + 180)
            if key == "Vorrat":
                yield "Koffer", polar(11.38, a, 0.751, t), (0, 0, a + 176)
    for a in (4, 18, 36, 51, 83, 98, 112, 128, 144, 157, 196, 211, 228, 252, 268, 300, 330, 346):
        yield "Leitungen", polar(17.06, a, 6), (0, 0, a + 180)
        if a in (36, 196, 211, 228):
            continue
        yield "Vorrat", polar(17.88, a, 6), (0, 0, a + 180)
        yield "Buendel" if a % 2 else "Koffer", polar(17.88, a, 6.751), (0, 0, a + 180)
        if a % 2:
            yield "Bettrolle", polar(17.88, a, 7.401), (0, 0, a + 180)
        else:
            yield "Sack", polar(17.88, a, 6, 1.07), (0, 0, a + 201)
    for a in (
        0,
        14,
        25,
        36,
        50,
        62,
        88,
        103,
        116,
        132,
        147,
        161,
        199,
        214,
        228,
        243,
        256,
        269,
        300,
        330,
        345,
    ):
        yield "Geruest", polar(21.54, a, 6), (0, 0, a + 180)
        yield "Netz" if a % 3 == 0 else "Waesche", polar(21.38, a, 9.91), (0, 0, a + 180)
        if a == 36:
            yield "Funk", polar(20.24, a, 6), (0, 0, a + 180)
        else:
            for i in range(3):
                key = ("Depot", "Fass", "Sack")[(a + i) % 3]
                t = (i - 1) * 1.39
                yield key, polar(20.45, a, 6, t), (0, 0, a + 180)
                if key == "Depot":
                    yield "Buendel", polar(20.45, a, 7.29, t), (0, 0, a + 180)
                    yield "Bettrolle", polar(20.45, a, 7.94, t), (0, 0, a + 180)
        if a % 2 == 0:
            yield "Feldlicht", polar(21.54, a, 10, 1.92), (0, 0, a)
        if a in (25, 36, 50):
            yield "Horn", polar(21.35, a, 9.81, -1.91), (0, 0, a + 180)
    for x, y, a, z in ((61, 7, 0, 1.2), (-7, -60, -90, 0)):
        yield item("Geschuetzsockel", x, y, z, a)
        for t in (-2.2, 0, 2.2):
            yield from cluster(defense(), Vector((x, y, 0)) + Vector(polar(4.14, a, 0, t)), a)


def paint_floor(scene):
    image = bpy.data.images.load(str(ROOT / "quartier/Weg.png"))
    image.colorspace_settings.name = "Non-Color"
    basis = bpy.data.objects.new("Farbauftrag", None)
    scene.collection.objects.link(basis)
    basis.location = (-16, -16, 0)
    basis.scale = (32, 32, 1)
    copies = {}
    for obj in scene.objects:
        if obj.name.split(".")[0] not in ("Boden", "Bruchboden"):
            continue
        for slot in obj.material_slots:
            original = slot.material
            if original not in copies:
                tinted = original.copy()
                tree = tinted.node_tree
                bs = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
                coord = tree.nodes.new("ShaderNodeTexCoord")
                coord.object = basis
                tex = tree.nodes.new("ShaderNodeTexImage")
                tex.image = image
                tex.extension = "CLIP"
                tree.links.new(coord.outputs["Object"], tex.inputs[0])
                mix = tree.nodes.new("ShaderNodeMixRGB")
                base = bs.inputs["Base Color"]
                if base.is_linked:
                    tree.links.new(base.links[0].from_socket, mix.inputs[1])
                else:
                    mix.inputs[1].default_value = base.default_value
                mix.inputs[2].default_value = (0.94, 0.468, 0.036, 1)
                tree.links.new(tex.outputs[0], mix.inputs[0])
                tree.links.new(mix.outputs[0], base)
                copies[original] = tinted
            slot.link = "OBJECT"
            slot.material = copies[original]


GROUND = ("P_Moos", "P_UferRanke", "P_Kriecher")


def overgrowth(scene, parts, manifest):
    # The loose wetland meshes are in centimetres. Hanging clusters take their pivot from the lip.
    from random import Random

    from mathutils import Matrix

    rng = Random(2027)
    rows = manifest["instances"]
    anchors = [o for o in scene.objects if o.name.split(".")[0] in machine.PERIOD]
    moving = []

    def add(key, loc, yaw, pitch, scale, parent=None):
        obj = bpy.data.objects.new(key, parts[key][0].data)
        scene.collection.objects.link(obj)
        if parent:
            idx, base = parent
            obj.parent = base
        obj.matrix_basis = (
            Matrix.Translation(loc)
            @ Matrix.Rotation(math.radians(yaw), 4, "Z")
            @ Matrix.Rotation(math.radians(pitch), 4, "Y")
        )
        obj.scale = scale
        mat = obj.matrix_basis
        if parent:
            mat = base.matrix_world @ mat
            moving.append(obj)
        x, y, z = mat.to_euler("XYZ")
        row = {
            "mesh": "SM_" + key,
            "cm": cm(mat.translation),
            "pitch": round(-math.degrees(y), 5),
            "yaw": round(-math.degrees(z), 5),
            "roll": round(math.degrees(x), 5),
            "scale": [round(v, 5) for v in scale],
        }
        if parent:
            row["parentIndex"] = idx
        rows.append(row)

    def drape(loc, a, length, parent=None):
        for i in range(3):
            add(
                "P_UferRanke",
                loc,
                a + i * 97,
                81 + rng.uniform(-7, 16),
                (length * (1 - i * 0.207), 1.46, 1.34),
                parent,
            )
        add("P_Moos", loc, a, 0, (1.13, 0.77, 0.62), parent)

    for a in range(0, 360, 5):
        if min(abs((a - d + 180) % 360 - 180) for d in (0, 60, 180, 270)) < 12:
            continue
        if 187 < a < 233:
            z = 6 * (232.5 - a) / 45
            t = (a - 187.5) / 45
            top = z - 0.33 + 0.96 * (0.96 + 0.53 * (1 - t) ** 5 - 0.50 * t**16)
            drape(polar(16.88, a, top), a, rng.uniform(1, 2.1))
            if a in (195, 200, 215, 225, 230):
                for i in range(3):
                    loc = polar(12.04, a, top - 0.14 * i, -0.308 + 0.289 * i)
                    add("P_Moos", loc, a, 0, (0.58, 0.88, 0.79))
                    add("P_UferRanke", loc, a + 143 + i * 49, 82, (0.78 + 0.38 * i, 0.83, 0.88))
            continue
        if rng.random() < 0.77:
            drape(polar(17.02, a, 5.98), a, rng.uniform(1.48, 4.01))
        for i in range(3):
            loc = polar(rng.uniform(11.9, 17.1), a + rng.uniform(-1, 1), 0.01)
            add(
                "P_Moos", loc, a, 0, (rng.uniform(1.08, 2.39), rng.uniform(1.1, 2.3), rng.uniform(0.24, 0.91))
            )
            add("P_Kriecher", loc, a + 38, 0, (rng.uniform(1.1, 2.41), 1.54, 1))
    for a in (244, 249, 254, 257, 284, 289, 295, 301):
        for i in range(3):
            loc = polar(11.77 + i * 0.85, a + i * 2, 0)
            add("P_Moos", loc, a, 0, (1.27, 1.81, 0.49))
            add("P_UferRanke", loc, a + 32, 0, (1.74, 1.1, 0.94))
    for a in (26, 51, 117, 131, 153, 198, 231, 309, 332):
        for j in range(3):
            loc = polar(2.91 + j * 0.89, a + j * 4, 0)
            add("P_Moos", loc, a, 0, (1.71, 1.44, 0.63))
            add("P_Kriecher", loc, a, 0, (1.41, 2.22, 1.49))
    ringrows = [i for i, row in enumerate(rows) if row["mesh"][8:] in machine.PERIOD]
    for j, (idx, obj) in enumerate(zip(ringrows, anchors, strict=True)):
        if j == 0 or j % 3 == 0:
            continue
        key = obj.name.split(".")[0]
        assert rows[idx]["mesh"] == "SM_Hoch_" + key
        r = 7.29 if key == "Ring" else 9.79
        drape(polar(r, rng.uniform(3, 19), 0.29), rng.uniform(0, 360), rng.uniform(1.21, 2.54), (idx, obj))
    # Each corner sweeps a circle about the tilted local Z axis. Bound its lowest
    # world height over the entire turn, including angles between preview frames.
    lowest = math.inf
    for obj in moving:
        x, y, z, height = obj.parent.matrix_world[2]
        for corner in obj.bound_box:
            p = obj.matrix_basis @ Vector(corner)
            lowest = min(lowest, height + z * p.z - math.hypot(x, y) * p.xy.length)
    assert moving and lowest > 4.12, lowest
    print("Ring clearance (m)", lowest)
    manifest["nonBlocking"].extend("SM_" + k for k in GROUND)
    manifest["lodDistanceCm"] = {
        "SM_P_Moos": [220, 670],
        "SM_P_Kriecher": [260, 620],
        "SM_P_UferRanke": [360, 920],
        "SM_Brut_Brutbelag": [210, 540],
        "SM_Segelstaude_300": [410, 880, 1610],
        "SM_Segelstaude_540": [590, 1250, 2100],
    }


def plants(folder):
    library, atlas = (
        (folder / "Pflanzen.blend", folder / "T_Wetland.png")
        if folder
        else (ROOT.parents[1] / "plants/Pflanzen.blend", ROOT.parent / "plants/T_Wetland.png")
    )
    with bpy.data.libraries.load(str(library), link=False) as (src, dst):
        names = ["SM_" + k + "_LOD0" for k in PLANTS]
        dst.meshes = ["SM_" + k + "_LOD0" for k in GROUND]
        dst.objects = names + [
            n for n in src.objects if any(n.startswith("UCX_" + key + "_") for key in names)
        ]
    image = bpy.data.images["T_Wetland.png"]
    tex = bpy.data.images.load(str(atlas))
    assert tex.size[0] > 0
    image.user_remap(tex)
    result = {}
    for k, obj in zip(PLANTS, dst.objects[: len(PLANTS)], strict=True):
        obj.data.transform(kit.Matrix.Scale(0.01, 4))
        hulls = []
        for h in dst.objects[len(PLANTS) :]:
            if h.name.startswith("UCX_SM_" + k + "_"):
                hulls.append(
                    ([v.co * 0.01 for v in h.data.vertices], [tuple(f.vertices) for f in h.data.polygons])
                )
        if k == PLANTS[0]:
            assert len(hulls) == 18
        result[k] = (obj, hulls)
    for k, mesh in zip(GROUND, dst.meshes, strict=True):
        mesh.transform(kit.Matrix.Scale(0.01, 4))
        result[k] = (bpy.data.objects.new(k + "_src", mesh), [])
    return result


def cm(pos):
    return [round(100 * p, 3) for p in (pos[0], -pos[1], pos[2])]


def verify(layout, parts, mode):
    verts, faces = [], []
    for key, pos, rot in layout:
        if key in ("Spur", "Leitungen", "Brutbelag", "Harzfaeden"):
            continue
        mat = kit.pose(pos, rot)
        for vs, fs in parts[key][1]:
            n = len(verts)
            verts.extend(mat @ Vector(v) for v in vs)
            faces.extend([[n + i for i in f] for f in fs])
    walk = Walker.__new__(Walker)
    walk.bvh = BVHTree.FromPolygons(verts, faces)
    walk.floors, walk.free = {}, {}
    for a in (0, 60, 180, 270):
        for j in range(-10, 11):
            for h in (0.18, 0.72, 1.8, 3.98):
                assert walk.sees(polar(8.35, a, h, j * 0.199), polar(21.4, a, h, j * 0.199)), (a, j, h)
    for a in range(360):
        for r in (6.35, 7.35, 8.35, 9.35, 10.35):
            assert walk.sees(polar(r, a, 0.15), polar(r, a, 4)), (a, r)
    for start, end in (
        ((5.05, 18.8, 6), (-14.5, 0, 6)),
        ((-14.5, 0, 6), (-8, -13, 0)),
        ((-8, -13, 0), (-21, 0, 0)),
        ((-21, 0, 0), (10.5, 18.2, 0)),
    ):
        assert walk.path(start, end), (start, end)
    if mode == "ruine":
        markers = json.loads((ROOT / "graybox/graybox.json").read_text())["markers"]
        for marker in markers:
            x, y, z = marker["pos"]
            if marker["kind"] == "enemy" and z >= 0 and math.hypot(x, y) < 2200:
                for h in (0.48, 0.72):
                    loc = Vector((x / 100, -y / 100, z / 100 + h))
                    assert walk.bvh.find_nearest(loc, 0.475)[0] is None, marker
                    assert walk.fits(x / 100, -y / 100, z / 100), marker
    if mode == "vorposten":
        for sign in (-1, 1):
            for j in range(-10, 11):
                assert walk.sees((j * 0.199, sign * 7, 1), (j * 0.199, sign * 3.1, 1))
    if mode == "fertig":
        for name, foot, left, right in jobs():
            assert walk.fits(*foot), name
            start = (5.05, 18.8, 6) if foot.z > 1 else (0, -8, 0)
            route = walk.path(start, foot)
            assert route and (route[1][-1] - foot).length < 0.36, name
            for hand in (left, right):
                assert (hand.xy - foot.xy).length < 0.78, name
    print(mode, "WALK OK")


def build(mode, folder, out, w, n):
    scene = common.reset()
    mats = kit.materials()
    camp = campmats()
    bio = kit.materials(brood.PALETTE)
    finish.apply(bio)
    layout = [t for t in hoch.courtyard() if mode != "fertig" or t[0] not in DEBRIS]
    layout = [
        (k, (-5.25 if pos[0] < 0 else 5.25, pos[1], 0), r)
        if k in DEBRIS and pos[1] < -12 and abs(pos[0]) < 4
        else (k, pos, r)
        for k, pos, r in layout
    ]
    layout += list({"ruine": ruin, "vorposten": outpost, "fertig": finished}[mode]())
    unique = {k for k, _, _ in layout}
    parts = {}
    for group, materials in (
        (hoch.KIT, mats),
        (FURNITURE, camp),
        (EXTRA, camp),
        (quarters.KIT, camp),
        (brood.KIT, bio),
    ):
        parts.update(kit.create({k: f for k, f in group.items() if k in unique}, materials))
    if (Path(common.EXPORT)/"beschlaege").is_dir():
        import fittings

        deck = {"SM_Cult_" + k: v for k, v in parts.items() if "SM_Cult_" + k in fittings.PARTS}
        if deck:
            fittings.preview(Path(common.EXPORT), set(deck), deck)
            parts.update({key.removeprefix("SM_Cult_"): v for key, v in deck.items()})
    if mode == "ruine":
        parts.update(plants(folder))
    kit.place(parts, layout)
    verify(layout, parts, mode)
    machine.verify_turns(scene)
    lighting(scene, mats)
    rows = []
    for k, pos, rot in layout:
        prefix = (
            "Hoch_"
            if k in hoch.KIT
            else "Quartier_"
            if k in quarters.KIT
            else "Lager_"
            if k in EXTRA
            else "Cult_"
            if k in cult.KIT
            else ""
            if k in PLANTS
            else "Brut_"
        )
        x, y, z = kit.pose(pos, rot).to_euler("XYZ")
        rows.append(
            {
                "mesh": "SM_" + prefix + k,
                "cm": cm(pos),
                "pitch": round(-math.degrees(y), 5),
                "yaw": round(-math.degrees(z), 5),
                "roll": round(math.degrees(x), 5),
            }
        )
    manifest = machine.manifest(rows)
    manifest["nonBlocking"] = [
        "SM_Lager_Spur",
        "SM_Lager_Leitungen",
        "SM_Brut_Brutbelag",
        "SM_Brut_Harzfaeden",
    ]
    manifest["mountsCm"] = []
    if mode == "fertig":
        paint_floor(scene)
        manifest["nonBlocking"].remove("SM_Lager_Spur")
        manifest["floorPaint"] = {
            "map": "../quartier/Weg.png",
            "centerCm": [0, 0, 0],
            "widthCm": 3200,
            "colorLinear": [0.94, 0.468, 0.036],
            "srgb": False,
        }
        manifest["lodDistanceCm"] = {"SM_Cult_Kiste": [300, 700], "SM_Cult_Plane": [600, 1600]}
        manifest["workplaces"] = []
        for name, foot, left, right in jobs():
            v = (left + right) * 0.5 - foot
            manifest["workplaces"].append(
                {
                    "name": name,
                    "standCm": cm(foot),
                    "yaw": round(-math.degrees(math.atan2(v.y, v.x)), 3),
                    "leftHandCm": cm(left),
                    "rightHandCm": cm(right),
                }
            )
    for k, pos, rot in layout:
        if k == "Geschuetzsockel":
            manifest["mountsCm"].append(cm(Vector(pos) + Vector((0, 0, 1.22))))
        if k == "Feldlicht":
            direction = Vector((-pos[0], -pos[1], 0)).normalized()
            src = Vector(pos) + Vector((0, 0, 0.289)) + 0.25 * direction
            aim = src + direction * 2 - Vector((0, 0, 1.25))
            light("AREA", src, aim, (1, 0.52, 0.157), 175, 0.39)
            manifest["lights"].append(
                {
                    "source": k,
                    "cm": cm(src),
                    "aimCm": cm(aim),
                    "powerW": 175,
                    "rangeCm": 500,
                    "diameterCm": 39,
                    "colorLinear": [1, 0.52, 0.157],
                }
            )
    if mode == "fertig":
        # Light reflected from the fabric and the shrine shelf. Confine it to the work area.
        for a, r in ((29, 14.1), (149, 14.1), (120, 14.1), (315, 19.41), (36, 20.2)):
            z = 6 if a == 36 else 0
            src = polar(r - 1.42, a, z + 2.35, 0.61)
            aim = polar(r, a, z + 1)
            col = (1, 0.76, 0.54) if a != 29 else (0.81, 0.89, 1)
            light("AREA", src, aim, col, 209, 1.64)
            manifest["lights"].append(
                {
                    "source": "Arbeitslicht",
                    "cm": cm(src),
                    "aimCm": cm(aim),
                    "powerW": 209,
                    "rangeCm": 370,
                    "diameterCm": 164,
                    "colorLinear": col,
                }
            )
    if mode == "ruine":
        overgrowth(scene, parts, manifest)
    target = ROOT / "zustaende"
    target.mkdir(exist_ok=True)
    common.write_json(target / (mode + ".json"), manifest)
    print(
        "DETAIL",
        mode,
        len(rows),
        sum(
            len(o.data.loop_triangles)
            for o in scene.objects
            if o.type == "MESH" and not o.hide_render and o.name not in ("Lichthof", "Staub")
        ),
    )
    common.camera(scene, (1.48, -18.48, 4.03), (-2.3, 0, 3.8), 18.6)
    if n:
        render(scene, str(out / (mode + ".png")), w, n)
        if mode == "fertig" and n >= 12:
            eye = Vector((5.15, -12.68, 5.47))
            scene.camera.location = eye
            scene.camera.rotation_euler = (
                (Vector((-2.54, 2.45, 3.61)) - eye).to_track_quat("-Z", "Y").to_euler()
            )
            scene.camera.data.lens = 16.7
            render(scene, str(out / "quartier.png"), w, n)
            for name, a in (
                ("lazarett", 29),
                ("werkstatt", 120),
                ("kueche", 149),
                ("funk", 36),
                ("schrein", 315),
            ):
                floor = 6 if name == "funk" else 0
                radius = {"funk": 20, "schrein": 19.8}.get(name, 14.03)
                dist, offset, h = {
                    "lazarett": (4.62, 0.21, 1.45),
                    "schrein": (3.13, -2.61, 1.76),
                    "werkstatt": (6.82, -1.92, 1.84),
                    "kueche": (5.15, -0.41, 1.68),
                    "funk": (5.05, 0.95, 2.01),
                }[name]
                eye = Vector(polar(radius - dist, a, floor + h, offset))
                focus = Vector(polar(radius, a, floor + (2.18 if name in ("werkstatt", "funk") else 1.41)))
                scene.camera.location = eye
                scene.camera.rotation_euler = (focus - eye).to_track_quat("-Z", "Y").to_euler()
                scene.camera.data.lens = 22 if name in ("schrein", "lazarett", "werkstatt") else 25
                render(scene, str(out / (name + ".png")), 1056, 12)


def export_camp(extra=False):
    common.reset()
    mats = campmats()
    folder, group = ("quartier", quarters.KIT) if extra else ("lager", EXTRA)
    export(folder.title(), folder, group, mats, [item(k, i * 5, 0) for i, k in enumerate(group)])
    finish.write_recipes(
        ROOT / folder,
        mats,
        {
            "M_" + k: {"colorLinear": v[0], "roughness": v[1], "metallic": v[2], "emission": v[3]}
            for k, v in COLORS.items()
        },
    )


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :]
    if args[0] == "nah":
        near(args[1])
    elif args[0] in ("export", "quartier"):
        export_camp(args[0] == "quartier")
    else:
        out, w, n, folder, *modes = args
        for mode in modes or ("ruine", "vorposten", "fertig"):
            build(mode, Path(folder) if folder != "-" else None, Path(out), int(w), int(n))
