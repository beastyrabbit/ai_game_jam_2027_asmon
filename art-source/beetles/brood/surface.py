"""Tiled organic stocks. Linear C, tangent N and occlusion/roughness/emission."""

import bpy
import numpy as np
from coating import save

stocks = [
    ("Ivory", (0.664, 0.505, 0.391), 0.407, 43),
    ("Horn", (0.208, 0.113, 0.054), 0.267, 23),
    ("Membrane", (0.096, 0.057, 0.032), 0.343, 20),
    ("Amber", (0.94, 0.30, 0.007), 0.21, 17),
    ("Eye", (0.098, 0.047, 0.021), 0.104, 12),
    ("Pupil", (0.009, 0.005, 0.003), 0.13, 18),
    ("Resin", (0.88, 0.365, 0.035), 0.173, 22),
]


def sample(i):
    name, color, rough, _ = stocks[i]
    size = [512, 256, 256, 256, 128, 64, 256][i]
    rng = np.random.default_rng(5153 + i)
    v, u = np.indices((size, size)) / size

    def noise(h, w):
        a, b = v * h, u * w
        x, y = a.astype(int), b.astype(int)
        f, g = a - x, b - y
        f = f * f * (3 - 2 * f)
        g = g * g * (3 - 2 * g)
        q = rng.normal(size=(h, w))
        return (q[x, y] * (1 - g) + q[x, (y + 1) % w] * g) * (1 - f) + (
            q[(x + 1) % h, y] * (1 - g) + q[(x + 1) % h, (y + 1) % w] * g
        ) * f

    grain = noise(size, size)
    cloud = noise(6, 7)
    stripe = noise(5, size // 3)
    if i == 0:
        # Fracture lines end between growth bands, leaving most of each plate intact.
        hair = noise(7, 9) + 0.173 * noise(31, 35) + 0.097 * noise(75, 77)
        crack = np.exp(-((hair / 0.055) ** 2)) * np.clip(
            0.48 + 0.86 * noise(4, 5), 0, 1
        )
        pits = np.clip((-grain - 1.6) * 0.68, 0, 1)
        split = abs(hair)
        lip = np.exp(-(((split - 0.126) / 0.064) ** 2)) * np.clip(
            0.48 + 0.86 * cloud, 0, 1
        )
        h = 0.46 * lip - 1.42 * crack - 0.65 * pits + 0.046 * grain
        albedo = (
            1
            + 0.168 * cloud
            + 0.023 * stripe
            - 0.33 * crack
            + 0.14 * lip
            - 0.5 * pits
            + 0.069 * grain
        )
    elif i == 1:
        rings = 2 * np.pi * (v * 17 + 0.20 * cloud + 0.038 * noise(17, 21))
        lines = np.exp(-((np.sin(rings * 0.5) / 0.26) ** 2))
        pits = np.clip((-grain - 1.27) * 0.62, 0, 1)
        h = 0.18 * lines + 0.04 * grain - 0.37 * pits
        albedo = 1 + 0.14 * cloud - 0.13 * lines - 0.36 * pits + 0.056 * grain
    elif i == 2:
        pleat = np.sin(2 * np.pi * (v * 13 + 0.36 * noise(4, 6)))
        h = 0.31 * pleat + 0.115 * grain + 0.08 * cloud
        albedo = 1 + 0.21 * pleat + 0.13 * grain + 0.11 * cloud
    elif i in (3, 6):
        veins = np.exp(-np.square((cloud + 0.28 * noise(19, 23)) / 0.17))
        h = 0.032 * veins + 0.006 * grain
        albedo = 0.71 + 0.27 * veins + 0.19 * cloud + 0.058 * grain
    else:
        h = 0.003 * grain + 0.013 * cloud
        albedo = 1 + 0.16 * noise(13, 9) + 0.12 * cloud
    col = np.clip(albedo[..., None] * color, 0, 1)
    dx, dy = [(np.roll(h, -1, a) - np.roll(h, 1, a)) * 0.5 for a in (1, 0)]
    n = np.stack((-dx, dy, np.ones_like(h)), -1)
    n = n / np.linalg.norm(n, axis=-1, keepdims=True) * 0.5 + 0.5
    orm = np.stack(
        (
            np.clip(1 + h * 0.29, 0.38, 1),
            np.clip(rough + 0.19 * h + 0.021 * cloud, 0.075, 0.92),
            np.clip(albedo if i in (3, 6) else h * 0, 0, 1),
        ),
        -1,
    )
    return col, n, orm


def build(out, i):
    name, _, _, _ = stocks[i]
    mat = bpy.data.materials.new("M_Silk_" + name)
    mat.use_nodes = True
    nd = mat.node_tree
    bs = nd.nodes["Principled BSDF"]
    bs.location = (860, 100)
    nd.nodes["Material Output"].location = (1180, 100)
    link = nd.links.new

    def node(typ, x, y):
        a = nd.nodes.new("ShaderNode" + typ)
        a.location = (x, y)
        return a

    def mix(kind, f, a, b, x, y):
        m = node("MixRGB", x, y)
        m.blend_type = kind
        for sock, val in zip(m.inputs, (f, a, b)):
            if isinstance(val, bpy.types.NodeSocket):
                link(val, sock)
            else:
                sock.default_value = val
        return m.outputs[0]

    maps = []
    for j, (k, rgb) in enumerate(zip(("C", "N", "ORE"), sample(i))):
        tex = node("TexImage", -1250, 520 - j * 360)
        tex.image = save(out, "T_Silk_" + name + "_" + k, rgb)
        maps.append(tex.outputs[0])
    channels = node("SeparateColor", -953, -284)
    link(maps[2], channels.inputs[0])
    ao, rough, glow = channels.outputs[:3]
    attr = node("VertexColor", -1170, 730)
    attr.layer_name = "Wear"
    split = node("SeparateColor", -913, 791)
    link(attr.outputs[0], split.inputs[0])
    shade, thin, ridge = split.outputs[:3]
    base = mix("MULTIPLY", 1.0, maps[0], shade, -590, 631)
    base = mix("MULTIPLY", 1.0, base, ao, -333, 545)
    if i < 2:
        base = mix("MULTIPLY", ridge, base, (1.33, 1.4, 1.58, 1), -70, 518)
        base = mix("MULTIPLY", thin, base, (1.38, 1.21, 0.94, 1), 166, 503)
        # Fine warm shift at the transparent plate edge.
        base = mix("MULTIPLY", thin, base, (1.04, 0.79, 0.53, 1), 465, 636)
        # Diffuse transmission on the feathered edges, independent of metal.
        tx = node("Math", 430, -196)
        tx.operation = "MULTIPLY"
        tx.inputs[1].default_value = 0.31
        link(thin, tx.inputs[0])
        link(tx.outputs[0], bs.inputs["Transmission Weight"])
    if i == 6:
        tip = attr.outputs["Alpha"]
        base = mix("MIX", tip, base, (1, 0.68, 0.18, 1), 320, 610)
        bs.inputs["Transmission Weight"].default_value = 0.55
        bs.inputs["IOR"].default_value = 1.54
        link(base, bs.inputs["Emission Color"])
        mult = node("Math", 430, -440)
        mult.operation = "MULTIPLY_ADD"
        mult.inputs[1].default_value = 0.83
        mult.inputs[2].default_value = 0.034
        link(tip, mult.inputs[0])
        link(mult.outputs[0], bs.inputs["Emission Strength"])
    if i in (1, 2):
        bs.inputs["Coat Weight"].default_value = 0.37
        bs.inputs["Coat Roughness"].default_value = 0.175
    if i == 3:
        link(base, bs.inputs["Emission Color"])
        mult = node("Math", 457, -580)
        mult.operation = "MULTIPLY"
        import sculpt

        mult.inputs[1].default_value = 3.8 if sculpt.study else 0.84
        link(glow, mult.inputs[0])
        link(mult.outputs[0], bs.inputs["Emission Strength"])
    if i >= 3:
        bs.inputs["Coat Weight"].default_value = 0.83
        bs.inputs["Coat Roughness"].default_value = 0.083
    link(base, bs.inputs["Base Color"])
    link(rough, bs.inputs["Roughness"])
    flip = node("VectorMath", -577, 70)
    flip.operation = "MULTIPLY_ADD"
    flip.inputs[1].default_value = (1, -1, 1)
    flip.inputs[2].default_value = (0, 1, 0)
    link(maps[1], flip.inputs[0])
    nm = node("NormalMap", 141, 30)
    link(flip.outputs[0], nm.inputs["Color"])
    link(nm.outputs[0], bs.inputs["Normal"])
    return mat
