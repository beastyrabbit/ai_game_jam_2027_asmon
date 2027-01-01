"""Export kits and verify the actual FBX hierarchy, transforms, UVs and collision."""

import json
import math
import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import addon_utils
import bpy
import common
import finish
import fixtures
import hoch
import kit
import machine
import surfaces
from check_graybox import Walker
from graybox_layout import ROUTE_HIGH
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from preview_kit import CAMERA, lighting

addon_utils.enable("io_scene_fbx")
import itertools

from io_scene_fbx import parse_fbx


def verify_fbx(file, name, lods, hulls):
    data, _ = parse_fbx.parse(str(file))
    sections = {s.id: s for s in data.elems}
    objects = sections[b"Objects"].elems
    models = {n.props[1].split(b"\0")[0].decode(): n for n in objects if n.id == b"Model"}
    settings = next(n for n in sections[b"GlobalSettings"].elems if n.id == b"Properties70")
    settings = {n.props[0]: n.props[-1] for n in settings.elems}
    assert settings[b"UpAxis"] == 2 and settings[b"UnitScaleFactor"] == 1
    links = {e.props[1]: e.props[2] for e in sections[b"Connections"].elems if e.props[0] == b"OO"}
    group = models[name].props[0]
    assert any(
        n.id == b"NodeAttribute" and n.props[2] == b"LodGroup" and links[n.props[0]] == group for n in objects
    )
    for i, lod in enumerate(lods):
        mesh = models[f"{name}_LOD{i}"].props[0]
        assert links[mesh] == group
        geo = next(e for e in objects if e.id == b"Geometry" and links[e.props[0]] == mesh)
        table = {e.id: e for e in geo.elems}
        assert b"LayerElementUV" in table
        assert len(table[b"Vertices"].props[0]) == 3 * len(lod.data.vertices)
        assert (
            abs(
                max(map(abs, table[b"Vertices"].props[0]))
                - max(abs(c) for v in lod.data.vertices for c in v.co) * 100
            )
            < 0.01
        )
    assert len(models) == 4 + len(hulls)
    for i in range(len(hulls)):
        assert f"UCX_{name}_LOD0_{i:03d}" in models


def check_hof(parts, layout):
    # Same capsule and step limits as in the gray rooms. Test the exported UCX geometry.
    verts, faces = [], []
    for name, pos, angles in layout:
        mat = kit.pose(pos, angles)
        for points, polys in parts[name][1]:
            base = len(verts)
            verts.extend(mat @ Vector(v) for v in points)
            faces.extend([[base + j for j in f] for f in polys])
    walk = Walker.__new__(Walker)
    walk.bvh = BVHTree.FromPolygons(verts, faces)
    walk.floors, walk.free = {}, {}
    report = {}
    for (a, start), (b, end) in itertools.pairwise(ROUTE_HIGH[1:]):
        if b == "Ausgang Hof":
            end = (-21.5, 0, 0)
        found = walk.path(start, end)
        assert found, (a, b)
        distance, line = found
        assert all(abs(v.z - w.z) <= 0.45 for v, w in itertools.pairwise(line))
        if b == "Treppe unten":
            assert distance < 21 and min(p.x for p in line) < -14
        report[a + " bis " + b] = round(distance, 2)
    # Horizontal sight rays across all four metres of both approach lanes, including debris.
    for a in (60, 180):
        for i in range(-10, 11):
            for h in (0.18, 0.75, 1.8, 3.98):
                t = i * 0.199
                assert walk.sees(hoch.polar(0, a, h, t), hoch.polar(23, a, h, t)), (a, t, h)
    for a, h in ((60, 0), (75, 6), (180, 0)):
        for t in (-1.99, 0, 1.99):
            for z in (0.1, 2, 4.0):
                assert walk.sees(hoch.polar(20.8, a, h + z, t), hoch.polar(23, a, h + z, t)), (a, t, z)
    return report


def export(prefix, folder, kit_data, mats, layout):
    directory = Path(common.EXPORT) / folder
    directory.mkdir(parents=True, exist_ok=True)
    levels = [kit.create(kit_data, mats, i) for i in range(3)]
    result = {}
    for key in kit_data:
        name = f"SM_{prefix}_{key}"
        lods = [parts[key][0] for parts in levels]
        hulls = levels[0][key][1]
        assert hulls, key
        file = directory / (name + ".fbx")
        size = common.export_fbx(str(file), name, lods, hulls)
        verify_fbx(file, name, lods, hulls)
        assert size < 50_000_000
        result[key] = {"dreiecke": [common.triangles(lod) for lod in lods], "kollision": len(hulls), "bytes": size}
    placements = []
    for key, pos, angles in layout:
        mat = kit.pose(pos, angles)
        x, y, z = mat.to_euler("XYZ")
        placements.append(
            {
                "mesh": f"SM_{prefix}_{key}",
                "cm": [round(pos[0] * 100, 3), round(-pos[1] * 100, 3), round(pos[2] * 100, 3)],
                "pitch": round(-math.degrees(y), 5),
                "yaw": round(-math.degrees(z), 5),
                "roll": round(math.degrees(x), 5),
            }
        )
    if prefix == "Hoch":
        machine.check_sweep(levels[0])
        placements = fixtures.update(machine.manifest(placements))
    common.write_json(directory / ("hof.json" if prefix == "Hoch" else "teile.json"), placements)
    metrics = {
        "teile": result,
        "bytes": sum(o["bytes"] for o in result.values()),
        "instanzen": len(layout),
        "hof_dreiecke": [sum(result[key]["dreiecke"][i] for key, _, _ in layout) for i in range(3)],
    }
    if prefix == "Hoch":
        metrics["laufwege_m"] = check_hof(levels[0], layout)
    common.write_json(Path(common.NOTES) / ("messwerte-" + folder + ".json"), metrics)
    print("TOTAL", {k: v for k, v in metrics.items() if k != "teile"})
    return levels[0]


def save(scene, name):
    scene.render.filepath = "//"
    scene.render.engine = "CYCLES"
    scene.view_settings.look = "AgX - Medium High Contrast"
    path = Path(__file__).with_name(name + ".blend")
    for screen in bpy.data.screens:
        for area in screen.areas:
            for space in area.spaces:
                if space.type == "FILE_BROWSER" and space.params:
                    # Clear the unused tail of the fixed-size field, too.
                    space.params.directory = b"/" * 512
                    space.params.directory = b"//"
    finish.prepare_save()
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(path), compress=False)
    assert os.fsencode(Path.home()) not in path.read_bytes()
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False)
    for img in bpy.data.images:
        if img.source == "FILE" and img.filepath:
            assert img.filepath.startswith("//../export/world/fotos/") and img.size[0] == img.size[1] and img.size[0] in (256, 512, 1024), (
                img.filepath
            )
    assert bpy.context.scene.camera and len(bpy.context.scene.objects) > 1


if __name__ == "__main__":
    scene = common.reset()
    mats = kit.materials()
    layout = list(hoch.courtyard())
    parts = export("Hoch", "hochkultur", hoch.KIT, mats, layout)
    kit.place(parts, layout)
    directory = Path(common.EXPORT) / "hochkultur"
    finish.write_recipes(directory, mats, surfaces.maps(directory, kit.PALETTE))
    lighting(scene, mats)
    fixtures.preview(json.loads((Path(common.EXPORT) / "hochkultur/hof.json").read_text()))
    common.camera(scene, *CAMERA)
    save(scene, "hochkultur")
    machine.verify_turns(bpy.context.scene)
