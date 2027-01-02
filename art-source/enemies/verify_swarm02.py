"""Audit imported beetle LODs, animation lengths, bind transforms, support and inter-leg contacts."""

from pathlib import Path
import itertools, json, bpy, sys, numpy as np
from collections import defaultdict
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "lib")]
from check_ground import import_fbx
import blkit as bk, rigkit

args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0]).resolve()
name = root.name
kind = "Runner" if name == "RunnerUE03" else name[:-2]
stride = float(args[1]) if len(args) > 1 else 0.5
meta = json.loads((root / (name + ".json")).read_text())
base = meta["shared"][:-2] if "shared" in meta else kind
ref = here.parent / "export" / ("beetle_" + base.lower())
old = json.loads((ref / ("Beetle_" + base + ".json")).read_text())
if base != kind:
    assert set(meta["clips"]) == {"Hatch"}
    meta["clips"].update(old["clips"])
else:
    assert meta["clips"] == old["clips"]


def group(k):
    first = k.split("_")[0]
    if first in ("front", "mid", "rear"):
        return first + k[-1]
    if first in ("head", "jaw", "lid", "iris", "fan", "tusk"):
        return "face"
    if first == "vane":
        return k
    return "trunk"


def test(mesh, rig, takes, check_wings):
    keys = [group(g.name) for g in mesh.vertex_groups]
    k = [keys[max(v.groups, key=lambda a: a.weight).group] for v in mesh.data.vertices]
    faces = defaultdict(list)
    mesh.data.calc_loop_triangles()
    for f in mesh.data.loop_triangles:
        names = {k[i] for i in f.vertices}
        key = next(iter(names)) if len(names) == 1 else "trunk"
        if key != "trunk":
            faces[key].append(tuple(f.vertices))
    parts = {}
    for key, tri in faces.items():
        ids, inv = np.unique(tri, return_inverse=True)
        parts[key] = (ids, inv.reshape(-1, 3).tolist())
    assert len(parts) == 9
    scene = bpy.context.scene
    pts = np.empty((len(k), 3), "f")
    report = {}
    hatch_end = None
    for clip, spec in meta["clips"].items():
        act = takes[clip]
        rig.animation_data.action = None
        for b in rig.pose.bones:
            b.matrix_basis.identity()
        rigkit.play(rig, act)
        start, end = map(round, act.frame_range)
        assert end - start == spec["frames"], (clip, start, end)
        samples = np.arange(0, end - start + 1e-5, stride)
        bottom = []
        hits = defaultdict(list)
        for t in samples:
            scene.frame_set(int(t) + start, subframe=float(t % 1))
            mesh.evaluated_get(
                bpy.context.evaluated_depsgraph_get()
            ).data.vertices.foreach_get("co", pts.ravel())
            assert np.isfinite(pts).all()
            bottom.append(float(pts[:, 2].min()))
            if t == 0:
                first = pts.copy()
                if clip == "Idle" and hatch_end is not None:
                    assert abs(first - hatch_end).max() < 0.01, abs(
                        first - hatch_end
                    ).max()
            if clip == "Hatch" and t == end - start:
                hatch_end = pts.copy()
            if t == end - start and spec["loop"]:
                assert np.max(abs(pts - first)) < 0.035, clip
            boxes = {}
            trees = {}
            for key, (idx, _) in parts.items():
                p = pts[idx]
                boxes[key] = p.min(0), p.max(0)
            for a, b in itertools.combinations(parts, 2):
                if check_wings and not (a.startswith("vane") or b.startswith("vane")):
                    continue
                if (boxes[a][1] < boxes[b][0]).any() or (
                    boxes[b][1] < boxes[a][0]
                ).any():
                    continue
                for key in (a, b):
                    if key not in trees:
                        idx, polys = parts[key]
                        trees[key] = BVHTree.FromPolygons(
                            pts[idx].tolist(), polys, all_triangles=True
                        )
                contact = trees[a].overlap(trees[b])
                if contact:
                    hits[a + " " + b].append(float(t))
        report[clip] = dict(
            samples=len(bottom),
            min_cm=round(min(bottom), 5),
            max_cm=round(max(bottom), 5),
            contacts={k: [min(v), max(v), len(v)] for k, v in hits.items()},
        )
        if base != kind and max(bottom) > 1:
            # Visual offset at half-frame intervals, preserving the shared skeletal clips.
            report[clip]["mesh_z_cm_60hz"] = [
                round(-max(0.0, x - 0.52) * meta["scale"], 4) for x in bottom
            ]
        print(clip, report[clip], flush=True)
    return report


