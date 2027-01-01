"""Price and verify the same stand for classic LOD and Nanite before engine import."""

from pathlib import Path
import math, json, random
from collections import Counter
from PIL import Image

root = Path(__file__).resolve().parents[3]
base = root / "art-source/export/plants"
folder = base / "hain"
docs = root / "_bmad-output/pflanzen"


def read(path):
    return json.loads(path.read_text())


forms = read(folder / "Formen.json")
atlas = read(folder / "Fern.json")
original = read(base / "kern.json")["instances"]
layout = read(base / "kern-hain.json")["instances"]
assert len(layout) == len(original) == 572
trees = []
for a, b in zip(original, layout):
    if b["mesh"] not in forms:
        assert a == b
        continue
    assert a["mesh"] == b["original"] and a["cm"] == b["cm"] and a["zone"] == b["zone"]
    assert all(
        0 <= i < len(forms[b["mesh"]]["growth"]["sockets"]) for i in b["sockets"]
    )
    trees.append(b)
assert len(trees) == 354
assert set(atlas) == set(forms) == set(r["mesh"] for r in trees)
assert set(read(folder / "Rinde.json")) == set(
    read(base / "waldholz/Baum-Rezepte.json")
)
stats = {}
for name in ("models", "nahmodelle", "wald", "baumkronen", "aufsitzer"):
    stats.update(read(docs / (name + ".json")))
stats.update(read(folder / "Stamm.json"))


def path_for(k):
    directory = next(
        (
            d
            for prefix, d in [
                ("SM_Wald_", "benchmark"),
                ("SM_Dach_", "living"),
                ("SM_Auf_", "living"),
                ("SM_Nah_", "detail"),
                ("SM_P_", "parts"),
            ]
            if k.startswith(prefix)
        ),
        "hain" if k.endswith("_B") else "waldholz",
    )
    p = base / directory / (k + ".fbx")
    assert p.stat().st_size == stats[k]["bytes"], p
    return p.relative_to(base).as_posix()


classic = {"SM_Wald_Bild"}
nanite = set()
summary = {}
source = {}
for name, r in forms.items():
    stats.update(read(base / "waldholz" / (r["family"] + ".json")))
    wood = r["wood"]
    classic.update(wood)
    classic.update(p["mesh"] for p in r["canopy"])
    growth = {p["mesh"] for p in r["growth"]["sockets"]}
    classic.update(growth)
    nanite.update(growth)
    nanite.update(wood)
    parts = r["nanite"]["canopy"]
    if parts == "canopy":
        parts = r["canopy"]
    nanite.update(p["mesh"] for p in parts)
    source[name] = dict(sourceLOD=0, stems=wood, parts=parts, attachmentSet=name)
    dense = sum(stats[k]["triangles"][0] for k in wood + [p["mesh"] for p in parts])
    counts = []
    for i, level in enumerate(r["levels"]):
        count = sum(stats[k]["triangles"][i] for k in wood)
        for j, p in enumerate(r["canopy"]):
            k = p["mesh"]
            sl = level["canopy"][k]
            if j not in level["omit"] and sl >= 0:
                count += stats[k]["triangles"][sl]
        assert (
            count == level["triangles"]
            and count + level["attachmentBudget"] <= (120000, 40000, 12000, 3000)[i]
        )
        counts.append(count)
    summary[name] = dict(classic=counts, naniteSource=dense)
assert sorted(a["pair"] for a in atlas.values()) == list(range(9))
pic = Image.open(folder / "T_Hain.png")
assert pic.size == (1920, 1920)
for i in range(144):
    x, y = i % 12 * 160, i // 12 * 160
    assert pic.crop((x, y, x + 160, y + 160)).getchannel("A").getextrema() == (0, 255)
old = read(base / "benchmark/wald.json")
rng = random.Random(741)
tags = list(forms) * 22 + ["Schleierbaum", "HohlB"]
rng.shuffle(tags)
instances = []
for tag, row in zip(tags, old["instances"], strict=True):
    s = row["scale"]
    instances.append(
        dict(
            cm=row["cm"],
            yaw=row["yaw"],
            scale=[rng.choice([-s, s]), s, s],
            mesh=tag,
            sockets=[],
        )
    )
assert (
    min(
        math.dist(a["cm"], b["cm"])
        for i, a in enumerate(instances)
        for b in instances[:i]
    )
    >= 470
)
stand = dict(
    sizeCm=old["sizeCm"],
    lodDistanceCm=old["lodDistanceCm"],
    fadeCm=old["fadeCm"],
    forms="Formen.json",
    nanite="Nanite.json",
    textures="Rinde.json",
    impostor=dict(
        mesh="../benchmark/SM_Wald_Bild.fbx",
        shader="../benchmark/WaldBild.hlsl",
        atlas="T_Hain.png",
        variants="Fern.json",
        views=16,
        columns=12,
        rows=12,
    ),
    instances=instances,
)
for filename, obj in [("Waldtest", stand), ("Nanite", source)]:
    (folder / (filename + ".json")).write_text(
        json.dumps(obj, separators=(",", ":")) + "\n"
    )
inventory = {}
for key, group in [("classic", classic), ("nanite", nanite)]:
    files = {k: path_for(k) for k in sorted(group)}
    inventory[key] = dict(
        bytes=sum((base / p).stat().st_size for p in files.values()), fbx=files
    )
    print(key, len(files), inventory[key]["bytes"])
(folder / "Import.json").write_text(json.dumps(inventory, indent=2) + "\n")
(docs / "hain.json").write_text(json.dumps(summary, indent=2) + "\n")
print(Counter(t["mesh"] for t in instances))
# Include the individually selected epiphytes in the worst permitted near view.
import sys

sys.path.insert(0, str(root / "art-source/plants/schirm"))
from distance import choose

samples = 0
for row in trees:
    r = forms[row["mesh"]]
    sockets = [r["growth"]["sockets"][i] for i in row["sockets"]]
    for l, level in enumerate(r["levels"]):
        data = dict(
            r["growth"], sockets=sockets, triangle_limit=level["attachmentBudget"]
        )
        for anchor in sockets:
            visible = choose(data, anchor["cm"], l)
            assert visible.count(0) == int(l == 0)
            total = sum(
                data["costs"][p["mesh"]][sl]
                for p, sl in zip(sockets, visible)
                if sl >= 0
            )
            assert total <= level["attachmentBudget"]
            samples += 1
print("Attachment checks", samples)
