"""Render part index or aircraft. All pivots and geometry are kept in centimetres."""

import json
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [
    str(here),
    str(here.parent / "drone"),
    str(here.parent / "soldiers/helmet01"),
    str(here.parent / "lib"),
]
import finish
import forms_drone as geo
import stock
from forms_drone import B, C, L, P, R, S
from modules import PARTS
from motion import check_rotors
from studies import OUT, quick, shot, studio

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = studio()
scene.world.color = (0.57, 0.63, 0.74)
scene.view_settings.exposure = 0.5
library = here.parent / "export/spare/helmet01-stock"
stocks = {key: finish.material(key, library) for key in [C, P, S, B, R, L]}
# Church, extraction crew, garrison, Bodkin, old works. All use the same maps.
colors = [
    ((1, 1, 1), (1, 1, 1)),
    ((1.45, 0.68, 0.19), (0.17, 0.57, 1.05)),
    ((0.42, 0.64, 0.41), (1.6, 3.8, 1)),
    ((0.32, 0.93, 1.31), (2.2, 2.1, 1)),
    ((0.71, 0.56, 1.03), (2.2, 4.2, 1.8)),
]


def coating(key, index):
    if key not in (C, P) or index == 0:
        return stocks[key]
    name = f"{key}_{index}"
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    mat = stocks[key].copy()
    mat.name = name
    tree = mat.node_tree
    socket = tree.nodes["Principled BSDF"].inputs["Base Color"]
    mult = tree.nodes.new("ShaderNodeMixRGB")
    mult.blend_type = "MULTIPLY"
    mult.inputs[0].default_value = 1
    mult.inputs[2].default_value = (*colors[index][int(key == P)], 1)
    tree.links.new(socket.links[0].from_socket, mult.inputs[1])
    tree.links.new(mult.outputs[0], socket)
    return mat


def reset():
    geo.pieces.clear()
    geo.hinges.clear()
    geo.hinges["root"] = ((0, 0, 0), None)
    geo.owner = "root"
    for obj in list(scene.objects):
        if obj.type == "MESH":
            me = obj.data
            bpy.data.objects.remove(obj, do_unlink=True)
            bpy.data.meshes.remove(me)


def mount(code, position=(0, 0, 0), size=1, angle=0, tilt=0, **params):
    stem = code
    k = 1
    while stem in geo.hinges:
        k += 1
        stem = f"{code}_{k}"
    start = len(geo.pieces)
    geo.link(stem, position, "root")
    PARTS[code[0]](int(code[1:]), **params)
    rot = Matrix.Rotation(angle, 3, "Z") @ Matrix.Rotation(tilt, 3, "Y")

    def place(v):
        return tuple(V(position) + (rot @ V(v)) * size)

    for i in range(start, len(geo.pieces)):
        owner, key, vs, fs = geo.pieces[i]
        geo.pieces[i] = (owner, key, [place(v) for v in vs], fs)
    for name, (origin, parent) in geo.hinges.copy().items():
        if parent == stem:
            geo.hinges[name] = (place(origin), parent)
    geo.owner = "root"


def mesh(name, extent, shop, reference=None):
    raw = np.array([v for _, _, vs, _ in geo.pieces for v in vs])
    factor = extent / (reference or max(np.ptp(raw, axis=0)))
    floor = np.array([0, 0, raw[:, 2].min()])
    pts = (raw - floor) * factor
    tris = 0
    for part in dict.fromkeys(p[0] for p in geo.pieces):
        origin = np.array(geo.hinges[part][0])
        verts, polys, indices, keys = [], [], [], []
        for owner, key, vs, fs in geo.pieces:
            if owner != part:
                continue
            if key not in keys:
                keys.append(key)
            indices.extend([keys.index(key)] * len(fs))
            polys.extend([[len(verts) + j for j in f] for f in fs])
            verts.extend(vs)
        me = bpy.data.meshes.new(part)
        me.from_pydata((np.array(verts) - origin) * factor, [], polys)
        assert not me.validate(), part
        for key in keys:
            me.materials.append(coating(key, shop))
        me.polygons.foreach_set("material_index", np.array(indices, "i"))
        me.polygons.foreach_set("use_smooth", np.ones(len(polys), bool))
        me.set_sharp_from_angle(angle=0.64)
        uv = me.uv_layers.new(name="Stock")
        coords = []
        wear = np.zeros(len(verts))
        for poly in me.polygons:
            normal = np.array(poly.normal)
            a = int(np.argmax(abs(normal)))
            scale = stock.RECIPES.get(keys[poly.material_index], (None, 6))[1] * max(
                1, extent / 90
            )
            for i in poly.vertices:
                co = me.vertices[i].co
                coords.extend((co[(a + 1) % 3] / scale, co[(a + 2) % 3] / scale))
                wear[i] = max(wear[i], 1 - poly.normal.dot(me.vertices[i].normal))
        uv.data.foreach_set("uv", np.asarray(coords, "f"))
        tint = np.ones((len(verts), 4), "f")
        tint[:, 0] = np.clip(
            0.05 + wear * [1.24, 1.87, 1.34, 1.65, 0.96][shop], 0, 0.89
        )
        me.color_attributes.new(
            name="Wear", type="FLOAT_COLOR", domain="POINT"
        ).data.foreach_set("color", tint.ravel())
        ob = bpy.data.objects.new(name + "_" + part, me)
        scene.collection.objects.link(ob)
        ob.location = (origin - floor) * factor
        tris += sum(len(p) - 2 for p in polys)
    return pts, {
        "triangles": tris,
        "cm": np.ptp(pts, axis=0).round(2).tolist(),
        "parts": list(geo.hinges)[1:],
    }


def catalogue():
    report = {}
    for key in PARTS:
        az, el = {
            "F": (21, 14),
            "R": (35, 51),
            "T": (14, 55),
            "H": (32, 27),
            "K": (42, 27),
            "W": (56, 24),
            "A": (29, 22),
            "G": (34, 12),
        }.get(key, (38, 23))
        for i in range(1, 11):
            reset()
            code = f"{key}{i:02}"
            mount(code)
            points, report[code] = mesh(code, 19, 0)
            shot(
                scene,
                points,
                az,
                el,
                code,
                244 if quick else 412,
                166 if quick else 284,
                3 if quick else 6,
            )
    (OUT / "parts.json").write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    if "parts" in sys.argv:
        catalogue()
    else:
        from fleet import fleet, swaps

        report = {}
        comparing = "swaps" in sys.argv
        targets = swaps if comparing else fleet
        for name in targets:
            original, changes = swaps[name] if comparing else (name, {})
            recipe = fleet[original]
            reset()
            extent, shop, az, el, build = recipe
            reference = None
            if comparing:
                # The hull retains its real dimensions when attachments change.
                build(mount)
                reference = max(
                    np.ptp([v for _, _, vs, _ in geo.pieces for v in vs], axis=0)
                )
                reset()
            build(
                lambda code, *args, changes=changes, **params: mount(
                    changes.get(code, code), *args, **params
                )
            )
            count = check_rotors()
            points, report[name] = mesh(name, extent, shop, reference)
            report[name]["rotors"] = count
            if "check" in sys.argv:
                continue
            shot(
                scene,
                points,
                az,
                el,
                name,
                520 if quick else 1090,
                298 if quick else 630,
                3 if quick else 10,
            )
        (OUT / ("swaps.json" if comparing else "fleet.json")).write_text(
            json.dumps(report, indent=2) + "\n"
        )
