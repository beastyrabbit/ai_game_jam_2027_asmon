"""Check the moving jaw, tooth rows, eyelids and dorsal organ after FBX import."""

import sys, json, bpy, numpy as np
from pathlib import Path
from mathutils.bvhtree import BVHTree
from collections import defaultdict

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "lib"))
import blkit as bk, rigkit
from check_ground import import_fbx

src = Path(__file__).resolve().parents[1] / "export/enemies"

bk.reset()
lod = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else None
target = src / "RunnerUE03" if lod else src / "Runner03"
path = (
    (f"SK_RunnerUE03_{lod}.fbx" if lod != "LOD0" else "SK_RunnerUE03.fbx")
    if lod
    else "SK_Runner03.fbx"
)
if "--" in sys.argv and len(sys.argv) > sys.argv.index("--") + 2:
    target = Path(sys.argv[sys.argv.index("--") + 2])
    path = "SK_Runner04" + ("" if lod == "LOD0" else "_" + lod) + ".fbx"
    info = target / "Runner04.json"
else:
    info = src / "Runner03/Runner03.json"
meta = json.loads(info.read_text())
arm, (ob,) = import_fbx(target / path)
import_fbx(src / "Runner02/AS_Runner02.fbx")
arm.animation_data_create()
me = ob.data
me.calc_loop_triangles()
faces = defaultdict(list)
tri = np.array([t.vertices[:] for t in me.loop_triangles])
ids = np.array([t.material_index for t in me.loop_triangles])
uv = np.array([s.uv[:] for s in me.uv_layers[0].data])
sample = uv[[t.loops[0] for t in me.loop_triangles]]
for mat, key, x, y, w, h in meta["islands"]:
    if key not in (
        "tusk",
        "tooth",
        "shutter",
        "cornea",
        "eye",
        "organ",
        "fan",
        "vane",
        "brow",
        "jaw_plate",
        "gum0",
        "gum1",
        "nose",
        "cheek",
    ):
        continue
    a, b = (sample * (4096 if meta["sheets"][mat] == "Plate" else 2048)).T
    q = (
        (a > x)
        & (a < x + w)
        & (b > y)
        & (b < y + h)
        & (ids == meta["slots"].index(mat))
    )
    for t in tri[q]:
        bone = ob.vertex_groups[me.vertices[t[0]].groups[0].group].name
        faces[key + ("_" + bone if key == "tooth" else "")].append(t.tolist())
groups = {}
for key, f in faces.items():
    idx, inv = np.unique(f, return_inverse=True)
    groups[key] = (idx, inv.reshape(-1, 3).tolist())
pairs = [
    ("tusk", "cornea"),
    ("tusk", "eye"),
    ("tusk", "shutter"),
    ("tusk", "tooth_jaw"),
    ("tusk", "tooth_head"),
    ("tooth_head", "tooth_jaw"),
    ("shutter", "cornea"),
    ("shutter", "eye"),
    ("fan", "vane"),
    ("organ", "vane"),
    ("tusk", "jaw_plate"),
    ("cornea", "brow"),
    ("cheek", "tooth_head"),
    ("cheek", "tooth_jaw"),
    ("tooth_head", "gum1"),
    ("tooth_jaw", "gum0"),
]
if lod == "LOD3":
    pairs = [p for p in pairs if all(k in groups for k in p)]
assert pairs and all(k in groups for p in pairs for k in p)
report = {"pairs": pairs, "clips": {}}
pts = np.empty((len(me.vertices), 3), "f")
for a in bpy.data.actions:
    clip = a.name.split("|")[-1]

    arm.animation_data.action = None
    for b in arm.pose.bones:
        b.matrix_basis.identity()
    rigkit.play(arm, a)
    hits = defaultdict(list)
    start, end = map(round, a.frame_range)
    assert end - start == meta["clips"][clip]["frames"]
    for half in range((end - start) * 2 + 1):
        t = half * 0.5
        bpy.context.scene.frame_set(start + int(t), subframe=t % 1)
        ob.evaluated_get(
            bpy.context.evaluated_depsgraph_get()
        ).data.vertices.foreach_get("co", pts.ravel())
        tree = {
            k: BVHTree.FromPolygons(pts[idx].tolist(), v, all_triangles=True)
            for k, (idx, v) in groups.items()
        }
        for k, l in pairs:
            contact = tree[k].overlap(tree[l])
            if contact:
                hits[k + "/" + l].append((t, len(contact)))
    report["clips"][clip] = dict(samples=half + 1, contacts=hits)
    print(clip, [(k, len(v), v[0]) for k, v in hits.items()], flush=True)
assert set(report["clips"]) == set(meta["clips"])
(target / (f"face-check-{lod}.json" if lod else "face-check.json")).write_text(
    json.dumps(report, indent=2) + "\n"
)
assert not any(c["contacts"] for c in report["clips"].values())
