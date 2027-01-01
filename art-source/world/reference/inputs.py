"""Populate a separate cache from the listed public CC0 files and pinned internal plant assets."""

import hashlib
import json
import subprocess
import sys
import zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
repo = here.parents[2]
cache = Path(sys.argv[1]).resolve()
if cache == repo or repo in cache.parents:
    raise ValueError("Use a scratch directory outside the project")
(cache / "input").mkdir(exist_ok=True, parents=True)


def store(path, data, expected):
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f"{path.name} differs from the verified source")
    if not path.exists():
        path.write_bytes(data)


for name, (url, digest) in json.loads((here / "sources.json").read_text()).items():
    path = cache / name
    data = (
        path.read_bytes()
        if path.exists()
        else subprocess.check_output(
            [
                "curl",
                "-fsSL",
                "--proto",
                "=https",
                "--retry",
                "2",
                "--max-time",
                "120",
                "-A",
                "DownComesHeavenArt/1.0",
                url,
            ]
        )
    )
    store(path, data, digest)

with zipfile.ZipFile(cache / "metal.zip") as archive:
    for kind in ("Color", "Displacement", "NormalGL", "Metalness", "Roughness"):
        name = f"Metal063_2K-JPG_{kind}.jpg"
        data = archive.read(name)
        path = cache / "input" / name
        store(path, path.read_bytes() if path.exists() else data, hashlib.sha256(data).hexdigest())

for ref, name in (
    ("92c30bd", "plants/Brustwehr.blend"),
    ("3cf786c", "plants/Pflanzen.blend"),
    ("3cf786c", "export/plants/T_Wetland.png"),
):
    path = cache / Path(name).name
    pointer = subprocess.check_output(["git", "show", f"{ref}:art-source/{name}"], cwd=repo)
    digest = pointer.decode().split("oid sha256:")[1].split()[0]
    data = (
        path.read_bytes()
        if path.exists()
        else subprocess.check_output(["git", "lfs", "smudge"], input=pointer, cwd=repo)
    )
    store(path, data, digest)
