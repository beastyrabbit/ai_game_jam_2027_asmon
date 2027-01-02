"""Estimate exterior additions from actual material bindings and unique meshes."""

import hashlib
import json
import re
import zlib
from pathlib import Path

from measure import blocks

world = Path("art-source/export/world")
notes = Path("_bmad-output/welt-modelle")


def read(path):
    return json.loads(path.read_text())


def geometry_rate():
    rates = []
    for name in ("werkstatt", "werkstatt-02"):
        d = read(notes / f"messwerte-{name}.json")
        rates.append(
            sum(d[f"LOD{i}"][1] for i in range(3)) / sum(d[f"triangles{i}"] for i in range(3))
        )
    return rates


def estimate():
    refs = {}
    groups = {}
    files = {f.stem: f for f in world.glob("*/*.fbx")}
    for label, kits in (
        ("landing", ["landing", "raeumer"]),
        ("outside", ["bastion", "horizon", "outlook"]),
    ):
        wanted = {name for name, f in files.items() if f.parent.name in kits}
        for kit in kits:
            path = world / kit / "szene.json"
            if path.exists():
                wanted.update(set(re.findall(r"SM_\w+", path.read_text())) & files.keys())
        if label == "outside":
            wanted.update(
                "SM_Props_" + name
                for name in ("Steilwand", "Rand", "Fluss", "Pfeiler", "Abriss", "Rauchfang", "Spur")
            )
        group = groups[label] = {"meshes": 0, "triangles": 0, "maps": 0, "packedMaps": 0}
        for name in sorted(wanted):
            path = files[name]
            data = path.read_bytes()
            digest = hashlib.sha256(data).digest()
            if digest in refs:
                continue
            refs[digest] = name
            mat = read(path.parent / "material.json")
            parts = read(notes / f"messwerte-{path.parent.name}.json")["teile"]
            part = parts[name.split("_", 2)[2]]
            assert part["bytes"] == len(data), name
            group["triangles"] += sum(part["dreiecke"])
            group["meshes"] += 1
            slots = set(re.findall(rb"([A-Za-z0-9_]+)\x00\x01Material", data))
            assert slots, name
            for slot in slots:
                recipe = mat[slot.decode()]
                paths = re.findall(r'"([^"]+\.png)"', json.dumps(recipe))
                if name == "SM_Horizon_Ridge":
                    paths.append("Night_C.png")
                for rel in paths:
                    tex = (path.parent / rel).resolve()
                    content = hashlib.sha256(tex.read_bytes()).digest()
                    if content in refs:
                        continue
                    refs[content] = tex.name
                    fmt = (
                        "DXT1"
                        if tex.name.startswith("C_") or tex.name.endswith("_C.png")
                        else "BC5"
                        if tex.name.endswith("_N.png")
                        else "DXT5"
                    )
                    packed = len(zlib.compress(blocks(tex, fmt))) - 6
                    group["maps"] += 1
                    group["packedMaps"] += packed
                    bucket = tex.parent.name
                    group[bucket] = group.get(bucket, 0) + packed
    rate = geometry_rate()
    extra = sum(g["packedMaps"] + g["triangles"] * rate[1] for g in groups.values())
    result = {"groups": groups, "bytesPerTriangle": rate, "exteriorEstimate": round(extra)}
    for number in ("02", "03"):
        study = read(notes / f"messwerte-werkstatt-{number}.json")
        textures = sum(
            pair[1]
            for key, pair in study.items()
            if isinstance(pair, list) and not key.startswith(("LOD", "Recipes"))
        )
        meshes = study["archive"] - textures
        detail = study["Patch"][1] + study["Wipe"][1]
        cases = {}
        for count in (6, 9):
            core = textures + count * meshes
            cases[str(count)] = {
                "shared": core,
                "individualDetails": core + (count - 1) * detail,
                "withExterior": round(core + (count - 1) * detail + extra),
            }
        result[number] = {
            "textures": textures,
            "modelsAndData": meshes,
            "detailPair": detail,
            "areas": cases,
        }
    # Alternative allocation: nine areas share the same masonry modules,
    # one shrine-sized unique set, four extra pairs of detail surfaces.
    parts = study["modelBytes"]
    saving = 8 * (parts["Wall"] + parts["Floor"] + parts["Shrine"]) + 4 * detail
    result["sharedModules03"] = result["03"]["areas"]["9"]["withExterior"] - saving
    return result


if __name__ == "__main__":
    print(json.dumps(estimate(), indent=2))
