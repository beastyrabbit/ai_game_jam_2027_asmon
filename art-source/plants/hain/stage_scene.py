"""Compile one fixed camera reference and a compact mobile-camera source."""

from math import dist

exec(
    (src / "schirm/distance.py").read_text(encoding="utf-8"),
    selection := {"__name__": "distance"},
)
plants = out / "Content/Data/Plants"
camera = next(v for v in layout["views"] if v["name"] == args.camera)["eyeCm"]
mode = args.tier
rows = []


def emit(mesh, cm, yaw, zone, scale=(1, 1, 1), pitch=0, roll=0, lod=0):
    assert mesh in assets, (mesh, zone)
    assert 0 <= lod < len(checks[mesh]["triangles"]), (mesh, lod)
    row = dict(
        mesh=mesh,
        cm=[round(c, 4) for c in cm],
        zone=zone,
        yaw=yaw,
        pitch=pitch,
        roll=roll,
        scale=list(scale),
        minLOD=lod,
        useUCX=False,
    )
    rows.append(row)
    return row


def compose(tree, child, lod):
    # Reflect around local X before yaw, including the child's basis.
    mirror = -1 if tree["scale"][0] < 0 else 1
    x, y, z = [a * b for a, b in zip(child["cm"], tree["scale"])]
    a = radians(tree["yaw"])
    u, v, w = tree["cm"]
    cm = (u + x * cos(a) - y * sin(a), v + x * sin(a) + y * cos(a), w + z)
    row = emit(
        child["mesh"],
        cm,
        tree["yaw"] + mirror * child["yaw"],
        tree["zone"],
        [a * b for a, b in zip(tree["scale"], child["scale"])],
        mirror * child["pitch"],
        child["roll"],
        lod,
    )
    wanted = matrix(tree) @ matrix(child)
    assert np.allclose(
        np.array(matrix(row)), np.array(wanted), rtol=1e-5, atol=0.009
    ), row


road_rows = [emit(k, cm, 0, "wege") for k, cm in roads.items()]
for row in road_rows:
    if row["mesh"].startswith("SM_Weg_Wild_"):
        row["zone"] = "pfad"
write(plants / "Zufahrt.json", approach)
hill_cover()
for row in brush:
    lod = brush_lod_index(row, camera, mode)
    assert row["mesh"] in assets
    if lod < 3:
        rows.append(
            dict(row, minLOD=min(lod, len(checks[row["mesh"]]["triangles"]) - 1))
        )
tufts = list(banks())
for row in tufts:
    lod = bank_lod(row, camera, mode)
    if lod < 3:
        rows.append(dict(row, minLOD=lod))
write(
    plants / "Wege.json",
    dict(
        instances=road_rows,
        verge=tufts,
        shrubs=brush,
        shrubLodM=brush_lod,
        vergeLodM=[[6, 14, 32], [9, 23, 48], [12, 32, 72]],
    ),
)
print("Verge", len(tufts), len(rows) - len(road_rows))
for tree in layout["instances"]:
    x, y, _ = tree["cm"]
    tree["cm"][2] = round(terrain.height(x / 100, -y / 100) * 100, 4)
    name = tree["mesh"]
    if name not in forms:
        tree["mesh"] = "SM_Fleck_" + name[3:]
        emit(tree["mesh"], tree["cm"], tree["yaw"], tree["zone"])
        continue
    f = forms[name]
    lod = sum(
        dist(camera, tree["cm"]) > tree["scale"][2] * d for d in (1500, 3300, 6500)
    )
    level = f["levels"][lod]
    for key in f["wood"]:
        emit(key, tree["cm"], tree["yaw"], tree["zone"], tree["scale"], lod=lod)
    for i, child in enumerate(f["canopy"]):
        detail = level["canopy"][child["mesh"]]
        if detail >= 0 and i not in level["omit"]:
            compose(tree, child, detail)
    g = dict(f["growth"], triangle_limit=level["attachmentBudget"])
    g["sockets"] = [g["sockets"][j] for j in tree["sockets"]]
    u, v, w = matrix(tree).inverted() @ V((camera[0], -camera[1], camera[2]))
    for child, detail in zip(g["sockets"], selection["choose"](g, (u, -v, w), lod)):
        if detail >= 0:
            compose(tree, child, detail)
base_count = len(rows)
for t in data["templates"]:
    for m in t["members"]:
        m[0] = "SM_Fleck_" + m[0]
for i, t in enumerate(data["templates"]):
    if any(data["farM"][t["rangeIndex"]]):
        t["farMesh"] = "SM_Insel_" + str(i)
