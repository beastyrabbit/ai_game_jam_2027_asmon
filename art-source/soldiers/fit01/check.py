"""Reimport, enumerate control corners, deform the actual vertices and compare fixed exports."""

import sys, json, time, itertools
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import proportions as fit
from proportions import ck, keys
import kit, blkit as bk
from mathutils.kdtree import KDTree

root = Path(sys.argv[sys.argv.index("--") + 1])
meta = json.loads((root / "Fit01.json").read_text())
scene = bk.reset()
master, _ = ck.import_fbx(fit.here.parents[1] / "export/spare/SK_Spare.fbx")
ref = ck.reference(master)
n = 0


def read(name, shaped):
    arm, (obj,) = ck.import_fbx(root / f"SK_{name}.fbx")
    assert ck.reference(arm) == ref
    mesh = obj.data
    assert len(mesh.vertices) == meta["files"][name]["vertices"]
    assert bk.tris(obj) == meta["files"][name]["triangles"]
    xyz = np.array([v.co[:] for v in mesh.vertices])
    d = []
    if shaped:
        blocks = mesh.shape_keys.key_blocks
        assert list(blocks.keys())[1:] == list(fit.shapes), list(blocks.keys())
        for key in fit.shapes:
            points = np.array([v.co[:] for v in blocks[key].data])
            assert np.linalg.norm(points - xyz) > 1
            d.append(points - xyz)
    else:
        assert mesh.shape_keys is None
    ids = []
    for v in mesh.vertices:
        ids.append(
            [
                (keys.index(obj.vertex_groups[g.group].name), g.weight)
                for g in v.groups
                if g.weight > 0
            ]
        )
    assert all(0 < len(w) <= 4 and abs(sum(y for _, y in w) - 1) < 1e-4 for w in ids)
    targets = np.array([max(i, key=lambda g: g[1])[0] for i in ids])
    extra = [(i, w) for i, w in enumerate(ids) if len(w) > 1]
    return obj, xyz, np.array(d), targets, extra


def skin(data, p, m):
    _, _, _, ids, extra = data
    r = m[ids]
    q = np.einsum("ijk,ik->ij", r[:, :3, :3], p) + r[:, :3, 3]
    for i, weights in extra:
        q[i] = sum(w * fit.apply(m[j], p[i]) for j, w in weights)
    return q


def anchors(data):
    _, p, _, ids, _ = data
    tree = KDTree(len(p))
    for i, v in enumerate(p):
        tree.insert(v, i)
    tree.balance()
    pairs = []
    for name, bone, ring, axis, spec in kit.seam_rows():
        for point in ring:
            hits = [
                i
                for _, i, _ in tree.find_range(point, 0.003)
                if ids[i] == keys.index(bone)
            ]
            assert len(hits) == 2, (name, bone, point, hits)
            pairs.append(hits)
    return np.array(pairs)


def mix(data, w):
    return data[1] + np.einsum("i,ijk->jk", w, data[2])


def cases():
    yield from fit.presets
    if "quick" in sys.argv:
        return
    for sex, h, w, c in itertools.product(
        ("F", "M"),
        (155, 205),
        itertools.product((0, 1), repeat=3),
        itertools.product((-1, 1), repeat=6),
    ):
        yield sex, h, w, c
    rng = np.random.default_rng(2027)
    for i in range(128):
        yield (
            ("M", "F")[i % 2],
            rng.uniform(155, 205),
            rng.random(3),
            rng.uniform(-1, 1, 6),
        )


bodies = {s: read("Body_" + s, True) for s in ("M", "F")}
suits = {s: read("A01_" + s, True) for s in ("M", "F")}
neutral = suits["M"]
rings = anchors(neutral)
assert len(rings) == 160
assert meta["sets"]["A01"]["parts"] == list(kit.outfit("11111"))
assert set(meta["sets"]["A01"]["parts"]).isdisjoint(meta["sets"]["Body"]["parts"])


# Under A01 no unprotected skin may be present, including at the seals.
# Spare's atlas marks exposed skin with the blue bit of FinishMask.
def skin_loops(obj):
    mask = obj.data.color_attributes["FinishMask"]
    return sum(v.color[2] > 0.5 for v in mask.data)


for s in suits:
    assert skin_loops(bodies[s][0]) > 0
    assert skin_loops(suits[s][0]) == 0
    assert np.array_equal(suits[s][3], neutral[3])
    for data in (suits[s], bodies[s]):
        assert np.isfinite(data[2]).all()
maxgap = maxgrip = maxreach = maxbake = maxheight = 0
count = 0
start = time.perf_counter()
for i, (sex, h, w, c) in enumerate(cases()):
    body = bodies[sex]
    suit = suits[sex]
    p = mix(suit, w)
    bp = mix(body, w)
    if i < 6:
        baked = read(f"A01_Fixed_{i + 1}", False)
        assert np.array_equal(suit[3], baked[3])
        maxbake = max(maxbake, float(abs(p - baked[1]).max()))
    rest = fit.rest(h, c, meta["base_crown_cm"])
    for name, (pose, prop) in fit.poses().items():
        matrices, gun, reach = fit.moved(rest, name)
        assert (
            np.array_equal(matrices["root"], np.eye(4))
            and meta["hit_capsule"] == fit.capsule
        )
        m = np.stack([matrices[k] for k in keys])
        actual = skin(suit, p, m)
        assert np.isfinite(actual).all()
        gap = np.linalg.norm(actual[rings[:, 0]] - actual[rings[:, 1]], axis=1)
        maxgap = max(maxgap, float(gap.max()))
        if name == "stand":
            height = np.ptp(skin(body, bp, m)[:, 2])
            maxheight = max(maxheight, float(abs(height - h)))
        if name == "aim":
            maxreach = max(maxreach, reach)
            for k in ("hand_l", "hand_r"):
                slot = np.linalg.inv(pose[k]) @ prop
                maxgrip = max(maxgrip, float(abs(matrices[k] @ slot - gun).max()))
        count += 1
    if i % 256 == 0:
        print(
            "TEST",
            i + 1,
            count,
            maxgap,
            maxgrip,
            maxreach,
            maxbake,
            maxheight,
            flush=True,
        )
stats = dict(
    bodies=i + 1,
    poses=count,
    seam_pairs=len(rings),
    max_gap_cm=maxgap,
    max_grip_error_cm=maxgrip,
    max_reach_extension=maxreach,
    max_baked_error_cm=maxbake,
    max_height_error_cm=maxheight,
    active_skin_loops=0,
    seconds=round(time.perf_counter() - start, 3),
)
print(stats, flush=True)
assert (
    maxgap < 0.003
    and maxgrip < 0.001
    and maxbake < 0.002
    and maxheight < 0.01
    and maxreach == 0
)
if "quick" not in sys.argv:
    (root / "checks.json").write_text(json.dumps(stats, indent=2) + "\n")
