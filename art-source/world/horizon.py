"""H9. Three distant, non-colliding landmarks and the camera on the actual south terrace."""

import itertools
import json
import math
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
import common
import fixtures
from forms import Part, rect

ROOT = Path(common.EXPORT)
DEST = ROOT / "horizon"
TARGETS = (
    ("Forbearance", "h9_forbearance", -1100, 3000, 256, 21),
    ("DeepKindness", "h9_deep_kindness", -4650, 5450, 148, 17),
    ("SafeArrival", "h9_safe_arrival", 2650, 3900, 211, 20),
)
# Local X runs along the horizon, local Y faces the terrace.
MATERIALS = {
    "Ridge": ((0.29, 0.185, 0.269), 0),
    "Haze": ((0.18, 0.118, 0.194), 0),
    "Foothills": ((0.057, 0.066, 0.132), 0),
    "Slate": ((0.039, 0.044, 0.089), 0),
    "Blue": ((0.096, 0.119, 0.178), 0),
    "Ash": ((0.17, 0.099, 0.128), 0),
    "Beacon": ((1, 0.55, 0.15), 22),
    "Ore": ((1, 0.19, 0.032), 4.2),
    "Copper": ((0.87, 0.127, 0.032), 0.55),
    **{f"Ring{i}": ((0.29, 0.89, 1), 5.2) for i in range(1, 4)},
}


def spire(p, key, x, y, w, h, lean):
    rows = []
    for z, k in [(-32, 1), (h * 0.64, 0.83), (h * 0.88, 0.61), (h, 0.085)]:
        dx = lean * (max(0, z) / h) ** 4
        rows.append([(x + dx + a * k, y + b * k, z) for a, b in rect(-w, w, -w * 0.75, w * 0.75)])
    p.solid(rows, key)


def city(p):
    rng = random.Random(411)
    for i in range(68):
        x = (i - 33.5) * 14 + rng.uniform(-5, 5)
        if abs(x) < 33:
            continue
        w = rng.uniform(5, 17)
        h = 44 + (1 - abs(x) / 550) * rng.uniform(30, 133)
        y = rng.uniform(-99, 69)
        if i % 5 == 0:
            spire(p, "Slate", x, y, w, h + 40, -w * 1.4)
        else:
            p.box(("Blue", "Slate", "Ash")[i % 3], (x, y, h / 2 - 20), (2 * w, 22, h + 40))
    spire(p, "Slate", 0, 0, 45, 310, -38)
    spire(p, "Blue", 34, -9, 15, 235, -19)
    for sign in (-1, 1):
        for i in range(1, 6):
            x = sign * i * 44
            p.box("Slate", (x, 93, 30), (8, 11, 126))
            p.beam("Blue", (x, 93, 93 - i * 4), (x - sign * 44, 93, 97 - i * 4), 8)
    for z, w in ((174, 77), (184, 71), (207, 64)):
        p.box("Blue", (0, 25, z), (w, 5, 4))
    p.box("Slate", (-14, 28, 256), (20, 9, 28))
    p.box("Beacon", fixtures.BEACON, (13, 4, 22))


def mine(p):
    rng = random.Random(942)
    for level, key in enumerate(("Copper", "Ore", "Copper", "Slate")):
        rows = []
        for i in range(-28, 29):
            x = i * 24
            height = 189 - 24 * level - (abs(i) / 28) ** 1.4 * 112 + rng.uniform(-5, 5)
            if level == 3:
                height = 82 + 77 * abs(i) / 28 + rng.uniform(-10, 12)
            y = -115 + level * 70
            rows.append([(x, y + dy, z) for dy, z in rect(-34.5, 34.5, -42, height)])
        p.solid(rows, key)
    for sign in (-1, 1):
        for j in range(8):
            x = sign * (240 + j * 38)
            h = rng.uniform(173, 246)
            p.box("Slate", (x, 52, h / 2), (rng.uniform(10, 26), 22, h))
            p.box("Ash", (x, 52, h - 24), (34, 30, 9))
        p.beam("Slate", (sign * 512, 97, 110), (sign * 191, 97, 246), 17)
        for k in range(6):
            x = 191 + 53 * k
            p.beam("Blue", (sign * x, 97, 246 - 22 * k), (sign * (x + 35), 97, 210 - 22 * k), 6)
        for k in (0, 1, 2):
            p.beam("Slate", (sign * (205 + 12 * k), 97, 240 - 5 * k), (sign * (205 + 12 * k), 97, 140), 4)
        p.beam("Slate", (sign * 312, 97, 97), (sign * 312, 97, 202), 12)


