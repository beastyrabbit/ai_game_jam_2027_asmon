"""Additive outer forest. Work in east/north metres until serialisation."""

import json, subprocess, math, sys
from random import Random
from pathlib import Path
import bpy
import numpy as np

src = Path(__file__).resolve().parent
out = src.parent / "export/plants"


def world(ref, file):
    return json.loads(
        subprocess.check_output(
            ["git", "show", ref + ":art-source/export/world/" + file]
        )
    )


gray = world("15b7825", "graybox/graybox.json")
landing = world("4d4564a", "landing/szene.json")
records = json.loads((out / "plants.json").read_text())
rng = Random(513)
bpy.ops.wm.open_mainfile(filepath=str(src / "Pflanzen.blend"), load_ui=False)
bounds = {}
for name, record in records.items():
    ext = []
    for level in range(3):
        mesh = bpy.data.meshes.get(name + "_LOD" + str(level))
        if mesh is None:
            mesh = bpy.data.meshes[
                name + ("_preview" + str(level) if level else "_source")
            ]
        v = np.empty(len(mesh.vertices) * 3, np.float32)
        mesh.vertices.foreach_get("co", v)
        v = v.reshape((-1, 3)) * 0.01
        ext.append((float(np.hypot(v[:, 0], v[:, 1]).max()), float(v[:, 2].max())))
    bounds[name] = tuple(map(max, zip(*ext)))


def local(cm):
    return cm[0] / 100, -cm[1] / 100, cm[2] / 100


reserved = [(-90, 66, -66, 92), (-74, -2, 88, 230)]
for b in gray["boxes"]:
    x, y, z = local(b["center"])
    if z < -3:
        continue
    a = math.radians(b["yaw"])
    u, v, h = [m / 200 for m in b["size"]]
    dx = abs(u * math.cos(a)) + abs(v * math.sin(a))
    dy = abs(v * math.cos(a)) + abs(u * math.sin(a))
    reserved.append((x - dx, x + dx, y - dy, y + dy))
paths = [
    ([(-38, 230), (-38, 88)], 6),
    ([(-38, 136), (-130, 173), (-171, 253)], 5),
    ([(-38, 136), (-88, 201), (-171, 253)], 4),
    (
        [
            (0, -66),
            (-40, -132),
            (-12, -214),
            (-69, -275),
            (-36, -350),
            (2, -420),
            (85, -460),
        ],
        4,
    ),
    ([(66, 0), (152, -28)], 4),
]


def segment(x, y, a, b):
    dx = b[0] - a[0]
    dy = b[1] - a[1]
    t = max(0, min(1, ((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy)))
    return math.hypot(x - a[0] - dx * t, y - a[1] - dy * t), t


sights = [
    (eye, tip)
    for eye in [(-38, 212, 9.65), (-38, 218.59, 9.77)]
    for tip in [(-46, 66, 29), (-30, 66, 29), (-38, 64, 16), (42, 12, 63)]
]
sights.extend([((0, -21, 25.65), (85, -460, 96)), ((0, -21, 25.65), (92, -340, -16))])
existing = []
for item in landing["instances"]:
    x, y, z = local(item["cm"])
    existing.append(
        (
            x,
            y,
            bounds[item["mesh"]][0] * max(item.get("scale", [1]))
            if item["mesh"] in bounds
            else 1,
        )
    )


def clear(x, y, r, top):
    if any(a - r <= x <= b + r and c - r <= y <= d + r for a, b, c, d in reserved):
        return False
    if any(
        segment(x, y, a, b)[0] < r + margin
        for path, margin in paths
        for a, b in zip(path, path[1:])
    ):
        return False
    if any(math.hypot(x - u, y - v) <= r + k + 0.6 for u, v, k in existing):
        return False
    for a, b in sights:
        distance, t = segment(x, y, a, b)
        if distance < r + 1 and top + 1 >= a[2] + t * (b[2] - a[2]):
            return False
    if y < 0:
        if math.hypot(x, y + 21) < 90 + r and top > 17:
            return False
        if ((x - 92) / (70 + r)) ** 2 + ((y + 340) / (37 + r)) ** 2 < 1:
            return False
        if math.hypot(x - 85, y + 460) < 58 + r:
            return False
    return True


def height(n):
    if n >= 0:
        return max(0, min(8, (n - 88) * 8 / 102))
    knots = [
        (0, 0),
        (66, 0),
        (132, -5),
        (214, -11),
        (275, -13),
        (350, -14),
        (420, -13),
        (460, -12),
    ]
    return float(np.interp(-n, *zip(*knots)))


if "zones" in sys.argv:
    data = dict(
        paths=paths, sights=sights, reserved=reserved, existing=existing, bounds=bounds
    )
    (Path(sys.argv[-1]) / "zones.json").write_text(json.dumps(data))
    raise SystemExit(0)

if "hain" in sys.argv:
    exec((src / "hain/map.py").read_text())
    raise SystemExit(0)

used = []
items = []
for zone, qty, box in [
    ("wald_deck", 90, (-134, 58, 189, 265)),
    ("wald_zufahrt", 102, (-132, 59, 93, 189)),
    ("wald_sued", 380, (-148, 185, -417, -69)),
]:
    tries = 0
    while qty:
        tries += 1
        assert tries < 16000, (zone, qty)
        x = round(rng.uniform(*box[:2]), 2)
        y = round(rng.uniform(*box[2:]), 2)
        n = rng.choice([1, 1, 1, 2, 2, 5, 8, 8, 9, 9, 8, 2, 11, 11, 15, 17, 18])
        if qty > (132 if zone == "wald_sued" else 61) and n > 10:
            continue
        name = rng.choice([k for k, v in records.items() if v["number"] == n])
        r, h = bounds[name]
        r += 0.15
        z = round(height(y), 2)
        if not clear(x, y, r, z + h):
            continue
        if any(math.hypot(x - u, y - v) < max(2.3, 0.76 * (r + s)) for u, v, s in used):
            continue
        items.append(
            dict(
                mesh=name,
                cm=[round(x * 100), round(-y * 100), round(z * 100)],
                yaw=rng.randrange(360),
                pitch=0,
                roll=0,
                zone=zone,
            )
        )
        used.append((x, y, r))
        qty -= 1
data = dict(
    instances=items,
    plantLibrary="plants.json",
    worldBase="4d4564a",
    grayboxBase="15b7825",
    views=[
        dict(
            name="dach_sued",
            eyeCm=[0, 2100, 2565],
            targetCm=[750, 46000, -1200],
            lensMm=27.72,
        )
    ],
)
dest = out / "kern.json"
dest.write_text(json.dumps(data, separators=(",", ":")) + "\n")
for item in json.loads(dest.read_text())["instances"]:
    x, y, z = local(item["cm"])
    r, h = bounds[item["mesh"]]
    assert clear(x, y, r, z + h)
from collections import Counter

print(
    "Placement",
    len(items),
    dest.stat().st_size,
    Counter(i["zone"] for i in items),
    Counter(records[i["mesh"]]["number"] for i in items),
)