result = {}
for lod, total in meta["lods"].items():
    bk.reset()
    path = root / ("SK_" + name + ("" if lod == "LOD0" else "_" + lod) + ".fbx")
    rig, (mesh,) = import_fbx(path)
    assert bk.tris(mesh) == total, (lod, bk.tris(mesh), total)
    assert mesh.data.uv_layers.get("Stock") and mesh.data.color_attributes.get("Wear")
    assert len(rig.data.bones) == meta["bones"]
    if lod == "LOD0":
        xyz = np.array([v.co[:] for v in mesh.data.vertices])
        assert np.allclose([xyz.min(0), xyz.max(0)], meta["bounds_cm"], atol=0.002)
    legacy, _ = import_fbx(ref / ("SK_Beetle_" + base + ".fbx"))
    if name in ("Runner03", "RunnerUE03", "Runner04"):
        motion, _ = import_fbx(here.parent / "export/enemies/Runner02/AS_Runner02.fbx")
        assert [m.name for m in mesh.data.materials] == [
            "Runner_" + k for k in meta["slots"]
        ]
    else:
        motion, _ = import_fbx(root / ("AS_" + name + ".fbx"))
    if base != kind:
        assert len(mesh.data.materials) == 2
        import_fbx(here.parent / "export/enemies/Runner02/AS_Runner02.fbx")
    for ref_rig in [legacy, motion]:
        assert set(rig.data.bones.keys()) == set(ref_rig.data.bones.keys())
        for bone in rig.data.bones:
            orig = ref_rig.data.bones[bone.name]
            assert (orig.parent.name if orig.parent else None) == (
                bone.parent.name if bone.parent else None
            )
            assert np.allclose(bone.matrix_local, orig.matrix_local, atol=0.002), (
                bone.name
            )
    rig.animation_data_create()
    takes = {a.name.split("|")[-1]: a for a in bpy.data.actions}
    assert set(takes) == set(meta["clips"]), takes.keys()
    if kind in ("Runner", "Spitter") and name not in (
        "Runner03",
        "RunnerUE03",
        "Runner04",
    ):
        assert all(k.value == 0 for k in mesh.data.shape_keys.key_blocks[1:])
    result[lod] = {}
    variants = (
        ["Base", "ChipL", "ChipR"]
        if name == "Runner04"
        else meta.get("variants", {"Base": {}})
    )
    for variant in variants:
        print(lod, variant, flush=True)
        if mesh.data.shape_keys:
            keys = mesh.data.shape_keys.key_blocks
            for key in keys[1:]:
                key.value = float(key.name == variant)
            if variant in ("Caustic", "Elder"):
                assert keys[variant].value == 1
                mask = [c.color[3] for c in mesh.data.color_attributes["Wear"].data]
                assert min(mask) < 0.2 and max(mask) > 0.8
                if lod == "LOD0":
                    q = np.array([v.co[:] for v in keys[variant].data])
                    assert np.allclose(
                        [q.min(0), q.max(0)],
                        meta["variants"][variant]["bounds_cm"],
                        atol=0.002,
                    )
        result[lod][variant] = test(
            mesh, rig, takes, variant in ("Reed", "Flint", "ChipL", "ChipR")
        )
(root / "checks.json").write_text(json.dumps(result, indent=2) + "\n")
if name == "Runner04":
    assert all(
        c["min_cm"] >= 0 and not c["contacts"]
        for level in result.values()
        for case in level.values()
        for c in case.values()
    )
