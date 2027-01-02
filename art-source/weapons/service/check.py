"""Check exported poses, materials, rigid modules, pickup and Spare's actual gloves."""

import sys, json, importlib
from pathlib import Path
import bpy
import numpy as np
from mathutils import Matrix

here = Path(__file__).resolve().parent
src = here.parents[1]
sys.path[:0] = [str(here), str(here.parent), str(src / "lib"), str(src / "soldiers")]
from check_ground import import_fbx
import blkit as bk, fit, rigkit

slug, folder, *_ = sys.argv[sys.argv.index("--") + 1 :]
config = importlib.import_module(slug)
name = config.name
base = Path(folder)
root = base / slug
spec = json.loads((root / (name + ".json")).read_text())
bpy.ops.wm.open_mainfile(filepath=str(base / (slug + ".blend")))
scene = bpy.context.scene
arm = bpy.data.objects["Armature"]
report = {}
assert all(
    img.packed_file for img in bpy.data.images if img.source == "FILE" and img.users
)
sockets = spec["ue_reference_sockets"]
assert set(sockets) >= {
    "Grip_R",
    "Foregrip_L",
    "Stock",
    "Muzzle",
    "Eject",
    "Sight",
    "Magazine",
    "MagTarget",
    "Charm",
    "Seal",
}
for key, entry in sockets.items():
    marker = scene.objects[key]
    assert marker.parent_bone == entry["bone"]
for key, n in spec["clips"].items():
    rigkit.play(arm, bpy.data.actions[key])
    for i in range(n):
        scene.frame_set(i)
        for k, entry in sockets.items():
            b = arm.pose.bones[entry["bone"]]
            neutral = (
                b.bone.matrix_local
                @ b.matrix.inverted()
                @ scene.objects[k].matrix_world
            )
            assert np.max(abs(np.array(neutral - fit.decode(entry)))) < 0.001
assert (
    abs(
        spec["animation"]["events_seconds"]["Reload"]["insert"]
        - config.reload * config.insert
    )
    < 1e-6
)
assert spec["magazine"] == spec["ammo"]["capacity"]
assert (
    bpy.data.materials[spec["ammo"]["material"]]
    .node_tree.nodes["Fill"]
    .outputs[0]
    .is_linked
)
scene = bk.reset()
soldier, body = fit.load_spare()
pose, gun, _, reach = fit.solve(spec)
fit.apply(soldier, pose)
graph = bpy.context.evaluated_depsgraph_get()
regions = [
    fit.geometry(o.evaluated_get(graph), space=gun.inverted() @ o.matrix_world)
    for o in body
]
report["reach_and_limit_cm"] = reach
box = spec["pickup_collision"]
assert box["mode"] == "QueryOnly" and box["overlap"] == "Pawn"
hit = {}
geometry = {}
levels = []
for i, (lod, parts) in enumerate(spec["lods"].items()):
    suffix = "" if i == 0 else "_" + lod
    rig, objs = import_fbx(root / ("SK_" + name + suffix + ".fbx"))
    assert set(rig.data.bones.keys()) == set(config.heads)
    assert {ob.name: bk.tris(ob) for ob in objs} == parts
    assert len(objs) == len(config.parts) + 1
    level = {}
    levels.append(level)
    for ob in objs:
        p = np.array([v.co[:] for v in ob.data.vertices])
        assert np.isfinite(p).all()
        assert np.all(abs(p * [1, -1, 1] - box["center_cm"]) <= box["half_extents_cm"])
        if ob.name.startswith("Ammo_"):
            assert bk.tris(ob) == 4
            uv = ob.data.uv_layers[0].data
            assert sorted(round(l.uv.x) for l in uv) == [0] * 4 + [1] * 4
            bone = "root"
        else:
            assert (
                ob.data.color_attributes.get("Contact")
                and ob.data.uv_layers.get("Stock")
                and ob.data.uv_layers.get("Scuffs")
            )
            bone = next(
                k for k, n in spec["meshes_by_bone"].items() if n + suffix == ob.name
            )
        assert all(
            len(v.groups) == 1
            and v.groups[0].weight > 0.9999
            and ob.vertex_groups[v.groups[0].group].name == bone
            for v in ob.data.vertices
        )
        if "story_switch" in spec and bone == "stock":
            tag = spec["story_switch"]["material"]
            faces = [
                f
                for f in ob.data.polygons
                if ob.data.materials[f.material_index].name.split(".")[0] == tag
            ]
            assert faces, lod
            vertices = np.array(
                [ob.data.vertices[v].co[:] for f in faces for v in f.vertices]
            )
            assert np.ptp(vertices[:, 2]) > 1.5 and np.ptp(vertices[:, 0]) < 0.9
            report.setdefault("eighth_faces", {})[lod] = len(faces)
        geom = fit.geometry(ob)
        level[bone if not ob.name.startswith("Ammo_") else "display"] = (ob, geom)
        overlaps = sum(len(region.overlap(geom)) for region in regions)
        if overlaps:
            hit[ob.name] = overlaps
        if not i:
            geometry[ob.name] = geom
            if "payload" in sockets:
                center = np.array(spec["drone_plate_center_cm"])
                r = np.array(spec["drone_plate_cm"]) / 2
                if np.any((abs(p - center) < r).all(1)):
                    report.setdefault("watchbill_plate_penetration_cm", {})[ob.name] = (
                        round(float(p[:, 2].max() - (center - r)[2]), 4)
                    )
