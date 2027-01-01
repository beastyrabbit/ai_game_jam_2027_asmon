"""Compose loader inputs in a NEW staging directory. Never edit game files in place."""

import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from terrain import ROOT


def read(path):
    return json.loads(path.read_text())


def trim(doc, skip):
    rows = doc["instances"]
    indices = {i: j for j, i in enumerate(i for i in range(len(rows)) if i not in skip)}
    doc["instances"] = [rows[i] for i in indices]
    for r in doc["instances"] + doc.get("lights", []):
        for key in ("ownerIndex", "parentIndex"):
            if key in r:
                r[key] = indices[r[key]]
    if "clock" in doc:
        clock = doc["clock"]
        clock["faces"] = [[indices[i] for i in face] for face in clock["faces"]]


def fork_rail(gray, landing):
    # Retain the protection of A1. Both tracks cross west of the ramp above N=130.
    length = math.hypot(42, 42 * 8 / 102)
    mid = 109
    z = (mid - 88) * 8 / 102
    tilt = math.atan(8 / 102)
    (rail,) = [
        r
        for r in gray["boxes"]
        if r["zone"] == "aussen_zufahrt"
        and r["kind"] == "rail"
        and r["center"][0] < -7000
    ]
    rail["center"] = [
        -7380,
        round(-mid * 100 + 60 * math.sin(tilt), 4),
        round(z * 100 + 60 * math.cos(tilt), 4),
    ]
    rail["size"][0] = round(length * 100, 4)
    (part,) = [
        r
        for r in landing["instances"]
        if r["mesh"] == "SM_Landing_Blech"
        and r["cm"][0] == -7380
        and r["zone"] == "aussen_zufahrt"
    ]
    part["cm"] = [-7380, -mid * 100, round(z * 100 + 120 / math.cos(tilt), 4)]
    part["scale"][1] = length


def link(gray, landing, bastion):
    old = len(gray["boxes"])
    gray["boxes"] = [
        r
        for r in gray["boxes"]
        if not (
            r["zone"] == "aussen_hof"
            and r["kind"] == "rail"
            and (r["center"][0] > 8000 or r["center"][1] >= 7400)
        )
    ]
    assert old - len(gray["boxes"]) == 4
    skip = {
        i
        for i, r in enumerate(bastion["instances"])
        if r["zone"] == "aussen_hof"
        and r["mesh"] == "SM_Bastion_Tragwerk"
        and (r["cm"][0] > 8000 or r["cm"][1] >= 7400)
    }
    assert len(skip) == 4
    trim(bastion, skip)
    fork_rail(gray, landing)
    skip = set()
    for i, r in enumerate(landing["instances"]):
        x, y, _ = r["cm"]
        if r["zone"] != "aussen_zufahrt" or x >= -4300 or not -19000 < y < -13000:
            continue
        if r["mesh"] == "SM_Landing_Blech":
            continue
        # The new west shoulder replaces the old ground, ditch, rocks and tree scatter.
        assert not r.get("useUCX") and not r.get("switch")
        skip.add(i)
    trim(landing, skip)
    core = read(ROOT / "szene.json")
    assert not any(r["zone"] == "terrain" for r in landing["instances"])
    landing["instances"].extend(core["instances"])
    landing["lodDistanceCm"].update(core["lodDistanceCm"])
    return len(skip)


def stage(destination, source=None):
    if source:
        gray = read(source / "graybox.json")
        world = source / "World"
    else:
        world = ROOT.parent
        gray = read(world / "graybox/graybox.json")
    landing = read(world / "landing/szene.json")
    bastion = read(world / "bastion/szene.json")
    print("Replaced west shoulder pieces", link(gray, landing, bastion))
    destination.mkdir(parents=True, exist_ok=False)
    for name, data in (
        ("graybox.json", gray),
        ("World/landing/szene.json", landing),
        ("World/bastion/szene.json", bastion),
    ):
        out = destination / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(data, ensure_ascii=False, indent=1) + "\n")


def enable_collision():
    """Run after the World import in the Unreal editor Python environment."""
    import unreal

    for row in read(ROOT / "szene.json")["instances"]:
        if not row["useUCX"]:
            continue
        asset = unreal.load_asset("/Game/World/Meshes/" + row["mesh"])
        if not asset:
            raise RuntimeError(row["mesh"])
        body = asset.get_editor_property("body_setup")
        flag = unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        body.set_editor_property("collision_trace_flag", flag)
        assert body.get_editor_property("collision_trace_flag") == flag
        if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
            raise RuntimeError(row["mesh"])


if __name__ == "__main__":
    if sys.argv[1:] == ["--collision"]:
        enable_collision()
    else:
        stage(*map(Path, sys.argv[1:]))
