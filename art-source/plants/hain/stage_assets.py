"""Generate the missing near and far patch meshes and a static_mesh import manifest."""

from functools import lru_cache
from random import Random
from math import sin, cos, pi
import shutil


def surface_mesh(name, vs, fs, m):
    result = bpy.data.meshes.new(name)
    result.from_pydata(vs, [], fs)
    result.materials.append(m)
    result.polygons.foreach_set("use_smooth", np.ones(len(fs), bool))
    return result


def write(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj, separators=(",", ":"), allow_nan=False) + "\n")


def stage_mesh(key, meshes):
    # Reuse the same material slots across levels. No import of Blender node graphs.
    group = bpy.data.objects.new(key, None)
    group["fbx_type"] = "LodGroup"
    sc.collection.objects.link(group)
    bpy.ops.object.select_all(action="DESELECT")
    group.select_set(True)
    members = []
    for level, m in enumerate(meshes):
        if any(
            mat.get("organ") or mat.name in ("Fahrbahn", "Streulaub")
            for mat in m.materials
        ):
            assert m.uv_layers, (key, level)
            uv = np.empty(len(m.loops) * 2, "f")
            m.uv_layers[0].data.foreach_get("uv", uv)
            assert np.isfinite(uv).all() and np.ptp(uv) > 0, (key, level)
        ob = bpy.data.objects.new(key + "_LOD" + str(level), m)
        sc.collection.objects.link(ob)
        ob.parent = group
        ob.select_set(True)
        members.append(ob)
    path = folder(key) / (key + ".fbx")
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        axis_forward="Y",
        axis_up="Z",
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        use_metadata=False,
        bake_anim=False,
        path_mode="STRIP",
        use_triangles=True,
    )
    # FBX records the source document even with use_metadata=False. Preserve
    # binary offsets while stripping the machine-specific prefix before parsing.
    raw = path.read_bytes()
    source = bpy.data.filepath.encode("utf-8")
    for local_path in {source, source.replace(b"\\", b"/")}:
        if local_path and local_path in raw:
            raw = raw.replace(local_path, b"Ufer.blend".rjust(len(local_path), b"_"))
    path.write_bytes(raw)
    for ob in members + [group]:
        bpy.data.objects.remove(ob, do_unlink=True)
    slots[key] = [m.name for m in meshes[0].materials]
    register(key, path)


def folder(key):
    path = stage / key
    path.mkdir(exist_ok=True)
    return path


