"""Populate a local cache from the Poly Haven CC0 originals."""

import hashlib
import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

out = Path(sys.argv[1])
out.mkdir(exist_ok=True, parents=True)


def fetch(url):
    return subprocess.check_output(
        ["curl", "-fsSL", "--retry", "3", "--max-time", "120", url]
    )


def download(task):
    name, res = task
    meta = json.loads(fetch("https://api.polyhaven.com/files/" + name))
    for channel, ext in (
        [("hdri", "hdr")]
        if "hdri" in meta
        else [
            (k, "jpg")
            for k in (
                ("Diffuse", "Displacement", "Rough")
                if name == "bark_willow"
                else ("Diffuse",)
                if name == "forest_leaves_03"
                else ("Diffuse", "Displacement")
            )
        ]
    ):
        item = meta[channel][res][ext]
        target = out / (name + "_" + channel + "." + ext)
        if (
            not target.exists()
            or hashlib.md5(target.read_bytes()).hexdigest() != item["md5"]
        ):
            data = fetch(item["url"])
            assert hashlib.md5(data).hexdigest() == item["md5"]
            target.write_bytes(data)
        print(target.name, flush=True)


with ThreadPoolExecutor(4) as pool:
    list(
        pool.map(
            download,
            [
                (n, "4k")
                for n in (
                    "forest_grove",
                    "bark_willow",
                    "concrete_floor_damaged_01",
                    "forest_floor",
                )
            ]
            + [
                (n, "2k")
                for n in (
                    "brown_mud_rocks_01",
                    "gravel_stones",
                    "forest_leaves_03",
                    "chipped_concrete",
                    "rusty_metal_02",
                    "mossy_rock",
                )
            ],
        )
    )
