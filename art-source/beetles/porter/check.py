"""Reimport Porter geometry and actions. Intersect the actual animated triangles."""

import sys, json, itertools
from pathlib import Path
from collections import defaultdict
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "lib"))
from check_ground import import_fbx
import blkit as bk

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
quick = "quick" in sys.argv
whole = (out / "Porter_02.json").exists()
stem = "Porter_02" if whole else "Porter_Front"
level = int(next((s[3:] for s in sys.argv if s.startswith("LOD")), "0"))
lod = "LOD" + str(level)
meta = json.loads((out / (stem + ".json")).read_text())
old = here.parents[1] / "export/beetle_porter"
timing = json.loads((old / "Beetle_Porter.json").read_text())["clips"]
scene = bk.reset()
other, _ = import_fbx(old / "SK_Beetle_Porter.fbx")


def layout(arm):
    return {
        b.name: (b.parent.name if b.parent else None, np.array(b.matrix_local))
        for b in arm.data.bones
    }


base = layout(other)
scene = bk.reset()
rig, (obj,) = import_fbx(out / ("SK_" + stem + ("_" + lod if level else "") + ".fbx"))
rig2 = layout(rig)
assert len(base) == len(rig2) == 51 and base.keys() == rig2.keys()
for k, (parent, m) in base.items():
    assert rig2[k][0] == parent and np.allclose(m, rig2[k][1], atol=0.002), k
mesh = obj.data
assert (
    bk.tris(obj) == meta["lods"][lod]["triangles"]
    and mesh.uv_layers.get("Stock")
    and mesh.color_attributes.get("Wear")
)
names = [g.name for g in obj.vertex_groups]
mesh.calc_loop_triangles()
d = defaultdict(list)
owner = [names[max(v.groups, key=lambda g: g.weight).group] for v in mesh.vertices]
for tri in mesh.loop_triangles:
    (k,) = {owner[i] for i in tri.vertices}
    d[k].append(tuple(tri.vertices))
assert set(d) == set(meta["moving_groups"])
groups = {}
for k, tris in d.items():
    ids, inv = np.unique(tris, return_inverse=True)
    groups[k] = (ids, inv.reshape(-1, 3))
raw = np.empty((len(mesh.vertices), 3), "f")
mesh.vertices.foreach_get("co", raw.ravel())
pts = np.empty_like(raw)
pairs = defaultdict(list)
mater = {}
for tri in mesh.loop_triangles:
    k = owner[tri.vertices[0]]
    material = mesh.materials[tri.material_index].name.split(".")[0]
    mater.setdefault(k, []).append(
        (
            "Calcite",
            "Chitin",
            "Skin",
            "Lens",
            "Amber",
            "Moss",
            "Steel",
            "Oxide",
            "Gate",
            "Mouth",
        ).index(material.removeprefix("M_Porter2_"))
    )
mater = {k: np.array(v) for k, v in mater.items()}
kinds = defaultdict(set)


def test(f):
    scene.frame_set(int(f), subframe=f % 1)
    deps = bpy.context.evaluated_depsgraph_get()
    ob = obj.evaluated_get(deps)
    ob.data.vertices.foreach_get("co", pts.ravel())
    assert np.isfinite(pts).all() and np.allclose(
        np.array(ob.matrix_world), np.eye(4), atol=0.0002
    )
    boxes = {}
    trees = {}
    for k, (ids, fs) in groups.items():
        p = pts[ids]
        boxes[k] = p.min(0), p.max(0)
    for a, b in itertools.combinations(groups, 2):
        if (boxes[a][1] < boxes[b][0]).any() or (boxes[b][1] < boxes[a][0]).any():
            continue
        for k in (a, b):
            if k not in trees:
                ids, fs = groups[k]
                trees[k] = BVHTree.FromPolygons(
                    pts[ids].tolist(), fs.tolist(), all_triangles=True
                )
        hits = trees[a].overlap(trees[b])
        if not hits:
            continue
        ma, mb = mater[a][np.array(hits)[:, 0]], mater[b][np.array(hits)[:, 1]]
        hard_indices = ~(np.isin(ma, [2, 9]) | np.isin(mb, [2, 9]))
        if hard_indices.any() and not any(
            2 not in pair and 9 not in pair for pair in kinds[a, b]
        ):
            for side, group in enumerate((a, b)):
                vi, faces = groups[group]
                hard_pts = raw[vi[faces[np.array(hits)[hard_indices, side]]]].reshape(
                    -1, 3
                )
                print(
                    "CROSS",
                    name,
                    f,
                    group,
                    np.floor(hard_pts.min(0)).astype(int),
                    np.ceil(hard_pts.max(0)).astype(int),
                    flush=True,
                )
        kinds[a, b].update(zip(ma.tolist(), mb.tolist()))
        ids, fs = groups[b]
        p = raw[ids[fs[np.array(hits)[:, 1]]]].reshape(-1, 3)
        pairs[a, b].append(
            (name, round(float(f - start), 2), len(hits), p.min(0), p.max(0))
        )
    if pts[:, 2].min() < -0.16:
        index = pts[:, 2].argmin()
        print("BELOW", owner[index], name, f, raw[index], pts[index], flush=True)
    return float(pts[:, 2].min())


counts = {}
if not quick:
    assert meta["clips"].keys() == timing.keys()
