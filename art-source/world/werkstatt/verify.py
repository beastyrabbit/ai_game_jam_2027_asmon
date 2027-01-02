"""Check actual light placement against FBX vertices and validate channel declarations."""

import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image


def fixture(root, models, key, slot, lod):
    with np.load(root / "hoch" / f"{key}_{lod}.npz") as mesh:
        index = models[key]["slots"].index(slot)
        faces = mesh["indices"].reshape(-1, 3)[mesh["slots"] == index]
        return mesh["xyz"].reshape(-1, 3)[np.unique(faces)] * 0.01


def check(root):
    out = root / "spiel"
    for lod in range(3):
        data = json.loads((out / f"Court_LOD{lod}.json").read_text())
        models = data["models"]
        used = {slot for model in models.values() for slot in model["slots"]}
        for slot in used:
            recipe = data["materials"][slot]
            info = data["surfaces"][recipe["set"]]
            assert set(info["maps"]) == {"C", "ACTR", "DX"}
            for key, filename in info["maps"].items():
                with Image.open(out / filename) as im:
                    assert im.size == (info["size"],) * 2
                    assert im.mode == ("RGBA" if key == "ACTR" else "RGB")
                    im.verify()
        points = [
            l["location"] for l in data["lightsMetres"] if l["type"] == "POINT" and l["watts"] > 0
        ]
        area = [l for l in data["lightsMetres"] if l["type"] == "AREA" and l["watts"] > 0]
        assert len(points) == 16 and len(area) == 1
        fire = fixture(root, models, "Shrine", "Fire", lod)
        dist = np.linalg.norm(fire[:, None, :] - np.array(points), axis=2)
        assert np.all((dist < 0.04).sum(axis=1) == 1)
        assert np.all(dist.min(axis=0) < 0.012)
        for i, pt in enumerate(points):
            flame = fire[dist[:, i] < 0.04]
            assert np.all(flame.min(axis=0) < pt) and np.all(flame.max(axis=0) > pt)
        diffuser = fixture(root, models, "Orisune", "Lamp", lod)
        lamp = np.asarray(area[0]["location"])
        assert 0.01 < diffuser[:, 2].min() - lamp[2] < 0.02
        assert np.all(abs(diffuser.mean(axis=0)[:2] - lamp[:2]) < 0.006)
        print(lod, len(used), "materials, 16 fires and 1 task light checked")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
