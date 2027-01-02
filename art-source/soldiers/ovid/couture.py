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
        relief = mix(0.24, micro, vor.outputs[0])
    if metal:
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
    mat("Gilt", (0.34, 0.138, 0.032), (0.786, 0.451, 0.122), 0.29, 0.92, 14, 0.009)
    mat("Couching", (0.31, 0.103, 0.015), (0.94, 0.58, 0.21), 0.34, 0.71, 22, 0.022)
    mat("Braid", (0.16, 0.047, 0.009), (0.78, 0.45, 0.127), 0.46, 0.65, 19, 0.028)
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
    mat("Nail", (0.186, 0.073, 0.042), (0.354, 0.197, 0.127), 0.41, 0, 24, 0.009)
    for k in ("Ovid_Sleeve_r", "Ovid_Sleeve_l"):
        o = objs[k]
        o.data.materials[o.data.materials.find(mats["Pearl"].name)] = mats["Linen"]
    high(objs["Ovid_Tools"], 2)
    objs["Ovid_Hand_r"].hide_render = True
    hand(transform, mats["Clay"], mats["Nail"])
    import stitch

    stitch.seams(objs, mats)
    for panel, p in layers:
        stitch.tapes(p, mats, panel.name == "Epaulette")
        panel.data.materials[1] = mats["Linen"]
        for q in panel.data.uv_layers.active.data:
            q.uv.x *= 13.7
            q.uv.y *= 3.4