for name, info in meta["clips"].items():
    assert all(timing[name][k] == info[k] for k in ("frames", "loop"))
    cliprig, _ = import_fbx(out / ("AS_" + stem + "_" + name + ".fbx"))
    c = cliprig.animation_data.action
    anim = rig.animation_data_create()
    anim.action = c
    anim.action_slot = c.slots[0]
    start, end = map(round, c.frame_range)
    assert end - start == info["frames"]
    samples = (
        sorted(
            {
                start,
                end,
                start + (end - start) // 2,
                min(end, start + 7),
                min(end, start + 12),
            }
        )
        if quick
        else np.arange(start, end + 0.1, 0.5)
    )
    if "survey" in sys.argv:
        samples = np.unique(
            np.r_[
                samples[::8]
                if name not in ("Run", "Walk", "ChargeRun", "Death")
                else samples[::2],
                end,
            ]
        )
    lows = []
    for f in samples:
        lows.append(test(f))
        if f == start:
            first = pts.copy()
    if info["loop"] and not quick:
        assert np.max(np.abs(first - pts)) < 0.01, (name, np.max(np.abs(first - pts)))
    counts[name] = dict(
        samples=len(samples), min_cm=round(min(lows), 4), max_cm=round(max(lows), 4)
    )
    print(name, counts[name], flush=True)
    bpy.data.objects.remove(cliprig, do_unlink=True)
for (a, b), rows in pairs.items():
    if whole:
        continue
    print(
        "PAIR",
        kinds[a, b],
        a,
        b,
        len(rows),
        max(r[2] for r in rows),
        np.floor(np.min([r[3] for r in rows], 0)).astype(int),
        np.ceil(np.max([r[4] for r in rows], 0)).astype(int),
        sorted({r[0] for r in rows}),
    )

if whole:

    def connection(a, b):
        if a.startswith("front_") or a.startswith("mid_") or a.startswith("rear_"):
            if b == "chest":
                return "femur" in a
            return rig2[b][0] == a or rig2[a][0] == b
        return (
            (
                a == "chest"
                and (b in ("head", "organ") or b.startswith("vane_") or "femur" in b)
            )
            or (a == "head" and (b == "jaw" or b.startswith("tusk_")))
            or (a.startswith("vane_") and b == "organ")
        )

    bad = []
    for (a, b), rows in pairs.items():
        hard = [pair for pair in kinds[a, b] if not {2, 9}.intersection(pair)]
        if hard or not connection(a, b):
            bad.append((a, b))
            print(
                "BAD",
                a,
                b,
                kinds[a, b],
                len(rows),
                np.floor(np.min([r[3] for r in rows], 0)).astype(int),
                np.ceil(np.max([r[4] for r in rows], 0)).astype(int),
                sorted({r[0] for r in rows}),
                rows[0][1],
                flush=True,
            )
    total = sum(v["samples"] for v in counts.values())
    print("SAMPLES", total, "pairs", len(pairs), "bad", len(bad), flush=True)
    assert not bad
    assert min(v["min_cm"] for v in counts.values()) >= -0.16
    if not quick and "survey" not in sys.argv:
        result = dict(
            samples=total,
            rig_bones=len(base),
            weighted_groups=len(groups),
            per_clip=counts,
            hard_surface_crossings=0,
            unexpected_contacts=0,
            joints=[dict(parts=[a, b], samples=len(v)) for (a, b), v in pairs.items()],
        )
        (out / (lod + "_contacts.json")).write_text(json.dumps(result, indent=2) + "\n")
    print("PASS", lod, flush=True)
    sys.exit(0)

# Contact windows in the child's bind space, in cm. A soft membrane is required
# on at least one side. No allowance for hard plates crossing each other, even
# within the joint. The two shutters may never touch any other animated group.
seats = {
    "head": ((127, -50, 64), (180, 50, 103)),
    "jaw": ((125, -30, 39), (182, 30, 81)),
    "tusk_l": ((176, 10, 39), (216, 42, 70)),
    "tusk_r": ((176, -42, 39), (216, -10, 70)),
    "front_femur_l": ((55, 75, 72), (155, 194, 130)),
    "front_tibia_l": ((125, 124, 66), (176, 206, 111)),
    "front_foot_l": ((157, 130, 23), (207, 210, 44)),
}
for j in range(3):
    y = 168 + (1 - j) * 31
    seats[f"front_toe{j}_l"] = ((190, y - 16, 0), (217, y + 16, 37))
assert [m.name.split(".")[0] for m in mesh.materials] == [
    "M_Porter2_" + k
    for k in (
        "Calcite",
        "Chitin",
        "Skin",
        "Lens",
        "Amber",
        "Moss",
        "Steel",
        "Oxide",
        "Gate",
        "Mouth",
    )
]
total = sum(v["samples"] for v in counts.values())
assert len(groups) == 13 and len(pairs) == len(seats)
for (a, b), rows in pairs.items():
    assert b in seats and rig2[b][0] == a, (a, b)
    assert len(rows) == total, (a, b, len(rows), total)
    assert all(2 in pair or 9 in pair for pair in kinds[a, b]), (a, b, kinds[a, b])
    for clip, frame, n, lo, hi in rows:
        assert np.all(lo >= seats[b][0]) and np.all(hi <= seats[b][1]), (
            a,
            b,
            clip,
            frame,
            lo,
            hi,
        )
for clip, stats in counts.items():
    assert stats["min_cm"] >= -0.1, (clip, stats)
report = dict(
    samples=total,
    clips=counts,
    rig_bones=len(base),
    weighted_groups=len(groups),
    contact_windows_cm=seats,
    contacts_outside_windows=0,
    hard_surface_crossings=0,
    scope="Intersections between animated groups, excluding static overlaps within each rigid assembly.",
)
if not quick:
    (out / "contacts.json").write_text(json.dumps(report, indent=2) + "\n")
print("PASS", total, "samples")
