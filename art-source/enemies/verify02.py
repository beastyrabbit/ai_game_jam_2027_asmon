"""Audit evaluated animation in Blender or after a fresh FBX import."""

from pathlib import Path
import numpy as np, sys, bpy, json, itertools
from collections import defaultdict
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import workshop as workshop, blkit as bk, rigkit
from gesture import clips
from check_ground import import_fbx

args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0]).resolve()
stride = float(args[1]) if len(args) > 1 else 0.5


def measure(obj, rig, takes):
    m = obj.data
    m.calc_loop_triangles()
    keys = [g.name for g in obj.vertex_groups]
    g = [keys[max(v.groups, key=lambda a: a.weight).group] for v in m.vertices]
    faces = defaultdict(list)
    for f in m.loop_triangles:
        a, b, c = f.vertices
        mat = m.materials[f.material_index].name.split("_")[-1].split(".")[0]
        if (
            mat in ("Skin", "Lining")
            or g[a] != g[b]
            or g[b] != g[c]
            or g[a]
            in (
                "pelvis",
                "arm_r",
                "arm_l",
                "finger_r",
                "finger_l",
                "hand_r",
                "hand_l",
                "throat",
            )
        ):
            k = "flesh"
        else:
            k = g[a]
        faces[k].append((a, b, c))
    faces = {k: np.asarray(v) for k, v in faces.items()}
    ids = {}
    tris = {}
    for k, f in faces.items():
        ids[k], inv = np.unique(f, return_inverse=True)
        tris[k] = inv.reshape(-1, 3).tolist()
    pts = np.empty((len(g), 3), "f")
    scene = bpy.context.scene
    report = {}
    for name, n in clips("Shooter" in root.name).items():
        act = takes[name]
        rigkit.play(rig, act)
        start, end = map(round, act.frame_range)
        assert end - start == n
        touches = defaultdict(list)
        z = []
        loop = None
        for i in np.arange(0, n + 1e-5, stride):
            scene.frame_set(start + int(i), subframe=float(i % 1))
            obj.evaluated_get(
                bpy.context.evaluated_depsgraph_get()
            ).data.vertices.foreach_get("co", pts.ravel())
            assert np.isfinite(pts).all()
            z.append(float(pts[:, 2].min()))
            if i == 0:
                loop = pts.copy()
            if i == n and name in ("Idle", "Walk", "Run", "Cover"):
                assert np.max(abs(pts - loop)) < 0.015, name
            boxes = {}
            trees = {}
            for k, idx in ids.items():
                p = pts[idx]
                boxes[k] = p.min(0), p.max(0)
            for a, b in itertools.combinations(faces, 2):
                pair = {a, b}
                if "flesh" in pair and not any(
                    k.startswith(("gear", "breech", "capsule", "hose")) for k in pair
                ):
                    continue
                if "head" in pair or any(k.startswith("lid_") for k in pair):
                    continue
                if pair in (
                    {"apron", "chest"},
                    {"gear", "breech"},
                    {"capsule", "chest"},
                    {"hose0", "chest"},
                    {"gear", "hose15"},
                ):
                    continue
                if (
                    a.startswith("hose")
                    and b.startswith("hose")
                    and abs(int(a[4:]) - int(b[4:])) == 1
                ):
                    continue
                if (boxes[a][1] < boxes[b][0]).any() or (
                    boxes[b][1] < boxes[a][0]
                ).any():
                    continue
                for k in (a, b):
                    if k not in trees:
                        trees[k] = BVHTree.FromPolygons(
                            pts[ids[k]].tolist(), tris[k], all_triangles=True
                        )
                hits = trees[a].overlap(trees[b])
                if hits:
                    touches[a + " " + b].append(float(i))
        report[name] = dict(
            samples=len(z),
            min_cm=round(min(z), 5),
            max_cm=round(max(z), 5),
            contacts={k: [min(v), max(v), len(v)] for k, v in touches.items()},
        )
        print(name, report[name], flush=True)
    return report


if root.is_file():
    bpy.ops.wm.open_mainfile(filepath=str(root))
    rig = bpy.data.objects["Armature"]
    measure(
        next(o for o in bpy.context.scene.objects if o.type == "MESH"),
        rig,
        bpy.data.actions,
    )
else:
    meta = json.loads((root / (root.name + ".json")).read_text())
    result = {}
    for lod, total in meta["lods"].items():
        bk.reset()
        rig, (mesh,) = import_fbx(
            root / ("SK_" + root.name + ("" if lod == "LOD0" else "_" + lod) + ".fbx")
        )
        print(
            "IMPORT",
            lod,
            bk.tris(mesh),
            total,
            len(rig.data.bones),
            meta["bones"],
            flush=True,
        )
        assert bk.tris(mesh) == total and len(rig.data.bones) == meta["bones"]
        assert mesh.data.uv_layers.get("Stock") and mesh.data.color_attributes.get(
            "Wear"
        )
        source, _ = import_fbx(root / ("AS_" + root.name + ".fbx"))
        assert set(rig.data.bones.keys()) == set(source.data.bones.keys())
        for b in rig.data.bones:
            assert np.allclose(
                np.array(b.matrix_local),
                np.array(source.data.bones[b.name].matrix_local),
                atol=0.002,
            )
        if root.name == "Shooter02":
            base, _ = import_fbx(
                here.parent / "export/enemies/Shepherd02/SK_Shepherd02.fbx"
            )
            assert set(rig.data.bones.keys()) == set(base.data.bones.keys())
            for b in rig.data.bones:
                ref = base.data.bones[b.name]
                assert (b.parent.name if b.parent else None) == (
                    ref.parent.name if ref.parent else None
                )
                assert np.allclose(
                    np.array(b.matrix_local), np.array(ref.matrix_local), atol=0.002
                )
        rig.animation_data_create()
        takes = {a.name.split("|")[-1]: a for a in bpy.data.actions}
        assert set(takes) == set(meta["clips"])
        result[lod] = measure(mesh, rig, takes)
    (root / "checks.json").write_text(json.dumps(result, indent=2) + "\n")
