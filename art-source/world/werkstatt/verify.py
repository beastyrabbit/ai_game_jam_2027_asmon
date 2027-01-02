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


def check_unrolled(root, models, lod):
    """Catch lost cloth coordinates and wrong or repeated slips on reimport."""
    for group, slots in (("Service", ("Rag",)), ("Shrine", ("Slip", "Manila"))):
        with np.load(root / "hoch" / f"{group}_{lod}.npz") as mesh:
            for slot in slots:
                index = models[group]["slots"].index(slot)
                uv = mesh["uv"].reshape(-1, 3, 2)[mesh["slots"] == index]
                assert np.all((uv > 0) & (uv < 1))
                if slot == "Rag":
                    assert np.all(np.ptp(uv, axis=(0, 1)) > (0.284 / 0.6, 0.85))
                    continue
                cells = (uv * [4, 3]).astype(int)
                assert np.all(cells == cells[:, :1])
                pages, count = np.unique(cells[:, 0], axis=0, return_counts=True)
                assert len(pages) == 6 and np.all(count == 24)
                assert np.all(pages[:, 0] % 2 == (slot == "Manila"))


def check_lip(root, models, lod):
    """Minimum separating clearance from even the unbevelled timber corner."""
    with np.load(root / "hoch" / f"Service_{lod}.npz") as mesh:
        slots = models["Service"]["slots"]
        faces = np.isin(
            mesh["slots"], [slots.index(k) for k in ("Rag", "Thread", "Hem") if k in slots]
        )
        tri = mesh["xyz"].reshape(-1, 3)[mesh["indices"].reshape(-1, 3)[faces]] * 0.01
        # The maximum of two signed distances has its minimum on a vertex
        # or where their equality line crosses a triangle edge.
        y, z = tri[:, :, 1], tri[:, :, 2]
        front = 0.461 - 0.253 / 2
        top = 1.06
        dy, dz = np.roll(y, 1, axis=1) - y, np.roll(z, 1, axis=1) - z
        f = np.divide(
            front + top - y - z, dy + dz, out=np.zeros_like(y), where=abs(dy + dz) > 1e-10
        )
        f = np.clip(f, 0, 1)
        clearance = min(
            np.maximum(front - y, z - top).min(),
            np.maximum(front - y - f * dy, z + f * dz - top).min(),
        )
        assert clearance > 0
        print(lod, "wipe clearance in mm", round(float(clearance) * 1000, 3))


def check(root):
    out = root / "spiel"
    reference_lights = None
    for lod in range(3):
        data = json.loads((out / f"Court_LOD{lod}.json").read_text())
        if lod == 0:
            reference_lights = data["lightsMetres"]
        assert data["lightsMetres"] == reference_lights
        assert len(data["lightsMetres"]) == 17
        models = data["models"]
        check_unrolled(root, models, lod)
        check_lip(root, models, lod)
        used = {slot for model in models.values() for slot in model["slots"]}
        for slot in used:
            recipe = data["materials"][slot]
            info = data["surfaces"][recipe["set"]]
            assert set(info["maps"]) == {"C", "ACTR", "DX"}
            channels = dict(info["maps"])
            if "metalMap" in recipe:
                channels["M"] = recipe["metalMap"]
            for key, filename in channels.items():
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
