"""Check the material names inside delivered FBX files, including all LODs."""

import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import common
from build_kit import parse_fbx

root = Path(common.EXPORT)
used_maps = {(root / "quartier/Weg.png").resolve()}
if (root / "horizon/ende.json").exists():
    sky = json.loads((root / "horizon/ende.json").read_text())["sky"]
    used_maps.add((root / "horizon" / sky["image"]).resolve())
errors = []
count = 0
for listing in sorted(root.glob("*/material.json")):
    folder = listing.parent
    recipes = json.loads(listing.read_text())
    for name, recipe in recipes.items():
        for channel in ("base", "map", "control", "normal", "orm", "mask"):
            if channel in recipe:
                path = (folder / recipe[channel]).resolve()
                assert path.is_relative_to(root.resolve()) and path.is_file(), (name, channel, path)
    for file in sorted(folder.glob("*.fbx")):
        data, _ = parse_fbx.parse(str(file))
        objects = next(n for n in data.elems if n.id == b"Objects")
        mats = {n.props[1].split(b"\0")[0].decode() for n in objects.elems if n.id == b"Material"}
        if not mats or mats - recipes.keys():
            errors.append((file.stem, mats - recipes.keys()))
        for key in mats & recipes.keys():
            recipe = recipes[key]
            for channel in ("base", "map", "control", "normal", "orm", "mask"):
                if channel in recipe:
                    used_maps.add((folder / recipe[channel]).resolve())
        count += 1
    for recipe in recipes.values():
        if "wear" in recipe:
            used_maps.add((folder / recipe["wear"]["linearRGBA"]).resolve())
assert all(file.is_file() for file in used_maps)
print(
    "Unused PNG:",
    sorted(str(p.relative_to(root)) for p in root.glob("*/*.png") if p.resolve() not in used_maps),
)
print(count, "FBX", errors, flush=True)
assert count and not errors
