"""Generate shared trunk modules and distance choices for a family of catalogue trees."""

import gzip
from collections import Counter

exec((src / "timber/wood.py").read_text())
folder = out / "timber"
folder.mkdir(exist_ok=True)
family = int(sys.argv[-1])
library_data = {
    **json.loads((out / "plants.json").read_text()),
    **json.loads(gzip.decompress((out / "variants.json.gz").read_bytes())),
}
trees = {k: r for k, r in library_data.items() if r["number"] == family}
assert trees and family != 2
species = next(
    s["family"]
    for s in json.loads((src / "species.json").read_text())
    if s["number"] == family
)
crowns = json.loads((out / "living/Baeume.json").read_text())["crowns"]
stats = {
    **json.loads((docs / "baumkronen.json").read_text()),
    **json.loads((docs / "models.json").read_text()),
}
path = folder / "Holz.json"
index = json.loads(path.read_text()) if path.exists() else {}
if "previewwood" in sys.argv:
    folder = Path(sys.argv[-2]).resolve()
    path = folder / "Holz.json"
    index = json.loads(path.read_text())
used = set()
mat = bpy.data.materials.new("M_Stamm")
for tag, row in trees.items():
    for i, part in enumerate(row["parts"]):
        if str(i) not in crowns[tag] and part["mesh"] not in ("SM_P_Harz", "SM_P_Pilz"):
            used.add(part["mesh"][5:])
for key in sorted(used):
    name = "SM_Holz_" + key
    if name not in index or key in sys.argv:
        shapes = [wood_shape(key, l) for l in range(4)]
        group, _ = export(name, shapes, folder)
        discard(group)
        index[name] = report[name]
    stats[name] = index[name]
path.write_text(json.dumps(index, indent=2) + "\n")
limits = (120000, 40000, 12000, 3000)
records = {}
for tag, row in trees.items():
    names = []
    for i, part in enumerate(row["parts"]):
        name = part["mesh"]
        if name[5:] in used:
            name = "SM_Holz_" + name[5:]
        names.append(crowns[tag].get(str(i), name))
    counts = Counter(names)
    tri = {key: stats[key]["triangles"] for key in counts}
    levels = {key: [] for key in counts}
    totals = []
    for l, cap in enumerate(limits):
        pick = {
            key: min(len(seq) - 1, max(l, levels[key][-1] if l else 0))
            for key, seq in tri.items()
        }

        def cost(key):
            return counts[key] * tri[key][pick[key]] if pick[key] >= 0 else 0

        # Drop small fruit first, then reduce the most expensive repeated part.
        if l == 3 and "SM_P_Harz" in pick:
            pick["SM_P_Harz"] = -1
        while sum(map(cost, counts)) > cap:
            candidates = [k for k in counts if 0 <= pick[k] < len(tri[k]) - 1]
            if not candidates:
                break
            key = max(
                candidates,
                key=lambda k: cost(k) * (0.48 if k.startswith("SM_Holz_") else 1),
            )
            pick[key] += 1
        for key in counts:
            levels[key].append(pick[key])
        totals.append(sum(map(cost, counts)))
    assert totals[0] <= limits[0], (tag, totals)
    records[tag] = dict(meshes=names, lod=levels, triangles=totals)
    print(tag, totals, flush=True)
used_files = {key for r in records.values() for key in r["meshes"]}
result = dict(
    family=family, bytes=sum(stats[key]["bytes"] for key in used_files), trees=records
)
(folder / (species + ".json")).write_text(json.dumps(result, indent=2) + "\n")
if "study" in sys.argv:
    exec((src / "timber/study.py").read_text())
