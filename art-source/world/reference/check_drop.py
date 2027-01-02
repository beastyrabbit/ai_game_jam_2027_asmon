"""Check the game FBX drop against original and moving arcs, in world centimetres."""

import sys
from collections import defaultdict
from itertools import pairwise
from math import dist, radians
from pathlib import Path

import bpy
import numpy as np
from mathutils import Euler, Matrix
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent))
import common
from ring_state import sample
from terrain_install import read


def load(path):
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.fbx(filepath=str(path))
    return set(bpy.context.scene.objects) - before


def geometry(mesh):
    xyz = np.empty((len(mesh.vertices), 3), "f")
    mesh.vertices.foreach_get("co", xyz.ravel())
    mesh.calc_loop_triangles()
    faces = np.empty((len(mesh.loop_triangles), 3), "i")
    mesh.loop_triangles.foreach_get("vertices", faces.ravel())
    return xyz, faces


def transform(xyz, m):
    return xyz @ m[:3, :3].T + m[:3, 3]


def rigid(folder, name):
    objs = load(folder / (name + ".fbx"))
    result = []
    for lod in range(3):
        obj = next(o for o in objs if o.name == name + "_LOD" + str(lod))
        xyz, faces = geometry(obj.data)
        xyz = transform(xyz, np.array(obj.matrix_world)) * 100
        result.append((xyz, faces))
    return result


def pose(xyz, r):
    rot = Euler(tuple(map(radians, (r["roll"], -r["pitch"], -r["yaw"]))))
    return (xyz @ np.array(rot.to_matrix()).T) * [1, -1, 1] + r["cm"]


def tree(xyz, faces):
    return BVHTree.FromPolygons(xyz.tolist(), faces.tolist(), all_triangles=True)


def check_grips(world, cave, placement):
    """Match the eight authored claw tips to the actual high-detail FBX surfaces."""
    targets = placement["targets"]
    assert len(targets) == 8
    roots = {}
    seen = defaultdict(int)
    for row in cave["instances"]:
        name = row["mesh"]
        if not name.startswith("SM_Brut_Strang"):
            continue
        index = seen[name]
        seen[name] += 1
        key = name.removeprefix("SM_Brut_") + (f".{index:03d}" if index else "")
        roots[key] = row
    parts = {}
    for leg, target in targets.items():
        row = roots[target["mesh"]]
        name = row["mesh"]
        if name not in parts:
            parts[name] = rigid(world / "brut", name)[0]
        xyz, faces = parts[name]
        surface = tree(pose(xyz * row["scale"], row), faces)
        spot = np.array(target["cm"]) * [-1, 1, 1] + placement["origin_cm_ue"]
        error = surface.find_nearest(spot)[3]
        print("Grip", leg, target["mesh"], "offset cm", error, flush=True)
        assert error < 0.1, (leg, target["mesh"], error)


def check_landings(folder, group, event, drop):
    assert event["releaseClipSec"] == drop["release_seconds"]
    assert event["bodyContactClipSec"] == drop["impact_seconds"]
    assert event["clipEndSec"] == drop["end_seconds"]
    hull = drop["landing"]["hull_xy_world_cm"]
    cover = read(folder / "cover.json")
    assert len(cover["positions"]) == 3
    targets = [group["instances"][t["groundIndex"]]["cm"][:2] for t in event["tracks"]]
    # The complete player footprint and debris must fit without overlapping.
    radius = 105
    half_diagonal = dist(cover["player_prism_cm"][:2], (0, 0)) / 2
    shelter = min(dist(c, r["player"][:2]) for c in targets for r in cover["positions"])
    assert shelter > radius + half_diagonal

    def gap(q, a, b):
        v = np.subtract(b, a)
        t = np.clip(np.dot(np.subtract(q, a), v) / max(np.dot(v, v), 1e-12), 0, 1)
        return dist(q, a + t * v)

    # check_core separately excludes the entire bounding rectangle.
    margin = min(gap(c, a, b) for c in targets for a, b in pairwise(hull + hull[:1]))
    assert margin > radius
    print(
        "Minimum cm from pile centres to outline and cover", margin, shelter, flush=True
    )


def check(folder, levels):
    scene = common.reset()
    m = read(folder / "Mater.json")
    drop = m["drop"]
    assert m["fps"] == 30 and drop["release_frame"] == 12
    scene.render.fps = m["fps"]
    world = Path(common.EXPORT)
    cave = read(world / "brut/hoehle.json")
    group = read(world / "ringfall/szene.json")
    event = group["events"][drop["event"]]
    check_grips(world, cave, m["placement"])
    check_landings(folder, group, event, drop)
    old = rigid(world / "brut", "SM_Brut_Ringbruch")
    assert 770 < np.max(old[0][0][:, 0]) < 800
    parts = {
        name: rigid(world / "ringfall", name)
        for name in {r["mesh"] for r in group["instances"]}
    }
    for xyz, _ in parts["SM_Ringfall_Schutt"]:
        assert max(xyz[:, 2]) < 35 and max(np.linalg.norm(xyz[:, :2], axis=1)) < 105
    (motion,) = [o for o in load(folder / "AS_Mater_Drop.fbx") if o.type == "ARMATURE"]
    clip = motion.animation_data.action
    start, last = map(round, clip.frame_range)
    assert last - start == 72
    for level in levels:
        models = load(folder / m["lods"][str(level)]["file"])
        (rig,) = [o for o in models if o.type == "ARMATURE"]
        (obj,) = [o for o in models if o.type == "MESH"]
        anim = rig.animation_data_create()
        anim.action = clip
        anim.action_slot = clip.slots[0]
        lod = min(2, level)
        orig = [
            (i, tree(pose(old[lod][0], cave["instances"][i]), old[lod][1]))
            for i in event["caveIndices"]
        ]
        intact = defaultdict(list)
        hits = defaultdict(list)
        matrices = drop["ue_world_matrices"]
        assert len(matrices) == last - start + 1
        for half in range(2 * drop["release_frame"], 2 * len(matrices) - 1):
            i, sub = divmod(half, 2)
            mat = Matrix(matrices[i])
            if sub:
                mat = mat.lerp(Matrix(matrices[i + 1]), 0.5)
            scene.frame_set(start + i, subframe=0.5 * sub)
            evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
            xyz, faces = geometry(evaluated.data)
            # The imported rig stores centimetres in bone-local Blender coordinates.
            body = tree(transform(xyz * [1, -1, 1], np.asarray(mat)), faces)
            state = sample(event, (half / 2 - drop["release_frame"]) / m["fps"])
            for index, shape in orig:
                if not sub and body.overlap(shape):
                    intact[index].append(i)
            for index, row in enumerate(group["instances"]):
                if not state["visible"].get(index, state["torn"]):
                    continue
                for detail, (vertices, triangles) in enumerate(parts[row["mesh"]]):
                    if body.overlap(
                        tree(pose(vertices, state["poses"].get(index, row)), triangles)
                    ):
                        hits[index, detail].append(half / 2)
        windows = {i: [min(f), max(f)] for i, f in intact.items()}
        print("Drop", level, "control", windows, "hits", dict(hits), flush=True)
        if level == 0:
            official = read(folder / "verification.json")["ring_if_left_in_place"]
            assert [windows[i] for i in event["caveIndices"]] == [
                official["Ringbruch" + (f".{j:03}" if j else "")] for j in range(4)
            ], "Control failed"
        assert not hits


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :]
    check(Path(args[0]), list(map(int, args[1:])) or range(4))
