"""Compare the 6f23a2a near FBX and the current delivery under identical lighting."""

import math
import sys
import json
from pathlib import Path
import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib")]
import blkit as bk
import portrait
from check_ground import import_fbx
from kit import SLOTS


def load(root, key, suffix, meta):
    path = root / ("SK_Spare_" + key + suffix + ".fbx")
    stats = meta["parts"][key]["files"][path.name]
    assert stats["bytes"] == path.stat().st_size
    arm, (part,) = import_fbx(path)
    assert bk.tris(part) == stats["triangles"]
    for m in part.material_slots:
        m.material = bpy.data.materials[m.material.name.split(".")[0]]
    return arm, part


def inspect_piece(scene, arm, part, slot, folder, key):
    # Frame the right glove or boot on its own. Leave both legs attached at the belt.
    if slot in ("Gloves", "Boots"):
        bm = bmesh.new()
        bm.from_mesh(part.data)
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.y > 0], context="VERTS")
        bm.to_mesh(part.data)
        bm.free()
    center, diameter = {
        "Helmet": ((3, 0, 179), 44),
        "Chest": ((-2, 0, 137), 114),
        "Gloves": ((1, -48, 114), 57),
        "Legs": ((1, 0, 78), 84),
        "Boots": ((4, -21, 28), 72),
    }[slot]
    pivot = Vector((0, 0, 128))
    scene.render.use_border = False
    scene.render.resolution_x = scene.render.resolution_y = 640
    scene.cycles.samples = 10
    bpy.data.objects["floor"].hide_render = True
    bk.camera(pivot + Vector((360, -112, 62)), pivot, ortho=diameter)
    for i in range(12):
        arm.matrix_world = (
            Matrix.Translation(pivot)
            @ Matrix.Rotation(i * math.tau / 12, 4, "Z")
            @ Matrix.Translation(-Vector(center))
        )
        bpy.context.view_layer.update()
        assert (part.matrix_world @ Vector(center) - pivot).length < 0.001
        bk.shot(str(folder / f"{key}-{i:02}.png"))


def run(old, out):
    for mode, source, root, suffix in [
        ("old", old / "wardrobe.blend", old / "modules", "_LOD1"),
        ("near", HERE / "wardrobe.blend", HERE.parent / "export/spare/modules", ""),
    ]:
        folder = out / mode
        folder.mkdir(parents=True, exist_ok=True)
        meta = json.loads((root / "sizes.json").read_text())
        bpy.ops.wm.open_mainfile(filepath=str(source))
        scene = bpy.context.scene
        for ob in list(scene.objects):
            bpy.data.objects.remove(ob, do_unlink=True)
        portrait.studio((1920, 1080), 16)
        bpy.data.materials["M_Health"].node_tree.nodes["Fill"].outputs[0].default_value = 0.67
        for kind in ("A01", "A05"):
            group = [load(root, kind + "_" + slot, suffix, meta) for slot in SLOTS]
            scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
            scene.cycles.samples = 16
            scene.render.use_border = scene.render.use_crop_to_border = True
            scene.render.border_min_x, scene.render.border_max_x = 0.34375, 0.65625
            scene.render.border_min_y, scene.render.border_max_y = 0.075, 0.925
            bpy.data.objects["floor"].hide_render = False
            target = Vector((0, 0, 97))
            cam = bk.camera(
                target + Vector((1, -0.44, 0.13)).normalized() * 300,
                target,
                lens=18 / math.tan(math.radians(40)),
            )
            assert abs(math.degrees(cam.data.angle_x) - 80) < 0.001
            bk.shot(str(folder / f"{kind}-3m.png"))
            for _, ob in group:
                ob.hide_render = True
            for slot, (arm, ob) in zip(SLOTS, group):
                ob.hide_render = False
                inspect_piece(scene, arm, ob, slot, folder, kind + "_" + slot)
                bpy.data.objects.remove(ob, do_unlink=True)
                bpy.data.objects.remove(arm, do_unlink=True)


run(*(Path(p).resolve() for p in sys.argv[sys.argv.index("--") + 1 :]))
