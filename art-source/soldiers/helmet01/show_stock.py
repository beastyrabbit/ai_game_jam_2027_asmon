"""Reassemble five FBX files for Cycles, with the original camera and lights."""

from pathlib import Path
import sys, json
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1] / "lib")]
import lighting, blkit as bk

args = sys.argv[sys.argv.index("--") + 1 :]
root, out = [Path(x).resolve() for x in args[:2]]
quick = "quick" in args
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.open_mainfile(
    filepath=str((root if (root / "Stock01.blend").exists() else HERE) / "Stock01.blend")
)
scene = bpy.context.scene
for o in list(scene.objects):
    bpy.data.objects.remove(o, do_unlink=True)
parts = {}
for key, entry in json.loads((root / "Stock01.json").read_text())["files"].items():
    bpy.ops.import_scene.fbx(filepath=str(root / (key + ".fbx")))
    (o,) = [o for o in bpy.context.selected_objects if o.type == "MESH"]
    for i, name in enumerate(entry["materials"]):
        mat = bpy.data.materials[name]
        for n in mat.node_tree.nodes:
            if n.type == "TEX_IMAGE":
                assert n.image and n.image.packed_file
        o.data.materials[i] = mat
    o.location = entry["position_cm"]
    parts[key] = o
focus = Vector((2, 0, 179.1))
lighting.studio(scene, focus, quick)
for name, offset in [
    ("hero", (1, -0.60, 0.31)),
    ("face", (1, 0, 0.04)),
    ("side", (0.1, -1, 0.17)),
    ("rear", (-1, -0.8, 0.46)),
    ("parts", (1, -0.33, 0.11)),
]:
    if quick and name not in ("hero", "side", "parts"):
        continue
    distance = 123
    if name == "parts":
        # Keep each piece at its own scale in a separated projection.
        centers = {
            "SK_Spare_A01_Helmet": (0, 13),
            "SM_H01_Visor": (0, -12),
            "SM_H01_Filter_L": (-23, -10),
            "SM_H01_Filter_R": (23, -10),
            "SM_H01_Chin": (0, -23),
        }
        cam = bk.camera(focus + Vector(offset).normalized() * 260, focus, ortho=68)
        basis = cam.rotation_euler.to_matrix()
        bpy.context.view_layer.update()
        for key, o in parts.items():
            pos = sum((o.matrix_world @ Vector(pt) for pt in o.bound_box), Vector()) / 8
            x, y = centers[key]
            o.location += focus + basis @ Vector((x, y, 0)) - pos
        bk.shot(str(out / (name + ".png")))
        continue
    bk.camera(focus + Vector(offset).normalized() * distance, focus, lens=96)
    bk.shot(str(out / (name + ".png")))
