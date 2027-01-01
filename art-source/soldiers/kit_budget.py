"""Measure the raw, single-level FBX delivery. No Blender required."""

import json
import sys
from pathlib import Path
from statistics import mean
from itertools import product


def measure(root):
    meta = json.loads((root / "sizes.json").read_text())
    parts = meta["parts"]
    shared = [k for k, p in parts.items() if not p["design"]]
    groups = {
        slot: [k for k, p in parts.items() if p["slot"] == slot and p["design"]] for slot in meta["slots"]
    }
    folder = root.parent
    if (folder / "atlas").is_dir():
        folder = folder / "atlas"
    images = sum((folder / f"T_Spare_{key}.png").stat().st_size for key in ("D", "N", "ORM"))
    assert {f.name for f in root.glob("*.fbx")} == {f"SK_Spare_{k}.fbx" for k in parts}
    files = {}
    for k, p in parts.items():
        f = root / f"SK_Spare_{k}.fbx"
        assert set(p["files"]) == {f.name}, f
        files[k] = p["files"][f.name]
        assert f.stat().st_size == files[k]["bytes"], f

    def total(names):
        return {key: sum(files[k][key] for k in names) for key in ("triangles", "bytes")}

    trial = ["A07H_Helmet", "A07L_Chest", "A11H_Gloves", "A03_Legs", "A03_Boots"]
    assert [parts[k]["slot"] for k in trial] == list(groups)
    typical = sum(mean(files[k]["bytes"] for k in keys) for keys in groups.values())
    mixes = [total(keys) for keys in product(*groups.values())]
    worst = {key: max(m[key] for m in mixes) for key in ("triangles", "bytes")}
    assert worst["bytes"] <= 1_500_000 and worst["triangles"] <= 30_000, worst
    base = total(shared)["bytes"]
    return {
        "sets": {k: total([k + "_" + s for s in groups]) for k in meta["choices"] if k != "Base"},
        "trial": total(trial),
        "slot_samples": {k: len(v) for k, v in groups.items()},
        "outfits": len(mixes),
        "worst_by_metric": worst,
        "mean_fbx_per_outfit": round(typical),
        "shared_fbx": base,
        "textures": images,
        "measured_fbx": total(parts)["bytes"],
        "metadata": sum(f.stat().st_size for f in root.glob("*.json")),
        "estimated_180_armour_only": round(36 * typical),
        "estimated_180_with_shared_fbx_and_textures": round(36 * typical) + base + images,
    }


if __name__ == "__main__":
    root = (
        Path(sys.argv[1])
        if len(sys.argv) > 1
        else Path(__file__).resolve().parents[1] / "export/spare/modules"
    )
    print(json.dumps(measure(root), indent=2))
