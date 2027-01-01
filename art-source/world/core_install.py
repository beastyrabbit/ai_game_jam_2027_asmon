"""Combine core additions with the terrain staging area. Never mutate the game checkout."""

import json
import sys
from pathlib import Path

from terrain_install import ROOT, read, stage, trim

WORLD = ROOT.parent


def append(scene, group):
    offset = len(scene["instances"])
    for i, row in enumerate(group["instances"]):
        if "parentIndex" in row:
            assert 0 <= row["parentIndex"] < i
            row["parentIndex"] += offset
        scene["instances"].append(row)
        scene["lodDistanceCm"].setdefault(row["mesh"], group["lodDistanceCm"])
    for lamp in group["lights"]:
        lamp["ownerIndex"] += offset
        assert scene["instances"][lamp["ownerIndex"]].get("switch") == lamp.get(
            "switch"
        )
        scene["lights"].append(lamp)
    if "lift" in group:
        lift = group["lift"]
        lift["instanceIndices"] = [
            offset + i
            for i, r in enumerate(group["instances"])
            if r["zone"] in lift["movingZones"]
        ]
        lift["lightIndices"] = [
            i
            for i, l in enumerate(scene["lights"])
            if l.get("ownerIndex") in lift["instanceIndices"]
        ]
        lift["fixedIndices"] = [
            offset + i
            for i, r in enumerate(group["instances"])
            if r["zone"] == lift["fixedBottom"]
        ]
    for track in group["events"].get("h8_brood_release", {}).get("tracks", []):
        for key in ("instanceIndex", "groundIndex"):
            track[key] += offset
    for axis in group.get("articulation", []):
        for key in ("yawIndex", "pitchIndex"):
            axis[key] += offset
    return {
        k: v
        for k, v in group.items()
        if k not in ("instances", "lights", "replace", "relocate", "lodDistanceCm")
    }


def install(destination, kits):
    stage(destination)
    folder = destination / "World"
    base = read(folder / "bastion/szene.json")
    final = read(WORLD / "zustaende/fertig.json")
    plans = {name: read(WORLD / name / "szene.json") for name in kits}
    for plan in plans.values():
        for move in plan.get("relocate", []):
            (i,) = [
                i
                for i, r in enumerate(final["instances"])
                if r["mesh"] == move["mesh"] and r["cm"] == move["cm"]
            ]
            for record in [final["instances"][i]] + [
                lamp for lamp in final["lights"] if lamp.get("ownerIndex") == i
            ]:
                record["cm"] = [
                    round(a + b, 3)
                    for a, b in zip(record["cm"], move["delta"], strict=True)
                ]
        for target in plan["replace"]:
            hits = [
                (doc, i)
                for doc in (base, final)
                for i, r in enumerate(doc["instances"])
                if r["mesh"] == target["mesh"] and r["cm"] == target["cm"]
            ]
            assert len(hits) == 1, target
            doc, i = hits[0]
            doc["lights"] = [l for l in doc["lights"] if l.get("ownerIndex") != i]
            trim(doc, {i})
    rules = {name: append(base, g) for name, g in plans.items()}
    if "ringfall" in rules:
        # Keep the cave file intact. Original indices address the separate
        # cave actor list. The twelve moving indices refer to the merged scene.
        rules["events"] = rules.pop("ringfall")["events"]
    rules["sky"] = read(WORLD / "horizon/sun.json")
    for name, data in [
        ("bastion/szene", base),
        ("zustaende/fertig", final),
        ("core", rules),
    ]:
        path = folder / (name + ".json")
        path.parent.mkdir(exist_ok=True)
        path.write_text(json.dumps(data, ensure_ascii=False, indent=1) + "\n")
    print("World/bastion", len(base["instances"]), len(base["lights"]))


if __name__ == "__main__":
    install(
        Path(sys.argv[1]),
        sys.argv[2:] or ["service", "altar", "passage", "outlook", "ringfall", "props"],
    )
