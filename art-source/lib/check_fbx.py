"""Reads every FBX of a folder back in and checks scale, axes, bones and weights.

blender -b --factory-startup -P check_fbx.py -- DIR
"""
import glob
import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_ground import check_export

d = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
bad = 0
for f in sorted(glob.glob(os.path.join(d, "*.fbx"))):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.fbx(filepath=f)
    o = bpy.context.scene.objects
    arm = [x for x in o if x.type == "ARMATURE"]
    me = [x for x in o if x.type == "MESH"]
    line = os.path.basename(f)
    for m in me:
        v = [m.matrix_world @ x.co for x in m.data.vertices]
        b = [(round(min(p[i] for p in v)), round(max(p[i] for p in v))) for i in range(3)]
        t = sum(len(p.vertices) - 2 for p in m.data.polygons)
        line += f" | {t} tris, cm x{b[0]} y{b[1]} z{b[2]}, {len(m.data.materials)} material"
        if arm:
            free = sum(1 for x in m.data.vertices if not x.groups)
            most = max(len(x.groups) for x in m.data.vertices)
            line += f", {free} loose vertices, max {most} bones"
            bad += free > 0 or most > 4
    for a in arm:
        roots = [x.name for x in a.data.bones if not x.parent]
        act = a.animation_data.action if a.animation_data else None
        line += f" | {len(a.data.bones)} bones, root {roots}, scale {[round(x, 4) for x in a.matrix_world.to_scale()]}"
        if act:
            line += f", frames {tuple(round(x) for x in act.frame_range)}"
        bad += roots != ["root"]
    print("FBX", line)
if bad:
    raise ValueError(f"{bad} invalid meshes or skeletons")
check_export(d)
print("PROBLEMS", bad)
