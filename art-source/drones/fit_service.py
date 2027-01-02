"""Read both delivered FBX sets. Check the socket and service clips in the neutral mount."""

import json
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "lib"))
import blkit as bk
from check_ground import import_fbx

wb, weapon = map(Path, sys.argv[sys.argv.index("--") + 1 :])
craft = json.loads((wb / "Watchbill.json").read_text())
service = json.loads((weapon / "Patience.json").read_text())
offset = np.array(craft["hinges_cm"]["payload"][0]) - service["payload"]
assert np.array_equal(offset, [0, 0, 30])
for name, n in service["files_bytes"].items():
    assert (weapon / name).stat().st_size == n


def geometry(ob):
    m = ob.data
    xyz = np.empty((len(m.vertices), 3), "f")
    m.vertices.foreach_get("co", xyz.ravel())
    world = np.array(ob.matrix_world)
    xyz = xyz @ world[:3, :3].T + world[:3, 3]
    m.calc_loop_triangles()
    faces = np.empty((len(m.loop_triangles), 3), "i")
    m.loop_triangles.foreach_get("vertices", faces.ravel())
    return xyz, faces.tolist()


def tree(xyz, faces):
    return BVHTree.FromPolygons(xyz.tolist(), faces, all_triangles=True)


def check(lod, level):
    scene = bk.reset()
    solids = {}
    hover, _ = import_fbx(wb / craft["clips"]["Hover"]["file"])
    for slot, part in craft["lods"][level]["parts"].items():
        if slot == "Weapon":
            continue
        rig, (model,) = import_fbx(wb / part["file"])
        xyz, faces = geometry(model)
        solids[slot] = (xyz.min(0), xyz.max(0), tree(xyz, faces))
        if slot in ("Frame", "Drive"):
            anim = rig.animation_data_create()
            anim.action = hover.animation_data.action
            anim.action_slot = hover.animation_data.action_slot
            scene.frame_set(round(anim.action.frame_range[0]))
            pts, polys = geometry(
                model.evaluated_get(bpy.context.evaluated_depsgraph_get())
            )
            pts[:, 2] -= 34
            solids[slot + "_hover"] = (pts.min(0), pts.max(0), tree(pts, polys))
    name = "SK_Patience" + ("" if lod == "LOD0" else "_" + lod) + ".fbx"
    arm, models = import_fbx(weapon / name)
    failures = set()
    report = {}
    for clip in ("Rest", "Fire", "Reload"):
        start = end = 0
        if clip != "Rest":
            source, _ = import_fbx(weapon / f"AS_Patience_{clip}.fbx")
            a = arm.animation_data_create()
            a.action = source.animation_data.action
            a.action_slot = source.animation_data.action_slot
            start, end = map(round, a.action.frame_range)
            assert end - start + 1 == service["clips"][clip]
        count = 2 * (end - start) + 1
        floor = 1e3
        for frame in np.linspace(start, end, count):
            scene.frame_set(int(frame), subframe=frame % 1)
            graph = bpy.context.evaluated_depsgraph_get()
            for model in models:
                xyz, faces = geometry(model.evaluated_get(graph))
                xyz += offset
                lo, hi = xyz.min(0), xyz.max(0)
                floor = min(floor, lo[2])
                for slot, (lower, upper, body) in solids.items():
                    if not ((lo > upper).any() or (hi < lower).any()) and body.overlap(
                        tree(xyz, faces)
                    ):
                        failures.add((slot, model.name))
        report[clip] = {"samples": count, "lowest_z_cm": round(float(floor), 3)}
        print(lod, clip, report[clip], failures, flush=True)
    assert not failures, failures
    assert report["Rest"]["lowest_z_cm"] > 10 and report["Fire"]["lowest_z_cm"] > 10
    assert report["Reload"]["lowest_z_cm"] + 34 > 15
    return report


result = {
    level: {lod: check(lod, level) for lod in craft["lods"]} for level in craft["lods"]
}
budget = {}
for level, lod, limit in [("LOD0", "LOD1", 40000), ("LOD1", "LOD2", 14000)]:
    body = craft["lods"][level]
    total = (
        body["triangles"]
        - body["parts"]["Weapon"]["triangles"]
        + service["triangles"][lod]
    )
    assert total <= limit
    budget[level] = {"patience": lod, "triangles": total}
(wb / "PatienceFit.json").write_text(
    json.dumps(
        {
            "source": "ce823c74",
            "socket": "payload",
            "origin_cm": offset.tolist(),
            "reload": "hover_only",
            "hover_lift_cm": 34,
            "neutral_mount": result,
            "replace_slot": "Weapon",
            "levels": budget,
            "LOD2": "use_baked_weapon_only",
        },
        indent=2,
    )
    + "\n"
)
