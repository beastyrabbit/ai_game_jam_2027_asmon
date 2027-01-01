"""One tiled steel stock. The door faces use the registered press and wear bake."""

import bpy
import common

# Linear tint, metallic factor and roughness offset.
recipes = {
    "Rail": ((0.92, 0.94, 0.98), 0.16, 0.045),
    "RailRed": ((0.84, 0.163, 0.068), 0.21, 0.04),
    "Iron": ((0.32, 0.40, 0.48), 0.82, 0.02),
    "Primer": ((1.68, 0.17, 0.048), 0.17, 0.025),
    "Zinc": ((2.3, 2.13, 1.87), 0.97, -0.11),
    "Oxide": ((0.66, 0.25, 0.085), 0.49, 0.14),
    "Rubber": ((0.068, 0.077, 0.081), 0.03, 0.095),
    "Ochre": ((3.13, 1.03, 0.115), 0.22, 0.04),
    "Enamel": ((2.76, 2.44, 1.97), 0.17, 0.08),
    "Plate": ((0.25, 0.33, 0.40), 0.74, -0.08),
    "Tread": ((0.42, 0.51, 0.58), 0.8, -0.028),
    "Stone": ((0.46, 0.35, 0.235), 0.0, 0.29),
    "Panel": ((1, 1, 1), 1, 0),
    "Scar": ((0.85, 0.88, 0.85), 1, 0),
}


def materials(root):
    mats = {"Sodium": common.material("Ref_Sodium", (1, 0.40, 0.072), 0.2, 0, 20)}
    for k, (tint, metal, offset) in recipes.items():
        m = mats[k] = common.material("Ref_" + k, (0.4, 0.4, 0.4))
        tree = m.node_tree
        add = tree.nodes.new
        link = tree.links.new
        bs = next(q for q in tree.nodes if q.type == "BSDF_PRINCIPLED")

        def texture(file, data=True, add=add):
            tex = add("ShaderNodeTexImage")
            tex.image = bpy.data.images.load(str(root / (file + ".png")), check_existing=True)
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

        key = "Panel" if k in ("Panel", "Scar") else "Steel"
        orm = add("ShaderNodeSeparateColor")
        link(texture(key + "_ORM"), orm.inputs[0])
        base = colour(texture(("Rail" if k.startswith("Rail") else key) + "_C", False), tint)
        link(colour(base, orm.outputs[0]), bs.inputs["Base Color"])
        link(product(orm.outputs[1], offset, "ADD"), bs.inputs["Roughness"])
        link(product(orm.outputs[2], metal), bs.inputs["Metallic"])
        norm = add("ShaderNodeNormalMap")
        link(texture(("Tread" if k == "Tread" else key) + "_N"), norm.inputs[1])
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
