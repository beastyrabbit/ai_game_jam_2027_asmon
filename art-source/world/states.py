"""One courtyard, three mutually exclusive sets of furnishings."""

from pathlib import Path
import json
import math
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import common
import cult
import kit
import finish
import hoch
import machine
from metal import block, pipe, nut
from build_kit import export
from mathutils import Vector
from forms import polar
from preview_kit import render, lighting, light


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
    pipe(p, "Gummi", [(0.54, 0.87, 1.8), (0.61, 0.86, 1.39), (0.49, 0.74, 0.91), (0.27, 0.29, 0.81)], 0.011, 6)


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
    from metal import fabric
    from forms import steps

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

        def cloth(t, v):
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
from check_graybox import Walker
from mathutils.bvhtree import BVHTree
import brood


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
    for y in (-1.19, 1.19):
        yield item("Trage", 0.47, y, 0, 90)
        yield item("Kiste", -1.38, y)
    yield item("Feldlicht", -1.38, 1.19, 0.86)


def kitchen():
    yield item("Plane", 0, 0, 3)
    yield item("Feldherd", -1.21, 0.49)
    for z in (0, 0.86):
        yield item("Kiste", -1.28, -1.59, z)
    yield item("Feldlicht", -1.28, -1.59, 1.72)
    for x in (0.46, 1.57):
        yield item("Bank", x, 0.76)
        yield item("Bank", x, -1.38)


def finished():
    yield item("Kartentisch", 0, 0)
    yield item("Karte", 0, 0, 1.151, 19)
    yield item("Energieblock", 3.17, 0, 0, 0)
    for a in (26, 112, 159, 187, 226, 303, 333):
        yield "Kiste", polar(3.36, a, 0), (0, 0, a)
        if a in (112, 187, 333):
            yield "Feldlicht", polar(3.36, a, 0.86), (0, 0, a)
    for a in (66, 266):
        yield "Bank", polar(3.34, a, 0), (0, 0, a)
    for a in (19, 42, 118, 136, 157, 179, 199, 215, 325, 342):
        for j in range(1 + a % 2):
            yield "Kiste", polar(4.87, a, j * 0.86), (0, 0, a + 8)
        if a in (42, 136, 215, 325):
            yield "Feldlicht", polar(4.87, a, (1 + a % 2) * 0.86), (0, 0, a)
    for a in range(0, 360, 15):
        if a not in (0, 60, 180, 225, 270):
            yield item("Spur", 0, 0, 0, a)
    for a, setup in (
        (29, treatment),
        (90, station),
        (120, repair),
        (149, kitchen),
        (303, repair),
        (332, treatment),
    ):
        yield from cluster(setup(), polar(14.03, a, 0), a + 180)
        yield "Geruest", polar(16.42, a, 0), (0, 0, a + 180)
        for t in (-1.93, 1.93):
            yield "Feldlicht", polar(16.42, a, 4, t), (0, 0, a)
    yield item("Schrein", 14, -14, 0, 135)
    yield item("Horn", 14.29, -14.29, 3.15, 135)
    for a in (82, 103, 135, 159, 294, 315, 338):
        for i in (-1, 0, 1):
            for j in range(1 + (a + i) % 2):
                yield "Kiste", polar(11.33, a, j * 0.86, i * 1.41), (0, 0, a + 180 + i * 4)
    for a in (18, 36, 51, 83, 98, 128, 144, 157, 205, 252, 304, 330):
        yield "Leitungen", polar(17.06, a, 6), (0, 0, a + 180)
    for a in (0, 27, 51, 95, 119, 145, 204, 238, 265, 341):
        yield "Geruest", polar(21.54, a, 6), (0, 0, a + 180)
        for i in (-1, 0, 1):
            for j in range(1 + (a + i) % 3):
                yield "Kiste", polar(20.64, a, 6 + j * 0.86, i * 1.39), (0, 0, a + 180)
        yield "Feldlicht", polar(21.54, a, 10, 1.92), (0, 0, a)
        if a in (0, 27, 51):
            yield "Horn", polar(21.35, a, 9.81, -1.91), (0, 0, a + 180)
            yield "Energieblock", polar(19.43, a, 6), (0, 0, a + 180)
    for x, y, a, z in ((61, 7, 0, 1.2), (-7, -60, -90, 0)):
        yield item("Geschuetzsockel", x, y, z, a)
        for t in (-2.2, 0, 2.2):
            yield from cluster(defense(), Vector((x, y, 0)) + Vector(polar(4.14, a, 0, t)), a)


