"""Surface contacts, with shared ring indices excluded from contact candidates."""

import numpy as np, sys
from mathutils.bvhtree import BVHTree
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from grid06 import read, faces

root = Path(sys.argv[sys.argv.index("--") + 1])
low = "high" not in sys.argv


def probe():
    trees = {}
    count = 0
    for name, mat, p, c, holes, S in read(root, low):
        f = faces(name, p.shape, holes, S)
        v = p.reshape(-1, 3)
        pts = v[f]
        area = (
            np.linalg.norm(
                np.cross(pts[:, 1] - pts[:, 0], pts[:, 2] - pts[:, 0]), axis=-1
            )
            * 0.5
        )
        if area.min() < 1e-8:
            print("small", name, area.min(), (area < 1e-8).sum(), flush=True)
        bv = BVHTree.FromPolygons(v.tolist(), f.tolist(), all_triangles=True)

        def report(k, hits, w, g):
            nonlocal count
            if not hits:
                return
            i, j = np.array(hits).T
            a, b = v[f[i]], w[g[j]]
            contact = (
                np.min(
                    np.linalg.norm(a[:, :, None] - b[:, None, :], axis=-1), axis=(1, 2)
                )
                > 0.00012
            )
            if contact.any():
                count += contact.sum()
                print(
                    name,
                    k,
                    int(contact.sum()),
                    "of",
                    len(hits),
                    np.unravel_index(f[i[contact][0], 0], p.shape[:2]),
                    a[contact].mean((0, 1)).round(2),
                    flush=True,
                )

        report(name, bv.overlap(bv), v, f)
        for k, (b, w, g) in trees.items():
            report(k, bv.overlap(b), w, g)
        trees[name] = (bv, v, f)
    print("contacts", count, flush=True)
    assert count == 0


probe()
