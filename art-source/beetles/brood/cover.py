"""Independently verify the three refreshed cover meshes, their UCX and the protected spaces."""

from pathlib import Path
import bpy, sys, json
import numpy as np
from mathutils import Matrix as M
from mathutils.bvhtree import BVHTree as Tree

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parents[1] / "lib")]
import blkit as bk, chamber
from check_ground import import_fbx

args = sys.argv[sys.argv.index("--") + 1 :]
out, world = map(Path, args[:2])
meta = json.loads((out / "Mater.json").read_text())
scene = bk.reset()
name = "SM_Brut_Deckungsfels"
rows = [
    r
    for r in json.loads((world / "hoehle.json").read_text())["instances"]
    if r["mesh"] == name
]
assert len(rows) == 3
bpy.ops.import_scene.fbx(filepath=str(world / (name + ".fbx")))
rock = {}
for o in scene.objects:
    if o.type != "MESH":
        continue
    vs = np.array([o.matrix_world @ v.co for v in o.data.vertices])
    o.data.calc_loop_triangles()
    faces = [tuple(f.vertices) for f in o.data.loop_triangles]
    if o.name.startswith("UCX"):
        planes = []
        for tri in faces:
            x, y, z = vs[list(tri)]
            normal = np.cross(y - x, z - x)
            normal = normal / np.linalg.norm(normal)
            if normal @ (vs.mean(0) - x) > 0:
                normal = -normal
            planes.append([*normal, -normal @ x])
        planes = np.array(planes)
    label = "UCX" if o.name.startswith("UCX") else o.name.split("_")[-1]
    rock[label] = (
        Tree.FromPolygons(vs.tolist(), faces, all_triangles=True),
        vs.min(0),
        vs.max(0),
    )
assert set(rock) == {"UCX", "LOD0", "LOD1", "LOD2"}
assert np.allclose(rock["UCX"][2] - rock["UCX"][1], [250, 400, 350], atol=0.01)
# A solid square prism of 84 x 84 x 205 cm contains both player test capsules.
corners = np.array(
    [[x, y, z] for x in (233, 317) for y in (-42, 42) for z in (0, 205)], float
)
hull = Tree.FromPolygons(
    corners.tolist(),
    [
        (0, 1, 3, 2),
        (4, 6, 7, 5),
        (0, 4, 5, 1),
        (2, 3, 7, 6),
        (0, 2, 6, 4),
        (1, 5, 7, 3),
    ],
)
assert all(not hull.overlap(tree) and hi[0] < 233 for tree, lo, hi in rock.values()), [
    h[2] for h in rock.values()
]
checks = {
    "source": "8488550",
    "rock_local_bounds_cm": {
        k: [lo.tolist(), hi.tolist()] for k, (_, lo, hi) in rock.items()
    },
    "player_prism_cm": [84, 84, 205],
    "rock_margin_cm": round(233 - max(hi[0] for _, _, hi in rock.values()), 2),
    "collision_margin_cm": round(233 - rock["UCX"][2][0], 2),
    "positions": [],
}
rock["Shelter"] = (hull, corners.min(0), corners.max(0))
cent = np.array(meta["placement"]["origin_cm_ue"])
poses = []
for r in rows:
    offset = (np.array(r["cm"]) - cent) * [1, -1, 1]
    mat = M.Translation(offset) @ M.Rotation(-np.deg2rad(r["yaw"]), 4, "Z")
    poses.append(np.array(mat.inverted()) @ np.diag([-1, -1, 1, 1]))
    checks["positions"].append(
        dict(
            rock=r["cm"],
            player=(cent + offset * 1250 / 975 * [1, -1, 1]).round(3).tolist(),
            player_margin_cm=1e6,
            hull_gap_cm=1e6,
            contacts={},
        )
    )
# Check animation keys and their midpoints. Rotation and position use the same path as act.placement.
models = []
for level, spec in meta["lods"].items():
    rig, (obj,) = import_fbx(out / spec["file"])
    models.append(chamber.clouds(obj))
    if level == "0":
        driver = rig
    if "quick" in args:
        break
assert (
    min(v[1][0] for v in rock.values()) > -260
    and max(v[2][2] for v in rock.values()) < 420
)
assert all(v[1][1] > -340 and v[2][1] < 340 for v in rock.values())
for clipname in ["Drop", "Death", "Idle"]:
    src, _ = import_fbx(out / ("AS_Mater_" + clipname + ".fbx"))
    clip = src.animation_data.action
    anim = driver.animation_data_create()
    anim.action = clip
    anim.action_slot = clip.slots[0]
    start, last = map(round, clip.frame_range)
    samples = range(0, 2 * (last - start) + 1, 4 if "quick" in args else 1)
    checks[clipname] = len(samples)
    inv = {b.name: np.linalg.inv(np.array(b.matrix_local)) for b in driver.data.bones}
    for code in samples:
        t = code * 0.5
        scene.frame_set(start + int(t), subframe=t % 1)
        D = {b.name: np.array(b.matrix) @ inv[b.name] for b in driver.pose.bones}
        if clipname == "Drop":
            u = max(0, min((t - 12) / 46, 1))
            place = np.array(
                chamber.matrix(
                    705, 1120 * (1 - u * u), 0.24 * (1 - u * u * (3 - 2 * u))
                )
            )
        else:
            place = np.array(chamber.matrix(705, 0, 0))
        for index, to_local in enumerate(poses):
            row = checks["positions"][index]
            mat = to_local @ place
            for key, deform in D.items():
                transform = mat @ deform
                # Check every exported detail level, including the reduced tips.
                for level, data in enumerate(models):
                    if key not in data:
                        continue
                    xyz, faces = data[key]
                    p = xyz @ transform[:3, :3].T + transform[:3, 3]
                    low, high = p.min(0), p.max(0)
                    # Lower bound on gap to the full prism, using all vertices of each link.
                    gap = max(*(corners.min(0) - high), *(low - corners.max(0)))
                    row["player_margin_cm"] = min(
                        row["player_margin_cm"], round(float(gap), 2)
                    )
                    margin = max(*(rock["UCX"][1] - high), *(low - rock["UCX"][2]))
                    if margin < row["hull_gap_cm"]:
                        # A separating face gives a conservative distance, including the tapered back.
                        for plane in planes:
                            margin = max(margin, (p @ plane[:3]).min() + plane[3])
                        row["hull_gap_cm"] = min(
                            row["hull_gap_cm"], round(float(margin), 3)
                        )
                    if high[0] < -260 or low[2] > 420 or high[1] < -340 or low[1] > 340:
                        continue
                    tree = None
                    for label, (solid, lo, hi) in rock.items():
                        if (low > hi).any() or (high < lo).any():
                            continue
                        if tree is None:
                            tree = Tree.FromPolygons(
                                p.tolist(), faces, all_triangles=True
                            )
                        hits = tree.overlap(solid)
                        if hits:
                            entry = f"{clipname}/{key}/{label}/L{level}"
                            interval = row["contacts"].setdefault(entry, [t, t])
                            interval[1] = t
    print(
        clipname,
        [
            (item["player_margin_cm"], list(item["contacts"])[:10])
            for item in checks["positions"]
        ],
        flush=True,
    )

checks["detail_levels"] = len(models)
(out / "cover.json").write_text(json.dumps(checks, indent=2, default=float) + "\n")
assert all(
    not item["contacts"] and item["player_margin_cm"] > 0
    for item in checks["positions"]
)
print("PASS", checks["rock_margin_cm"], checks["collision_margin_cm"])
