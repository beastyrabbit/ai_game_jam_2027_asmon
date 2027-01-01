"""One shared material graph, with stock selected by surface and use."""

import bpy
import common

# Map set, linear tint, metallic factor and roughness offset.
white = (1, 1, 1)
recipes = {
    "Rail": ("Rail", (0.92, 0.94, 0.98), 0, 0),
    "RailRed": ("Rail", (0.84, 0.163, 0.068), 0, 0),
    "Iron": ("Steel", (0.32, 0.40, 0.48), 0.72, 0.06),
    "Plate": ("Steel", (0.25, 0.33, 0.40), 0.65, 0.105),
    "Primer": ("Paint", (1.42, 0.126, 0.041), 0, 0.025),
    "Ochre": ("Paint", (2.34, 0.83, 0.095), 0, 0.01),
    "Enamel": ("Paint", (2.27, 2.1, 1.88), 0, 0),
    "Scar": ("Panel", (0.85, 0.88, 0.85), 1, 0),
    **{k: (k, white, 0, 0) for k in ("Rubber", "Oxide", "Stone")},
    **{k: (k, white, 1, 0) for k in ("Panel", "Zinc", "Cage", "Collar", "Tread", "Flat", "Hatch", "Lever")},
}


def recipe(k):
    key, tint, metal, offset = recipes[k]
    profile = "Cage" if key == "Collar" else key
    return {
        "base": key + "_C.png",
        "normal": profile + "_N.png",
        "orm": profile + "_ORM.png",
        "colorLinear": tint,
        "metalFactor": metal,
        "roughnessOffset": offset,
    }


def materials(root):
    mats = {"Sodium": common.material("Ref_Sodium", (1, 0.40, 0.072), 0.2, 0, 20)}
    for k in recipes:
        spec = recipe(k)
        m = mats[k] = common.material("Ref_" + k, (0.4, 0.4, 0.4))
        tree = m.node_tree
        add = tree.nodes.new
        link = tree.links.new
        bs = next(q for q in tree.nodes if q.type == "BSDF_PRINCIPLED")

        def texture(file, data=True, add=add):
            tex = add("ShaderNodeTexImage")
            tex.image = bpy.data.images.load(str(root / file), check_existing=True)
            if data:
                tex.image.colorspace_settings.name = "Non-Color"
            return tex.outputs[0]

        def product(a, b, op="MULTIPLY", add=add, link=link):
            node = add("ShaderNodeMath")
            node.operation = op
            link(a, node.inputs[0])
            if isinstance(b, (float, int)):
                node.inputs[1].default_value = b
            else:
                link(b, node.inputs[1])
            return node.outputs[0]

        def colour(a, b, add=add, link=link):
            node = add("ShaderNodeMixRGB")
            node.blend_type = "MULTIPLY"
            node.inputs[0].default_value = 1
            link(a, node.inputs[1])
            if isinstance(b, tuple):
                node.inputs[2].default_value = (*b, 1)
            else:
                link(b, node.inputs[2])
            return node.outputs[0]

        orm = add("ShaderNodeSeparateColor")
        link(texture(spec["orm"]), orm.inputs[0])
        base = colour(texture(spec["base"], False), spec["colorLinear"])
        link(colour(base, orm.outputs[0]), bs.inputs["Base Color"])
        link(product(orm.outputs[1], spec["roughnessOffset"], "ADD"), bs.inputs["Roughness"])
        link(product(orm.outputs[2], spec["metalFactor"]), bs.inputs["Metallic"])
        norm = add("ShaderNodeNormalMap")
        link(texture(spec["normal"]), norm.inputs[1])
        link(norm.outputs[0], bs.inputs["Normal"])
    for num in (7, 8, 9):
        key = "Mark" + str(num)
        m = mats[key] = common.material("Ref_" + key, (0.84, 0.74, 0.50), 0.56)
        tex = m.node_tree.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(str(root / (key + ".png")))
        tex.image.colorspace_settings.name = "Non-Color"
        bs = next(q for q in m.node_tree.nodes if q.type == "BSDF_PRINCIPLED")
        m.node_tree.links.new(tex.outputs[0], bs.inputs["Alpha"])
    return mats
