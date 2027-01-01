"""Reimport every part and clip. Check rigid weights, floor and joint clearance."""

import json
import sys
from itertools import combinations
from pathlib import Path

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(here), str(here.parent / "lib"), str(here.parent / "drone")]
import blkit as bk
import flight
from check_ground import import_fbx

out = Path(sys.argv[sys.argv.index("--") + 1])
airframe = flight.select(sys.argv)
pilot = airframe is flight.airframe
title = "Watchbill" if pilot else airframe.title
data = json.loads((out / (title + ".json")).read_text())
bones = data["hinges_cm"]
samples = {}


def skeleton(rig):
    assert set(rig.data.bones.keys()) == set(bones), rig.name
    for b in rig.data.bones:
        center, parent = bones[b.name]
        assert (b.parent.name if b.parent else None) == parent
        assert np.linalg.norm(np.array(b.head_local) - center) < 0.002, (
            b.name,
            b.head_local,
            center,
        )


def geometry(obj, record):
    m = obj.data
    assert bk.tris(obj) == record["triangles"], (
        obj.name,
        bk.tris(obj),
        record["triangles"],
    )
    assert m.uv_layers.get("Stock") and m.color_attributes.get(
        "SkyColor" if record["file"].startswith("SM_") else "Wear"
    ), obj.name
    points = np.array([v.co[:] for v in m.vertices])
    assert np.isfinite(points).all()
    bounds = np.array([points.min(0), points.max(0)])
    assert np.max(abs(bounds - record["bounds_cm"])) < 0.002, (
        obj.name,
        bounds,
        record["bounds_cm"],
    )
    return points


def parts(level):
    bk.reset()
    groups = {}
    for slot, record in level["parts"].items():
        rig, (obj,) = import_fbx(out / record["file"])
        skeleton(rig)
        xyz = geometry(obj, record)
        m = obj.data
        names = [mat.name.split(".")[0] for mat in m.materials]
        assert names == record["materials"], (slot, names, record["materials"])
        keys = []
        for v in m.vertices:
            assert len(v.groups) == 1 and v.groups[0].weight > 0.999
            key = obj.vertex_groups[v.groups[0].group].name
            assert key in attachments[slot]["bones"]
            keys.append(key)
        keys = np.array(keys)
        m.calc_loop_triangles()
        faces = np.array([t.vertices[:] for t in m.loop_triangles])
        assert (keys[faces] == keys[faces[:, :1]]).all()
        for key in set(keys):
            indices = faces[keys[faces[:, 0]] == key]
            unique, remap = np.unique(indices, return_inverse=True)
            groups[str(key)] = (xyz[unique], remap.reshape(-1, 3).tolist())
    assert set(groups) == set(bones) - {"root"}, set(bones) - set(groups)
    return groups


def motions():
    # One common skeleton across every module and all three levels.
    bk.reset()
    scene = bpy.context.scene
    animated = {}
    rig, _ = import_fbx(out / data["lods"]["LOD0"]["parts"]["Frame"]["file"])
    rig.data.pose_position = "POSE"
    for name, clip in data["clips"].items():
        source, meshes = import_fbx(out / clip["file"])
        assert not meshes
        skeleton(source)
        animation = rig.animation_data_create()
        animation.action = source.animation_data.action
        animation.action_slot = source.animation_data.action_slot
        start, end = map(round, rig.animation_data.action.frame_range)
        assert end - start + 1 == clip["frames"]
        frames = []
        for f in np.linspace(start, end, 1 + 2 * (end - start)):
            scene.frame_set(int(f), subframe=f % 1)
            t = (f - start) / (end - start)
            graph = bpy.context.evaluated_depsgraph_get()
            evaluated = rig.evaluated_get(graph)
            pose = {
                b.name: np.array(b.matrix @ b.bone.matrix_local.inverted())
                for b in evaluated.pose.bones
            }
            if f % 1 == 0:
                for k, expected in airframe.pose(name, t, bones).items():
                    assert abs(pose[k] - expected).max() < 0.003, (
                        name,
                        f,
                        k,
                        abs(pose[k] - expected).max(),
                    )
            frames.append(pose)
        animated[name] = frames
    for key in bones:
        base = animated["Hover"][0][key]
        for name, idx in [
            ("Hover", -1),
            ("Brake", -1),
            ("Brake", 0),
            ("Bank", 0),
            ("Bank", -1),
            ("Takeoff", -1),
            ("Land", 0),
        ]:
            assert abs(animated[name][idx][key] - base).max() < 0.003, (name, key)
        assert (
            abs(animated["Takeoff"][0][key] - animated["Land"][-1][key]).max() < 0.003
        )
    return animated


