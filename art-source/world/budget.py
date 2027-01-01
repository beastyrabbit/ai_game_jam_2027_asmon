"""Estimate unique runtime payloads, excluding editor assets. System Python, no engine required."""

import json
import struct
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[2]
notes = root / "_bmad-output/welt-modelle"
export = root / "art-source/export/world"


def mip_bytes(file, block):
    with file.open("rb") as stream:
        header = stream.read(24)
    assert header[:4] == b"\x89PNG"
    w, h = struct.unpack(">II", header[16:])
    total = 0
    while True:
        total += ((w + 3) // 4) * ((h + 3) // 4) * block
        if w == h == 1:
            return total
        w, h = max(1, w // 2), max(1, h // 2)


def report(names):
    tex = set()
    tris = 0
    fbx = 0
    for name in names:
        folder = export / name
        if name == "quartier":
            tex.add(folder / "Weg.png")
        if name == "horizon":
            tex.add(folder / "Night_C.png")
        materials = folder / "material.json"
        if materials.exists():
            for record in json.loads(materials.read_text()).values():
                if "wear" in record:
                    tex.add((folder / record["wear"]["linearRGBA"]).resolve())
                for key in ("map", "base", "control", "normal", "orm", "mask"):
                    if key in record:
                        tex.add((folder / record[key]).resolve())
        metrics = json.loads((notes / f"messwerte-{name}.json").read_text())
        assert sum(file.stat().st_size for file in folder.glob("*.fbx")) == metrics["bytes"]
        fbx += metrics["bytes"]
        for item in metrics["teile"].values():
            tris += sum(item["dreiecke"])
    # BC1 for colour and BC7 for packed data, or BC7 for everything.
    lo = sum(
        mip_bytes(p, 8 if p.name.startswith("C_") or p.name.endswith("_C.png") or p.name == "Weg.png" else 16)
        for p in tex
    )
    hi = sum(mip_bytes(p, 16) for p in tex)
    result = {
        "kits": names,
        "triangles": tris,
        "fbx": fbx,
        "png": sum(p.stat().st_size for p in tex),
        "textureBlocks": [lo, hi],
        "estimateMB": [round((lo + tris * 16) * 1.1 / 1e6, 1), round((hi + tris * 36) * 1.2 / 1e6, 1)],
    }
    print(result)
    return result


if __name__ == "__main__":
    report(
        sys.argv[1:]
        or ["hochkultur", "cult", "brut", "lager", "raeumer", "quartier", "landing", "bastion", "descent", "horizon"]
    )
