"""Sample the actual visible cave meshes in local cm, +X towards the entrance."""

from pathlib import Path
import bpy, sys
import numpy as np
from mathutils import Vector as V, Matrix as M
from mathutils.bvhtree import BVHTree


def extract(dest):
    verts, faces, labels = [], [], []
    offset = 0
    graph = bpy.context.evaluated_depsgraph_get()
    for ob in bpy.context.scene.objects:
        if ob.type != "MESH" or ob.hide_render or ob.name == "Nebel":
            continue
        ev = ob.evaluated_get(graph)
        mesh = ev.data
        mesh.calc_loop_triangles()
        p = np.empty((len(mesh.vertices), 3), "f")
        mesh.vertices.foreach_get("co", p.ravel())
        mat = np.array(ev.matrix_world)
        p = (p @ mat[:3, :3].T + mat[:3, 3] + [22, 18, 26]) * [-100, -100, 100]
        f = np.empty((len(mesh.loop_triangles), 3), "i")
        mesh.loop_triangles.foreach_get("vertices", f.ravel())
        verts.append(p)
        faces.append(f + offset)
        offset += len(p)
        labels.extend([ob.name] * len(f))
    np.savez(dest, xyz=np.concatenate(verts), tri=np.concatenate(faces), labels=labels)
    print("Cave", len(set(labels)), len(labels))


if __name__ == "__main__":
    extract(Path(sys.argv[sys.argv.index("--") + 1]))


def matrix(offset, height, pitch):
    return (
        M.Translation((0, 0, height))
        @ M.Rotation(pitch, 4, "Y")
        @ M.Translation((offset, 0, 0))
    )


def read(path):
    data = np.load(path)
    return BVHTree.FromPolygons(
        data["xyz"].tolist(), data["tri"].tolist(), all_triangles=True
    ), data["labels"]


def fit(tree, labels, G, data):
    import anatomy as a, act

    anchors = {}
    transforms = act.frame(0, True)
    targets = {}
    for code, (base, knee, ankle) in a.mounts.items():
        s = 1 if code[-1] == "L" else -1
        direction = 1 if code[0] in "12" else -1
        p = np.array(M(transforms[a.joints["thigh_" + code][1]].tolist()) @ V(base))
        reach = np.linalg.norm(knee - base) + np.linalg.norm(ankle - knee)
        foot = M(transforms["foot_" + code].tolist()).to_3x3()
        tip = foot @ V((direction * 76, 15 * s, -43))
        options = []
        for x in range(-175, 201, 15):
            for y in range(137, 430, 12):
                w = G @ V(p + [x * direction, y * s, 0]) + G.to_3x3() @ tip
                hit, n, idx, d = tree.ray_cast((w.x, w.y, 1280), (0, 0, 1), 820)
                if hit is None or hit.z < 1390:
                    continue
                q = G.inverted() @ hit - tip
                delta = np.array(q) - p
                distance = np.linalg.norm(delta)
                if distance > reach - 35 or delta[2] < 83:
                    continue
                score = (
                    abs(x - 85) * 0.45
                    + abs(y - 310) * 0.6
                    + abs(delta[2] - 233) * 0.62
                    + abs(n.z + 1) * 25
                )
                if not str(labels[idx]).startswith("Strang"):
                    continue
                options.append((score, q, hit, labels[idx]))
        # Search for a three-centimetre bite into the root with a free shin and knee.
        best = None
        for score, q, hit, label in sorted(options, key=lambda row: row[0]):
            q = q + G.to_3x3().inverted() @ V((0, 0, 3))
            subset = {k: v for k, v in data.items() if k.endswith("_" + code)}
            yq = act.ik(
                base,
                knee,
                ankle,
                p,
                np.array(q),
                np.array([direction * 0.42, s * 0.6, -1.0]),
            )
            D = {
                "thigh_" + code: np.array(act.link(base, knee, p, yq)),
                "shin_" + code: np.array(act.link(knee, ankle, yq, np.array(q))),
                "foot_" + code: np.array(
                    M.Translation(q) @ foot.to_4x4() @ M.Translation(-V(ankle))
                ),
            }
            hitmap = collision(tree, labels, G, subset, D)
            if set(hitmap) != {"foot_" + code}:
                continue
            hh = hitmap["foot_" + code]
            if set(hh) != {label} or sum(hh.values()) > 44:
                continue
            best = (score, q, hit, label)
            break
        if best is None:
            return None, None
        anchors[code] = list(best[1])
        targets[code] = dict(cm=list(best[2]), mesh=str(best[3]))
    return anchors, targets


def clouds(ob):
    mesh = ob.data
    xyz = np.empty((len(mesh.vertices), 3), "f")
    mesh.vertices.foreach_get("co", xyz.ravel())
    mesh.calc_loop_triangles()
    faces = np.empty((len(mesh.loop_triangles), 3), "i")
    mesh.loop_triangles.foreach_get("vertices", faces.ravel())
    groups = np.array([v.groups[0].group for v in mesh.vertices])
    clouds = {}
    for g in ob.vertex_groups:
        ff = faces[groups[faces[:, 0]] == g.index]
        ids, order = np.unique(ff, return_inverse=True)
        clouds[g.name] = (xyz[ids], order.reshape(-1, 3).tolist())
    return clouds


def collision(tree, labels, G, data, D, exclude=()):
    from collections import Counter

    result = {}
    for k, (v, f) in data.items():
        if k.startswith(tuple(exclude)):
            continue
        mat = np.array(G) @ D[k]
        p = v @ mat[:3, :3].T + mat[:3, 3]
        b = BVHTree.FromPolygons(p.tolist(), f, all_triangles=True)
        hits = tree.overlap(b)
        if hits:
            result[k] = dict(Counter(str(labels[i]) for i, _ in hits))
    return result
