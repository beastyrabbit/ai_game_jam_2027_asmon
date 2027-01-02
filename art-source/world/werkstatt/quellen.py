"""CC0 originals for the workshop. Keep this cache outside the repository."""

import hashlib
import sys
from pathlib import Path

import requests


def fetch(folder):
    folder.mkdir(exist_ok=True, parents=True)
    for name in (
        "wood_table_worn",
        "denim_fabric_04",
        "chipped_concrete",
        "concrete_floor_damaged_01",
        "rusty_metal_02",
        "forest_grove",
    ):
        hdr = name == "forest_grove"
        size = "4k" if hdr or name == "concrete_floor_damaged_01" else "2k"
        extension = "hdr" if hdr else "jpg"
        manifest = requests.get("https://api.polyhaven.com/files/" + name, timeout=25).json()
        for channel in ("hdri",) if hdr else ("Diffuse", "Displacement", "Rough"):
            spec = manifest[channel][size][extension]
            dest = folder / (name + "_" + channel + "." + extension)
            if dest.exists() and hashlib.md5(dest.read_bytes()).hexdigest() == spec["md5"]:
                continue
            r = requests.get(spec["url"], timeout=90)
            r.raise_for_status()
            assert hashlib.md5(r.content).hexdigest() == spec["md5"]
            dest.write_bytes(r.content)
            print(name, channel, flush=True)


if __name__ == "__main__":
    fetch(Path(sys.argv[1]))
