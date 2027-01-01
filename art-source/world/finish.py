"""CC0 surface sheets. Base colour in sRGB, relief/roughness/metallic in linear RGB."""

from pathlib import Path
import bpy
import common

# Four metres per UV unit. 'repeat' is the size of one photographic tile in metres.
RECIPES = {
    "Panzerstahl": ("Stahl", 1.35, (0.67, 0.73, 0.77)),
    "Rostblech": ("Lack", 1.2, (0.75, 0.65, 0.59)),
    "Segeltuch": ("Stoff", 1.25, (0.76, 0.78, 0.85)),
    "Papier": ("Email", 1.2, (1, 0.98, 0.92)),
    "Gummi": ("Stahl", 0.75, (0.19, 0.175, 0.157)),
    "Wachs": ("Email", 0.84, (0.6, 0.57, 0.45)),
    "Blank": ("Stahl", 0.84, (2.25, 2.14, 1.94)),
    "Oel": ("Stahl", 0.85, (0.19, 0.14, 0.12)),
    "Rotstoff": ("Stoff", 1.14, (0.46, 0.185, 0.24)),
    "Flicken": ("Stoff", 0.72, (0.52, 0.62, 0.59)),
    "Keramik": ("Beton", 2.5, (3.48, 3.37, 3.04)),
    "Stein": ("Beton", 2.4, (0.64, 0.72, 0.81)),
    "Erde": ("Erde", 2.22, (0.62, 0.55, 0.49)),
}


def apply(mats):
    for key, m in mats.items():
        if key not in RECIPES:
            continue
        file, repeat, tint = RECIPES[key]
        tree = m.node_tree
        bs = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
        for node in list(tree.nodes):
            if node.type not in ("BSDF_PRINCIPLED", "OUTPUT_MATERIAL"):
                tree.nodes.remove(node)
        add = tree.nodes.new
        link = tree.links.new
        uv = add("ShaderNodeTexCoord")
        scale = add("ShaderNodeVectorMath")
        scale.operation = "SCALE"
        scale.inputs["Scale"].default_value = 4 / repeat
        link(uv.outputs["UV"], scale.inputs[0])
        textures = []
        for prefix in ("C", "H"):
            img = add("ShaderNodeTexImage")
            path = Path(common.EXPORT) / "fotos" / (prefix + "_" + file + ".png")
            img.image = bpy.data.images.load(str(path), check_existing=True)
            if prefix == "H":
                img.image.colorspace_settings.name = "Non-Color"
            link(scale.outputs[0], img.inputs[0])
            textures.append(img)
        mul = add("ShaderNodeMixRGB")
        mul.blend_type = "MULTIPLY"
        mul.inputs[0].default_value = 1
        mul.inputs[2].default_value = (*tint, 1)
        link(textures[0].outputs[0], mul.inputs[1])
        link(mul.outputs[0], bs.inputs["Base Color"])
        split = add("ShaderNodeSeparateColor")
        link(textures[1].outputs[0], split.inputs[0])
        bump = add("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.54
        bump.inputs["Distance"].default_value = 0.012 if file == "Stoff" else 0.019
        link(split.outputs[0], bump.inputs["Height"])
        link(bump.outputs[0], bs.inputs["Normal"])
        if key not in ("Gummi", "Blank", "Wachs", "Oel", "Keramik", "Stein"):
            link(split.outputs[1], bs.inputs["Roughness"])
            link(split.outputs[2], bs.inputs["Metallic"])
        for i, node in enumerate((uv, scale, *textures, mul, split, bump, bs)):
            node.location = ((-1200, -1000, -790, -790, -460, -470, -250, 0)[i], -350 if i in (3, 5, 6) else 120)


def write_recipes(folder, mats, data=None):
    data = {} if data is None else data
    for key in mats:
        if key not in RECIPES:
            continue
        file, repeat, tint = RECIPES[key]
        data["M_" + key] = {
            "base": "../fotos/C_" + file + ".png",
            "control": "../fotos/H_" + file + ".png",
            "repeatM": repeat,
            "tintLinear": tint,
            "bumpM": 0.012 if file == "Stoff" else 0.019,
            "bumpStrength": 0.54,
        }
        bs = next(n for n in mats[key].node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        for channel in ("Roughness", "Metallic"):
            if not bs.inputs[channel].is_linked:
                data["M_" + key][channel.lower()] = round(bs.inputs[channel].default_value, 4)
    common.write_json(folder / "material.json", data)


def prepare_save():
    for image in bpy.data.images:
        if image.source == "FILE" and image.filepath:
            filename = Path(image.filepath).name
            image.filepath = "/" * 512
            image.filepath = "//../export/world/fotos/" + filename
