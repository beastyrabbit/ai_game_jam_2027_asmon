"""Examine the imported triangle corners rather than just counting UV layers."""

from pathlib import Path
import sys, json
import bpy, numpy as np


def overlaps(uv):
    # Reject intersecting interiors, allow adjacent triangles to share an edge.
    low = uv.min(1)
    high = uv.max(1)
    order = np.argsort(low[:, 0])
    pairs = []
    sorted_x = low[order, 0]
    for j, i in enumerate(order):
        last = np.searchsorted(sorted_x, high[i, 0], side="left")
        candidates = order[j + 1 : last]
        hits = candidates[
            (high[candidates, 1] > low[i, 1]) & (low[candidates, 1] < high[i, 1])
        ]
        pairs.extend((i, k) for k in hits)
    out = np.zeros(len(uv), bool)
    if pairs:
        a, b = np.array(pairs).T
        edges = np.roll(uv, 1, 1) - uv
        axes = np.concatenate((edges[a], edges[b]), 1)[:, :, [1, 0]] * [1, -1]
        axes /= np.maximum(1.0e-10, np.linalg.norm(axes, axis=2, keepdims=True))
        x = uv[a] @ axes.transpose(0, 2, 1)
        y = uv[b] @ axes.transpose(0, 2, 1)
        depth = np.minimum(x.max(1) - y.min(1), y.max(1) - x.min(1))
        use = (depth > 1.0e-8).all(1)
        out[a[use]] = True
        out[b[use]] = True
    return out


def measure(ob, split=False):
    me = ob.data
    me.calc_loop_triangles()
    faces = np.array([t.vertices[:] for t in me.loop_triangles])
    corners = np.array([t.loops[:] for t in me.loop_triangles])
    ids = np.array([t.material_index for t in me.loop_triangles])
    assert len(faces) and me.uv_layers.active
    xyz = np.array([v.co[:] for v in me.vertices])[faces]
    uv = np.array([v.uv[:] for v in me.uv_layers.active.data])[corners]
    assert np.isfinite(uv).all()
    e = xyz[:, 1:] - xyz[:, :1]
    d = uv[:, 1:] - uv[:, :1]
    det = np.abs(np.linalg.det(d))
    area = np.linalg.norm(np.cross(e[:, 0], e[:, 1]), axis=1)
    # Singular-value ratio of the derivative in an orthonormal surface frame.
    gram = e @ e.transpose(0, 2, 1)
    valid = (area > 1e-8) & (det > 1e-11)
    r = np.zeros(len(area))
    g = np.linalg.pinv(gram[valid])
    trace = np.trace(d[valid].transpose(0, 2, 1) @ g @ d[valid], axis1=1, axis2=2)
    s = trace * area[valid] / det[valid] * 0.5
    r[valid] = s + np.sqrt(np.maximum(0, s * s - 1))
    collision = overlaps(uv) if split or ob.name.startswith("Panel_") else None
    if split:
        edges = {
            key
            for i in np.flatnonzero(
                (r > 1.65) | (np.linalg.det(d) < 0) | ~valid | collision
            )
            for key in me.polygons[me.loop_triangles[i].polygon_index].edge_keys
        }
        for e in me.edges:
            if e.key in edges:
                e.use_seam = True
        return bool(edges)
    stats = {}
    for i, mat in enumerate(me.materials):
        in_slot = ids == i
        if not in_slot.any():
            continue
        use = in_slot & valid
        stats[mat.name] = dict(
            triangles=int(in_slot.sum()),
            flat_uv=int((in_slot & (det <= 1e-11)).sum()),
            flat_xyz=int((in_slot & (area <= 1e-8)).sum()),
            overlap=int((collision & in_slot).sum()) if collision is not None else None,
            stretch_max=round(float(r[use].max()), 3) if use.any() else None,
            stretch_p95=round(float(np.percentile(r[use], 95)), 2)
            if use.any()
            else None,
            coverage_cm2=round(float(area[use].sum() / 2), 2),
            images=[
                n.image.name
                for n in mat.node_tree.nodes
                if n.type == "TEX_IMAGE" and n.image
            ]
            if mat.node_tree
            else [],
        )
    return stats


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[2] / "export/ovid"
    out = Path(sys.argv[-1])
    report = {}
    for path in sorted(root.glob("SK_Ovid*.fbx")):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        bpy.ops.import_scene.fbx(filepath=str(path))
        entries = {
            o.name: measure(o) for o in bpy.context.scene.objects if o.type == "MESH"
        }
        report[path.stem] = entries
        print(
            path.name,
            [
                (
                    k,
                    {
                        key: (v["flat_uv"], v["stretch_p95"], len(v["images"]))
                        for key, v in m.items()
                    },
                )
                for k, m in entries.items()
            ],
        )
    (out / "legacy_uv.json").write_text(json.dumps(report, indent=2) + "\n")
