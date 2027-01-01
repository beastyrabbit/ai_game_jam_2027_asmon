"""Validate the phase scene, owner indices and swept plan of the supply truck."""

import json, sys
from pathlib import Path
from math import sin, cos, radians, degrees, atan, hypot

root = Path(sys.argv[1])
plants = root / "Content/Data/Plants"
read = lambda p: json.loads(p.read_text(encoding="utf-8"))
scene = read(plants / "Zufahrt.json")
rows = scene["instances"]
route = scene["route"]
truck = route["ownerIndex"]
catalog = {r["id"] for r in read(root / "manifest.json")["entries"]}
vehicle = route["vehicle"]
assert all(r["mesh"] in catalog | {vehicle["body"], vehicle["wheel"]} for r in rows)
assert len([r for r in rows if r.get("parentIndex") == truck]) == 6
for mode in ("start", "fertig"):
    active = scene["phases"][mode]["show"]
    on = [i for i, r in enumerate(rows) if "switch" not in r or r["switch"] in active]
    lights = [l for l in scene["lights"] if l["ownerIndex"] in on]
    assert len(lights) == (14 if mode == "fertig" else 0)
    assert (truck in on) == (mode == "fertig")
    for i in on:
        row = rows[i]
        assert row.get("parentIndex", i) in on
        if row["mesh"].endswith("_Mast"):
            assert sum(l["ownerIndex"] == i for l in lights) == 1
for light in scene["lights"]:
    owner = rows[light["ownerIndex"]]
    assert owner["switch"] == light["switch"] and owner["hidden"] == light["hidden"]
    assert (
        light["kind"] == "point"
        and 0 < light["rangeCm"] < light["maxDrawCm"]
        and light["intensityCd"] > 0
    )
assert route["truckCm"][1] < route["widthCm"]
assert degrees(atan(509.5 / route["turn"]["radiusCm"])) <= vehicle["maxSteerDeg"]
corners = []
last = None
for r in route["samples"]:
    x, y, z = r["cm"]
    a = radians(r["yaw"])
    if last and last["gear"] != r["gear"]:
        assert last["holdS"] > 0
    last = r
    for u in (-455, 451):
        for v in (-152, 152):
            p = x + u * cos(a) - v * sin(a)
            q = y + u * sin(a) + v * cos(a)
            if -y <= 19000:
                assert -4200 < p < -3800 and -q > 8800
            else:
                corners.append((p, -q))
                assert -4520 < p < -3080 and 18600 < -q < 20900, (p, q)
print("turn envelope cm", [(round(min(t)), round(max(t))) for t in zip(*corners)])
assert (
    len([r for r in read(plants / "Wege.json")["instances"] if r["zone"] == "pfad"])
    >= 2
)
print(
    len(rows),
    "placements",
    len(scene["lights"]),
    "lights",
    len(route["samples"]),
    "poses",
)