def plants(folder):
    library, atlas = (
        (folder / "Pflanzen.blend", folder / "T_Wetland.png")
        if folder
        else (ROOT.parents[1] / "plants/Pflanzen.blend", ROOT.parent / "plants/T_Wetland.png")
    )
    with bpy.data.libraries.load(str(library), link=False) as (src, dst):
        names = ["SM_" + k + "_LOD0" for k in PLANTS]
        dst.objects = names + [n for n in src.objects if any(n.startswith("UCX_" + key + "_") for key in names)]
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
    for group, materials in ((hoch.KIT, mats), (FURNITURE, camp), (EXTRA, camp), (brood.KIT, bio)):
        parts.update(kit.create({k: f for k, f in group.items() if k in unique}, materials))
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
            dict(
                mesh="SM_" + prefix + k,
                cm=cm(pos),
                pitch=round(-math.degrees(y), 5),
                yaw=round(-math.degrees(z), 5),
                roll=round(math.degrees(x), 5),
            )
        )
    manifest = machine.manifest(rows)
    manifest["nonBlocking"] = ["SM_Lager_Spur", "SM_Lager_Leitungen", "SM_Brut_Brutbelag", "SM_Brut_Harzfaeden"]
    manifest["mountsCm"] = []
    for k, pos, rot in layout:
        if k == "Geschuetzsockel":
            manifest["mountsCm"].append(cm(Vector(pos) + Vector((0, 0, 1.22))))
        if k == "Feldlicht":
            direction = Vector((-pos[0], -pos[1], 0)).normalized()
            src = Vector(pos) + Vector((0, 0, 0.289)) + 0.25 * direction
            aim = src + direction * 2 - Vector((0, 0, 1.25))
            light("AREA", src, aim, (1, 0.52, 0.157), 175, 0.39)
            manifest["lights"].append(
                dict(
                    source=k,
                    cm=cm(src),
                    aimCm=cm(aim),
                    powerW=175,
                    rangeCm=500,
                    diameterCm=39,
                    colorLinear=[1, 0.52, 0.157],
                )
            )
    target = ROOT / "zustaende"
    target.mkdir(exist_ok=True)
    common.write_json(target / (mode + ".json"), manifest)
    print("DETAIL", mode, len(layout), sum(common.triangles(parts[k][0]) for k, _, _ in layout))
    common.camera(scene, (1.48, -18.48, 4.03), (-2.3, 0, 3.8), 18.6)
    if n:
        render(scene, str(out / (mode + ".png")), w, n)


def export_camp():
    common.reset()
    mats = campmats()
    export("Lager", "lager", EXTRA, mats, [item(k, i * 5, 0) for i, k in enumerate(EXTRA)])
    finish.write_recipes(
        ROOT / "lager",
        mats,
        {
            "M_" + k: dict(colorLinear=v[0], roughness=v[1], metallic=v[2], emission=v[3])
            for k, v in COLORS.items()
        },
    )


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :]
    if args[0] == "nah":
        near(args[1])
    elif args[0] == "export":
        export_camp()
    else:
        out, w, n, folder, *modes = args
        for mode in modes or ("ruine", "vorposten", "fertig"):
            build(mode, Path(folder) if folder != "-" else None, Path(out), int(w), int(n))
