"""Verify seam coincidence and triangle areas before the static render."""

import numpy as np
from pathlib import Path
import sys

src = Path(sys.argv[1])
coords = {}
count = 0
for k in ["Scute", "Lining", "Rim", "Root", "Front", "Rear", "Temple"]:
    data = np.load(src / (k + ".npz"))
    a = data["xyz"]
    assert np.isfinite(a).all() and np.isfinite(data["rgba"]).all()
    coords[k] = a
    d = a[:-1, :-1]
    e = a[:-1, 1:] - d
    f = a[1:, :-1] - d
    g = a[1:, 1:] - d
    h = np.cross(e, g)
    j = np.cross(g, f)
    area = min(np.linalg.norm(h, axis=-1).min(), np.linalg.norm(j, axis=-1).min()) / 2
    assert area > 0
    assert ((h * j).sum(2) > 0).all(), k
    print(k, area, "cm²")
    count += 2 * h.shape[0] * h.shape[1]
print("triangles", count)
s = coords["Scute"]
l = coords["Lining"][::-1]
for k, a, b in [
    ("Rim", s[:, -1], l[:, -1]),
    ("Root", s[::-1, 0], l[::-1, 0]),
    ("Front", s[0], l[0]),
    ("Rear", s[-1, ::-1], l[-1, ::-1]),
]:
    assert np.array_equal(a, coords[k][:, 0]) and np.array_equal(b, coords[k][:, -1])
for k, k2 in [("Rim", "Rear"), ("Rear", "Root"), ("Root", "Front"), ("Front", "Rim")]:
    assert np.array_equal(coords[k][-1], coords[k2][0])
print("all seams match")
