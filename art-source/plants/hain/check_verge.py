"""Recount conservative instance bounds from a staged plant installation."""

import json
from pathlib import Path
import sys
import numpy as np


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def upper_bound(points, radius):
    # Every camera lies within sqrt(0.5) metres of a grid point. Round outwards.
    points = points - np.floor(points.min(axis=0)) + radius + 3
    grid = np.zeros(np.ceil(points.max(axis=0) + radius + 5).astype(int), int)
    offsets = np.arange(-radius - 1, radius + 3)
    for x, y in points:
        i, j = int(x), int(y)
        d2 = (offsets[:, None] + i - x) ** 2 + (offsets + j - y) ** 2
        grid[i - radius - 1 : i + radius + 3, j - radius - 1 : j + radius + 3] += (
            d2 <= (radius + 0.708) ** 2
        )
    return int(grid.max())


plants = Path(sys.argv[1]) / "Content/Data/Plants"
trees = read(plants / "Baumgruppen.json")
roads = read(plants / "Wege.json")
stats = read(Path(__file__).resolve().parents[2] / "export/plants/hain/Kernprobe.json")
parts = 0
for row in trees["instances"]:
    form = trees["forms"].get(row["mesh"])
    parts += (
        len(form["wood"]) + len(form["canopy"]) + len(row["sockets"]) if form else 1
    )
assert len(trees["instances"]) == stats["base"]
points = np.array([v["cm"][:2] for v in roads["verge"]]) / 100
fixed = (
    parts
    + len(roads["instances"])
    + len(roads["shrubs"])
    + 1
    + len(read(plants / "Zufahrt.json")["instances"])
)
print("Tree components", parts, "Grass patches", len(points))
for distances, tier in zip(roads["vergeLodM"], stats["tiers"], strict=True):
    radius = distances[-1]
    count = upper_bound(points, radius)
    total = tier["withBaseUpper"] - stats["base"] + fixed + count
    assert total <= 78000, (radius, total)
    print(radius, "m, grass", count, "total", total)
