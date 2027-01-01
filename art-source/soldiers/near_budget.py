"""Estimate uncompressed delivery costs, anchored on the first baked helmet study."""

from pathlib import Path
import json

root = Path(__file__).resolve().parents[1] / "export/spare"
study = json.loads((root / "helmet01-study/study.json").read_text())
parts = json.loads((root / "modules/sizes.json").read_text())["parts"]
stock = json.loads((root / "helmet01-stock/Stock01.json").read_text())
samples = {
    key: next(iter(part["files"].values()))
    for key, part in parts.items()
    if not part["design"]
}
fixed = (
    sum(item["bytes"] for item in samples.values())
    + stock["shared_stock_bytes"]
    + study["shared_images_bytes"]
)
gear = sum(
    item["triangles"] for key, item in samples.items() if key.startswith("Gear_")
)
# Preserve the measured FBX overhead for each skinned slot. Use the extra
# triangles from the baked helmet to price the additional surface detail.
base = next(iter(parts["A01_Helmet"]["files"].values()))
helmet = study["files"]["SK_Spare_A01_Helmet.fbx"]
slope = (helmet - base["bytes"]) / (study["low"] - base["triangles"])
assert slope > 0
slots = {
    "Helmet": (study["low"], 512, 512),
    "Chest": (18000, 1024, 512),
    "Gloves": (7000, 512, 256),
    "Legs": (13500, 1024, 512),
    "Boots": (7500, 512, 256),
}
cost = {}
for key, (count, w, h) in slots.items():
    sample = next(iter(parts["A01_" + key]["files"].values()))
    fbx = round(sample["bytes"] + slope * (count - sample["triangles"]))
    images = round(study["local_images_bytes"] * w * h / 512**2)
    cost[key] = {
        "triangles": count,
        "resolution": [w, h],
        "fbx": fbx,
        "images": images,
        "sum": fbx + images,
    }
assert cost["Helmet"]["sum"] == study["helmet_bytes"]
triangles = sum(k["triangles"] for k in cost.values()) + gear
assert triangles <= 60000
raw = sum(k["sum"] for k in cost.values())
totals = {
    str(n): {
        "sets": n * raw,
        "including_shared": fixed + n * raw,
        "triangles_including_gear_once": (triangles - gear) * n + gear,
    }
    for n in (1, 12, 36)
}
print(
    json.dumps(
        dict(
            bytes_per_extra_triangle=slope,
            slots=cost,
            gear_triangles=gear,
            worn_triangles=triangles,
            shared_bytes=fixed,
            totals=totals,
        ),
        indent=2,
    )
)
