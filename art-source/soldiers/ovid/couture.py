"""Silk twill, linen, aged hardware and hand finishes for the static study."""

import bpy
from pathlib import Path
from study import high
from sculpt import hand


def surface(m, lo, hi, rough, metal, grain, depth, kind=""):
    t = m.node_tree
    t.nodes.clear()

    def node(k):
        return t.nodes.new("ShaderNode" + k)

    def feed(n, key, a):
        if isinstance(a, bpy.types.NodeSocket):
            t.links.new(a, n.inputs[key])
        else:
            n.inputs[key].default_value = a

    def mix(f, a, b, mode="MIX"):
        n = node("MixRGB")
        n.blend_type = mode
        for i, k in enumerate((f, a, b)):
            feed(n, i, k)
        return n.outputs[0]

    def noise(scale, detail=3):
        n = node("TexNoise")
        feed(n, 0, tc.outputs["Object"])
        feed(n, "Scale", scale)
        feed(n, "Detail", detail)
        return n.outputs[0]

    def math(mode, x, y):
        n = node("Math")
        n.operation = mode
        feed(n, 0, x)
        feed(n, 1, y)
        return n.outputs[0]

    bs = node("BsdfPrincipled")
    feed(node("OutputMaterial"), 0, bs.outputs[0])
    tc = node("TexCoord")
    low = noise(0.54, 5)
    micro = noise(grain, 3)
    mid = noise(3.2, 5)
    relief = micro
    v = math("ADD", math("MULTIPLY", low, 0.53), math("MULTIPLY", mid, 0.47))
    v = math("MULTIPLY", math("SUBTRACT", v, 0.26), 2.02)
    tint = mix(v, (*lo, 1), (*hi, 1))
    if kind in ("silk", "linen", "velvet"):
        feed(bs, "Sheen Weight", 0.28 if kind != "linen" else 0.13)
        feed(bs, "Sheen Roughness", 0.46)
        # Fine woven leaf, with locally varied warp, gloss and thread density.
        tex = node("TexImage")
        tex.image = bpy.data.images["Jacquard.png"]
        scale = node("VectorMath")
        scale.operation = "SCALE"
        feed(scale, 0, tc.outputs["UV"])
        feed(scale, "Scale", 1.52)
        warp = node("VectorMath")
        warp.operation = "SCALE"
        feed(warp, 0, noise(0.147))
        feed(warp, "Scale", 0.29)
        add = node("VectorMath")
        add.operation = "ADD"
        feed(add, 0, scale.outputs[0])
        feed(add, 1, warp.outputs[0])
        feed(tex, 0, add.outputs[0])
        sep = node("SeparateColor")
        feed(sep, 0, tex.outputs[0])
        motif = sep.outputs[0]
        if kind != "linen":
            tint = mix(0.17 if kind == "silk" else 0.115, tint, motif, "MULTIPLY")
            rough = math("SUBTRACT", rough, math("MULTIPLY", motif, 0.22))
            feed(bs, "Anisotropic", 0.31)
        warp = []
        for axis in "XY":
            n = node("TexWave")
            n.bands_direction = axis
            feed(n, 0, tc.outputs["Object"])
            feed(n, "Scale", grain * (0.95 if axis == "X" else 1.23))
            feed(n, "Distortion", 1.28)
            feed(n, "Detail Scale", 0.32)
            warp.append(n.outputs[0])
        relief = mix(0.52, mix(0.54, warp[0], warp[1]), micro)
        if kind != "linen":
            relief = mix(0.21, relief, motif)
        tint = mix(0.23, tint, relief, "MULTIPLY")
        tint = mix(0.11, tint, low, "MULTIPLY")
    if kind == "leather":
        img = node("TexImage")
        img.image = bpy.data.images.load(
            str(Path(__file__).parents[1] / "surface/brown_leather.jpg"),
            check_existing=True,
        )
        img.projection = "BOX"
        img.projection_blend = 0.46
        scale = node("VectorMath")
        scale.operation = "SCALE"
        feed(scale, 0, tc.outputs["Object"])
        feed(scale, "Scale", 0.1)
        feed(img, 0, scale.outputs[0])
        relief = mix(0.25, img.outputs[0], micro)
        tint = mix(0.63, tint, img.outputs[0], "MULTIPLY")
    if kind in ("silk", "linen", "velvet", "leather", "trim", "thread"):
        # Local contact zones stamped in garment space before shading.
        attr = node("Attribute")
        attr.attribute_name = "Handling"
        split = node("SeparateColor")
        feed(split, 0, attr.outputs[0])

        def broken(slot, factor):
            field = math(
                "ADD", math("MULTIPLY", low, 0.61), math("MULTIPLY", mid, 0.39)
            )
            amount = math("MULTIPLY", split.outputs[slot], factor)
            return math("MULTIPLY", amount, math("POWER", field, 2.52))

        dust = broken(0, 4.7)
        oil = broken(1, 4.73)
        tint = mix(dust, tint, (0.128, 0.079, 0.04, 1))
        tint = mix(oil, tint, (0.026, 0.018, 0.012, 1))
        rough = math("SUBTRACT", rough, math("MULTIPLY", oil, 0.154))
        if kind == "thread":
            feed(bs, "Sheen Weight", 0.35)
            feed(bs, "Anisotropic", 0.64)
            relief = mix(0.41, relief, noise(29.4))
        elif kind == "trim":
            # Waxed russet binding on the cuff and belt, with rubbed grains.
            relief = mix(0.35, relief, noise(6.7))
            tint = mix(0.26, tint, mid, "MULTIPLY")
    if kind == "skin":
        attr = node("Attribute")
        attr.attribute_name = "Contact"
        split = node("SeparateColor")
        feed(split, 0, attr.outputs[0])
        oil = math("MULTIPLY", split.outputs[0], math("MULTIPLY", mid, 1.76))
        feed(bs, "Subsurface Weight", 0.26)
        feed(bs, "Subsurface Scale", 0.19)
        tint = mix(
            math("MULTIPLY", split.outputs[1], 0.2), tint, (0.047, 0.062, 0.047, 1)
        )
        tint = mix(
            math("MULTIPLY", split.outputs[2], 0.32), tint, (0.29, 0.063, 0.036, 1)
        )
        freckles = math("MULTIPLY", math("POWER", noise(2.84, 2), 9), 2.6)
        tint = mix(freckles, tint, (0.047, 0.018, 0.006, 1))
        tint = mix(oil, tint, (0.016, 0.009, 0.005, 1))
        rough = math("SUBTRACT", rough, math("MULTIPLY", oil, 0.29))
        vor = node("TexVoronoi")
        vor.feature = "DISTANCE_TO_EDGE"
        feed(vor, 0, tc.outputs["Object"])
        feed(vor, "Scale", 8.6)
        pore = node("TexVoronoi")
        feed(pore, 0, tc.outputs["Object"])
        feed(pore, "Scale", 12.1)
        pits = math("MAXIMUM", 0, math("SUBTRACT", 0.275, pore.outputs[0]))
        relief = math(
            "SUBTRACT", mix(0.23, micro, vor.outputs[0]), math("MULTIPLY", pits, 1.52)
        )
        nail = node("Attribute")
        nail.attribute_name = "NailBed"
        rgb = node("SeparateColor")
        feed(rgb, 0, nail.outputs[0])
        tint = mix(
            math("MULTIPLY", rgb.outputs[2], 0.54), tint, (0.48, 0.235, 0.133, 1)
        )
        plate = mix(mid, (0.176, 0.062, 0.032, 1), (0.41, 0.208, 0.143, 1))
        plate = mix(rgb.outputs[1], plate, (0.368, 0.232, 0.15, 1))
        tint = mix(rgb.outputs[0], tint, plate)
        rough = mix(rgb.outputs[0], rough, (0.336, 0.336, 0.336, 1))
        relief = mix(rgb.outputs[0], relief, mix(0.92, micro, (0.5, 0.5, 0.5, 1)))
    if metal > 0.75:
        edge = node("NewGeometry").outputs["Pointiness"]
        bright = math("MULTIPLY", math("SUBTRACT", edge, 0.511), 6.85)
        dark = math("MULTIPLY", math("SUBTRACT", 0.49, edge), 6.3)
        tint = mix(bright, tint, (*[min(1, x * 1.35 + 0.057) for x in hi], 1))
        tint = mix(dark, tint, (0.021, 0.013, 0.008, 1))
        rough = math(
            "MAXIMUM", 0.175, math("SUBTRACT", rough, math("MULTIPLY", bright, 0.126))
        )
        scratches = []
        for scale in ((1.2, 12.4, 0.51), (0.49, 1.61, 18.3)):
            uv = node("VectorMath")
            uv.operation = "MULTIPLY"
            feed(uv, 0, tc.outputs["Object"])
            feed(uv, 1, scale)
            tool = node("TexNoise")
            feed(tool, 0, uv.outputs[0])
            feed(tool, "Scale", 1.58)
            feed(tool, "Detail", 2.3)
            scratches.append(
                math("MAXIMUM", 0, math("SUBTRACT", tool.outputs[0], 0.695))
            )
        scratch = math("MULTIPLY", math("ADD", *scratches), 7.8)
        relief = math("SUBTRACT", relief, scratch)
        tint = mix(scratch, tint, (*hi, 1))
        feed(bs, "Anisotropic", 0.38)
        tint = mix(
            math("MULTIPLY", math("POWER", mid, 4), 0.84),
            tint,
            (0.023, 0.013, 0.008, 1),
        )
    feed(bs, "Base Color", tint)
    feed(bs, "Metallic", metal)
    feed(
        bs,
        "Roughness",
        math("ADD", rough, math("MULTIPLY", math("SUBTRACT", mid, 0.5), 0.44)),
    )
    bump = node("Bump")
    feed(bump, "Height", relief)
    feed(bump, "Strength", 0.65)
    feed(bump, "Distance", depth)
    feed(bs, "Normal", bump.outputs[0])
    return m