def register(key, path):
    assert key not in assets and path.read_bytes().startswith(b"Kaydara FBX Binary"), (
        key
    )
    parts = models_from(path)
    lods = sorted(n for n in parts if not n.startswith("UCX_"))
    assert lods and all(n.startswith(key) for n in lods), (key, lods)
    meta = dict(
        bytes=path.stat().st_size,
        triangles=[len(val(parts[n], b"PolygonVertexIndex")) // 3 for n in lods],
        collision=len(parts) - len(lods),
        height_cm=round(float(coords(parts[lods[0]])[:, 2].max()), 3),
    )
    assert min(meta["triangles"]) > 0
    write(path.parent / "meta.json", {key: meta})
    dest_path = "/Game/World/Meshes"
    if key.startswith("SM_P_"):
        dest_path = "/Game/World/Plants/Parts"
    if key == "SM_Totholz":
        dest_path = "/Game/World/Plants/Wahrzeichen"
    assets[key] = dict(
        id=key,
        label=key,
        type="static_mesh",
        sourceBranch="jam/pflanzen",
        sourceCommit="staged",
        sourceDir=".",
        metadataJson="meta.json",
        modelName=key,
        destContentPath=dest_path,
        staticMesh=path.name,
        textures=[],
        importOptions=dict(
            uniformScale=1.0,
            importMeshLods=True,
            autoGenerateCollision=False,
            vertexColorImport="replace",
        ),
    )
    checks[key] = meta


stage = out / "staging"
stage.mkdir()
assets = {}
checks = {}
slots = {}
bpy.ops.wm.open_mainfile(filepath=str(src / "shore/Ufer.blend"), load_ui=False)
sc = bpy.context.scene
sc.unit_settings.system = "METRIC"
sc.unit_settings.scale_length = 0.01
exec((src / "shore/surfaces.py").read_text(encoding="utf-8"))
exec((src / "hain/understory.py").read_text(encoding="utf-8"))
exec((src / "hain/tassels.py").read_text())
for seed in range(2):
    stage_mesh("SM_Faden_" + str(seed), [tassel(seed, lod) for lod in range(2)])
exec((src / "hain/far_cover.py").read_text(encoding="utf-8"))
selected = read(dest / "Import.json")["classic"]["fbx"]
selected["SM_Totholz"] = "Wahrzeichen/SM_Totholz.fbx"
for key, rel in selected.items():
    path = folder(key) / (key + ".fbx")
    shutil.copyfile(base / rel, path)
    register(key, path)
for name in sorted({p[0] for t in data["templates"] for p in t["members"]}):
    levels = [species(name, l)[0] for l in range(3)]
    if levels[0] == levels[1]:
        levels = levels[:1]
    stage_mesh("SM_Fleck_" + name, levels)
for i, t in enumerate(data["templates"]):
    if any(data["farM"][t["rangeIndex"]]):
        stage_mesh("SM_Insel_" + str(i), [silhouette(i, q) for q in (2, 1, 0)])

# Road sections use independent local pivots. Recompute heights on every run.
images.update({im.name: im for im in bpy.data.images})
exec((src / "hain/trails.py").read_text(encoding="utf-8"))
exec((src / "hain/verge.py").read_text())
for seed in range(4):
    stage_mesh("SM_Saum_" + str(seed), [tuft(seed, lod) for lod in range(3)])
roads = {}
for key, center, road_mesh in track_sections():
    assert road_mesh.color_attributes.get("Earth") and road_mesh.uv_layers
    roads[key] = [center.x * 100, -center.y * 100, center.z * 100]
    stage_mesh(key, [road_mesh])
    exported = models_from(folder(key) / (key + ".fbx"))[key + "_LOD0"]
    assert {b"LayerElementUV", b"LayerElementColor"} <= {e.id for e in exported.elems}
    xyz = coords(exported) / 100 + np.array(center)
    assert np.isfinite(xyz).all()
    for west, east, south, north in terrain.PADS:
        inside = (
            (xyz[:, 0] > west)
            & (xyz[:, 0] < east)
            & (xyz[:, 1] > south)
            & (xyz[:, 1] < north)
        )
        assert not inside.any(), (key, int(inside.sum()))
    assert not checks[key]["collision"]
assert {key.split("_")[2] for key in roads} == {
    "Platten",
    "Bohlen",
    "Wurzeln",
    "Lehm",
    "Wild",
}
print(
    "Roads",
    len(roads),
    sum(checks[k]["bytes"] for k in roads),
    sum(checks[k]["triangles"][0] for k in roads),
    flush=True,
)
exec((src / "hain/convoy.py").read_text())
works, approach = military(args.world.parent / "export/world")
for key, model in works.items():
    stage_mesh(key, [model])
# Shared image files are staged once. Include the packed scan maps for the leaf cards.
owner = next(iter(assets))


def texture(path, role):
    assert path.read_bytes().startswith((b"\x89PNG", b"\xff\xd8")), path
    assets[owner]["textures"].append(
        dict(
            sourceFile=path.name,
            destContentPath="/Game/World/Plants/Shared",
            role=role,
            greenChannelAlreadyFlipped=role == "normal",
        )
    )


for rel in [
    "T_Wetland.png",
    "living/T_Aufsitzer.png",
    "living/T_Borke.png",
    "detail/T_Krone.png",
    "detail/T_Rinde_Farbe.png",
    "detail/T_Rinde_NormalDX.png",
    "detail/T_Rinde_Relief.png",
    "benchmark/T_Bueschel.png",
    "hain/T_Hain.png",
    "hain/T_Wegstein.png",
    "hain/T_Wildspur.png",
    "hain/T_Wildspur_NormalDX.png",
    "hain/T_Organe.png",
    "hain/T_Organe_NormalDX.png",
    "hain/T_Fahrbahn.png",
    "hain/T_Fahrbahn_NormalDX.png",
]:
    path = folder(owner) / Path(rel).name
    shutil.copyfile(base / rel, path)
    texture(
        path,
        "normal"
        if "NormalDX" in rel
        else "mask_linear"
        if "Relief" in rel or "Borke" in rel
        else "diffuse",
    )
for name in [
    "forest_floor_diff",
    "fern_02_diff",
    "fern_02_alpha",
    "moss_01_diff",
    "moss_01_alpha",
    "bark_debris_01_diff",
]:
    path = folder(owner) / (name + ".jpg")
    path.write_bytes(bpy.data.images[path.name].packed_file.data)
    texture(path, "mask_linear" if "alpha" in name else "diffuse")
for role in ("Moos", "Laub", "Feder"):
    palette[role] = [c * 0.59 for c in palette[role]]
shutil.copyfile(src / "plant_materials.py", out / "plant_materials.py")
write(out / "manifest.json", dict(schemaVersion=2, entries=list(assets.values())))
write(
    out / "materials.json",
    dict(slots=slots, linear=palette, bark=read(dest / "Rinde.json")),
)
