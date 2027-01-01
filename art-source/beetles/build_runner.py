"""Builds the finished runner: textures, skeletal mesh with detail levels, clips, torn-off parts, .blend.

blender -b --factory-startup -P build_runner.py -- EXPORT_DIR BLEND_FILE
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import bpy
import numpy as np
from mathutils import Matrix

import blkit as bk
import family
import motion
import rigkit
import runner

out, blend = sys.argv[sys.argv.index("--") + 1:][:2]
os.makedirs(out, exist_ok=True)
NAME = "Beetle_Runner"
LODS = [(1.0, None), (0.55, 11000), (0.55, 4500), (0.55, 1400)]  # detail factor, triangle target


def decimate(ob, target):
    have = bk.tris(ob)
    if target and have > target:
        m = ob.modifiers.new("d", "DECIMATE")
        m.ratio = target / have
        m.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = ob
        bpy.ops.object.modifier_move_to_index(modifier="d", index=0)
        bpy.ops.object.modifier_apply(modifier="d")


def limit_weights(ob, n=4):
    for v in ob.data.vertices:
        g = sorted(((x.weight, x.group) for x in v.groups), reverse=True)
        keep, s = g[:n], sum(w for w, _ in g[:n])
        for w, i in g[n:]:
            ob.vertex_groups[i].remove([v.index])
        for w, i in keep:
            ob.vertex_groups[i].add([v.index], w / s, "REPLACE")


def fbx(path, objs, kind, anim=False):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types=kind, apply_unit_scale=True, global_scale=1.0,
                             apply_scale_options="FBX_SCALE_NONE", axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE",
                             use_mesh_modifiers=False, add_leaf_bones=False, primary_bone_axis="Y", secondary_bone_axis="X",
                             use_armature_deform_only=False, bake_anim=anim, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, path_mode="STRIP", embed_textures=False)


scene = bk.reset()
B = runner.build(1.0)
rects, scale = family.layout(list(B.charts.values()))
im = family.textures(B, rects, scale)
for k, i in im.items():
    if k == "N":  # Unreal expects the green channel pointing down
        a = np.empty(len(i.pixels), np.float32)
        i.pixels.foreach_get(a)
        a[1::4] = 1 - a[1::4]
        d = bpy.data.images.new("beetle_N_dx", *i.size, alpha=False)
        d.colorspace_settings.name = "Non-Color"
        d.pixels.foreach_set(a)
        family.save_image(d, os.path.join(out, "T_Beetle_N.png"))
        bpy.data.images.remove(d)
    else:
        family.save_image(i, os.path.join(out, f"T_Beetle_{k}.png"))
mat = family.material(im)
skel = runner.skeleton()
arm = rigkit.armature(skel)
report = {"lods": {}, "clips": {}, "parts": {}, "bones": len(skel), "texel_per_cm": round(scale, 2)}

lods = []
for i, (q, target) in enumerate(LODS):
    b = B if i == 0 else runner.build(q)
    for p in b.pieces:  # charts keep the layout of the full-detail model
        p.chart = b.charts[p.chart.name]
    ob = bk.to_object(f"SK_{NAME}_LOD{i}", b.pieces, [mat], rects, by_mat=False)
    decimate(ob, target)
    limit_weights(ob)
    rigkit.bind(ob, arm)
    lods.append(ob)
    report["lods"][f"LOD{i}"] = {"triangles": bk.tris(ob), "vertices": len(ob.data.vertices)}
    fbx(os.path.join(out, f"SK_{NAME}{'' if i == 0 else f'_LOD{i}'}.fbx"), [arm, ob], {"ARMATURE", "MESH"})

G = runner.build(0.75)
for g in sorted({p.group for p in G.pieces if p.group.endswith(("_leg_l", "_leg_r")) or p.group.startswith("vane_")}):
    ob = bk.to_object(f"SM_{NAME}_{g}", [p for p in G.pieces if p.group == g], [mat], rects, by_mat=False)
    ob.vertex_groups.clear()
    piv = skel[g if g.startswith("vane") else g.replace("_leg_", "_femur_")][0]
    ob.data.transform(Matrix.Translation([-x for x in piv]))
    fbx(os.path.join(out, ob.name + ".fbx"), [ob], {"MESH"})
    report["parts"][g] = {"triangles": bk.tris(ob), "pivot_cm": [round(float(x), 1) for x in piv]}
    ob.location = piv
    ob.hide_render = True
    ob.hide_set(True)

C = motion.clips()
for n, c in C.items():
    act = rigkit.action(arm, n, motion.bake(skel, c), c[2])
    rigkit.play(arm, act)
    scene.frame_start, scene.frame_end = 0, c[1]
    fbx(os.path.join(out, f"AS_{NAME}_{n}.fbx"), [arm], {"ARMATURE"}, True)
    report["clips"][n] = {"frames": c[1], "loop": c[2], "speed_cm_s": round(c[3]), "note": c[4]}
report["files_bytes"] = {f: os.path.getsize(os.path.join(out, f)) for f in sorted(os.listdir(out)) if f.endswith((".fbx", ".png"))}
json.dump(report, open(os.path.join(out, f"{NAME}.json"), "w"), indent=1)

for o in lods[1:]:
    o.hide_render = True
    o.hide_set(True)
for i in im.values():
    i.pack()
    i.filepath_raw = "//" + i.name + ".png"
rigkit.play(arm, bpy.data.actions["Idle"])
scene.frame_start, scene.frame_end = 0, 60
# write the data only: window settings would carry the private home folder into the file
bpy.data.libraries.write(blend, {scene, *bpy.data.actions}, path_remap="NONE", fake_user=True, compress=True)
print("REPORT", json.dumps({k: report[k] for k in ("lods", "parts", "clips")}))
