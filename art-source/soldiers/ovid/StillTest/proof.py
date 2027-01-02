import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import bpy, source, package, root, json, dump
from maps import spec
from lights import views

keys = {
    "Base": {"space": "sRGB", "rgb": "base_color"},
    "Normal": {
        "space": "linear",
        "rgb": "tangent XYZ, +Y",
        "invert_green_in_Unreal": True,
    },
    "ORM": {
        "space": "linear",
        "r": "ambient_occlusion",
        "g": "roughness",
        "b": "metallic",
    },
    "CT": {
        "space": "linear",
        "r": "curvature, neutral 0.5",
        "g": "thickness_cm / 4",
        "b": "unused",
    },
}


def manifest(size):
    read = json.loads((root / "read.json").read_text())
    tex = json.loads((root / "texels.json").read_text())
    contents = {}
    folder = package / str(size)
    for i, name in enumerate(read["slots"]):
        k = name.split("_")[-1]
        gauge, sheen, skin, metal, rough = spec[k]
        contents[name] = dict(
            index=i,
            texels_at_4096=tex["coverage"][k],
            maps={a: "Ovid_" + a + ".png" for a in keys},
            sheen_weight=sheen,
            sheen_roughness=0.46,
            subsurface_weight=skin,
            subsurface_scale_cm=0.19 if skin else 0,
            metallic_default=metal,
            roughness_default=rough,
            thickness_cm=gauge,
            thickness_method="inward ray, capped at 4 cm"
            if skin
            else "cut or nominal gauge",
            anisotropy={"Pearl": 0.31, "Ink": 0.31, "Couching": 0.64}.get(
                k, 0.38 if metal > 0.75 else 0
            ),
        )
    doc = dict(
        static_study_only=True,
        mesh="../SM_Ovid_Study.fbx",
        size=size,
        axes="cm, +X forward, +Z up",
        uv_channel=0,
        textures=keys,
        slots=contents,
        material_usage="Opaque, two-sided. Use mapped roughness and metallic, constants only as fallback. AO unlit by default in proof, supplied to game material. Skin uses a subsurface profile. Sheen is a cloth lobe weight.",
    )
    p = folder / "Materials.json"
    dump(p, doc)
    return json.loads(p.read_text())


def show(size):
    doc = manifest(size)
    folder = package / str(size)
    source()
    sc = bpy.context.scene
    for o in list(sc.objects):
        if o.type == "MESH":
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.orphans_purge(do_recursive=True)
    assert not any(o.type == "MESH" for o in sc.objects)
    bpy.ops.import_scene.fbx(filepath=str((folder / doc["mesh"]).resolve()))
    (ob,) = bpy.context.selected_objects
    assert list(doc["slots"]) == [m.name for m in ob.data.materials]
    for i, mat in enumerate(ob.data.materials):
        v = doc["slots"][mat.name]
        assert v["index"] == i and v["texels_at_4096"] > 0
        mat.use_nodes = True
        t = mat.node_tree
        t.nodes.clear()
        add = t.nodes.new
        link = t.links.new
        bs = add("ShaderNodeBsdfPrincipled")
        bs.inputs["Sheen Weight"].default_value = v["sheen_weight"]
        bs.inputs["Sheen Roughness"].default_value = v["sheen_roughness"]
        bs.inputs["Anisotropic"].default_value = v["anisotropy"]
        bs.inputs["Subsurface Weight"].default_value = v["subsurface_weight"]
        bs.inputs["Subsurface Scale"].default_value = v["subsurface_scale_cm"]
        link(bs.outputs[0], add("ShaderNodeOutputMaterial").inputs[0])
        maps = {}
        for key, filename in v["maps"].items():
            node = add("ShaderNodeTexImage")
            img = node.image = bpy.data.images.load(
                str(folder / filename), check_existing=True
            )
            assert tuple(img.size) == (size, size)
            img.colorspace_settings.name = (
                "sRGB" if keys[key]["space"] == "sRGB" else "Non-Color"
            )
            maps[key] = node.outputs[0]
        link(maps["Base"], bs.inputs["Base Color"])
        normal = add("ShaderNodeNormalMap")
        link(maps["Normal"], normal.inputs["Color"])
        link(normal.outputs[0], bs.inputs["Normal"])
        orm = add("ShaderNodeSeparateColor")
        link(maps["ORM"], orm.inputs[0])
        link(orm.outputs[1], bs.inputs["Roughness"])
        link(orm.outputs[2], bs.inputs["Metallic"])
    print("FBX verified", size, len(ob.data.polygons), len(doc["slots"]), flush=True)
    views(str(size))


for size in [4096, 2048]:
    if (
        not any(k.isdigit() for k in sys.argv[sys.argv.index("--") + 2 :])
        or str(size) in sys.argv
    ):
        show(size)
