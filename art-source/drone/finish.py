"""Use Spare's five linear stocks. R in Wear is the exposure of a panel edge."""

import bpy
import stock
from coating import packed
from forms_drone import C, S, B, P, G, A, L


def material(name, library):
    mat = bpy.data.materials.new("M_I6_" + name)
    mat.use_nodes = True
    nd = mat.node_tree
    link = nd.links.new
    bs = nd.nodes["Principled BSDF"]
    bs.location = (860, 280)
    nd.nodes["Material Output"].location = (1190, 280)

    def node(t, x, y):
        a = nd.nodes.new("ShaderNode" + t)
        a.location = (x, y)
        return a

    def put(s, v):
        if isinstance(v, bpy.types.NodeSocket):
            link(v, s)
        else:
            s.default_value = v

    def calc(op, x, y, a, b):
        q = node("Math", x, y)
        q.operation = op
        put(q.inputs[0], a)
        put(q.inputs[1], b)
        return q.outputs[0]

    def blend(op, x, y, f, a, b):
        q = node("MixRGB", x, y)
        q.blend_type = op
        for sock, val in zip(q.inputs, (f, a, b)):
            put(sock, val)
        return q.outputs[0]

    if name in stock.RECIPES:
        tex = []
        for i, k in enumerate(("C", "N", "ORM")):
            t = node("TexImage", -1540, 560 - i * 390)
            im = bpy.data.images.load(str(library / f"T_Stock_{name}_{k}.png"))
            im.name = f"T_Stock_{name}_{k}"
            im.colorspace_settings.name = "Non-Color"
            t.image = packed(im)
            tex.append(t.outputs[0])
        base, normal, orm = tex
        flip = node("VectorMath", -1180, -80)
        flip.operation = "MULTIPLY_ADD"
        link(normal, flip.inputs[0])
        flip.inputs[1].default_value = (1, -1, 1)
        flip.inputs[2].default_value = (0, 1, 0)
        nm = node("NormalMap", -881, -150)
        link(flip.outputs[0], nm.inputs["Color"])
        link(nm.outputs[0], bs.inputs["Normal"])
        split = node("SeparateColor", -1170, -363)
        link(orm, split.inputs[0])
        ao, rough, metal = split.outputs[:3]
        if name == P:
            base = blend("MULTIPLY", -1180, 560, 1, base, (0.63, 0.077, 0.031, 1))
        if name in (C, P, S, B):
            attr = node("VertexColor", -1540, 780)
            attr.layer_name = "Wear"
            exposure = node("SeparateColor", -1190, 836)
            link(attr.outputs[0], exposure.inputs[0])
            r = exposure.outputs[0]
            cut = calc("SUBTRACT", -910, 830, 1, ao)
            threshold = calc("MULTIPLY", -710, 830, cut, 18)
            stress = calc("ADD", -515, 830, threshold, r)
            chip = calc("SUBTRACT", -305, 830, stress, 1.01)
            wear = calc("MULTIPLY", -93, 830, chip, 5)
            wear.node.use_clamp = True
            if name == S:
                # The steel grain is independent of the wear mask. Only exposed
                # edges catch light. Grease and soot remain in the base stock.
                rim = calc("SUBTRACT", -515, 1030, r, 0.19)
                rim = calc("MULTIPLY", -305, 1030, rim, 0.74)
                rim.node.use_clamp = True
                wear = rim
            edge = (0.17, 0.102, 0.056, 1) if name in (P, C) else (0.42, 0.36, 0.25, 1)
            if name == S:
                edge = (0.26, 0.25, 0.22, 1)
            base = blend("MIX", 155, 620, wear, base, edge)
        link(base, bs.inputs["Base Color"])
        link(metal, bs.inputs["Metallic"])
        link(
            calc("MULTIPLY", 50, -230, rough, 0.67 if name in (B, S) else 0.91),
            bs.inputs["Roughness"],
        )
    else:
        color, light, alpha = {
            G: ((1, 0.954, 0.72), 0, 0.975),
            A: ((0.65, 0.231, 0.002), 0.25, 0.84),
            L: ((1, 0.54, 0.008), 1.43, 0),
            "Bubble": ((1, 0.83, 0.21), 2.4, 0.22),
        }[name]
        for k, v in [
            ("Base Color", (*color, 1)),
            ("Roughness", 0.115),
            ("IOR", 1.23 if name == G else 1.44),
            ("Transmission Weight", alpha),
            ("Emission Color", (*color, 1)),
            ("Emission Strength", light),
            ("Coat Weight", 0.4),
        ]:
            put(bs.inputs[k], v)
        if name == A:
            # Amber is darker at grazing angles. The bright centre stays visible through the window.
            fresnel = node("LayerWeight", 100, 170)
            amber = blend(
                "MIX",
                430,
                265,
                fresnel.outputs["Facing"],
                (0.98, 0.56, 0.003, 1),
                (0.41, 0.121, 0.001, 1),
            )
            link(amber, bs.inputs["Base Color"])
            link(amber, bs.inputs["Emission Color"])
    return mat
