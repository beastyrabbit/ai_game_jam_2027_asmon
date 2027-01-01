"""Build the common atlas and runner. Add --family to export siblings alongside it.

blender -b --factory-startup -P build_runner.py -- EXPORT_DIR BLEND_FILE --family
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
import variants
from delivery import fbx, decimate, limit_weights
import rigkit
import runner
from check_ground import check_export

out, blend = sys.argv[sys.argv.index("--") + 1 :][:2]
os.makedirs(out, exist_ok=True)
LODS = [(1.0, None), (0.55, 11000), (0.55, 4500), (0.55, 1400)]  # detail factor, triangle target


def household():
    """Lay out unique surfaces once. Space bodies apart for the contact-shadow bake."""
    from meshkit import Piece

    all_pieces = runner.Builder(1.0)
    for index, kind in enumerate(variants.SIZES):
        animal = variants.build(kind)
        for part in animal.pieces:
            all_pieces.charts.setdefault(part.chart.name, part.chart)
            all_pieces.pieces.append(
                Piece(part.chart, part.P + [index * 420, 0, 0], part.weights, part.mirrored, part.group)
            )
    return all_pieces


scene = bk.reset()
family.texkit.PAINT.update({m: variants.gate_paint for m in (10, 11, 12)})
B = household()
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
for image in im.values():
    image.pack()
    image.filepath_raw = "//" + image.name + ".png"
    for pack in image.packed_files:
        pack.filepath = image.filepath_raw
scene.render.filepath = "//"


def export(kind, out, blend):
    os.makedirs(out, exist_ok=True)
    NAME = "Beetle_" + kind
    size = variants.SIZES[kind]
    skel = {k: (h * size, t * size, up, parent) for k, (h, t, up, parent) in runner.skeleton().items()}

    arm = rigkit.armature(skel)
    report = {"lods": {}, "clips": {}, "parts": {}, "bones": len(skel), "texel_per_cm": round(scale, 2)}

    lods = []
    for i, (q, target) in enumerate(LODS):
        b = variants.build(kind, q)
        for p in b.pieces:  # charts keep the layout of the full-detail model
            p.P = p.P * size
            if p.chart.name.startswith("valve"):
                # Keep the seam narrower than a pixel, but above the weld tolerance.
                # Otherwise one half drags the opposite lip across the open throat.
                p.P[..., 1] += -0.02 if p.mirrored else 0.02
        ob = bk.to_object(f"SK_{NAME}_LOD{i}", b.pieces, [mat], rects, by_mat=False)
        decimate(ob, target)
        ob.data.validate()
        limit_weights(ob)
        rigkit.bind(ob, arm)
        lods.append(ob)
        report["lods"][f"LOD{i}"] = {"triangles": bk.tris(ob), "vertices": len(ob.data.vertices)}
        fbx(os.path.join(out, f"SK_{NAME}{'' if i == 0 else f'_LOD{i}'}.fbx"), [arm, ob], {"ARMATURE", "MESH"})

    G = variants.build(kind, 0.75)
    for p in G.pieces:
        p.P = p.P * size
    for g in sorted(
        {p.group for p in G.pieces if p.group.endswith(("_leg_l", "_leg_r")) or p.group.startswith("vane_")}
    ):
        ob = bk.to_object(f"SM_{NAME}_{g}", [p for p in G.pieces if p.group == g], [mat], rects, by_mat=False)
        ob.vertex_groups.clear()
        piv = skel[g if g.startswith("vane") else g.replace("_leg_", "_femur_")][0]
        ob.data.transform(Matrix.Translation([-x for x in piv]))
        fbx(os.path.join(out, ob.name + ".fbx"), [ob], {"MESH"})
        report["parts"][g] = {"triangles": bk.tris(ob), "pivot_cm": [round(float(x), 1) for x in piv]}
        ob.location = piv
        ob.hide_render = True
        ob.hide_set(True)

    C = variants.clips(kind)
    for n, c in C.items():
        act = rigkit.action(arm, n, variants.animate(kind, c), c[2], complete=True)
        rigkit.export_action(arm, act, os.path.join(out, f"AS_{NAME}_{n}.fbx"))
        report["clips"][n] = {"frames": c[1], "loop": c[2], "speed_cm_s": round(c[3] * size), "note": c[4]}
    report["additive_local_frame_zero"] = {
        "Blink": ["lid_l", "lid_r"],
        "Snap": ["tusk_l", "tusk_r"] + ([] if kind == "Spitter" else ["jaw"]),
    }
    if kind == "Spitter":
        report["lip_cm_rest"] = [round(x * size, 2) for x in (106.4, 0, 121.8)]
    if kind != "Runner":
        report["textures"] = "../beetle_runner/T_Beetle_{D,N,ORE}.png"
        center = (71, 0, 66) if kind == "Spitter" else (-85, 0, 71)
        report["weak_spot_cm_rest"] = [round(x * size, 2) for x in center]
    report["files_bytes"] = {
        f: os.path.getsize(os.path.join(out, f)) for f in sorted(os.listdir(out)) if f.endswith((".fbx", ".png"))
    }
    json.dump(report, open(os.path.join(out, f"{NAME}.json"), "w"), indent=1)

    for o in lods[1:]:
        o.hide_render = True
        o.hide_set(True)
    rigkit.play(arm, bpy.data.actions["Idle"])
    scene.frame_set(0)
    scene.frame_start, scene.frame_end = 0, C["Idle"][1]
    # write the data only: window settings would carry the private home folder into the file
    bpy.data.libraries.write(blend, {scene, *bpy.data.actions}, path_remap="NONE", fake_user=True, compress=True)
    print("REPORT", json.dumps({k: report[k] for k in ("lods", "parts", "clips")}))


export("Runner", out, blend)
exports = [out]
if "--family" in sys.argv:
    for kind in ("Spitter", "Porter"):
        for o in list(bpy.data.objects):
            bpy.data.objects.remove(o, do_unlink=True)
        for a in list(bpy.data.actions):
            bpy.data.actions.remove(a)
        key = "beetle_" + kind.lower()
        exports.append(os.path.join(os.path.dirname(os.path.abspath(out)), key))
        export(
            kind,
            exports[-1],
            os.path.join(os.path.dirname(blend), key + ".blend"),
        )

# Reimport only after writing every source, as verification clears the scene.
for directory in exports:
    check_export(directory)