def arrival(p):
    for i, (x, y, z, radius) in enumerate(fixtures.RINGS, 1):
        for s in (-1, 1):
            p.beam(
                "Slate",
                (x + s * radius * 0.72, y, -28),
                (x + s * radius * 0.46, y, z - radius * 0.83),
                16,
            )
        for key, inner, outer, depth in (("Blue", -9, 10, 11), (f"Ring{i}", -5, 5, 14)):
            rows = []
            for j in range(31):
                a = math.radians(117 + 306 * j / 30)
                rows.append(
                    [
                        (
                            x + (radius + r) * math.cos(a),
                            y + t,
                            z + (radius + r) * math.sin(a),
                        )
                        for r, t in rect(inner, outer, -depth, depth)
                    ]
                )
            p.solid(rows, key)


def skyline(p):
    """Three receding folds of ground beyond the edge of the playable marsh."""
    rng = random.Random(217)
    for layer, (mat, distance, level) in enumerate(
        (("Ridge", 2330, 0.62), ("Haze", 1480, -0.02), ("Foothills", 862, -0.61))
    ):
        # Unequal runs of tableland, slumped shoulders and long saddles.
        # The three skyline windows are centred on the actual signal bearings.
        bands = []
        for lo, hi, amplitude in ((8, 24, 1.24), (2, 8, 0.48), (0.34, 1.8, 0.105)):
            edge = 90
            band = []
            while edge < 290:
                band.append((edge, rng.uniform(-amplitude, amplitude)))
                edge += rng.uniform(lo, hi)
            bands.append(band)

        def sample(band, a):
            for (start, h), (q, k) in itertools.pairwise(band):
                if start <= a <= q:
                    f = (a - start) / (q - start)
                    return h + (k - h) * f * f * (3 - 2 * f)
            raise ValueError(a)

        for i in range(641):
            a = 109 + 153 * i / 640
            rise = sum(sample(band, a) for band in bands)
            angle = level + (1.42, 0.94, 0.75)[layer] + rise
            for center, span, saddle in ((146, 8, 0.46), (156, 5, 1.2), (200, 10, 0.35), (221, 12, 0.08)):
                t = min(1, abs(a-center) / span)
                angle = min(angle, saddle - layer * 0.25 + 3.2*t*t + 0.15*rise)
            # Shallow gullies stay visible even across the low passes.
            angle += 0.39 * sample(bands[1], a + 8.3)
            angle += 1.16 * sample(bands[2], a - 4.1) + rng.uniform(-0.034, 0.034)
            d = distance + 16 * rise
            x, y = d * math.sin(math.radians(a)), d * math.cos(math.radians(a))
            top = 25.75 + d * math.tan(math.radians(angle))
            n = len(p.v)
            p.v.extend(((x, y, -74), (x, y, top)))
            if i:
                p.f.extend(((n - 2, n, n - 1), (n, n + 1, n - 1)))
                p.slots.extend((mat, mat))


def listing():
    # Coordinates are already reflected and in Unreal cm. Yaw 90 looks south.
    cast = {
        name: {"feetCm": [x, y, 2400], "yaw": yaw, "endYaw": 90}
        for name, x, y, yaw in (
            ("Spare", 104, 1994, 97),
            ("Garrity", -220, 2297, -44),
            ("Ovid", -412, 2291, -28),
            ("Wick", -333, 2074, 28),
            ("Tully", 207, 2297, -122),
            ("Hobday", 416, 2291, -159),
        )
    }
    start = [0, 1862, 2574]
    rail = [0, 2130, 2575]
    shots = [
        {"name": "shoulder", "eyeCm": start, "aimCm": [0, 2297, 2563], "hfov": 79},
        {"name": "rail", "eyeCm": rail, "aimCm": [350, 22130, 2925], "hfov": 66},
    ]
    rows = []
    for key, switch, x, y, z, fov in TARGETS:
        yaw = math.degrees(math.atan2(-x, y - 21.3))
        rows.append(
            {
                "mesh": "SM_Horizon_" + key,
                "cm": [100 * x, 100 * y, 0],
                "yaw": round(yaw, 5),
                "roll": 0,
                "pitch": 0,
                "hidden": True,
                "switch": switch,
                "collision": False,
            }
        )
        shots.append(
            {
                "name": key,
                "eyeCm": rail,
                "aimCm": [100 * x, 100 * y, 100 * z],
                "hfov": fov,
                "switch": switch,
            }
        )
    shots.append({"name": "wide", "eyeCm": rail, "aimCm": [-1050, 22130, 2820], "hfov": 94})
    rows.append(
        {"mesh": "SM_Horizon_Ridge", "cm": [0, 0, 0], "yaw": 0, "pitch": 0, "roll": 0, "collision": False}
    )
    return fixtures.update(
        {
            "instances": rows,
            "nonBlocking": [r["mesh"] for r in rows],
            "cast": cast,
            "camera": shots,
            "cameraPathCm": [start, [0, 1980, 2580], rail],
            "afterLine": "H9-11",
            "order": [s[1] for s in TARGETS],
            "ringDelaySeconds": {f"M_H9_Ring{i + 1}": t for i, t in enumerate((0, 0.38, 0.76))},
            "sky": {
                "image": "Night_C.png",
                "bearingZero": "north",
                "clockwise": True,
                "topDegrees": 78,
                "bottomDegrees": -12,
                "wrapU": True,
                "clampV": True,
                "farClipCm": 950000,
            },
            "terrace": {"scene": "../landing/szene.json", "zone": "aussen_dach", "additionalLights": 0},
        }
    )


