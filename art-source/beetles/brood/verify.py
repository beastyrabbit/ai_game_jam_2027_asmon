"""Replay game FBX against the physical cave and export bounds for placement."""

from pathlib import Path
import bpy, sys, json
import numpy as np
from collections import defaultdict
from mathutils import Matrix as M

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parents[1] / "lib")]
from check_ground import import_fbx
import blkit as bk
import chamber, contacts

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0])
path = out / "Mater.json"
meta = json.loads(path.read_text())
scene = bk.reset()
loc = meta["placement"]
tree, labels = chamber.read(Path(args[1]))
hanging = M(loc["hang_matrix"])
report = {
    "checks": {},
    "cave_meshes": len(set(labels)),
    "triangles_in_cave": len(labels),
}
assert report["cave_meshes"] == 442
models = {}
for level, spec in meta["lods"].items():
    rig, (obj,) = import_fbx(out / spec["file"])
    assert bk.tris(obj) == spec["triangles"]
    assert obj.data.color_attributes.get("Wear") and obj.data.uv_layers.get("Stock")
    assert len(rig.data.bones) == meta["bones"]
    assert all(
        len(v.groups) == 1 and v.groups[0].weight > 0.9999 for v in obj.data.vertices
    )
    parents = {b.name: b.parent.name if b.parent else None for b in rig.data.bones}
    models[level] = rig, obj, contacts.Check(obj, parents)


def footprint(points):
    # Convex hull, rounded out to the nearest centimetre for telegraphing the impact.
    pts = sorted(set(map(tuple, np.rint(points).astype(int).tolist())))

    def half(order):
        chain = []
        for x, y in order:
            while len(chain) > 1:
                a, b = chain[-2]
                c, d = chain[-1]
                if (c - a) * (y - b) > (d - b) * (x - a):
                    break
                chain.pop()
            chain.append([x, y])
        return chain[:-1]

    return half(pts) + half(reversed(pts))


def ue(mat):
    pose = np.diag([-1, 1, 1, 1]) @ np.array(mat) @ np.diag([1, -1, 1, 1])
    pose[:3, 3] += loc["origin_cm_ue"]
    return pose.round(7).tolist()


meta["drop"]["ue_world_matrices"] = [ue(m) for m in meta["drop"]["room_matrices"]]
meta["drop"]["matrix_layout"] = (
    "local Unreal cm to world cm, row-major, column vectors, translation in last column, 30 Hz"
)
meta["drop"]["air_seconds"] = 46 / 30
meta["drop"]["end_seconds"] = 72 / 30
meta["placement"]["ue_world_matrix"] = ue(hanging)


def box(p):
    p = np.asarray(p, dtype=float)
    return {
        "min": p.min(axis=0).round(2).tolist(),
        "max": p.max(axis=0).round(2).tolist(),
    }


def group(k, check, d):
    v = check.data[k][0]
    return v @ d[k][:3, :3].T + d[k][:3, 3]


def ground_area(d, check):
    # The outer extent is conservative. The contact patch only includes the toes.
    local = np.vstack([group(k, check, d) for k in check.data])
    ue = (local + [loc["offset"], 0, 0]) * [-1, 1, 1]
    near = ue[ue[:, 2] <= 200, :2]
    base = np.array(loc["origin_cm_ue"][:2])
    return {
        "axis": "Unreal XY cm",
        "relative_to_room_cm": box(ue[:, :2]),
        "world_cm": box(ue[:, :2] + base),
        "hull_xy_world_cm": footprint(ue[:, :2] + base),
        "below_two_metres_world_cm": box(near + base),
        "feet_world_cm": {
            k: box(((group(k, check, d)[:, :2] + [loc["offset"], 0]) * [-1, 1] + base))
            for k in check.data
            if k.startswith("foot_")
        },
    }


