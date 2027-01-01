"""Small, seamless tangent relief maps. XY normal, B linear modulation, A roughness."""

import bpy
import numpy as np
from math import pi
import workshop as w
from workshop import unit

# Tint, starting roughness, metallic, physical tile width and output resolution.
palette = {
    "Skin": ((0.296, 0.113, 0.055), 0.584, 0, 39, 448),
    "Brass": ((0.52, 0.282, 0.10), 0.38, 0.85, 16, 160),
    "Copper": ((0.387, 0.146, 0.069), 0.42, 0.79, 18, 192),
    "Plate": ((0.145, 0.195, 0.197), 0.46, 0.65, 21, 256),
    "Hide": ((0.108, 0.049, 0.027), 0.64, 0, 15, 192),
    "Fold": ((0.031, 0.016, 0.009), 0.66, 0, 11, 48),
    "Eye": ((0.011, 0.005, 0.002), 0.124, 0, 12, 48),
    "Amber": ((1, 0.387, 0.002), 0.19, 0, 36, 320),
    "Rubber": ((0.084, 0.062, 0.047), 0.57, 0, 8, 128),
    "Wood": ((0.24, 0.099, 0.039), 0.58, 0, 19, 192),
    "Bone": ((0.58, 0.433, 0.266), 0.51, 0, 22, 160),
    "Glass": ((0.84, 0.335, 0.035), 0.134, 0, 28, 64),
    "Cord": ((0.324, 0.194, 0.1), 0.73, 0, 9, 112),
}


def prepare():
    for k, data in palette.items():
        w.stocks[k] = data[:4]