def collide(groups, animated):
    fixed = {}
    moving = {
        k
        for k in groups
        if k.startswith(("flap_", "strut_") if pilot else airframe.moving)
    }
    assert moving
    pairs = [
        (a, b) for a, b in combinations(sorted(groups), 2) if a in moving or b in moving
    ]
    events = {}
    for name, frames in animated.items():
        floor, weapon = 1e3, 1e3
        for i, pose in enumerate(frames):
            inv = np.linalg.inv(pose["chassis"])
            boxes = {}
            trees = {}
            for key, (xyz, fs) in groups.items():
                m = pose[key]
                z = (xyz @ m[2, :3] + m[2, 3]).min()
                floor = min(floor, z)
                if key == "payload":
                    weapon = min(weapon, z)
                if key not in moving:
                    if key not in fixed:
                        fixed[key] = (
                            xyz.min(0),
                            xyz.max(0),
                            BVHTree.FromPolygons(xyz.tolist(), fs, all_triangles=True),
                        )
                    boxes[key] = fixed[key][:2]
                    trees[key] = fixed[key][2]
                else:
                    transform = inv @ m
                    pts = xyz @ transform[:3, :3].T + transform[:3, 3]
                    boxes[key] = (pts.min(0), pts.max(0))
                    trees[key] = BVHTree.FromPolygons(
                        pts.tolist(), fs, all_triangles=True
                    )
            for a, b in pairs:
                if (boxes[a][1] < boxes[b][0]).any() or (
                    boxes[b][1] < boxes[a][0]
                ).any():
                    continue
                if trees[a].overlap(trees[b]):
                    events.setdefault((a, b), (name, i))
            if i == 0 and name == "Takeoff" or i == len(frames) - 1 and name == "Land":
                assert any(
                    k.startswith("strut" if pilot else airframe.contact) for k in groups
                )
                assert all(
                    abs((xyz @ pose[k][2, :3] + pose[k][2, 3]).min()) < 0.05
                    for k, (xyz, _) in groups.items()
                    if k.startswith("strut" if pilot else airframe.contact)
                ), name
        print(name, len(frames), round(floor, 4), flush=True)
        assert floor >= -0.01 and (not pilot or weapon > 10), (name, floor, weapon)
        samples[name] = {
            "samples": len(frames),
            "floor_cm": round(float(floor), 3),
            **({"weapon_cm": round(float(weapon), 3)} if pilot else {}),
        }
    assert not events, events
    return samples.copy()


if "skeleton_from" in data:
    base = json.loads((out / data["skeleton_from"]).read_text())
    assert base["hinges_cm"] == bones
    assert {c["file"] for c in data["clips"].values()} == {
        "../" + base["name"] + "/" + c["file"] for c in base["clips"].values()
    }
assert data["clips"].keys() == flight.airframe.clips.keys()
attachments = {item["slot"]: item for item in data["attachments"]}
assert data["leader"] in attachments
assert {slot: item["id"] for slot, item in attachments.items()} == airframe.parts
assert sorted(k for item in attachments.values() for k in item["bones"]) == sorted(
    set(bones) - {"root"}
)
assert all(
    level["parts"].keys() == attachments.keys() for level in data["lods"].values()
)
assert {p.name for p in out.glob("*.fbx")} == set(data["fbx_bytes"])
for file, size in data["fbx_bytes"].items():
    assert (out / file).stat().st_size == size
for volume in data["collision"]["boxes"]:
    assert volume["bone"] in bones and min(volume["size_cm"]) > 0
for key in ("sky", "sky_empty"):
    if key not in data:
        continue
    bk.reset()
    bpy.ops.import_scene.fbx(filepath=str(out / data[key]["file"]))
    sky = next(ob for ob in bpy.context.scene.objects if ob.type == "MESH")
    assert len(sky.data.materials) == 1 and sky.data.materials[0].name == "M_DCH_Sky"
    geometry(sky, data[key])
moves = motions()
results = {}
for name, level in data["lods"].items():
    print(name, flush=True)
    results[name] = collide(parts(level), moves)
(out / "checks.json").write_text(json.dumps(results, indent=2) + "\n")
