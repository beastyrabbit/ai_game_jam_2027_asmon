"""Model a reduced core forest as reusable meshes, shared surfaces and transforms."""

import json
import sys
from pathlib import Path

import numpy as np

root = Path(sys.argv[-1])


def load(k):
    return json.loads((root / (k + ".json")).read_text())


mats = load("Materials")
items = [load(k) for k in load("Instances")]


def size(keys):
    return sum(
        (root / file).stat().st_size for k in keys for file in mats[k]["maps"].values()
    )


def meshes(prefixes):
    return np.sum(
        [
            [x["A"]["bytes"], sum(l["bytes"] for l in x["B"])]
            for x in items
            if x["id"].startswith(prefixes)
        ],
        axis=0,
    )


trees = meshes(("Stamm", "Wurzeln", "Pilze", "Flechten"))
plants = meshes(("Nah_", "Adern", "Frucht", "Staude_")) / 7
litter = meshes(
    (
        "Halm_",
        "Laub_",
        "Reisig",
        "Korn_Kies",
        "Korn_Wurzelballen",
        "Korn_Moos",
        "Korn_Flechten",
    )
)
leaves = ["Faltenblatt", "Lanzette", "Nessel"]
shared = [
    "Boden",
    "Flechten",
    "Moos",
    "Schichtpilz",
    "Lamellen",
    "Porensaum",
    "Halme",
    "Segge",
    "Kies",
    "Wurzelballen",
    "Bast",
    "Leitgefaess",
    "Trockenrand",
    "Huelle",
]
textures = size(shared) + 3 * size(["Borke"]) + 11 * size(leaves) / 3
print("tree / plant / scatter", trees, plants, litter)
print(
    "textures",
    textures,
    "sets",
    len(shared) + 3 + 11,
    "2048 equivalents",
    len(shared) + 3 + 11 + 4 * 3,
)
for variants, crown in [(1, 0.5), (2, 1.5)]:
    geo = 3 * trees * (1 + crown) + 8 * variants * plants + litter
    print(
        "geometry MiB",
        geo / 2**20,
        "total MiB",
        (geo + textures + (560364 + 572) * 48) / 2**20,
    )