def verify(data):
    from math import dist

    assert len(set(data["order"])) == 3 and all(
        r["hidden"] and not r["collision"] for r in data["instances"][:3]
    )
    assert [r["switch"] for r in data["instances"][:3]] == data["order"]
    assert len(data["lights"]) == 5 and all(l["hidden"] for l in data["lights"])
    assert all(l["switch"] == data["instances"][l["ownerIndex"]]["switch"] for l in data["lights"])
    assert [l["source"] for l in data["lights"]].count("Stadtlicht") == 1
    terrace = json.loads((ROOT / "landing/szene.json").read_text())
    lamps = [l for l in terrace["lights"] if l.get("source") == "Brüstung"]
    assert len(lamps) == 4
    gray = json.loads((ROOT / "graybox/graybox.json").read_text())
    floor = next(
        r
        for r in gray["boxes"]
        if r["zone"] == "aussen_dach" and r["size"] == [1200, 600, 50] and r["kind"] == "floor"
    )
    assert floor["center"] == [0, 2100, 2375]
    feet = [r["feetCm"] for r in data["cast"].values()]
    for i, (x, y, z) in enumerate(feet):
        assert z == 2400 and abs(x) <= 530 and 1860 <= y <= 2335
        assert all(dist(feet[i], other) >= 110 for other in feet[:i])
    path = data["cameraPathCm"]
    for a, b in itertools.pairwise(path):
        for k in range(101):
            x, y, z = [u + (v - u) * k / 100 for u, v in zip(a, b, strict=True)]
            assert abs(x) < 510 and 1820 < y < 2350 and z > 2530
            assert min(dist((x, y), p[:2]) for p in feet) >= 66
    for shot in data["camera"][2:5]:
        x, y, z = shot["aimCm"]
        distance = math.dist(shot["eyeCm"], shot["aimCm"])
        assert distance < data["sky"]["farClipCm"]
        assert abs(90 + math.degrees(math.atan2(y - 2130, x)) - 183) < data["camera"][-1]["hfov"] / 2
    print("H9: 6 marks, 4 existing beacons, 3 independent switches, 202 camera samples OK")


def build():
    common.reset()
    data = listing()
    verify(data)
    recipes = {
        f"M_H9_{k}": {"colorLinear": rgb, "emission": power, "metallic": 0, "roughness": 0.93}
        for k, (rgb, power) in MATERIALS.items()
    }
    mats = {k: common.material("M_H9_" + k, rgb, 0.93, 0, power) for k, (rgb, power) in MATERIALS.items()}
    report = {}
    for row, fn in zip(data["instances"], (city, mine, arrival, skyline), strict=True):
        name = row["mesh"]
        part = Part(2)
        fn(part)
        assert not part.hulls
        obj = part.object(name + "_source", mats)
        if fn is skyline:
            for face in obj.data.polygons:
                if face.normal.dot(face.center) > 0:
                    face.flip()
            obj.data.update()
        path = DEST / (name + ".fbx")
        size = common.export_fbx(str(path), name, [obj], [])
        report[name.split("_")[-1]] = {"bytes": size, "dreiecke": [common.triangles(obj)], "kollision": 0}
        bpy.data.objects.remove(obj, do_unlink=True)
        bpy.ops.import_scene.fbx(filepath=str(path), use_anim=False, use_image_search=False)
        check = bpy.data.objects[name]
        assert common.triangles(check) == report[name.split("_")[-1]]["dreiecke"][0]
        if fn is skyline:
            assert all(f.normal.dot(f.center) < 0 for f in check.data.polygons)
        assert check.data.uv_layers and not any(o.name.startswith("UCX_") for o in bpy.data.objects)
        assert abs(check.dimensions.z - max(v[2] for v in part.v) + min(v[2] for v in part.v)) < 0.01
        bpy.data.objects.remove(check, do_unlink=True)
    common.write_json(DEST / "material.json", recipes)
    common.write_json(DEST / "ende.json", data)
    report = {"teile": report, "bytes": sum(r["bytes"] for r in report.values()), "instanzen": 4}
    common.write_json(Path(common.NOTES) / "messwerte-horizon.json", report)
    print(report)


if __name__ == "__main__":
    build()
