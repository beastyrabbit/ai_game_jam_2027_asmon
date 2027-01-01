"""One sky for the game and Blender. Bearings measured clockwise from north."""

import json
import sys
from math import cos, radians, sin
from pathlib import Path

SUNS = (
    ("gold", 156, 4, 1.38, (1, 0.62, 0.22), 13),
    ("pink", 163, 7, 0.81, (1, 0.095, 0.24), 3.8),
)


def lights():
    for name, bearing, elevation, radius, color, strength in SUNS:
        a, h = radians(bearing), radians(elevation)
        # World X east, Y south, Z up. A directional light points along the ray.
        ray = [-cos(h) * sin(a), cos(h) * cos(a), -sin(h)]
        yield {
            "id": name,
            "kind": "directional",
            "bearingDeg": bearing,
            "elevationDeg": elevation,
            "colorLinear": list(color),
            "sourceAngleDeg": 2 * radius,
            "rayUE": [round(v, 8) for v in ray],
            "pitch": -elevation,
            "yaw": 90 + bearing - 360,
            "roll": 0,
            "strengthBlender": strength,
        }


def setup():
    return {
        "suns": list(lights()),
        "fog": {
            "asset": "plants/hain/Nebel.json",
            "owner": "game",
            "coordinates": "UE cm",
            "radii": "half axes",
            "peakOpacity": "density before noise",
        },
        "sunset": {"before": "H7", "nightIntensity": 0},
    }


def verify(d, folder):
    from math import dist

    assert len(d["suns"]) == 2 and len({s["id"] for s in d["suns"]}) == 2
    for s in d["suns"]:
        y, p = radians(s["yaw"]), radians(s["pitch"])
        assert dist(s["rayUE"], [cos(y) * cos(p), sin(y) * cos(p), sin(p)]) < 1e-7
        assert s["sourceAngleDeg"] > 0 and s["strengthBlender"] > 0
    fog = json.loads((folder / d["fog"]["asset"]).read_text())
    assert len(fog) == 21
    for item in fog:
        assert len(item["cm"]) == len(item["radiusCm"]) == len(item["colorLinear"]) == 3
        assert min(item["radiusCm"]) > 0 and item["peakOpacity"] > 0
    print(len(d["suns"]), len(fog))


if __name__ == "__main__":
    d = setup()
    verify(d, Path(sys.argv[1]))
    (Path(__file__).resolve().parents[1] / "export/world/horizon/sun.json").write_text(
        json.dumps(d, indent=1) + "\n"
    )
