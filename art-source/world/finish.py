"""CC0 surface sheets. Base colour in sRGB, relief/roughness/metallic in linear RGB."""

from pathlib import Path

import bpy
import common

# Four metres per UV unit. 'repeat' is the size of one photographic tile in metres.
RECIPES = {
    "Borke": ("Borke", 4, (0.53, 0.63, 0.71)),
    "Bast": ("Borke", 4, (0.79, 0.64, 0.55)),
    "Einschnitt": ("Borke", 1, (0.12, 0.074, 0.049)),
    "Altbein": ("Beton", 1.66, (0.33, 0.44, 0.48)),
    "Schreinblech": ("Email", 3.32, (1.01, 0.98, 0.87)),
    "Hubwerk": ("Email", 1.94, (1.51, 0.84, 0.142)),
    "Altweiss": ("Email", 1.2, (1, 0.98, 0.92)),
    "Bohle": ("Bohle", 2.32, (1, 1, 1)),
    "Emaille": ("Emaille", 0.48, (1, 1, 1)),
    "Blauemaille": ("Emaille", 0.48, (0.039, 0.176, 0.236)),
    "Leinen": ("Stoff", 0.57, (1.64, 1.57, 1.27)),
    "Leder": ("Leder", 0.37, (1, 1, 1)),
    "Wurzelholz": ("Bohle", 1.14, (0.436, 0.536, 0.644)),
    "Elfenbein": ("Beton", 1.32, (1.59, 1.34, 1.07)),
    "Nassstein": ("Beton", 1.17, (0.48, 0.387, 0.316)),
    "Schiefer": ("Beton", 1.29, (0.34, 0.274, 0.23)),
    "Panzerstahl": ("Stahl", 1.35, (0.67, 0.73, 0.77)),
    "Rostblech": ("Lack", 1.2, (0.75, 0.65, 0.59)),
    "Segeltuch": ("Stoff", 1.25, (0.76, 0.78, 0.85)),
    "Papier": ("Faserpapier", 0.46, (1, 1, 1)),
    "Gummi": ("Dichtung", 0.41, (1, 1, 1)),
    "Wachs": ("Talg", 0.47, (1, 1, 1)),
    "Blank": ("Stahl", 0.42, (1.31, 1.28, 1.19)),
    "Oel": ("Stahl", 0.85, (0.19, 0.14, 0.12)),
    "Rotstoff": ("Stoff", 1.14, (0.46, 0.185, 0.24)),
    "Flicken": ("Stoff", 0.72, (0.52, 0.62, 0.59)),
    "Keramik": ("Beton", 0.94, (2.31, 2.17, 1.95)),
    "Stein": ("Beton", 2.9, (0.38, 0.39, 0.44)),
    "Altmetall": ("Bronze", 0.72, (1, 1, 1)),
    "Splitterglas": ("Stahl", 1.7, (0.78, 1.13, 1.66)),
    "Bruchkern": ("Beton", 0.56, (1.22, 1.04, 0.83)),
    "Eihaut": ("Talg", 0.41, (1.45, 0.694, 0.102)),
    "Nesthaut": ("Talg", 0.57, (1.24, 0.659, 0.086)),
    "Rinde": ("Chitin", 0.68, (0.324, 0.31, 0.272)),
    "Blase": ("Talg", 0.26, (1.33, 0.646, 0.097)),
    "Faser": ("Gewebe", 0.67, (0.29, 0.17, 0.723)),
    "Polster": ("Gewebe", 0.57, (0.061, 0.446, 0.519)),
    "Kiemen": ("Gewebe", 0.67, (0.13, 0.731, 0.76)),
    "Harzfaden": ("Talg", 0.28, (1.34, 0.729, 0.133)),
    "Erde": ("Erde", 2.22, (0.62, 0.55, 0.49)),
}


WET = {
    "Nassstein": 0,
    "Schiefer": 0,
    "Wurzelholz": 0,
    "Blase": 0.27,
    "Eihaut": 0.29,
    "Nesthaut": 0.31,
    "Harzfaden": 0.34,
    "Polster": 0,
    "Kiemen": 0,
    "Faser": 0,
    "Rinde": 0,
}


RESIN = {"Eihaut": 0.37, "Nesthaut": 0.21, "Harzfaden": 0.063, "Blase": 0.18}
CORE = (0.47, 0.33, 0.16)
EDGE = (2.19, 2.38, 1.84)


def amber(tree, bs, color, key):
    # Approximate the shorter optical path through a convex shell at grazing incidence.
    add, link = tree.nodes.new, tree.links.new
    facing = add("ShaderNodeLayerWeight")
    facing.inputs["Blend"].default_value = 0.5
    rim = add("ShaderNodeMixRGB")
    link(facing.outputs["Facing"], rim.inputs[0])
    rim.inputs[1].default_value = (*CORE, 1)
    rim.inputs[2].default_value = (*EDGE, 1)
    mix = add("ShaderNodeMixRGB")
    mix.blend_type = "MULTIPLY"
    mix.inputs[0].default_value = 1
    link(color, mix.inputs[1])
    link(rim.outputs[0], mix.inputs[2])
    for name in ("Base Color", "Emission Color"):
        link(mix.outputs[0], bs.inputs[name])
    bs.inputs["Emission Strength"].default_value = RESIN[key]
    bs.inputs["Roughness"].default_value = 0.283
    bs.inputs["Metallic"].default_value = 0


