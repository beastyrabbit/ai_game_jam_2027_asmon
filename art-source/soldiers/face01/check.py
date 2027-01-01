"""FBX round trip. Test seam invariance and containment in the rigid A01 shell."""

from pathlib import Path
from itertools import product
from collections import Counter
import sys, json
import numpy as np
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "fit01")]
import proportions as fit
from proportions import ck
import blkit as bk, kit

out = Path(sys.argv[sys.argv.index("--") + 1])
src = here.parents[1] / "export"
spec = json.loads((out / "Face01.json").read_text())
bk.reset()
refarm, _ = ck.import_fbx(src / "spare/SK_Spare.fbx")
ref = ck.reference(refarm)


def read(path):
    rig, (obj,) = ck.import_fbx(path)
    assert ck.reference(rig) == ref
    return obj


def points(data):
    return np.array([v.co[:] for v in data])


def rigid(ob, i, bone):
    groups = [g for g in ob.data.vertices[i].groups if g.weight > 0]
    return (
        len(groups) == 1
        and groups[0].weight > 0.99999
        and ob.vertex_groups[groups[0].group].name == bone
    )


def shell(ob):
    # Find the one continuous, closed inner helmet hull. Ignore details and visor.
    mesh = ob.data
    p = points(mesh.vertices)
    ids = np.arange(len(p))
    for e in mesh.edges:
        i, j = e.vertices
        if ids[i] != ids[j]:
            ids[ids == ids[i]] = ids[j]
    (component,) = [k for k in np.unique(ids) if np.ptp(p[ids == k, 2]) > 20]
    assert all(rigid(ob, int(i), "head") for i in np.where(ids == component)[0])
    faces = [
        tuple(f.vertices)
        for f in mesh.loop_triangles
        if ids[f.vertices[0]] == component
    ]
    assert faces
    counts = Counter(tuple(sorted((f[i - 1], f[i]))) for f in faces for i in range(3))
    assert set(counts.values()) == {2}, Counter(counts.values())
    return BVHTree.FromPolygons(p.tolist(), faces, all_triangles=True)


def inside(ob, tree):
    assert all(rigid(ob, i, "head") for i in range(len(ob.data.vertices)))
    p = points(ob.data.vertices)
    hair = BVHTree.FromPolygons(
        p.tolist(),
        [tuple(f.vertices) for f in ob.data.loop_triangles],
        all_triangles=True,
    )
    assert not tree.overlap(hair), ob.name
    gaps = []
    for v in ob.data.vertices:
        at, n, _, gap = tree.find_nearest(v.co)
        assert (v.co - at).dot(n) < 0, (ob.name, v.index, gap)
        gaps.append(gap)
    return min(gaps)


def seam(ob, targets, start=0):
    p = points(ob.data.vertices)
    ids = []
    for v in ring:
        (i,) = np.where(np.linalg.norm(p[start:] - v, axis=1) < 0.001)[0]
        ids.append(int(i + start))
    assert all(rigid(ob, i, "neck_02") for i in ids)
    blocks = ob.data.shape_keys.key_blocks
    assert list(blocks.keys())[1:] == list(targets)
    for k in targets:
        vals = points(blocks[k].data)
        assert np.isfinite(vals).all() and np.array_equal(vals[ids], p[ids])
        assert np.linalg.norm(vals - p) > 0.1
    return p[ids]


def cases():
    yield from fit.presets
    yield from product(
        ("F", "M"), (155, 205), product((0, 1), repeat=3), product((-1, 1), repeat=6)
    )
    rng = np.random.default_rng(2027)
    for i in range(128):
        yield (
            ("M", "F")[i % 2],
            rng.uniform(155, 205),
            rng.random(3),
            rng.uniform(-1, 1, 6),
        )


ring = np.array(next(kit.seam_rows())[2])
assert len(ring) == 20
helmet = read(src / "spare/modules/SK_Spare_A01_Helmet.fbx")
helmet.data.calc_loop_triangles()
hull = shell(helmet)
old = points(read(src / "spare/modules/SK_Spare_Head.fbx").data.vertices)
heads = {}
bodies = {}
clearance = {}
for name, row in spec["files"].items():
    path = out / ("SK_" + name + ".fbx")
    ob = read(path)
    assert path.stat().st_size == row["bytes"] and bk.tris(ob) == row["triangles"]
    assert len(ob.data.vertices) == row["vertices"]
    assert ob.data.uv_layers["Local"]
    colors = ob.data.color_attributes[spec["color"]]
    rgba = np.empty(len(colors.data) * 4, dtype="f")
    colors.data.foreach_get("color", rgba)
    assert np.isfinite(rgba).all() and np.ptp(rgba.reshape(-1, 4)[:, :3]) > 0.03
    if name.startswith("Face"):
        heads[name[-1]] = seam(ob, spec["targets"])
        assert abs(points(ob.data.vertices)[:, 2].max() - spec["base_crown_cm"]) < 0.001
    elif name.endswith("_Fit"):
        ob.data.calc_loop_triangles()
        clearance[name] = inside(ob, hull)
    else:
        assert all(rigid(ob, i, "head") for i in range(len(ob.data.vertices)))
for sex in ("F", "M"):
    body = read(src / f"fit01/SK_Body_{sex}.fbx")
    assert np.array_equal(points(body.data.vertices)[: len(old)], old)
    assert all(
        max(f.vertices) < len(old) or min(f.vertices) >= len(old)
        for f in body.data.polygons
    )
    bodies[sex] = seam(body, fit.shapes, len(old))


def transform(p, m):
    return p @ m[:3, :3].T + m[:3, 3]


worst = 0
count = 0
# Both independent morph bases have zero displacement on the ring. Hence
# comparing these same points is exact for every simultaneous slider mixture.
for i, (sex, h, w, c) in enumerate(cases()):
    rest = fit.rest(h, c, spec["base_crown_cm"])
    for pose in fit.poses():
        m = fit.moved(rest, pose)[0]["neck_02"]
        for head in heads.values():
            gap = np.linalg.norm(transform(head, m) - transform(bodies[sex], m), axis=1)
            worst = max(worst, float(gap.max()))
            count += 1
assert count == 17456 and worst < 0.001
result = dict(
    variants=i + 1,
    poses=list(fit.poses()),
    head_body_checks=count,
    seam_pairs=len(ring),
    max_gap_cm=worst,
    helmet="SK_Spare_A01_Helmet",
    min_vertex_clearance_cm=clearance,
    helmet_triangle_intersections=0,
    replace_first_vertices_in_fit01_source_only=len(old),
    skeleton_bones=len(ref),
    bytes=sum(r["bytes"] for r in spec["files"].values()),
)
print(result)
(out / "checks.json").write_text(json.dumps(result, indent=2) + "\n")
