"""Preserve original anchors and enforce the original clearance tests on the new meshes."""

from collections import Counter

cache = Path(sys.argv[-1])
forms = json.loads((out / "hain/Formen.json").read_text())
map_data = json.loads((out / "kern.json").read_text())
items = map_data["instances"]
counter = Counter()
aliases = {"Schirmbaum": "Schirm", "Hohlstamm": "Hohl"}
trees = []
for i, row in enumerate(items):
    key = row["mesh"].split("_")[1]
    family = aliases.get(key, key)
    if family not in forms:
        continue
    idx = counter[family]
    counter[family] += 1
    tag = family + ("B" if family + "B" in forms and idx % 2 else "")
    f = forms[tag]
    x, y, z = local(row["cm"])
    radius, top = bounds[row["mesh"]]
    ext = f["boundsCm"]
    s = min(top * 100 / ext["top"], radius * 100 / ext["radius"]) * rng.uniform(
        0.84, 0.999
    )
    trees.append([i, tag, x, y, z, s])
# Solve for a clear gap between the full lower silhouettes, independent of yaw.
for a, t in enumerate(trees):
    for u in trees[:a]:
        separation = math.dist(t[2:4], u[2:4])
        required = sum(forms[q[1]]["boundsCm"]["foot"] * q[5] * 0.01 for q in (t, u))
        if required + 1.85 > separation:
            ratio = (separation - 1.85) / required
            t[5] *= ratio
            u[5] *= ratio
min_gap = 1e6
min_path = 1e6
placed = []
for i, tag, x, y, z, s in trees:
    row = items[i]
    f = forms[tag]
    b = f["boundsCm"]
    s = math.floor(s * 10000) / 10000
    assert s >= 0.365, (i, tag, s)
    radius = b["radius"] * s / 100
    foot = b["foot"] * s / 100
    height_m = b["top"] * s / 100
    assert clear(x, y, radius, z + height_m)
    for path, margin in paths:
        for a, c in zip(path, path[1:]):
            d = segment(x, y, a, c)[0] - radius
            assert d >= margin
            min_path = min(min_path, d)
    for px, py, pr, pf in placed:
        gap = math.hypot(x - px, y - py)
        assert gap >= max(2.3, 0.76 * (radius + pr))
        min_gap = min(min_gap, gap - foot - pf)
    placed.append((x, y, radius, foot))
    mirror = rng.choice((-1, 1))
    seats = list(range(len(f["growth"]["sockets"])))
    rng.shuffle(seats)
    row.update(
        original=row["mesh"],
        mesh=tag,
        yaw=(row["yaw"] + rng.randrange(360)) % 360,
        scale=[mirror * s, s, s],
        sockets=sorted(seats[: rng.randint(2, len(seats))]),
    )
assert min_gap >= 1.84 and len(placed) == 354
map_data["formLibrary"] = "hain/Formen.json"
map_data["views"].append(
    dict(
        name="wald",
        eyeCm=[-3250, 13260, -339],
        targetCm=[-1920, 15100, -110],
        lensMm=23,
    )
)
map_data["plantLibrary"] = "plants.json"
original = json.loads((out / "kern.json").read_text())["instances"]
for row, old in zip(items, original, strict=True):
    assert row["cm"] == old["cm"] and (row == old or row["original"] == old["mesh"])
(out / "kern-hain.json").write_text(json.dumps(map_data, separators=(",", ":")) + "\n")
result = dict(
    trees=len(trees),
    forms=Counter(t[1] for t in trees),
    minFootGapM=round(min_gap, 3),
    minPathAxisM=round(min_path, 3),
    paths=len(paths),
    sights=len(sights),
    reserved=len(reserved),
    landing=len(existing),
    scaleRange=[round(op(t[-1] for t in trees), 4) for op in (min, max)],
)
print(result, flush=True)
(out / "hain/Freiraum.json").write_text(json.dumps(result, indent=2) + "\n")
(cache / "terrain.json").write_text(json.dumps([height(n) for n in range(-520, 301)]))