# Fine mineral inclusions in the resin and lichen in the long furrows of the bark.
DETAIL = {
    "Wurzelholz": (0.436, 7.4),
    "Rinde": (0.314, 6.7),
    "Eihaut": (0.186, 3.8),
    "Nesthaut": (0.226, 4.4),
    "Harzfaden": (0.145, 2.8),
    "Blase": (0.167, 3.8),
}


def flecks(tree, uv, color, key):
    repeat, gain = DETAIL[key]
    add, link = tree.nodes.new, tree.links.new
    sample = add("ShaderNodeTexImage")
    sample.image = bpy.data.images.load(str(Path(common.EXPORT) / "fotos/C_Beton.png"), check_existing=True)
    freq = add("ShaderNodeVectorMath")
    freq.operation = "SCALE"
    freq.inputs["Scale"].default_value = 4 / repeat
    link(uv, freq.inputs[0])
    link(freq.outputs[0], sample.inputs[0])
    spread = add("ShaderNodeMapRange")
    spread.clamp = True
    for i, x in enumerate((0.08, 0.24, 1 - 0.08 * gain, 1 + 0.08 * gain)):
        spread.inputs[i + 1].default_value = x
    link(sample.outputs[0], spread.inputs[0])
    tint = add("ShaderNodeVectorMath")
    tint.operation = "SCALE"
    link(color, tint.inputs[0])
    link(spread.outputs[0], tint.inputs["Scale"])
    return tint


def bump_distance(key):
    if key in ("Schreinblech", "Hubwerk", "Emaille", "Blauemaille", "Papier", "Wachs"):
        return 0.0008
    if key in ("Gummi", "Leinen", "Bohle", "Leder", "Altmetall", "Blank"):
        return 0.003
    if key in ("Borke", "Bast", "Einschnitt"):
        return 0.023
    if key == "Elfenbein":
        return 0.004
    if key in ("Wurzelholz", "Nassstein", "Schiefer"):
        return 0.035
    if key in WET:
        return 0.002 if key in ("Eihaut", "Blase", "Harzfaden") else 0.007
    if key in ("Keramik", "Stein", "Splitterglas"):
        return 0.004
    return 0.012 if RECIPES[key][0] == "Stoff" else 0.019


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
        if key in DETAIL:
            mul = flecks(tree, uv.outputs["UV"], mul.outputs[0], key)
        color = mul
        if key == "Keramik":
            chalk = add("ShaderNodeMixRGB")
            chalk.blend_type = "ADD"
            chalk.inputs[0].default_value = 1
            chalk.inputs[2].default_value = (0.102, 0.088, 0.075, 1)
            chalk.location = (-242, 250)
            link(mul.outputs[0], chalk.inputs[1])
            color = chalk
        link(color.outputs[0], bs.inputs["Base Color"])
        split = add("ShaderNodeSeparateColor")
        link(textures[1].outputs[0], split.inputs[0])
        bump = add("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.54
        bump.inputs["Distance"].default_value = bump_distance(key)
        link(split.outputs[0], bump.inputs["Height"])
        link(bump.outputs[0], bs.inputs["Normal"])
        if key in WET:
            bs.inputs["Transmission Weight"].default_value = WET[key]
            bs.inputs["Coat Weight"].default_value = (
                0.06 if key in ("Wurzelholz", "Nassstein", "Schiefer", "Faser", "Polster", "Rinde") else 0.26
            )
            bs.inputs["Coat Roughness"].default_value = 0.38 if not WET[key] else 0.24
            if key in RESIN:
                amber(tree, bs, mul.outputs[0], key)
            if key in ("Wurzelholz", "Rinde"):
                bs.inputs["Roughness"].default_value = 0.697
        elif key not in ("Gummi", "Blank", "Wachs", "Oel", "Keramik", "Stein", "Splitterglas"):
            link(split.outputs[1], bs.inputs["Roughness"])
            link(split.outputs[2], bs.inputs["Metallic"])
        for i, node in enumerate((uv, scale, *textures, mul, split, bump, bs)):
            node.location = (
                (-1200, -1000, -790, -790, -460, -470, -250, 0)[i],
                -350 if i in (3, 5, 6) else 120,
            )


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
            "bumpM": bump_distance(key),
            "bumpStrength": 0.54,
        }
        if key == "Keramik":
            data["M_" + key]["addLinear"] = [0.102, 0.088, 0.075]
        if key in DETAIL:
            data["M_" + key].update(
                mask="../fotos/C_Beton.png",
                maskRepeatM=DETAIL[key][0],
                multiplyByLuminanceGain=DETAIL[key][1],
                luminancePivot=0.16,
            )
        bs = next(n for n in mats[key].node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        if key in WET:
            data["M_" + key].update(
                transmission=WET[key],
                coat=round(bs.inputs["Coat Weight"].default_value, 3),
                coatRoughness=round(bs.inputs["Coat Roughness"].default_value, 3),
                emission=round(bs.inputs["Emission Strength"].default_value, 4),
            )
        if key in RESIN:
            data["M_" + key].update(
                coreMultiply=CORE, edgeMultiply=EDGE, edgeWeight="1-abs(dot(normal,view))"
            )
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
