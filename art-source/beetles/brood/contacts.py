"""Intersections between individual rigid groups on deformed meshes."""

from itertools import combinations, product
from collections import defaultdict
from mathutils.bvhtree import BVHTree
import numpy as np
import chamber


def bvh(xyz, tri):
    return BVHTree.FromPolygons(xyz.tolist(), tri, all_triangles=True)


class Check:
    def __init__(self, obj, parents):
        self.data = chamber.clouds(obj)
        self.pairs = []
        self.rest = {}
        self.corners = {}
        self.legs = []
        for k, (v, f) in self.data.items():
            self.rest[k] = bvh(v, f)
            self.corners[k] = np.array(list(product(*zip(v.min(0), v.max(0)))))
        for a, b in combinations(self.data, 2):
            if (parents[a] == b or parents[b] == a) and "_lid_" not in a + b:
                continue
            if set((a, b)) == {"chest", "brood"}:
                continue
            if "offering" in (a, b) and (
                a.startswith("palm_") or b.startswith("palm_")
            ):
                continue
            if len(self.data[a][0]) < len(self.data[b][0]):
                a, b = b, a
            self.pairs.append((a, b))

    def test(self, D):
        bounds = {}
        inv = {}
        hits = []
        for k, v in self.corners.items():
            q = v @ D[k][:3, :3].T + D[k][:3, 3]
            bounds[k] = q.min(0), q.max(0)
        for a, b in self.pairs:
            lo, hi = bounds[a]
            other, end = bounds[b]
            if any(hi[i] < other[i] or end[i] < lo[i] for i in range(3)):
                continue
            if a not in inv:
                inv[a] = np.linalg.inv(D[a])
            mat = inv[a] @ D[b]
            v, f = self.data[b]
            if self.rest[a].overlap(bvh(v @ mat[:3, :3].T + mat[:3, 3], f)):
                hits.append(a + "/" + b)
        return hits

    def floor(self, D):
        return min(
            float((v @ D[k][2, :3]).min() + D[k][2, 3])
            for k, (v, _) in self.data.items()
        )


def probe(obj, location, tree, labels, stride):
    import act, anatomy

    check = Check(obj, {k: par for k, (_, par) in anatomy.joints.items()})
    for name, (n, loop, hung, cue) in act.clips.items():
        bad = defaultdict(list)
        low = 10000.0
        for i in sorted(set(range(0, n + 1, stride)) | {n, cue or 0}):
            D = act.sample(name, i, location)
            for pair in check.test(D):
                bad[pair].append(i)
            if hung or name == "Drop":
                G = act.placement(i / n if name == "Drop" else 0, location)
                excluded = ["brood"] if hung else []
                extra = chamber.collision(tree, labels, G, check.data, D, excluded)
                for k, items in extra.items():
                    if k.startswith("foot_") and hung:
                        continue
                    for part in items:
                        bad[k + "." + part].append(i)
            else:
                low = min(low, check.floor(D))
        print(
            name,
            round(low, 2),
            {k: (min(v), max(v)) for k, v in bad.items()},
            flush=True,
        )