collisions = defaultdict(list)
rings = defaultdict(list)
known = defaultdict(list)
for name, spec in meta["clips"].items():
    source, _ = import_fbx(out / ("AS_Mater_" + name + ".fbx"))
    clip = source.animation_data.action
    start, last = map(round, clip.frame_range)
    assert last - start == spec["last_frame"], (name, start, last)
    rig, obj, check = models["0"]
    assert set(rig.data.bones.keys()) == set(source.data.bones.keys())
    anim = rig.animation_data_create()
    anim.action = clip
    anim.action_slot = clip.slots[0]
    inverse = {b.name: np.linalg.inv(np.array(b.matrix_local)) for b in rig.data.bones}
    low = 10000.0
    stride = 3 if "quick" in args else 1
    samples = sorted(
        set(range(0, last - start + 1, stride)) | {last - start, spec["cue_frame"] or 0}
    )
    for i in samples:
        scene.frame_set(start + i)
        d = {b.name: np.array(b.matrix) @ inverse[b.name] for b in rig.pose.bones}
        assert np.isfinite(np.array(list(d.values()))).all()
        for level, (_, _, lod) in models.items():
            for pair in lod.test(d):
                collisions[name + "/" + level + "/" + pair].append(i)
            if not spec["hanging"] and name != "Drop":
                low = min(low, lod.floor(d))
        if i == 0:
            # Check the imported skin against the same bone transforms used for testing.
            me = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
            for v in list(obj.data.vertices)[::3071]:
                k = obj.vertex_groups[v.groups[0].group].name
                assert (
                    np.linalg.norm(
                        d[k][:3, :3] @ np.array(v.co)
                        + d[k][:3, 3]
                        - np.array(me.vertices[v.index].co)
                    )
                    < 0.01
                )
        if spec["hanging"] or name == "Drop":
            G = hanging if spec["hanging"] else M(meta["drop"]["room_matrices"][i])
            # Check both broad shells and every free part against visible triangles.
            hits = chamber.collision(tree, labels, G, check.data, d)
            if spec["hanging"] or i <= 12:
                for code, target in loc["targets"].items():
                    if target["mesh"] not in hits.get("foot_" + code, {}):
                        collisions[name + "/missing_anchor/" + code].append(i)
            for k, parts in hits.items():
                for label in parts:
                    if (
                        k.startswith("foot_")
                        and label == loc["targets"][k[5:]]["mesh"]
                        and (spec["hanging"] or i <= 23)
                    ):
                        known["grip/" + k].append(i)
                    elif name == "Drop" and i >= 12 and label.startswith("Ringbruch"):
                        rings[label].append(i)
                    elif (
                        name == "Drop"
                        and i >= 58
                        and label.startswith("Nestboden")
                        and k.startswith("foot_")
                    ):
                        known["floor/" + k].append(i)
                    else:
                        collisions[name + "/world/" + k + "/" + label].append(i)
        if name == "Idle" and i == 0:
            pts = np.vstack([group(k, check, d) for k in check.data])
            meta["rest_bounds_cm"] = box(pts)
            meta["rest_size_cm"] = np.ptp(pts.astype(float), axis=0).round(2).tolist()
            meta["rest_brood_min_cm"] = round(
                float(group("brood", check, d)[:, 2].min()), 3
            )
            meta["rest_foot_min_cm"] = {
                k: round(float(group(k, check, d)[:, 2].min()), 3)
                for k in check.data
                if k.startswith("foot_")
            }
        if name == "Drop" and i == 58:
            meta["drop"]["landing"] = ground_area(d, check)
    report["checks"][name] = len(samples)
    print(
        name,
        len(samples),
        round(low, 3),
        {
            k: (min(v), max(v))
            for k, v in collisions.items()
            if k.startswith(name + "/")
        },
        flush=True,
    )
    if low < 10000:
        report["min_ground_cm"] = round(min(low, report.get("min_ground_cm", 0)), 4)

report["unexpected"] = {k: [min(v), max(v)] for k, v in collisions.items()}
report["ring_if_left_in_place"] = {k: [min(v), max(v)] for k, v in rings.items()}
report["contacts"] = sorted(known)
report["sample_count_per_lod"] = sum(report["checks"].values())
(out / "verification.json").write_text(json.dumps(report, indent=2) + "\n")
path.write_text(json.dumps(meta, indent=2) + "\n")
assert not collisions, report["unexpected"]
assert report["min_ground_cm"] > -0.2
assert len(rings) == 4
print("PASS", report["sample_count_per_lod"])
