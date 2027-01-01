"""Measure the raw modular FBX set and estimate 180 parts by slot, without Blender."""

import json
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
    atlas = [root.parent / f"T_Spare_{key}.png" for key in ("D", "N", "ORM")]
    images = sum(p.stat().st_size for p in atlas)
    files = {}
    for k, p in parts.items():
        levels = []
        for suffix in ("", "_LOD1", "_LOD2", "_LOD3"):
            f = root / f"SK_Spare_{k}{suffix}.fbx"
            stats = p["files"][f.name]
            assert f.stat().st_size == stats["bytes"], f
            levels.append(stats)
        files[k] = levels

    def total(names, level):
        return {key: sum(files[k][level][key] for k in names) for key in ("triangles", "bytes")}

    trial = ["A07H_Helmet", "A07L_Chest", "A11H_Gloves", "A03_Legs", "A03_Boots"]
    starter = ["A01_" + slot for slot in groups]
    assert [parts[k]["slot"] for k in trial] == list(groups)
    results = {}
    for i in range(4):
        base = total(shared, i)["bytes"]
        typical = sum(mean(files[k][i]["bytes"] for k in keys) for keys in groups.values())
        mixes = [total(keys, i) for keys in product(*zip(starter, trial))]
        results[f"LOD{i}"] = {
            "trial": total(trial, i),
            "starter": total(starter, i),
            "worst_of_32_by_metric": {key: max(m[key] for m in mixes) for key in ("triangles", "bytes")},
            "shared_fbx": base,
            "measured_fbx": total(parts, i)["bytes"],
            "estimated_180_armour_only": round(36 * typical),
            "estimated_180_with_shared_fbx_and_textures": round(36 * typical) + base + images,
        }
    return {"textures": images, "slot_samples": {k: len(v) for k, v in groups.items()}, "levels": results}


if __name__ == "__main__":
    print(json.dumps(measure(Path(__file__).resolve().parents[1] / "export/spare/modules"), indent=2))