def finish(objs, layers, mats, out, flags, transform):
    def mat(key, *args):
        if key not in mats:
            m = bpy.data.materials.new("M_Ovid_" + key)
            m.use_nodes = True
            mats[key] = m
        return surface(mats[key], *args)

    mat("Pearl", (0.51, 0.413, 0.303), (0.95, 0.83, 0.66), 0.66, 0, 7, 0.027, "silk")
    mat(
        "Ink",
        (0.003, 0.007, 0.008),
        (0.021, 0.036, 0.027),
        0.76,
        0,
        12,
        0.022,
        "velvet",
    )
    mat("Linen", (0.28, 0.164, 0.081), (0.76, 0.64, 0.48), 0.82, 0, 4, 0.056, "linen")
    mat("Gilt", (0.34, 0.138, 0.032), (0.786, 0.451, 0.122), 0.285, 0.95, 14, 0.021)
    mat(
        "Couching",
        (0.245, 0.122, 0.033),
        (0.95, 0.686, 0.291),
        0.465,
        0.485,
        22,
        0.031,
        "thread",
    )
    mat(
        "Braid",
        (0.063, 0.017, 0.007),
        (0.395, 0.181, 0.052),
        0.56,
        0.092,
        15,
        0.041,
        "trim",
    )
    mat(
        "Hide",
        (0.026, 0.01, 0.004),
        (0.225, 0.078, 0.027),
        0.51,
        0,
        12,
        0.074,
        "leather",
    )
    mat("Steel", (0.093, 0.083, 0.073), (0.46, 0.49, 0.48), 0.31, 0.91, 18, 0.013)
    mat("Brass", (0.075, 0.028, 0.004), (0.53, 0.257, 0.056), 0.345, 0.88, 7, 0.018)
    mat("Niello", (0.002, 0.003, 0.004), (0.029, 0.032, 0.029), 0.31, 0.51, 13, 0.007)
    mat("Clay", (0.093, 0.037, 0.021), (0.34, 0.155, 0.091), 0.48, 0, 14, 0.034, "skin")
    for k in ("Ovid_Sleeve_r", "Ovid_Sleeve_l"):
        o = objs[k]
        o.data.materials[o.data.materials.find(mats["Pearl"].name)] = mats["Linen"]
    high(objs["Ovid_Tools"], 2)
    objs["Ovid_Hand_r"].hide_render = True
    hand(transform, mats["Clay"])
    import stitch

    stitch.seams(objs, mats)
    for panel, p in layers:
        stitch.tapes(p, mats, panel.name == "Epaulette")
        panel.data.materials[1] = mats["Linen"]
        for q in panel.data.uv_layers.active.data:
            q.uv.x *= 13.7
            q.uv.y *= 3.4
