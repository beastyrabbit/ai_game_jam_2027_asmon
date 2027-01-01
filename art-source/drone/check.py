"""Reimport all FBX files. Use the actual triangles for clearance tests at half frames."""

from pathlib import Path
import sys, json, itertools
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from collections import defaultdict

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
import blkit as bk
from check_ground import import_fbx

out = Path(sys.argv[sys.argv.index("--") + 1])
data = json.loads((out / "Rescue.json").read_text())


def check(tag, level):
    scene = bk.reset()
    arm, meshes = import_fbx(out / f"SK_Rescue{tag}.fbx")
    assert {o.name: bk.tris(o) for o in meshes} == level["triangles"]
    assert sum(bk.tris(o) for o in meshes) == level["total"] <= 40000
    assert set(arm.data.bones.keys()) == set(data["hinges_cm"])
    for k, (p, parent) in data["hinges_cm"].items():
        b = arm.data.bones[k]
        assert (b.parent.name if b.parent else None) == parent
        assert np.linalg.norm(np.array(b.head_local) - p) < 0.002
    groups = {}
    for o in meshes:
        m = o.data
        m.calc_loop_triangles()
        assert m.uv_layers.get("Stock") and m.color_attributes.get("Wear")
        k = o.name.removeprefix("I6_")
        assert [m.name.removeprefix("M_I6_") for m in o.data.materials] == data[
            "material_slots"
        ][k], k
        assert all(
            len(v.groups) == 1
            and o.vertex_groups[v.groups[0].group].name == k
            and v.groups[0].weight > 0.999
            for v in m.vertices
        )
        groups[k] = (
            o,
            np.empty((len(m.vertices), 3), "f"),
            [tuple(t.vertices) for t in m.loop_triangles],
        )
    for filename, count in data["fbx_bytes"].items():
        assert (out / filename).stat().st_size == count
    tests = {}
    ends = {}
    hits = defaultdict(list)
    for key, n in data["clips"].items():
        src, _ = import_fbx(out / f"AS_Rescue_{key}.fbx")
        c = src.animation_data.action
        ani = arm.animation_data_create()
        ani.action = c
        ani.action_slot = c.slots[0]
        start, end = map(round, c.frame_range)
        assert end - start + 1 == n
        frames = np.linspace(start, end, 1 + 2 * (n - 1))
        if "quick" in sys.argv:
            frames = np.unique(np.r_[frames[::4], end])
        paths = defaultdict(list)
        for f in frames:
            scene.frame_set(int(f), subframe=f % 1)
            graph = bpy.context.evaluated_depsgraph_get()
            boxes = {}
            trees = {}
            for k, (o, xyz, fs) in groups.items():
                ob = o.evaluated_get(graph)
                ob.data.vertices.foreach_get("co", xyz.ravel())
                mat = np.array(ob.matrix_world)
                xyz[:] = xyz @ mat[:3, :3].T + mat[:3, 3]
                assert np.isfinite(xyz).all()
                boxes[k] = (xyz.min(0), xyz.max(0))
                paths[k].append(np.array(arm.pose.bones[k].matrix))
            for a, b in itertools.combinations(sorted(groups), 2):
                if (boxes[a][1] < boxes[b][0]).any() or (
                    boxes[b][1] < boxes[a][0]
                ).any():
                    continue
                for k in (a, b):
                    if k not in trees:
                        _, xyz, fs = groups[k]
                        trees[k] = BVHTree.FromPolygons(
                            xyz.tolist(), fs, all_triangles=True
                        )
                pairs = trees[a].overlap(trees[b])
                if pairs:
                    pts = []
                    for i, j in enumerate((a, b)):
                        _, xyz, fs = groups[j]
                        pts.extend(xyz[[m for pair in pairs for m in fs[pair[i]]]])
                    hits[a, b].append(
                        (key, f, len(pairs), np.min(pts, 0), np.max(pts, 0))
                    )
            paths["floor"].append(min(p[0][2] for p in boxes.values()))
            paths["tip"].append(boxes["dose"][0][2])
        tests[key] = {
            "samples": len(frames),
            "floor_cm": float(min(paths["floor"])),
            "tip_cm": float(min(paths["tip"])),
        }
        assert min(paths["floor"]) > -0.002, key
        ends[key] = [
            {k: v[j] for k, v in paths.items() if k in groups} for j in (0, -1)
        ]
        if key in ("Bank", "Hover"):
            assert min(paths["floor"]) > 8
            for k in groups:
                assert np.allclose(paths[k][0], paths[k][-1], atol=0.0002), k
            for k in groups:
                if k.startswith("rotor"):
                    angles = [
                        np.linalg.inv(p) @ q for p, q in zip(paths["chassis"], paths[k])
                    ]
                    theta = np.unwrap([np.arctan2(m[0, 2], m[0, 0]) for m in angles])
                    assert abs(abs(theta[-1] - theta[0]) - 8 * np.pi) < 0.001, (
                        k,
                        theta,
                    )
        if key == "Land":
            assert paths["floor"][0] > 11.99 and abs(paths["floor"][-1]) < 0.002
        if key == "Serum":
            assert 0 < min(paths["tip"]) < 0.1
            for k, reach in [
                ("hatch", 1),
                ("carriage", 13.5),
                ("dose", 1),
                ("gripper", 0.99),
                ("ampoule", 0.25),
            ]:
                v = np.array(paths[k])
                assert np.max(abs(v - v[0])) > reach, k
                assert np.allclose(v[0], v[-1], atol=0.0002), k
        print(key, tests[key])
    for (a, b), rows in hits.items():
        print(
            "HIT",
            a,
            b,
            len(rows),
            rows[0][0:3],
            np.round(rows[0][3], 2),
            np.round(rows[0][4], 2),
        )

    assert not hits, list(hits)
    for a, b in [("Hover", "Bank"), ("Bank", "Land"), ("Land", "Serum")]:
        for k in groups:
            assert np.allclose(ends[a][-1][k], ends[b][0][k], atol=0.0002), (a, b, k)
    result = dict(
        tests=tests,
        samples=sum(t["samples"] for t in tests.values()),
        parts=len(groups),
        intersections=0,
    )
    print("PASS", result)
    return result


result = {"LOD0": check("", data)}
for tag, level in data["lods"].items():
    result[tag] = check("_" + tag, level)
if "quick" not in sys.argv:
    (out / "contacts.json").write_text(json.dumps(result, indent=2) + "\n")
