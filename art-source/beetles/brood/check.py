"""Locate actual triangle intersections in evaluated skinned meshes."""

from pathlib import Path
import sys, itertools, json
from collections import defaultdict
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parents[1] / "lib")]
from check_ground import import_fbx
import blkit as bk

out = Path(sys.argv[sys.argv.index("--") + 1])
meta = json.loads((out / "Silk03.json").read_text())
assert meta["clip"]["frames"] == 61
scene = bk.reset()
groups = {}
objects = []
for part, item in meta["parts"].items():
    rig, (obj,) = import_fbx(out / ("SK_Silk_" + part + ".fbx"))
    objects.append(obj)
    assert bk.tris(obj) == item["triangles"]
    assert obj.data.color_attributes.get("Wear") and obj.data.uv_layers.get("Stock")
    assert set(rig.data.bones.keys()) == set(meta["hinges_cm"])
    for name, p in meta["hinges_cm"].items():
        assert np.linalg.norm(np.array(rig.data.bones[name].head_local) - p) < 0.002
    d = defaultdict(list)
    names = [g.name for g in obj.vertex_groups]
    obj.data.calc_loop_triangles()
    owner = [
        names[max(v.groups, key=lambda g: g.weight).group] for v in obj.data.vertices
    ]
    for tri in obj.data.loop_triangles:
        (k,) = {owner[i] for i in tri.vertices}
        d[k].append(tuple(tri.vertices))
    for k, tris in d.items():
        ids, inv = np.unique(tris, return_inverse=True)
        groups[k] = (obj, ids, inv.reshape(-1, 3))
    if "clip" in meta:
        bpy.ops.import_scene.fbx(filepath=str(out / "AS_Silk_Test.fbx"))
        clip = next(
            o for o in bpy.context.selected_objects if o.type == "ARMATURE"
        ).animation_data.action
        anim = rig.animation_data_create()
        anim.action = clip
        anim.action_slot = clip.slots[0]

rotations = defaultdict(list)
pairs = defaultdict(list)


def test(f):
    scene.frame_set(int(f), subframe=f % 1)
    deps = bpy.context.evaluated_depsgraph_get()
    xyz = {}
    for o in objects:
        p = np.empty(len(o.data.vertices) * 3, "f")
        mesh = o.evaluated_get(deps).data
        mesh.vertices.foreach_get("co", p)
        assert np.isfinite(p).all()
        xyz[o] = p.reshape(-1, 3)
    for k, (o, _, _) in groups.items():
        rotations[k].append(o.parent.pose.bones[k].matrix_basis.to_quaternion())
    boxes = {}
    trees = {}
    for k, (o, ids, _) in groups.items():
        p = xyz[o][ids]
        boxes[k] = p.min(0), p.max(0)
    for a, b in itertools.combinations(groups, 2):
        if (boxes[a][1] < boxes[b][0]).any() or (boxes[b][1] < boxes[a][0]).any():
            continue
        for k in (a, b):
            if k not in trees:
                o, ids, fs = groups[k]
                trees[k] = BVHTree.FromPolygons(
                    xyz[o][ids].tolist(), fs.tolist(), all_triangles=True
                )
        hits = trees[a].overlap(trees[b])
        if not hits:
            continue

        def dist(k, ix):
            o, ids, fs = groups[k]
            pos = o.parent.pose.bones[k].head
            q = xyz[o][ids[fs[np.array(hits)[:, ix]]]].reshape(-1, 3)
            return np.linalg.norm(q - np.array(pos), axis=1).max()

        pairs[a, b].append(
            (
                round(f, 2),
                len(hits),
                round(float(dist(a, 0)), 2),
                round(float(dist(b, 1)), 2),
            )
        )


start, end = clip.frame_range
assert round(end - start) == 60
steps = 0.25 if "quick" in sys.argv else 2
samples = np.linspace(start, end, round((end - start) * steps) + 1)
for f in samples:
    test(f)
for k, vs in pairs.items():
    print("PAIR", *k, len(vs), *[max(a) for a in zip(*vs)])

# Rigid members seat in a smaller compliant socket on their direct parent.
# No allowance for eye contacts, unrelated bones, or locations outside these seats.
seats = {"forearm": 32, "sickle": 32}
for suffix in ("_L", "_R"):
    for stem, radius in {
        "jaw": 25,
        "inner": 8,
        "palp": 25,
        "palp_tip": 5,
        "antenna": 10,
        "whip": 3,
    }.items():
        seats[stem + suffix] = radius
for (a, b), rows in pairs.items():
    child = next(
        (k for k in (a, b) if groups[k][0].parent.data.bones[k].parent.name in (a, b)),
        None,
    )
    assert child in seats, (a, b, rows[:2])
    ix = 2 if child == a else 3
    assert max(r[ix] for r in rows) <= seats[child], (a, b, max(r[ix] for r in rows))
assert len(groups) == len(meta["hinges_cm"]) - 1
for k, angles in rotations.items():
    assert max(abs(angles[0].rotation_difference(q).angle) for q in angles) > 0.025, k
    assert abs(angles[0].dot(angles[-1])) > 0.99999, k
report = {
    "sample_count": len(samples),
    "tested_bones": len(groups),
    "seat_limits_cm": seats,
    "contacts": [
        {"bones": list(pair), "samples": len(rows)} for pair, rows in pairs.items()
    ],
    "outside_seats": 0,
}
print("PASS", len(samples), "samples", len(groups), "animated bones")
(out / "contacts.json").write_text(json.dumps(report, indent=2) + "\n")