print("contacts", hit, report, flush=True)
assert not hit, hit
report["aim_intersections"] = hit
if "pump_travel_cm" in spec:
    # The hand follows the moving fore-end. Include the exact turn-around between frames.
    offsets = {-spec["pump_travel_cm"]}
    for clip, n in spec["clips"].items():
        offsets.update(
            config.frame(i / 30, clip)["bolt"].translation.x for i in range(n)
        )
    for dx in sorted(offsets):
        if not dx:
            continue
        moving_pose, _, _, moving_reach = fit.solve(spec, dx)
        fit.apply(soldier, moving_pose)
        graph = bpy.context.evaluated_depsgraph_get()
        posed = [
            fit.geometry(o.evaluated_get(graph), space=gun.inverted() @ o.matrix_world)
            for o in body
        ]
        if dx == min(offsets):
            report["pump_reach_and_limit_cm"] = moving_reach
        for level in levels:
            pump = fit.geometry(level["bolt"][0], space=Matrix.Translation((dx, 0, 0)))
            assert not pump.overlap(level["magazine"][1]), dx
            for bone, (ob, rest) in level.items():
                tree = pump if bone == "bolt" else rest
                assert not any(tree.overlap(region) for region in posed), (ob.name, dx)
    report["pump_positions_checked"] = len(offsets)
    report["pump_intersections"] = {}
    # While the trigger or cassette moves, the pump stays forward.
    for clip, n in spec["clips"].items():
        for i in range(n):
            matrices = config.frame(i / 30, clip)
            for bone in ("magazine", "trigger"):
                if matrices[bone] == Matrix.Identity(4):
                    continue
                assert matrices["bolt"] == Matrix.Identity(4)
                for level in levels:
                    ob = level[bone][0]
                    moving = fit.geometry(ob, space=matrices[bone])
                    assert not moving.overlap(level["bolt"][1]), (ob.name, i)
                    assert not any(moving.overlap(r) for r in regions), (ob.name, i)
report["socket_surface_cm"] = {}
for key in ("Stock", "Foregrip_L", "Sight", "Magazine", "MagTarget", "Seal", "Charm"):
    point = fit.decode(sockets[key]).translation
    delta = min(tree.find_nearest(point)[3] for tree in geometry.values())
    report["socket_surface_cm"][key] = round(delta, 5)
    assert delta < 0.03, (key, delta)
if "payload" in sockets:
    assert sockets["payload"]["position_cm"] == [1, 0, 14]
    report["ground_clearance_at_rest_cm"] = round(
        44 - 14 + spec["ue_bounds_cm"]["min"][2], 3
    )
    report["ground_clearance_on_exchange_cm"] = round(
        report["ground_clearance_at_rest_cm"]
        + config.frame(config.events["Reload"]["exchange"], "Reload")[
            "magazine"
        ].translation.z,
        3,
    )
for key, n in spec["clips"].items():
    rig, meshes = import_fbx(root / f"AS_{name}_{key}.fbx")
    assert not meshes
    assert set(rig.data.bones.keys()) == set(config.heads)
    action = rig.animation_data.action
    start, stop = map(round, action.frame_range)
    assert stop - start + 1 == n
    worst = 0
    for f in range(n):
        scene.frame_set(start + f)
        expected = config.frame(f / 30, key)
        for b in rig.pose.bones:
            actual = b.matrix @ b.bone.matrix_local.inverted()
            err = float(np.max(abs(np.array(actual - expected[b.name]))))
            worst = max(worst, err)
    print("action", key, n, worst)
    assert worst < 0.002
    report[key] = dict(frames=n, max_matrix_delta=worst)
assert {f.name: f.stat().st_size for f in root.glob("*.fbx")} == spec["files_bytes"]
report["verified_lods"] = len(spec["lods"])
report["pickup_contains_rest_mesh"] = True
(root / "checks.json").write_text(json.dumps(report, indent=2) + "\n")
print("PASS", name, report)
