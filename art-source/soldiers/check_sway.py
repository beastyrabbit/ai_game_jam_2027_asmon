"""Measure the moving equipment on reimported modular FBX, including half frames."""

import sys, json, itertools
from pathlib import Path
import bpy
from mathutils import Matrix as M, Vector as V
from mathutils.bvhtree import BVHTree
from mathutils.geometry import intersect_ray_tri

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import check_kit as ck, sway


def read_motion(path):
    scene = bpy.context.scene
    scene.render.fps = sway.FPS
    arm, _ = ck.import_fbx(path)
    assert set(arm.data.bones.keys()) == set(ck.bones)
    clip = arm.animation_data.action
    start, end = map(round, clip.frame_range)
    src = list(sway.impulse())
    assert end - start + 1 == len(src) == sway.spec()["frames"]
    frames = []
    rest = ck.posture({})
    for i in range(2 * (end - start) + 1):
        scene.frame_set(start + i // 2, subframe=(i % 2) * 0.5)
        offsets = {}
        for b in arm.pose.bones:
            delta = b.matrix @ b.bone.matrix_local.inverted()
            offsets[b.name] = delta
            if b.name not in sway.LINKS:
                assert max(abs(x) for row in delta - M.Identity(4) for x in row) < 0.001, b.name
        if not i % 2:
            for k, expected in sway.apply(rest, src[i // 2]).items():
                assert max(abs(x) for row in offsets[k] - expected for x in row) < 0.002, (i, k)
        frames.append(offsets)
    return frames


def group(k):
    return "cloth_top" if k == "cloth_hem" else k if k in sway.LINKS else None


class Surface:
    def __init__(self, part, faces):
        ids = sorted(set(itertools.chain.from_iterable(faces)))
        remap = {i: j for j, i in enumerate(ids)}
        self.points = [(part.v[i], part.w[i]) for i in ids]
        self.faces = [tuple(remap[i] for i in f) for f in faces]

    def tree(self, pose):
        xyz = [sum((pose[k] @ p * w for k, w in groups), V()) for p, groups in self.points]
        self.xyz = xyz
        return BVHTree.FromPolygons(xyz, self.faces, all_triangles=True)


def split(parts):
    fixed, moving = {}, {}
    for name, part in parts.items():
        by_link = {}
        for f in part.f:
            links = {group(k) for i in f for k, _ in part.w[i]}
            assert len(links) == 1
            by_link.setdefault(links.pop(), []).append(f)
        fixed[name] = Surface(part, by_link.pop(None))
        for link, faces in by_link.items():
            moving[name, link] = Surface(part, faces)
        weights = {k for w in part.w for k, _ in w if k in sway.LINKS}
        expected = {k for k in sway.LINKS if k.startswith("pouch") == (name == "Gear_Pouches")}
        assert weights == (expected if name.endswith("_Chest") or name == "Gear_Pouches" else set()), name
    return fixed, moving


def at_pin(link, base, loose, fixed, i, j):
    # A plate can span several cm behind the axle. Test where the two
    # triangles actually intersect in the mounting frame.
    parent, (x, y, z), *_ = sway.LINKS[link]
    inv = base[parent].inverted()

    def inside(p):
        q = inv @ p
        return (q.x - x) ** 2 + (q.z - z) ** 2 <= 1.55**2 and abs(q.y - y) < 5.2

    a, b = [[s.xyz[v] for v in s.faces[n]] for s, n in ((loose, i), (fixed, j))]
    if all(map(inside, a)) or all(map(inside, b)):
        return True
    found = False
    for face, edges in ((a, b), (b, a)):
        for t in range(3):
            start = edges[t - 1]
            d = edges[t] - start
            p = intersect_ray_tri(*face, d, start, True)
            if p is None or (p - start).length > d.length + 0.001:
                continue
            if not inside(p):
                return False
            found = True
    return found


def check(level, parts, motion):
    fixed, moving = split(parts)
    errors = {}
    for name, base, gun in ck.samples():
        obstacles = {k: s.tree(base) for k, s in fixed.items()}
        for frame, offsets in enumerate(motion):
            pose = base.copy()
            for k, (parent, *_) in sway.LINKS.items():
                source = "spine_04" if parent == "cloth_top" else parent
                pose[k] = base[source] @ offsets[k]
            active = {key: s.tree(pose) for key, s in moving.items()}
            for (owner, k), tree in active.items():
                for other, obstacle in obstacles.items():
                    if other != owner and owner.endswith("_Chest") and parts[other].slot == "Chest":
                        continue
                    hits = tree.overlap(obstacle)
                    if not hits:
                        if owner == other:
                            errors.setdefault((name, owner, k, "detached"), frame / 2)
                        continue
                    if owner == other:
                        hits = [
                            (i, j)
                            for i, j in hits
                            if not at_pin(k, base, moving[owner, k], fixed[owner], i, j)
                        ]
                    if hits:
                        i, j = hits[0]
                        errors.setdefault(
                            (name, owner, k, other),
                            (
                                frame / 2,
                                len(hits),
                                [
                                    tuple(round(x, 1) for x in fixed[other].points[v][0])
                                    for v in fixed[other].faces[j]
                                ],
                            ),
                        )
            for ((owner, k), a), ((other, h), b) in itertools.combinations(active.items(), 2):
                if owner != other and parts[owner].slot == parts[other].slot:
                    continue
                if a.overlap(b):
                    errors.setdefault((name, owner, k, other, h), frame / 2)
    if errors:
        for k, v in errors.items():
            print("COLLISION", level, k, v, flush=True)
    else:
        print("PASS sway", level, len(motion), len(moving), flush=True)
    return errors


def run(root, clip):
    meta = json.loads((root / "sizes.json").read_text())
    assert meta["sway"] == sway.spec() and clip.name == meta["sway"]["clip"]
    failures = 0
    for level in range(4):
        parts = ck.read(root, meta, level, gear=True)
        frames = read_motion(clip)
        failures += len(check(level, parts, frames))
    assert not failures, failures


if __name__ == "__main__":
    run(*[Path(s).resolve() for s in sys.argv[sys.argv.index("--") + 1 :]])
