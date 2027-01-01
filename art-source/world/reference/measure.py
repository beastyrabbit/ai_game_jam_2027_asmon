"""Write only scratch FBXs. Read their geometry, UV, scale, LOD and collision groups back."""

import json
from collections import Counter
from math import isfinite
from pathlib import Path

import bpy
import coating
import common
from budget import mip_bytes
from build_kit import parse_fbx, verify_fbx
from mathutils import Matrix


def reduce(obj, ratio):
    mesh = obj.data.copy()
    duplicate = bpy.data.objects.new("Reduced", mesh)
    bpy.context.scene.collection.objects.link(duplicate)
    bpy.context.view_layer.objects.active = duplicate
    if mesh.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    m = duplicate.modifiers.new("Reduce", "DECIMATE")
    m.ratio = ratio
    bpy.ops.object.modifier_apply(modifier=m.name)
    m = duplicate.modifiers.new("Faces", "WEIGHTED_NORMAL")
    m.weight = 75
    bpy.ops.object.modifier_apply(modifier=m.name)
    duplicate.hide_render = True
    return duplicate


def check_size(obj, prototype):
    def bounds(mesh):
        return [(min(p[i] for p in mesh.bound_box), max(p[i] for p in mesh.bound_box)) for i in range(3)]

    before, after = bounds(prototype), bounds(obj)
    scale = [(b - a) / (d - c) for (a, b), (c, d) in zip(before, after, strict=True)]
    off = [a - c * s for (a, b), (c, d), s in zip(before, after, scale, strict=True)]
    obj.data.transform(Matrix.Translation(off) @ Matrix.Diagonal((*scale, 1)))
    bpy.context.view_layer.update()
    assert all(
        abs(a - c) < 0.0001 and abs(b - d) < 0.0001
        for (a, b), (c, d) in zip(before, bounds(obj), strict=True)
    )


def verify_layout(file, name, hulls):
    data, _ = parse_fbx.parse(str(file))
    sections = {s.id: s for s in data.elems}
    objects = sections[b"Objects"].elems
    models = {n.props[0]: n.props[1].split(b"\0")[0].decode() for n in objects if n.id == b"Model"}
    parents = {n.props[1]: n.props[2] for n in sections[b"Connections"].elems if n.props[0] == b"OO"}
    meshes = {models[parents[g.props[0]]]: {e.id: e for e in g.elems} for g in objects if g.id == b"Geometry"}
    for i, (points, _) in enumerate(hulls):
        coords = meshes[f"UCX_{name}_LOD0_{i:03d}"][b"Vertices"].props[0]
        expected = [c * 100 for v in points for c in v]
        assert (
            len(coords) == len(expected)
            and max(abs(x - y) for x, y in zip(coords, expected, strict=True)) < 0.001
        )
    for level in range(3):
        mesh = meshes[f"{name}_LOD{level}"]
        for layer, key in ((b"LayerElementUV", b"UV"), (b"LayerElementNormal", b"Normals")):
            values = next(e.props[0] for e in mesh[layer].elems if e.id == key)
            assert values and all(isfinite(x) for x in values)


def export(folder, site, models, bank, rocks, new):
    report = {}
    counts = Counter(o.data.name for o in new)
    for k, obj in {**models, **bank, "Rocks": rocks}.items():
        name = "SM_Landing_Schutzwand" if k.isdecimal() else k if k.startswith("SM_") else "SM_Ref_" + k
        hulls = site.parts[name][1] if name in site.parts else []
        file = folder / "fbx" / k / (name + ".fbx")
        lods = [obj, reduce(obj, 0.25), reduce(obj, 0.064)]
        tris = [common.triangles(o) for o in lods]
        assert tris[0] > tris[1] > tris[2] > 0
        size = common.export_fbx(str(file), name, lods, hulls)
        verify_fbx(file, name, lods, hulls)
        verify_layout(file, name, hulls)
        assert size < 50_000_000 and counts[obj.data.name]
        report[k] = {
            "name": name,
            "bytes": size,
            "triangles": tris,
            "hulls": len(hulls),
            "instances": counts[obj.data.name],
        }
    images = sorted((folder / "maps").glob("*.png"))
    texture = [
        sum(mip_bytes(p, 8 if "_C" in p.stem and not hi else 16) for p in images if p.stem != "Damage")
        for hi in (0, 1)
    ]
    tris = sum(sum(q["triangles"]) for q in report.values())
    instances = [sum(q["triangles"][i] * q["instances"] for q in report.values()) for i in range(3)]

    def cost(t):
        return [round((texture[0] + 16 * t) * 1.1 / 1e6, 2), round((texture[1] + 36 * t) * 1.2 / 1e6, 2)]

    results = {
        "models": report,
        "unique": tris,
        "scene": instances,
        "fbx": sum(x["bytes"] for x in report.values()),
        "png": sum(p.stat().st_size for p in images),
        "mask": (folder / "maps/Damage.png").stat().st_size,
        "textures": texture,
        "estimatedMB": cost(tris),
        "world160SharedMapsMB": cost(tris * 160 / len(report)),
        "worldWithCornerMB": [
            round((texture[0] + 13719256 + (1113808 - 34340 + tris) * 16) * 1.1 / 1e6, 2),
            round((texture[1] + 18612704 + (1113808 - 34340 + tris) * 36) * 1.2 / 1e6, 2),
        ],
    }
    stock = {}
    for k, (tint, metal, roughness) in coating.recipes.items():
        key = "Panel" if k in ("Panel", "Scar") else "Steel"
        stock["Ref_" + k] = {
            "base": ("Rail" if k.startswith("Rail") else key) + "_C.png",
            "normal": ("Tread" if k == "Tread" else key) + "_N.png",
            "orm": key + "_ORM.png",
            "colorLinear": tint,
            "metalFactor": metal,
            "roughnessOffset": roughness,
        }
    for i in range(7, 10):
        stock[f"Ref_Mark{i}"] = {"mask": f"Mark{i}.png", "colorLinear": [0.84, 0.74, 0.50], "roughness": 0.56}
    stock["Ref_Sodium"] = {"emission": 20, "colorLinear": [1, 0.4, 0.072], "roughness": 0.2}
    assert all(
        Path(folder, "maps", v).exists()
        for entry in stock.values()
        for v in entry.values()
        if isinstance(v, str)
    )
    common.write_json(str(folder / "material.json"), stock)
    common.write_json(str(folder / "measured.json"), results)
    print(json.dumps(results), flush=True)