def tile(name):
    _, rough, _, _, n = palette[name]
    r = np.random.default_rng(550 + list(palette).index(name))
    N = 2 * n
    v, u = np.indices((N, N)) / N

    def noise(h, b=None):
        b = b or h
        x, y = b * u, h * v
        i, j = x.astype(int), y.astype(int)
        a, c = x - i, y - j
        a, c = a * a * (3 - 2 * a), c * c * (3 - 2 * c)
        M = r.normal(size=(h, b))
        return (M[j, i] * (1 - a) + M[j, (i + 1) % b] * a) * (1 - c) + (
            M[(j + 1) % h, i] * (1 - a) + M[(j + 1) % h, (i + 1) % b] * a
        ) * c

    dust = noise(N)
    shift = noise(6, 5)
    patch = noise(10) + 0.47 * noise(26) + 0.24 * noise(65)
    fine = noise(n // 2)
    pits = np.clip(-1.16 - fine + 0.32 * dust, 0, 1)
    h = 0.09 * dust - 0.41 * pits
    val = 0.78 + 0.071 * patch + 0.033 * fine - 0.25 * pits
    rough = rough + 0.034 * patch + 0.04 * pits
    if name == "Skin":
        # Tiny cells cluster around warped folds. Dampness follows the valleys only.
        a = u * 38 + patch * 0.24 + 0.081 * noise(70)
        b = v * 42 + shift * 0.52 + 0.067 * noise(89)
        cells = r.uniform(0.09, 0.91, (42, 38, 2))
        d, e = u * 0 + 10, u * 0 + 10
        for x in (-1, 0, 1):
            for y in (-1, 0, 1):
                ix, iy = np.floor(a).astype(int) + x, np.floor(b).astype(int) + y
                off = cells[iy % 42, ix % 38]
                dist = (a - ix - off[..., 0]) ** 2 + (b - iy - off[..., 1]) ** 2
                e = np.minimum(e, np.maximum(d, dist))
                d = np.minimum(d, dist)
        dome = np.exp(-d * 6)
        boundary = np.exp(-(((e - d) / 0.046) ** 2)) * np.clip(
            0.67 + 0.34 * patch, 0, 1
        )
        wrinkle = np.exp(
            -(
                (
                    np.sin(
                        pi * (v * 6 + 0.51 * shift + 0.15 * patch + 0.025 * noise(97))
                    )
                    / 0.162
                )
                ** 2
            )
        ) * np.clip(0.29 + 0.29 * noise(6), 0, 1)
        crater = np.clip(noise(131) + 0.38 * fine - 1.11, 0, 1)
        h += (
            2.3 * dome
            - 1.08 * boundary
            - 1.02 * wrinkle
            - 0.79 * crater
            + 0.41 * noise(47)
            + 0.17 * noise(86)
        )
        val = (
            0.66
            + 0.134 * shift
            + 0.071 * patch
            + 0.158 * dome
            - 0.24 * boundary
            - 0.23 * wrinkle
            - 0.18 * crater
            + 0.052 * fine
        )
        rough -= 0.13 * boundary + 0.19 * wrinkle
    elif name in ("Plate", "Brass", "Copper"):
        peel = np.clip(0.86 * patch + 0.55 * fine + 0.36 * dust - 0.416, 0, 1)
        scoring = noise(6, n) * np.clip(noise(4) - 0.39, 0, 1)
        h += 0.23 * scoring + 0.59 * noise(25) - 0.5 * peel - 0.43 * pits
        val += 0.068 * scoring - 0.40 * peel + 0.085 * dust
        rough += 0.32 * peel
    elif name == "Hide":
        cut = np.exp(-(((noise(13) + 0.29 * noise(35) + 0.14 * fine) / 0.117) ** 2))
        h += 0.4 * noise(55) - 0.63 * cut
        val += 0.15 * shift - 0.22 * cut
    elif name == "Amber":
        line = noise(10, 6) + 0.43 * noise(19, 12) + 0.16 * noise(33, 22) + 0.04 * fine
        resin = np.exp(-((line / 0.095) ** 2))
        flow = 0.5 + 0.5 * np.cos(pi * (3 * u + 2 * v + 1.5 * shift + 0.36 * patch))
        val = (
            0.6
            + 0.135 * flow
            + 0.52 * resin
            + 0.108 * patch
            + 0.043 * shift
            + 0.069 * noise(52, 42)
        )
        h = 0.016 * resin + 0.009 * noise(39)
        rough = 0.2 + 0.026 * patch
    elif name in ("Wood", "Bone"):
        band = np.sin(2 * pi * (u * 27 + 0.24 * shift + 0.073 * patch))
        grain = noise(7, 95) + 0.47 * noise(14, 150)
        if name == "Wood":
            val += 0.083 * band + 0.104 * grain - 0.12
            h += 0.29 * band + 0.34 * grain
        else:
            val += 0.078 * grain + 0.042 * shift
            h += 0.08 * grain
    elif name == "Cord":
        twine = np.cos(2 * pi * (17 * u + v * 6))
        val += 0.19 * twine - 0.05
        h += 0.51 * twine
    elif name == "Rubber":
        rib = np.cos(2 * pi * v * 11)
        h += 1.37 * rib
        val += 0.195 * rib - 0.17
    elif name in ("Eye", "Glass"):
        h = 0.005 * noise(19)
        val = 0.89 + 0.042 * shift
        rough = rough * 0.56 + 0.038
    dx, dy = [0.5 * (np.roll(h, 1, k) - np.roll(h, -1, k)) for k in (1, 0)]
    high = unit(np.stack([dx, dy, np.ones_like(h)], -1))
    normal = unit(high.reshape(n, 2, n, 2, 3).mean((1, 3)))

    def shrink(q):
        return q.reshape(n, 2, n, 2).mean((1, 3))

    return np.clip(
        np.dstack((normal[:, :, :2] * 0.5 + 0.5, shrink(val), shrink(rough))), 0, 1
    )


def finish(name, out):
    old = bpy.data.materials.get("M_Fen_" + name)
    if old:
        return old
    mat = bpy.data.materials.new("M_Fen_" + name)
    mat.use_nodes = True
    nd = mat.node_tree
    bs = nd.nodes["Principled BSDF"]
    bs.location = (510, 210)
    nd.nodes["Material Output"].location = (850, 160)
    link = nd.links.new

    def node(t, x, y):
        a = nd.nodes.new("ShaderNode" + t)
        a.location = (x, y)
        return a

    t = node("TexImage", -950, 120)
    t.image = w.coating.save(out, "T_Fen_" + name, tile(name))
    sep = node("SeparateColor", -612, 42)
    link(t.outputs[0], sep.inputs[0])
    combine = node("CombineXYZ", -326, -106)
    for i in range(2):
        link(sep.outputs[i], combine.inputs[i])
    combine.inputs[2].default_value = 1
    nm = node("NormalMap", -36, -186)
    link(combine.outputs[0], nm.inputs["Color"])
    link(nm.outputs[0], bs.inputs["Normal"])
    attr = node("VertexColor", -606, 340)
    attr.layer_name = "Wear"
    base = node("MixRGB", -335, 374)
    base.blend_type = "MULTIPLY"
    base.inputs[0].default_value = 1
    link(attr.outputs[0], base.inputs[1])
    link(sep.outputs[2], base.inputs[2])
    color = base.outputs[0]
    rough = t.outputs[1]
    if name in ("Brass", "Copper", "Plate"):
        decay = node("MapRange", -313, 121)
        decay.inputs[1].default_value = palette[name][1] + 0.117
        decay.inputs[2].default_value = palette[name][1] + 0.284
        link(rough, decay.inputs[0])
        ox = node("MixRGB", -4, 442)
        link(decay.outputs[0], ox.inputs[0])
        link(color, ox.inputs[1])
        ox.inputs[2].default_value = (
            (0.092, 0.185, 0.154, 1) if name != "Plate" else (0.185, 0.091, 0.032, 1)
        )
        color = ox.outputs[0]
        m = node("Math", 128, 143)
        m.operation = "MULTIPLY_ADD"
        link(decay.outputs[0], m.inputs[0])
        m.inputs[1].default_value = -palette[name][2]
        m.inputs[2].default_value = palette[name][2]
        link(m.outputs[0], bs.inputs["Metallic"])
    if name == "Skin":
        m = node("Math", -156, 68)
        m.operation = "MULTIPLY"
        link(rough, m.inputs[0])
        link(attr.outputs[1], m.inputs[1])
        rough = m.outputs[0]
        bs.inputs["Specular IOR Level"].default_value = 0.215
    link(rough, bs.inputs["Roughness"])
    link(color, bs.inputs["Base Color"])
    if name == "Glass":
        bs.inputs["Transmission Weight"].default_value = 0.98
        bs.inputs["IOR"].default_value = 1.13
        bs.inputs["Coat Weight"].default_value = 0.14
        bs.inputs["Coat Roughness"].default_value = 0.07
    if name == "Amber":
        fire = node("MixRGB", 82, 625)
        fire.blend_type = "MULTIPLY"
        fire.inputs[0].default_value = 1
        link(color, fire.inputs[1])
        link(sep.outputs[2], fire.inputs[2])
        facing = node("LayerWeight", -227, 817)
        edge = node("MixRGB", 291, 717)
        edge.blend_type = "MULTIPLY"
        link(facing.outputs["Fresnel"], edge.inputs[0])
        link(fire.outputs[0], edge.inputs[1])
        edge.inputs[2].default_value = (0.24, 0.037, 0.006, 1)
        link(edge.outputs[0], bs.inputs["Emission Color"])
        bs.inputs["Emission Strength"].default_value = 1.73
    return mat
