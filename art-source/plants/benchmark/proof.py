"""Render the two near crowns from the same camera. Read masked geometry from FBX."""

from pathlib import Path
import bpy, sys
from mathutils import Vector

src = Path(__file__).resolve().parents[1]
folder = src.parent / "export/plants/benchmark"
cache = Path(sys.argv[-1])
bpy.ops.wm.open_mainfile(filepath=str(src / "shore/Ufer.blend"), load_ui=False)
sc = bpy.context.scene
tree = next(o for o in sc.objects if o.name.startswith("SM_Nah_Hohlstamm"))
original = [
    ob for ob in tree.children if ob.name.startswith(("SM_Nah_Laub", "SM_Nah_Ast"))
]
exec((src / "benchmark/read_crown.py").read_text())
m = read_crown(folder, original[0].data.materials[0])
ob = bpy.data.objects.new("Wald", m)
sc.collection.objects.link(ob)
ob.parent = tree
target = tree.matrix_world @ Vector((162, 0, 1380))
sc.camera.location = target + Vector((125, -124, -347))
sc.camera.rotation_euler = (
    (target - sc.camera.location).to_track_quat("-Z", "Y").to_euler()
)
sc.camera.data.lens = 17
sc.render.resolution_x, sc.render.resolution_y = 920, 720
sc.cycles.samples = 16
sc.cycles.transparent_max_bounces = 64
for mode in ("Wald", "Dicht"):
    ob.hide_render = mode == "Dicht"
    for obj in original:
        obj.hide_render = not ob.hide_render
    sc.render.filepath = str(cache / (mode + ".png"))
    bpy.ops.render.render(write_still=True)