levels = [0, 0, 0]
near = [0, 0, 0]
for record in data["rows"]:
    x, y, i, yaw = record
    a = radians(yaw)
    t = data["templates"][i]
    group = t["rangeIndex"]
    d = dist((x, y), camera[:2]) / 100
    terrain_z = round(100 * terrain.height(x / 100, -y / 100), 2)
    heights = []
    for mesh, u, v, s, angle, rank in t["members"]:
        X = x + cos(a) * u - sin(a) * v
        Y = y + sin(a) * u + cos(a) * v
        z = (
            t["levelCm"] + 0.9
            if "levelCm" in t
            else 100 * terrain.height(X / 100, -Y / 100) - 1.6
        )
        heights.append(round(z - terrain_z, 2))
        assert mesh in assets and rank in (0, 1, 2)
        for q in range(rank, 3):
            levels[q] += 1
            near[q] += int(d <= data["rangeM"][group][q])
        if rank <= mode and d <= data["rangeM"][group][mode]:
            emit(mesh, (X, Y, z), yaw + angle, "wald_flecken", [s / 1000] * 3)
    record.extend([terrain_z, heights])
    if data["rangeM"][group][mode] < d <= data["farM"][group][mode]:
        emit(t["farMesh"], (x, y, terrain_z), yaw, "wald_fern", lod=2 - mode)
data["columns"] += ["groundCm", "memberDeltaCm"]
stats = read(dest / "Kernprobe.json")
assert levels == [tier["total"] for tier in stats["tiers"]]
assert (
    len(rows) - base_count + len(layout["instances"])
    <= stats["tiers"][mode]["withBaseUpper"]
)
assert len(data["rows"]) == stats["patches"]
assert len(layout["instances"]) == stats["base"]
assert not any(stats["violations"].values()) and not any(
    stats["baseViolations"].values()
)
write(
    plants / "kern.json",
    dict(instances=rows, referenceCamera=args.camera, quality=mode),
)
write(plants / "Wahrzeichen/Standort.json", read(base / "Wahrzeichen/Standort.json"))
write(plants / "Kernflecken.json", data)
for f in forms.values():
    f.pop("nanite", None)
    assert all(k in assets for k in f["wood"])
    assert all(c["mesh"] in assets for c in f["canopy"] + f["growth"]["sockets"])
write(
    plants / "Baumgruppen.json",
    dict(
        instances=layout["instances"],
        forms=forms,
        lodDistanceCm=[1500, 3300, 6500, 9500],
        fern=read(dest / "Fern.json"),
    ),
)
write(plants / "Nebel.json", read(dest / "Nebel.json"))
assert all(
    row["mesh"] in checks and len(row["cm"]) == 3
    for row in read(plants / "kern.json")["instances"]
)
assert all(
    assets[m["id"]]["modelName"] in checks
    for m in read(out / "manifest.json")["entries"]
)
print(
    "Verified",
    len(assets),
    "meshes",
    len(rows),
    "instances",
    levels,
    "near camera",
    near,
    flush=True,
)
assert read(plants / "Wahrzeichen/Standort.json")["mesh"] in assets
fog = read(plants / "Nebel.json")
assert len(fog) == 21 and all(
    len(b["cm"]) == len(b["radiusCm"]) == len(b["colorLinear"]) == 3
    and min(b["radiusCm"]) > 0
    and 0 < b["peakOpacity"] <= 1
    for b in fog
)
for t in data["templates"]:
    group = t["rangeIndex"]
    for q in range(3):
        far = data["farM"][group][q]
        assert data["rangeM"][group][q] > 0
        if far:
            assert far > data["rangeM"][group][q]
            assert len(checks[t["farMesh"]]["triangles"]) == 3
files = []
maps = set()
for asset in read(out / "manifest.json")["entries"]:
    home = stage / asset["id"]
    files.append(home / asset["staticMesh"])
    for tex in asset["textures"]:
        path = home / tex["sourceFile"]
        files.append(path)
        maps.add(path.stem)
assert len(maps) == 22 and len(files) == len(assets) + 22
assert all(p.is_file() and p.stat().st_size > 256 for p in files)
print("FBX + textures (raw bytes)", sum(p.stat().st_size for p in files))
sys.path.insert(0, str(src))
import plant_materials

spec = read(out / "materials.json")
for key in assets:
    for role in plant_materials.bindings(key, slots, spec["bark"]):
        cfg = plant_materials.recipe(role, spec)
        for channel in ("base", "mask", "normal", "rough"):
            assert channel not in cfg or cfg[channel] in maps, (key, role, channel)
