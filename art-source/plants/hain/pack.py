"""Price simultaneous LODs, verify joints and bake local bounds from the shipped meshes."""

from collections import Counter
import numpy as np

exec((src / "hain/geometry.py").read_text())
exec((src / "living/contacts.py").read_text())
forms = read(cache / "forms.json")
data = {}
for table in ("baumkronen", "aufsitzer", "models", "nahmodelle", "wald"):
    data.update(read(docs / (table + ".json")))
data.update(read(dest / "Stamm.json"))
sources = {}
for family in forms.values():
    data.update(read(base / "waldholz" / (family["family"] + ".json")))
    for name in family["wood"] + [r["mesh"] for r in family["canopy"]]:
        if name in sources:
            continue
        parsed = models(name)
        sources[name] = []
        for l, n in enumerate(data[name]["triangles"]):
            e = parsed[name + "_LOD" + str(l)]
            xyz = coords(e)
            faces = np.array(val(e, b"PolygonVertexIndex"), "i").reshape(-1, 3)
            faces[:, 2] = ~faces[:, 2]
            assert len(faces) == n
            sources[name].append((xyz, faces))
        assert file_for(name).stat().st_size == data[name]["bytes"]


def boundary(mesh):
    xyz, faces = mesh
    edges = Counter(
        tuple(sorted((a, b))) for i, j, k in faces for a, b in [(i, j), (j, k), (k, i)]
    )
    assert set(edges.values()) == {1, 2}
    return {
        frozenset((tuple(xyz[i]), tuple(xyz[j])))
        for (i, j), n in edges.items()
        if n == 1
    }


def extend(sets, row):
    q = np.array(matrix(row))
    sets.extend(xyz @ q[:3, :3].T + q[:3, 3] for xyz, _ in sources[row["mesh"]])


for index, (tag, f) in enumerate(forms.items()):
    family = f["family"]
    stem, root = f["wood"]
    for l in range(4):
        border = boundary(sources[stem][l])
        assert len(border) > 12 and border == boundary(sources[root][l]), (tag, l)
    if tag != family:
        trees = [surface(x.tolist(), faces.tolist()) for x, faces in sources[stem][:3]]
        f["growth"]["sockets"] = sockets(trees, index + 1, data[stem]["height_cm"], tag)
    g = f["growth"]
    g["costs"] = {r["mesh"]: data[r["mesh"]]["triangles"] for r in g["sockets"]}
    reserve = max(t[0] for t in g["costs"].values())
    counts = Counter(p["mesh"] for p in f["canopy"])
    levels = []
    for l, cap in enumerate((120000, 40000, 12000, 3000)):
        wood = sum(data[key]["triangles"][l] for key in f["wood"])
        picks = {k: min(l, len(data[k]["triangles"]) - 1) for k in counts}
        if l == 3 and "SM_P_Harz" in picks:
            picks["SM_P_Harz"] = -1

        def price(k):
            return 0 if picks[k] < 0 else counts[k] * data[k]["triangles"][picks[k]]

        while wood + sum(map(price, counts)) + (reserve if l == 0 else 0) > cap:
            options = [
                k for k in counts if 0 <= picks[k] < len(data[k]["triangles"]) - 1
            ]
            if not options:
                break
            picks[max(options, key=price)] += 1
        skip = []
        if l >= 2:
            for i, row in enumerate(f["canopy"]):
                if (
                    wood
                    + sum(map(price, counts))
                    - sum(skip_cost for _, skip_cost in skip)
                    <= cap
                ):
                    break
                k = row["mesh"]
                if k.startswith(
                    (
                        "SM_Dach_Bart",
                        "SM_Dach_Saum",
                        "SM_Dach_Schuppe",
                        "SM_Dach_Mantel",
                        "SM_Dach_Schleier",
                    )
                ):
                    skip.append((i, price(k) // counts[k]))
        cost = wood + sum(map(price, counts)) - sum(t for _, t in skip)
        assert cost <= cap, (tag, l, cost)
        levels.append(
            dict(
                canopy=picks,
                omit=[i for i, _ in skip],
                triangles=cost,
                attachmentBudget=cap - cost if l < 3 else 0,
            )
        )
    g["triangle_limit"] = levels[0]["attachmentBudget"]
    f["levels"] = levels
    for old in ("triangle_upper_bound", "closest_lod", "core_instances"):
        f.pop(old, None)
    cloud = [xyz for k in f["wood"] for xyz, _ in sources[k]]
    rootcloud = np.concatenate(cloud)
    radius = lambda xyz: float(np.linalg.norm(xyz[:, :2], axis=1).max())
    feet = radius(rootcloud[rootcloud[:, 2] < 550])
    for row in f["canopy"] + g["sockets"]:
        key = row["mesh"]
        if key not in sources:
            sources[key] = [
                (coords(e), None)
                for n, e in models(key).items()
                if n.startswith(key + "_LOD")
            ]
        extend(cloud, row)
    for k in f["wood"]:
        cloud.extend(coords(e) for n, e in models(k).items() if n.startswith("UCX_"))
    f["nanite"] = dict(wood=f["wood"], sourceLOD=0, canopy="canopy")
    if family == "Hohl":
        nr = read(base / "detail/Krone.json")[int(tag != family)]
        for row in nr:
            key = row["mesh"]
            if key not in sources:
                sources[key] = [(coords(models(key)[key + "_LOD0"]), None)]
            row["scale"] = [row["scale"]] * 3
            row.update(pitch=0, roll=0)
            row["cm"] = [x + y for x, y in zip(row["cm"], f["canopy"][0]["cm"])]
            extend(cloud, row)
        f["nanite"]["canopy"] = nr
    xyz = np.concatenate(cloud)
    f["boundsCm"] = dict(
        radius=round(radius(xyz) + 4, 2),
        top=round(float(xyz[:, 2].max()) + 4, 2),
        foot=round(max(feet, radius(xyz[xyz[:, 2] < 550])) + 4, 2),
    )
    print(tag, f["boundsCm"], [l["triangles"] for l in levels], flush=True)
(dest / "Formen.json").write_text(json.dumps(forms, separators=(",", ":")) + "\n")
