"""Check actual animated mesh triangles between distinct legs, and ground clearance.
Blender -P check_contacts.py -- SOURCE_DIR [LOD count] [substeps per frame]
"""

import os
import sys
import itertools
from collections import defaultdict

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "lib"))
import rigkit


def groups(ob):
    def group(name):
        parts = name.split("_")
        if parts[0] in ("front", "mid", "rear"):
            return parts[0] + "_" + parts[-1]
        if parts[0] in ("head", "jaw", "tusk", "lid", "fan", "iris"):
            return "face"
        return "trunk"

    names = [group(v.name) for v in ob.vertex_groups]
    vertex = [names[max(v.groups, key=lambda g: g.weight).group] for v in ob.data.vertices]
    faces = defaultdict(list)
    for tri in ob.data.loop_triangles:
        # The neck is skin shared by chest and skull. It belongs to the torso,
        # including coarse triangles that reach all the way to a shoulder socket.
        regions = {vertex[i] for i in tri.vertices}
        key = "trunk" if "trunk" in regions else regions.pop()
        faces[key].append(tuple(tri.vertices))
    result = {}
    for key, tris in faces.items():
        if key == "trunk":
            continue
        idx, inverse = np.unique(tris, return_inverse=True)
        result[key] = idx, inverse.reshape(-1, 3).tolist()
    assert len(result) == 7
    return result


def overlaps(parts, xyz):
    boxes, trees = {}, {}
    for key, (idx, _) in parts.items():
        v = xyz[idx]
        boxes[key] = v.min(0), v.max(0)
    for a, b in itertools.combinations(parts, 2):
        if (boxes[a][1] < boxes[b][0]).any() or (boxes[b][1] < boxes[a][0]).any():
            continue
        for key in (a, b):
            if key not in trees:
                idx, faces = parts[key]
                trees[key] = BVHTree.FromPolygons(xyz[idx].tolist(), faces, all_triangles=True)
        hits = trees[a].overlap(trees[b])
        if hits:
            yield a, b, len(hits)


root, *args = sys.argv[sys.argv.index("--") + 1 :]
levels, steps = (list(map(int, args)) + [1, 1])[:2]
errors = 0
for kind in ("Runner", "Spitter", "Porter"):
    bpy.ops.wm.open_mainfile(filepath=os.path.abspath(os.path.join(root, "beetle_" + kind.lower() + ".blend")))
    arm = bpy.data.objects["Armature"]
    for lod in range(levels):
        ob = bpy.data.objects[f"SK_Beetle_{kind}_LOD{lod}"]
        ob.hide_set(False)
        index = groups(ob)
        xyz = np.empty(len(ob.data.vertices) * 3, "f")
        for action in list(bpy.data.actions):
            rigkit.play(arm, action)
            hits = defaultdict(list)
            low = 0
            samples = int(action.frame_range[1]) * steps + 1
            for i in range(samples):
                frame = i / steps
                bpy.context.scene.frame_set(int(frame), subframe=frame % 1)
                mesh = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
                mesh.vertices.foreach_get("co", xyz)
                assert np.isfinite(xyz).all()
                low = min(low, float(xyz[2::3].min()))
                for a, b, count in overlaps(index, xyz.reshape(-1, 3)):
                    hits[(a, b)].append((frame, count))
            for pair, events in hits.items():
                print(
                    "CONTACT",
                    kind,
                    lod,
                    action.name,
                    *pair,
                    len(events),
                    "peak",
                    max(events, key=lambda x: x[1]),
                    flush=True,
                )
            print("CHECK", kind, lod, action.name, samples, round(low, 3), flush=True)
            errors += bool(hits) or low < -0.05
assert not errors, errors
