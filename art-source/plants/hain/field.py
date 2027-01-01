"""Generate reusable understory patches on jam/welt e9b9a5f7. Units east/north metres."""

import sys, json, gzip
from pathlib import Path
from copy import deepcopy
from random import Random
from math import hypot, sin, cos, pi, floor
import numpy as np
from functools import lru_cache

palette = {}
exec(Path(__file__).with_name("colonies.py").read_text())

cache = Path(sys.argv[-1])
sys.path.insert(0, str(cache / "art-source/world"))
import terrain

root = Path(__file__).resolve().parents[2] / "export/plants"
dest = root / "hain"
read = lambda p: json.loads(p.read_text())
zones = read(cache / "zones.json")
sizes = read(cache / "sizes.json")
forms = read(dest / "Formen.json")
layout = read(root / "kern-hain.json")["instances"]
rng = Random(31147)
# North approach, eastern gun lane, southern breach and dead tree.
arenas = [(-58, -18, 62, 107), (61, 85, -13, 15), (-13, 13, -84, -50)]
pools = [
    (92, -340, 70, 37, -16, 2.1),
    (34, -196, 3, 33, -10.65, 5),
    (-96, -225, 3, 22, -12.1, 4),
    (109, -253, 4, 9, -12.75, 1.8),
    (-111, -365, 5, 11, -14.3, 1),
    (67, -122, 3, 10, -5.7, 1.2),
]


