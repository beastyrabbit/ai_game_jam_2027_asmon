"""Conservative tooth clearance over the Runner02 closing arc, in cm.
Every cell stores the full vertical envelope of all overlapping triangle boxes.
This intentionally overestimates occupied space, including sub-frame motion.
"""

from pathlib import Path
import numpy as np
import sys, json
from grid06 import read, faces

root = Path(sys.argv[1])
# runner.skeleton()['jaw'] and variants.py, Runner scale 1, jaw minimum -6.5.
pivot = np.array([67.88, 0, 41.88])
angle = np.radians(6.5)
s, c = np.sin(angle), np.cos(angle)
rotation = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
scale = 16
shape = (68 * scale, 48 * scale)
offset = np.array([56, -24])


def check(low):
    high_z = np.full(shape, 1e3)
    low_z = -high_z.copy()
    max_sag = 0
    for name, mat, p, _, holes, S in read(root, low):
        lower = name.startswith(("Lower", "TipLower", "Tongue", "Chin", "Mandible"))
        upper = name.startswith(
            ("Upper", "TipUpper", "Cheek", "Palate", "Beak", "Tusk", "TipTusk")
        )
        if not (lower or upper):
            continue
        tri = faces(name, p.shape, holes, S)
        v = p.reshape(-1, 3).astype(float)
        # Hull of both poses, expanded by the maximum arc-to-chord
        # distance, bounds every vertex and hence the entire triangle.
        if lower:
            end = (v - pivot) @ rotation + pivot
            sag = np.linalg.norm((v - pivot)[:, [0, 2]], axis=1).max() * (
                1 - np.cos(angle / 2)
            )
            max_sag = max(sag, max_sag)
            pad = np.array([sag, 0, sag])
            lo = np.minimum(v, end) - pad
            hi = np.maximum(v, end) + pad
        else:
            lo = hi = v
        a = lo[tri].min(1)
        b = hi[tri].max(1)
        # The entire dental arc lies in this window. Skip the flexible
        # hinge and posterior throat. Neither is assigned to a rigid jaw.
        inside = (b[:, 0] >= 72) & (a[:, 0] <= 112) & (a[:, 1] <= 20) & (b[:, 1] >= -20)
        a, b = a[inside], b[inside]
        if not len(a):
            continue
        xy = np.floor((a[:, :2] - offset) * scale).astype(int)
        wh = np.floor((b[:, :2] - offset) * scale).astype(int) - xy + 1
        assert np.all(xy >= 0) and np.all(xy + wh <= shape)
        # Chunk the box raster to keep temporary sample arrays small.
        for start in range(0, len(a), 25000):
            sl = slice(start, start + 25000)
            n = wh[sl].prod(1)
            k = np.repeat(np.arange(len(n)), n)
            i = np.arange(len(k)) - (n.cumsum() - n)[k]
            x, y = xy[sl][k].T
            x += i % wh[sl][k, 0]
            y += i // wh[sl][k, 0]
            if lower:
                np.maximum.at(low_z, (x, y), b[sl][k, 2])
            else:
                np.minimum.at(high_z, (x, y), a[sl][k, 2])
    ix, iy = np.indices(shape) / scale
    mask = (
        (ix + offset[0] >= 72) & (ix + offset[0] <= 112) & (abs(iy + offset[1]) <= 20)
    )
    gap = np.where(mask, high_z - low_z, 1e3)
    worst = np.unravel_index(gap.argmin(), shape)
    result = dict(
        min_vertical_gap_cm=float(gap.min()),
        at_xy_cm=(np.array(worst) / scale + offset).tolist(),
        max_sag_cm=float(max_sag),
        ambiguous_cells=int((gap <= 0).sum()),
    )
    print("game" if low else "high", result, flush=True)
    return result


result = {k: check(k == "game") for k in ("game", "high")}
assert all(0 < data["min_vertical_gap_cm"] < 100 for data in result.values())
(root / "bite.json").write_text(json.dumps(result, indent=2))
