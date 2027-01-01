"""Triangle-level inter-bone contact survey, both bind mesh and evaluated FBX."""

import itertools
from collections import defaultdict, Counter
import numpy as np
from mathutils.bvhtree import BVHTree


class Survey:
    def __init__(self, obj):
        mesh = obj.data
        names = [g.name for g in obj.vertex_groups]
        owner = [
            names[max(v.groups, key=lambda x: x.weight).group] for v in mesh.vertices
        ]
        mesh.calc_loop_triangles()
        tris = defaultdict(list)
        self.mats = defaultdict(list)
        for t in mesh.loop_triangles:
            (k,) = {owner[i] for i in t.vertices}
            tris[k].append(tuple(t.vertices))
            self.mats[k].append(
                mesh.materials[t.material_index].name.split(".")[0].split("_")[-1]
            )
        self.raw = np.empty((len(owner), 3), "f")
        mesh.vertices.foreach_get("co", self.raw.ravel())
        self.groups = {}
        for k, tri in tris.items():
            ids, inv = np.unique(tri, return_inverse=True)
            self.groups[k] = (ids, inv.reshape(-1, 3))
        self.source = {k: self.raw[ids] for k, (ids, _) in self.groups.items()}
        self.count = Counter()
        self.detail = defaultdict(set)
        self.timing = defaultdict(set)
        self.total = 0
        self.z = []

    def test(self, pts, name, t):
        self.z.append(float(pts[:, 2].min()))
        if self.z[-1] < -0.1:
            print(
                "low",
                name,
                t,
                min(self.groups, key=lambda k: pts[self.groups[k][0], 2].min()),
                self.z[-1],
            )
        self.total += 1
        boxes = {}
        trees = {}
        for k, (ids, fs) in self.groups.items():
            p = pts[ids]
            boxes[k] = p.min(0), p.max(0)
        for a, b in itertools.combinations(self.groups, 2):
            if (boxes[a][1] < boxes[b][0]).any() or (boxes[b][1] < boxes[a][0]).any():
                continue
            for k in (a, b):
                if k not in trees:
                    ids, fs = self.groups[k]
                    trees[k] = BVHTree.FromPolygons(
                        pts[ids].tolist(), fs.tolist(), all_triangles=True
                    )
            hits = trees[a].overlap(trees[b])
            if not hits:
                continue
            self.count[a, b] += 1
            if a == "gear" and b not in ("hand_r", "hose15"):
                print(
                    "gear",
                    name,
                    t,
                    b,
                    pts[self.groups[b][0][self.groups[b][1][hits[0][1]]]].mean(0),
                )
            self.timing[a, b].add(name)
            self.detail[a, b].update(
                (self.mats[a][i], self.mats[b][j]) for i, j in hits
            )

    def report(self):
        print("CONTACTS", self.total, min(self.z), max(self.z))
        for (a, b), count in self.count.items():
            if (
                a.startswith("hose")
                and b.startswith("hose")
                and abs(int(a[4:]) - int(b[4:])) == 1
            ):
                continue
            print(
                a,
                b,
                count,
                ",".join("/".join(p) for p in sorted(self.detail[a, b])),
                ",".join(sorted(self.timing[a, b])),
            )

    def sample(self, frames):
        p = np.empty_like(self.raw)
        for clip, seq in frames.items():
            for i, D in enumerate(seq):
                for k, (ids, _) in self.groups.items():
                    p[ids] = self.raw[ids] @ D[k][:3, :3].T + D[k][:3, 3]
                self.test(p, clip, i)
        self.report()