def check(x, y, r, top):
    masks = {}
    for name, boxes in [("reserved", zones["reserved"]), ("combat", arenas)]:
        hit = np.zeros(x.shape, bool)
        for a, b, c, d in boxes:
            hit |= (a - r <= x) & (x <= b + r) & (c - r <= y) & (y <= d + r)
        masks[name] = hit
    masks["combat"] |= np.hypot(x - 85, y + 460) < 58 + r
    landed = np.zeros(x.shape, bool)
    for u, v, k in zones["existing"]:
        landed |= (x - u) ** 2 + (y - v) ** 2 <= (r + k + 0.6) ** 2
    masks["landing"] = landed

    def segment(a, b):
        dx, dy = b[0] - a[0], b[1] - a[1]
        t = np.clip(((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy), 0, 1)
        return np.hypot(x - a[0] - dx * t, y - a[1] - dy * t) - r, t

    gap = np.full(x.shape, 1e4)
    for route, width in zones["paths"]:
        for a, b in zip(route, route[1:]):
            gap = np.minimum(gap, segment(a, b)[0] - width)
    masks["road"] = gap < 0
    sight = (np.hypot(x, y + 21) < 90 + r) & (top > 17) & (y < 0)
    for a, b in zones["sights"]:
        d, t = segment(a, b)
        slope = (b[2] - a[2]) / hypot(b[0] - a[0], b[1] - a[1])
        sight |= (d < 1) & (top + 1 >= a[2] + t * (b[2] - a[2]) - abs(slope) * (r + 1))
    masks["sight"] = sight
    return masks, gap


old = []
for row in layout:
    x, y = row["cm"][0] / 100, -row["cm"][1] / 100
    key = row["mesh"]
    if key in forms:
        e = forms[key]["boundsCm"]
        r, h = [e[k] * row["scale"][2] / 100 for k in ("radius", "top")]
    else:
        r, h = sizes[key[3:]]
    old.append((x, y, r, terrain.height(x, y) + h))
m, g = check(*np.array(old).T)
# Higher ridges can lift a crown into a protected sight line.
reductions = {}
for idx in np.flatnonzero(m["sight"]):
    u, v, r, top = old[idx]
    ground = terrain.height(u, v)
    for factor in (0.95, 0.9, 0.85, 0.8, 0.75, 0.7, 0.65, 0.6):
        candidate_tree = (u, v, r * factor, ground + (top - ground) * factor)
        masks, _ = check(*np.array([candidate_tree]).T)
        if not any(a.any() for a in masks.values()):
            reductions[str(idx)] = factor
            old[idx] = candidate_tree
            break
print("Reduced", reductions, flush=True)
(dest / "Hoehenanpassung.json").write_text(json.dumps(reductions, indent=1) + "\n")
m, g = check(*np.array(old).T)
assert not any(v.any() for v in m.values())
base_violations = {k: int(v.sum()) for k, v in m.items()}
print("base", {k: np.flatnonzero(v).tolist() for k, v in m.items()}, flush=True)
# Local offsets in centimetres, scale in thousandths. Each pattern is shared by many cells.
templates = []
for i in range(72):
    family = i // 8
    types = [
        "fern_020 fern_021 fern_022 Saegefaecher",
        "Schuppenbusch Schlingenbusch Roehrenhorst Haengekelch",
        "Tuerkisgabel Blasenbusch",
        "Kriechwurzel Funkenmoos Rostkonsole Schieferbruch Lochstein Rosette",
        "Segelstaude_300 Segelstaude_540 Segelstaude_700",
        "Kissen moss_010 moss_011 moss_012 bark_debris_010",
        "Rush",
        "Saegefaecher Schuppenbusch",
        "fern_020 fern_021 Rosette",
    ][family].split()
    n = [12, 6, 6, 8, 3, 15, 12, 8, 10][family]
    members = []
    for j in range(n):
        k = types[(i % 8 + j // 3) % len(types)]
        if j % 3 == 2 and family not in (5, 6):
            k = rng.choice(["Kissen", "fern_022", "fern_021"])
        a = j * 2.39996
        d = round((0.62 if family == 6 else 1.48) * 100 * ((j + 0.1) / n) ** 0.5)
        scale = rng.randint(640, 1090)
        if k.startswith("moss"):
            scale *= 4
        if k == "Roehrenhorst":
            scale = round(scale * 0.63)
        if k == "Rosette":
            scale //= 2
        members.append(
            [
                k,
                round(d * cos(a)),
                round(d * sin(a)),
                scale,
                rng.randrange(360),
                j * 3 // n,
            ]
        )
    radius = max(
        hypot(dx, dy) / 100 + sizes[k][0] * s / 1000 for k, dx, dy, s, _, _ in members
    )
    height = max(sizes[k][1] * s / 1000 for k, _, _, s, _, _ in members)
    templates.append(
        dict(
            radius=round(radius + 0.01, 3),
            height=round(height + 0.01, 3),
            rangeIndex=[1, 2, 2, 1, 3, 0, 1, 2, 1][family],
            members=members,
        )
    )
ranges = [[10, 15, 21], [18, 26, 36], [28, 42, 58], [55, 85, 125]]
rows = []


def candidate(x, y, kind=None):
    if abs(x) > 211 or not -511 < y < 311:
        return
    x, y = round(x, 2), round(y, 2)
    _, w = terrain.sample(x, y)
    if w["path"] > 0.15:
        return
    if w["bank"] > 0.25:
        kind = 6
    if kind is None:
        kind = rng.choice([0, 0, 0, 1, 1, 2, 3, 3, 4, 5, 5, 7, 8, 8])
        if kind == 4 and (y > 0 or rng.random() < 0.66):
            kind = 0
    tid = kind * 8 + rng.randrange(8)
    rows.append([round(x * 100), round(-y * 100), tid, rng.randrange(360)])


for x in np.arange(-210, 211, 2.68):
    for y in np.arange(-510, 311, 2.68):
        candidate(float(x) + rng.uniform(-1, 1), float(y) + rng.uniform(-1, 1))
for x, y, r, _ in old:
    for j in range(8):
        a = j * 2.4
        candidate(
            x + r * 0.75 * cos(a),
            y + r * 0.75 * sin(a),
            rng.choice([0, 0, 1, 2, 3, 5, 8]),
        )
for a, b, rx, ry, z, wave in pools:
    for i in range(round(6 * max(rx, ry))):
        t = i / max(rx, ry) * pi / 3
        q = (ry + 1) * sin(t)
        candidate(a + wave * sin(0.22 * q) + (rx + 1) * cos(t), b + q, 6)


def fields(rows):
    x, y, idx, yaw = np.asarray(rows).T
    x, y = x / 100, -y / 100
    r = np.array([templates[i]["radius"] for i in idx])
    # Highest vertex in the enclosing terrain rectangle bounds all interpolated anchors.
    grid = np.array(terrain.raster("height"))
    top = []
    for u, v, i in zip(x, y, idx):
        if "levelCm" in templates[i]:
            top.append(templates[i]["levelCm"] / 100 + 0.06)
            continue
        j = int((320 - v) / 2)
        k = int((u + 220) / 2)
        top.append(
            grid[j - 3 : j + 5, k - 3 : k + 5].max().item() / 1000
            - 24
            + templates[i]["height"]
        )
    return x, y, r, np.asarray(top)


# Floating patches share a water level. Reject any anchor near exposed mud.
for a, b, rx, ry, level, wave in pools:
    tid = len(templates)
    templates.append(
        dict(
            radius=1.08,
            height=0.05,
            levelCm=round(100 * level),
            rangeIndex=0,
            members=[
                ["Schwimmteller", u, v, 750, rot, tier]
                for u, v, rot, tier in [
                    (0, 0, 45, 0),
                    (44, 31, 110, 1),
                    (-51, 24, 248, 2),
                ]
            ],
        )
    )
    for j in range(round(2 * max(rx, ry))):
        angle = j * 2.4
        d = rng.uniform(0.52, 0.87)
        q = ry * d * sin(angle)
        x, y = a + wave * sin(0.22 * q) + rx * d * cos(angle), b + q
        if (
            max(
                terrain.height(x + u, y + v)
                for u in (-0.7, 0, 0.7)
                for v in (-0.7, 0, 0.7)
            )
            < level - 0.02
        ):
            rows.append([round(x * 100), round(-y * 100), tid, rng.randrange(360)])
x, y, r, top = fields(rows)
m, g = check(x, y, r, top)
wet = np.zeros(x.shape, bool)
for a, b, rx, ry, level, wave in pools:
    q = y - b
    wet |= np.hypot((x - a - wave * np.sin(q * 0.22)) / rx, q / ry) < 0.99
wet &= np.array([i < 72 for _, _, i, _ in rows])
keep = ~(np.logical_or.reduce(list(m.values())) | wet | (g < 0.12))
rows = [row for row, ok in zip(rows, keep) if ok]
g = g[keep]
# Reassign complete patches only where every possible substitution fits.
# Keep the original close-up and the wet margins intact.
x, y, r, top = fields(rows)
(dest / "Wege.json").write_text(json.dumps(zones["paths"], indent=1) + "\n")
candidates = [
    j for j, (_, _, i, _) in enumerate(rows) if i // 8 in (0, 1, 2, 3, 5, 7, 8)
]
templates.extend(deepcopy(templates[56:64]))
for i in range(56, 64):
    t = templates[i]
    for member in t["members"]:
        if member[0] == "Schuppenbusch":
            member[3] = round(member[3] * 1.65)
    t["radius"] = round(
        max(
            hypot(dx, dy) / 100 + sizes[k][0] * s / 1000
            for k, dx, dy, s, _, _ in t["members"]
        )
        + 0.01,
        3,
    )
    t["height"] = round(
        max(sizes[k][1] * s / 1000 for k, _, _, s, _, _ in t["members"]) + 0.01, 3
    )
# Retain the original smaller shape where there isn't room for a taller bush.
for row in rows:
    if 56 <= row[2] < 64:
        row[2] += 22
safe, margin = check(x, y, np.full_like(r, 4.2), top + 3)
allowed = (
    ~np.logical_or.reduce(list(safe.values()))
    & (margin > 0.12)
    & (np.hypot(x + 32.5, y + 132.6) > 62)
)


# Independent, overlapping seed colonies. A small amount of long-distance
# dispersal leaves strays across habitat boundaries and breaks up single-species belts.
scatter = Random(43621)
centres = {}


def colony(u, v, span):
    a, b = floor(u / span), floor(v / span)
    nearest = (10, 0, 0, 0)
    for j in range(a - 1, a + 2):
        for k in range(b - 1, b + 2):
            key = (j, k, span)
            if key not in centres:
                centres[key] = (
                    j + scatter.random(),
                    k + scatter.random(),
                    scatter.random(),
                )
            cx, cy, weight = centres[key]
            dx, dy = cx * span - u, cy * span - v
            nearest = min(nearest, (hypot(dx, dy) / span, dx, dy, weight))
    return nearest


# Two different sized patches per species, with a low companion layer.
for name, (radius, height, *_) in flora.items():
    for variant in range(2):
        members = []
        for j in range(7):
            a = scatter.random() * 2 * pi
            d = 0 if not j else scatter.uniform(35, 119)
            k = (
                name
                if j in (0, 1, 3, 5)
                else scatter.choice(["fern_021", "Kissen", "Rosette"])
            )
            members.append(
                [
                    k,
                    round(d * cos(a)),
                    round(d * sin(a)),
                    scatter.randint(610, 940) if j else (1080 if variant else 800),
                    scatter.randrange(360),
                    j * 3 // 7,
                ]
            )
        templates.append(
            dict(
                radius=round(1.25 + max(0.9, radius * 0.011), 3),
                height=round(max(0.69, height * 0.011), 3),
                rangeIndex=2 if height > 105 else 1,
                members=members,
            )
        )

# Shelter on the lee side, shade beneath the crowns, damp hollows and exposed ridges.
shade = np.zeros_like(x)
for u, v, rad, _ in old:
    if rad > 2.5:
        shade = np.maximum(shade, 1 - np.hypot(x - u - 1.6, y - v + 1.1) / (rad * 1.6))
zones_used = {}


def habitat(u, v, j):
    z, w = terrain.sample(u, v)
    west = terrain.height(u - 5, v)
    east = terrain.height(u + 5, v)
    bowl = (west + east + terrain.height(u, v - 5) + terrain.height(u, v + 5)) / 4 - z
    if g[j] + r[j] < 4:
        return "Saum", [0, 3, 8, 90, 92, 86, 93]
    if w["bank"] > 0.08 or w["mud"] > 0.56 or bowl > 0.46:
        return "Ufer", [6, 6, 2, 91, 91, 87, 88, 0]
    if shade[j] > 0.16 or w["litter"] > 0.6:
        return "Wald", [0, 0, 1, 7, 89, 89, 88, 3, 86]
    if bowl < -0.31 or east - west > 0.95:
        return "Kuppe", [3, 5, 8, 90, 90, 93, 93, 1]
    return "Lichtung", [0, 1, 2, 7, 8, 8, 86, 87, 92, 93]


def pick(group):
    return (
        group * 8 + scatter.randrange(8)
        if group < 9
        else 86 + 2 * (group - 86) + scatter.randrange(2)
    )


moves = []
indices = []
for j in candidates:
    u, v = x[j], y[j]
    d, dx, dy, kind = colony(u, v, 10)
    broad = colony(u, v, 31)[3]
    zone, mix = habitat(u, v, j)
    zones_used[zone] = zones_used.get(zone, 0) + 1
    if not allowed[j] and g[j] > 4 and shade[j] < 0.15:
        continue
    pull = scatter.uniform(0.06, 0.53) if kind > 0.23 else -0.13
    # Keep a few parent patches, scatter wind-borne seeds and recruit nearby colonies.
    n = int(allowed[j]) + int(
        scatter.random()
        < (0.15 + 0.34 * shade[j] + 0.49 * broad + 0.19 * (zone in ("Saum", "Ufer")))
    )
    for k in range(n):
        cohort = (
            mix[min(len(mix) - 1, int(kind * len(mix)))]
            if scatter.random() < 0.54
            else scatter.choice(mix)
        )
        if k == 0 and allowed[j] and scatter.random() < 0.38:
            cohort = scatter.choice([0, 1, 2, 7, 8])
        X = u + dx * pull + scatter.uniform(-1.65, 1.65)
        Y = v + dy * pull + scatter.uniform(-1.65, 1.65)
        if not (-211 < X < 211 and -511 < Y < 311):
            continue
        moves.append(
            [round(100 * X), -round(100 * Y), pick(cohort), scatter.randrange(360)]
        )
        indices.append(j if not k and allowed[j] else None)
mx, my, mr, mt = fields(moves)
blocked, clearance = check(mx, my, mr, mt)
clear = ~np.logical_or.reduce(list(blocked.values())) & (clearance > 0.14)
for a, b, rx, ry, level, wave in pools:
    clear &= np.hypot((mx - a - wave * np.sin((my - b) * 0.22)) / rx, (my - b) / ry) > 1
for ok, move, j in zip(clear, moves, indices):
    if not ok:
        continue
    u, v = move[0] / 100, -move[1] / 100
    if terrain.sample(u, v)[1]["path"] > 0.15:
        continue
    if j is None:
        rows.append(move)
    else:
        rows[j] = move
# Preserve the established close-up composition at the old arch. Re-test its
# original patches against the new terrain before allowing them back in.
rows = [row for row in rows if hypot(row[0] + 3250, row[1] - 13260) >= 1800]
bend = read(Path(__file__).with_name("wegkurve.json"))
bx, by, br, bt = fields(bend)
hits, gap = check(bx, by, br, bt)
for row, ok in zip(bend, ~np.logical_or.reduce(list(hits.values())) & (gap > 0.12)):
    if ok:
        rows.append(row)
print("Habitats", zones_used, len(rows), flush=True)
exec(Path(__file__).with_name("groves.py").read_text())
fog = []
for a, b, rx, ry, z, wave in pools:
    for side in (-0.39, 0.36):
        fog.append(
            ([a, b + side * ry, z + 1.53], [rx * 0.93 + 5, ry * 0.44 + 2, 3.48], 0.32)
        )
for u, v, rx, ry in [
    (-78, -158, 31, 9),
    (31, -160, 25, 8),
    (94, -206, 48, 11),
    (-99, -279, 41, 12),
    (21, -296, 47, 10),
    (126, -312, 30, 7),
    (-53, -375, 37, 8),
    (-86, 168, 24, 7),
    (34, 192, 31, 6),
]:
    heights = [(terrain.height(u + off, v), u + off) for off in range(-9, 10, 3)]
    level, east = min(heights)
    fog.append(([east, v, level + 2.4], [rx * 1.35, ry, 4.7], 0.49))
bands = [
    dict(
        cm=[round(u * 100), round(-v * 100), round(z * 100)],
        radiusCm=[round(s * 100) for s in size],
        peakOpacity=alpha,
        colorLinear=[0.527, 0.357, 0.2465],
    )
    for (u, v, z), size, alpha in fog
]
(dest / "Nebel.json").write_text(json.dumps(bands, indent=1) + "\n")

x, y, r, top = fields(rows)
m, g = check(x, y, r, top)
assert not any(v.any() for v in m.values())
print("patches", len(rows), g.min(), flush=True)


# Bin centres to nearest metre. Expanding each draw circle by sqrt(.5) covers
# the whole camera cell. Patch anchors themselves remain unrounded.
far = [[0, 0, 0], [90, 155, 260], [140, 230, 390], [180, 300, 460]]


def peak(q, extra, proxies=False):
    diff = np.zeros((841, 442), "i")

    def stamp(u, v, rad, n):
        ys = np.arange(max(0, int(np.ceil(v - rad))), min(841, int(v + rad) + 1))
        dx = np.sqrt(np.maximum(0, rad**2 - (ys - v) ** 2))
        left = np.maximum(0, np.ceil(u - dx).astype(int))
        right = np.minimum(441, np.floor(u + dx).astype(int) + 1)
        diff[ys, left] += n
        diff[ys, right] -= n

    for a, b, i, _ in rows:
        t = templates[i]
        n = sum(m[-1] <= q for m in t["members"])
        group = t["rangeIndex"]
        u, v = a / 100 + 220, b / 100 + 320
        if proxies and far[group][q]:
            stamp(u, v, far[group][q] + extra, 1)
            n -= 1
        stamp(u, v, ranges[group][q] + extra, n)
    values = diff.cumsum(1)[:, :441]
    j, i = np.unravel_index(values.argmax(), values.shape)
    return int(values[j, i]), [int(i) - 220, 320 - int(j)]


def refine(q, proxies):
    """Certify the peak on a 1 cm lattice by disc/rectangle bounds."""
    disks = []
    for a, b, i, _ in rows:
        t = templates[i]
        n = sum(m[-1] <= q for m in t["members"])
        group = t["rangeIndex"]
        if proxies and far[group][q]:
            disks.append((a, -b, (100 * far[group][q]) ** 2, 1))
            n -= 1
        if n:
            disks.append((a, -b, (100 * ranges[group][q]) ** 2, n))
    cx, cy, r2, w = np.asarray(disks, dtype=np.int64).T
    best = 0
    point = None

    def visit(l, r, b, t, idx, base):
        nonlocal best, point
        u, v = cx[idx], cy[idx]
        near = (
            np.maximum(0, np.maximum(u - r, l - u)) ** 2
            + np.maximum(0, np.maximum(v - t, b - v)) ** 2
        )
        hit = near <= r2[idx]
        if base + w[idx[hit]].sum() <= best:
            return
        x, y = (l + r) // 2, (b + t) // 2
        inside = (u - x) ** 2 + (v - y) ** 2 <= r2[idx]
        count = int(base + w[idx[inside]].sum())
        if count > best:
            best, point = count, [x / 100, y / 100]
        if l == r and b == t:
            return
        full = (
            np.maximum((u - r) ** 2, (u - l) ** 2)
            + np.maximum((v - t) ** 2, (v - b) ** 2)
            <= r2[idx]
        )
        base += int(w[idx[full]].sum())
        idx = idx[hit & ~full]
        for lo, hi in ((l, x), (x + 1, r)):
            for bottom, top in ((b, y), (y + 1, t)):
                if lo <= hi and bottom <= top:
                    visit(lo, hi, bottom, top, idx, base)

    visit(-22000, 22000, -52000, 32000, np.arange(len(w)), 0)
    return dict(count=best + (len(old) if proxies else 0), at=point)


stats = []
for q in range(3):
    exact, point = peak(q, 0)
    ceiling, _ = peak(q, 0.708)
    stats.append(
        dict(
            total=sum(
                sum(p[-1] <= q for p in templates[i]["members"]) for _, _, i, _ in rows
            ),
            cmPeak=refine(q, False),
            cmPeakWithBase=refine(q, True),
            gridMax=exact,
            at=point,
            upper=ceiling,
            withBaseUpper=peak(q, 0.708, True)[0] + len(old),
            withBaseGrid=peak(q, 0, True)[0] + len(old),
        )
    )
    print(stats[-1], flush=True)
data = dict(
    terrain="e9b9a5f7",
    columns=["eastCm", "southCm", "template", "yawDeg"],
    memberColumns=["name", "eastCm", "southCm", "scalePermille", "yawDeg", "minTier"],
    rangeM=ranges,
    farM=far,
    collision=False,
    templates=templates,
    rows=rows,
)
(dest / "Kernflecken.json.gz").write_bytes(
    gzip.compress(json.dumps(data, separators=(",", ":")).encode(), mtime=0)
)
result = dict(
    patches=len(rows),
    habitats=zones_used,
    reserved=len(zones["reserved"]),
    landing=len(zones["existing"]),
    baseViolations=base_violations,
    base=len(old),
    tiers=stats,
    roadMarginM=round(float(g.min()), 3),
    combatBoxes=arenas,
    paths=len(zones["paths"]),
    sights=len(zones["sights"]),
    violations={k: int(v.sum()) for k, v in m.items()},
)
(dest / "Kernprobe.json").write_text(json.dumps(result, indent=2) + "\n")
