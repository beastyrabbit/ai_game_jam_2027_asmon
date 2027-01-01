"""Price the ten reference assemblies, including their worst permitted epiphyte set."""

import json
from pathlib import Path
from collections import Counter

root = Path(__file__).resolve().parents[3]
docs = root / "_bmad-output/pflanzen"
base = root / "art-source/export/plants"
folder = base / "waldholz"


def read(path):
    return json.loads(path.read_text())


stats = {}
for stem in ("models", "baumkronen", "aufsitzer", "nahmodelle", "wald"):
    stats.update(read(docs / (stem + ".json")))
placements = read(base / "plants.json")
canopies = read(base / "living/Baeume.json")["crowns"]
frequency = Counter(
    r["mesh"].split("_")[1] for r in read(base / "kern.json")["instances"]
)
names = [
    "Schirm",
    "Hohl",
    "Netzbogen",
    "Windtreppe",
    "Schleierbaum",
    "Wickelbaum",
    "Zwillingskrone",
    "Stelzknolle",
    "Stufenstamm",
    "Segelbaum",
]
recipes = {}
core = set()
for family in names:
    wood = read(folder / (family + ".json"))
    stats.update(wood)
    seats = read(folder / (family + "-Auflage.json"))["sockets"]
    tag = {"Hohl": "SM_Hohlstamm", "Schirm": "SM_Schirmbaum_1200"}.get(
        family, "SM_" + family
    )
    rows = []
    if family == "Hohl":
        rows = [
            dict(
                mesh="SM_Wald_Krone0",
                cm=[0, 0, 0],
                yaw=0,
                pitch=0,
                roll=0,
                scale=[1, 1, 1],
            )
        ]
    else:
        for i, p in enumerate(placements[tag]["parts"]):
            mesh = canopies[tag].get(str(i), p["mesh"])
            if mesh[5:] in (
                "Glatt",
                "Bogen",
                "Wulst",
                "Stelze",
                "Brett",
                "Knolle",
                "Rohr",
                "Pilz",
            ):
                continue
            if family == "Schirm" and "Faecher" in mesh:
                mesh = "SM_Dach_Faecher_" + str((i // 4) % 2)
            rows.append(dict(p, mesh=mesh))
    count = Counter(p["mesh"] for p in rows)
    # Reserve one close attachment and the others at most on their second level.
    costs = [stats[r["mesh"]]["triangles"] for r in seats]
    growth = sum(t[1] for t in costs) + max(t[0] - t[1] for t in costs)
    picks = {key: 0 for key in count}

    def cost(k):
        return count[k] * stats[k]["triangles"][picks[k]]

    def total():
        return (
            sum(map(cost, count))
            + sum(t["triangles"][0] for t in wood.values())
            + growth
        )

    while total() - growth + max(t[0] for t in costs) > 120000:
        options = [k for k in count if picks[k] + 1 < len(stats[k]["triangles"])]
        picks[max(options, key=cost)] += 1
    seat_path = folder / (family + "-Auflage.json")
    data = read(seat_path)
    data["triangle_limit"] = 120000 - (total() - growth)
    data["costs"] = {r["mesh"]: stats[r["mesh"]]["triangles"] for r in seats}
    seat_path.write_text(json.dumps(data, indent=2) + "\n")
    n = frequency[tag.split("_")[1]]
    if n:
        core.update([*wood, *count, *(r["mesh"] for r in seats)])
    recipes[family] = dict(
        source=tag,
        core_instances=n,
        wood=list(wood),
        canopy=rows,
        closest_lod=picks,
        triangle_upper_bound=min(120000, total()),
    )
    print(
        family,
        n,
        recipes[family]["triangle_upper_bound"],
        sum(t["bytes"] for t in wood.values()),
        len(seats),
    )
(folder / "Baum-Rezepte.json").write_text(
    json.dumps(recipes, ensure_ascii=False, separators=(",", ":")) + "\n"
)
files = []
for k in sorted(core):
    sub = (
        "benchmark"
        if k.startswith("SM_Wald_")
        else "parts"
        if k.startswith("SM_P_")
        else "living"
        if k.startswith(("SM_Auf_", "SM_Dach_"))
        else "waldholz"
    )
    path = base / sub / (k + ".fbx")
    assert path.stat().st_size == stats[k]["bytes"], k
    files.append(path.relative_to(base).as_posix())
(folder / "Kern-FBX.json").write_text(json.dumps(files, indent=2) + "\n")
print("Core tree FBX", sum(stats[k]["bytes"] for k in core))
print("All wood FBX", sum(p.stat().st_size for p in folder.glob("*.fbx")))
