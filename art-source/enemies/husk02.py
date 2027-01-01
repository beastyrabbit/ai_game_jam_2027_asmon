"""Shared beetle stocks. The chart and the body position provide independent scales of detail."""

import bpy, numpy as np
from workshop import unit, coating
import meshkit as mk

names = [
    "Carapace",
    "Tendon",
    "Joint",
    "Resin",
    "Facet",
    "Frond",
    "Ivory",
    "Lichen",
    "Marrow",
    "Lining",
]
tones = np.array(
    [
        [0.37, 0.264, 0.19],
        [0.121, 0.064, 0.041],
        [0.027, 0.017, 0.013],
        [1, 0.263, 0.003],
        [0.023, 0.011, 0.004],
        [0.45, 0.32, 0.187],
        [0.408, 0.283, 0.147],
        [0.127, 0.161, 0.023],
        [0.205, 0.108, 0.023],
        [0.157, 0.092, 0.057],
    ]
)
sizes = [352, 192, 96, 144, 72, 112, 160, 144, 64, 96]
roughness = [0.359, 0.54, 0.41, 0.19, 0.16, 0.51, 0.36, 0.83, 0.36, 0.64]


def channels(i):
    n = sizes[i]
    v, u = np.indices((n, n)) / n
    rng = np.random.default_rng(5502 + i)

    def noise(h, w=None):
        w = w or h
        f, g = (v * h) % 1, (u * w) % 1
        f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g)
        x, y = (u * w).astype(int), (v * h).astype(int)
        a = rng.standard_normal((h, w))
        return (a[y, x] * (1 - g) + a[y, (x + 1) % w] * g) * (1 - f) + (
            a[(y + 1) % h, x] * (1 - g) + a[(y + 1) % h, (x + 1) % w] * g
        ) * f

    grain = noise(n)
    cloud = noise(6) + 0.52 * noise(17) + 0.29 * noise(39)
    pit = np.clip((-grain - 1.42) * 0.53, 0, 1)
    h = 0.082 * grain - 0.47 * pit
    rough = roughness[i] + 0.044 * cloud
    val = 0.81 + 0.094 * cloud + 0.055 * grain - 0.39 * pit
    if i in (mk.SHELL, mk.SHELL_IN):
        # Small, irregular cell borders and pits. Large scars are unique in model space.
        a = u * 11 + noise(24) * 0.17 + noise(79) * 0.035
        b = v * 11 + noise(17) * 0.14 + noise(66) * 0.034
        cells = rng.uniform(0.05, 0.95, (11, 11, 2))
        d, e = u * 0 + 10, u * 0 + 10
        for j in (-1, 0, 1):
            for k in (-1, 0, 1):
                x, y = np.floor(a).astype(int) + j, np.floor(b).astype(int) + k
                q = cells[y % 11, x % 11]
                r = np.hypot(a - x - q[:, :, 0], b - y - q[:, :, 1])
                e, d = np.minimum(e, np.maximum(d, r)), np.minimum(d, r)
        edge = np.exp(-(((e - d) / 0.064) ** 2)) * np.clip(0.24 + noise(8) * 0.72, 0, 1)
        h += 0.25 * noise(64) + 0.11 * noise(155) - 0.76 * edge
        val -= 0.26 * edge
        rough += 0.13 * edge
    elif i in (mk.FLESH, mk.CORE, mk.DARK):
        crease = np.exp(-((np.sin(np.pi * (u * 11 + 0.27 * cloud)) / 0.41) ** 2))
        h += 0.58 * noise(25, 6) - 0.63 * crease
        val -= 0.26 * crease
        rough -= 0.16 * crease
    elif i == mk.MOSS:
        h += 0.86 * noise(81) + 0.62 * noise(34)
        val += 0.26 * grain
    elif i == mk.AMBER:
        vein = np.exp(
            -(
                (np.sin(np.pi * (v * 5 + noise(5) * 0.49 + 0.098 * noise(16))) / 0.31)
                ** 2
            )
        )
        h = 0.19 * vein + 0.046 * cloud
        val = 0.85 + 0.129 * cloud - 0.37 * vein
    elif i == mk.EYE:
        c = np.cos(2 * np.pi * u * 13) * np.cos(2 * np.pi * v * 11)
        h = 0.14 * c
        val = 0.79 + 0.19 * c
    elif i == mk.FAN:
        rib = np.sin(np.pi * (v - 0.5 - np.sin(np.pi * u) * 0.21) * 10) ** 8
        h += rib * 0.42
        val -= 0.31 * rib
    else:
        stria = noise(7, 51)
        h += 0.26 * stria
        val += 0.09 * stria
    if i == mk.SHELL:
        val *= np.clip(
            0.93 + 0.148 * noise(17) + 0.18 * noise(43) - 0.37 * pit, 0.22, 1.3
        )
        h += 0.15 * noise(117)
    if i in (mk.AMBER, mk.MOSS):
        val *= np.clip(0.89 + 0.195 * cloud, 0.31, 1.09)
    dx, dy = [0.5 * (np.roll(h, 1, k) - np.roll(h, -1, k)) for k in (1, 0)]
    normal = unit(np.stack([dx, dy, np.ones_like(h)], -1))
    return np.clip(np.dstack((normal[:, :, :2] * 0.5 + 0.5, val, rough)), 0.03, 1)


def material(i, out):
    name = names[i]
    m = bpy.data.materials.new("M_Husk_" + name)
    m.use_nodes = True
    nd = m.node_tree
    link = nd.links.new

    def node(t, x, y):
        a = nd.nodes.new("ShaderNode" + t)
        a.location = (x, y)
        return a

    bs = nd.nodes["Principled BSDF"]
    bs.location = (410, 250)
    nd.nodes["Material Output"].location = (767, 250)
    tex = node("TexImage", -970, -30)
    tex.image = coating.save(out, "T_Husk_" + name, channels(i))
    sep = node("SeparateColor", -630, -56)
    link(tex.outputs[0], sep.inputs[0])
    vec = node("CombineXYZ", -390, -165)
    for k in range(2):
        link(sep.outputs[k], vec.inputs[k])
    vec.inputs[2].default_value = 1
    nm = node("NormalMap", -85, -109)
    nm.inputs["Strength"].default_value = 1.48
    link(vec.outputs[0], nm.inputs["Color"])
    link(nm.outputs[0], bs.inputs["Normal"])
    link(tex.outputs[1], bs.inputs["Roughness"])
    color = node("VertexColor", -696, 379)
    color.layer_name = "Wear"
    base = node("MixRGB", -386, 388)
    base.blend_type = "MULTIPLY"
    base.inputs[0].default_value = 1
    link(color.outputs[0], base.inputs[1])
    link(sep.outputs[2], base.inputs[2])
    dye = node("MixRGB", -86, 442)
    dye.name = "Dye"
    dye.blend_type = "MULTIPLY"
    dye.inputs[0].default_value = 1
    dye.inputs[2].default_value = (1, 1, 1, 1)
    link(base.outputs[0], dye.inputs[1])
    link(dye.outputs[0], bs.inputs["Base Color"])
    if i in (mk.AMBER, mk.EYE):
        bs.inputs["Coat Weight"].default_value = 0.36
        bs.inputs["Coat Roughness"].default_value = 0.16
        if i == mk.AMBER:
            link(dye.outputs[0], bs.inputs["Emission Color"])
            bs.inputs["Emission Strength"].default_value = 1.18
    return m


def finish(ob, pieces, far):
    data = ob.data
    rows = []
    for p in pieces:
        c = p.chart
        j = c.mat
        x, y, z = p.P.transpose(2, 0, 1)
        shade = np.ones(x.shape)
        tone = np.tile(tones[j], x.shape + (1,))
        shade *= (
            0.93
            + 0.126 * np.sin(0.164 * x + 0.22 * y + 0.12 * z)
            + 0.115 * np.cos(0.36 * y + 0.35 * z + 0.135 * x)
        )
        if j == mk.SHELL:
            shade *= 0.84 + 0.23 * np.cos(
                0.24 * x + 0.27 * y + 0.21 * z + 0.19 * np.sin(0.39 * x)
            )
            shade += 0.32 * np.sin(0.285 * x + 0.11 * y - 0.18 * z) ** 8

            shade *= np.interp(
                c.edge, [-1, 0, 1.3, 4, 8], [0.17, 0.71, 1.61, 0.62, 1.02]
            )
            # Rare, local damage cuts across chart boundaries in body space.
            scar = np.abs(
                z
                + 0.43 * x
                + 5 * np.sin(y * 0.106 + x * 0.043)
                + 1.4 * np.sin(y * 0.45)
                - (0.26 * y + 76)
            )
            shade *= 1 - 0.56 * np.exp(-((scar / 1.49) ** 2))
            if c.name.startswith(("vane", "sac_wing", "crown", "bell_rim")):
                shade *= 1.14 if not far else 1.48
            if c.name == "bell_rim":
                tone[:] = [0.95, 0.79, 0.43]
        if j == mk.HORN:
            if c.name == "tusk" or "claw" in c.name:
                shade *= 0.61 + 1.1 * c.extra
            if c.name == "bell":
                shade *= 0.59 + 0.69 * np.linspace(0, 1, len(shade))[:, None]
        if j == mk.FLESH:
            shade *= 0.78 + 0.21 * np.sin(x * 0.67 + z * 0.74 + y * 0.22)
            if c.name.startswith("valve"):
                tone[:] = [0.214, 0.113, 0.034]
        if c.name == "throatRib":
            tone[:] = [0.275, 0.114, 0.021]
            shade *= 0.64 + np.clip((76 - z) / 19, 0, 1)
        if c.name == "throat":
            shade *= np.interp(z, [45, 58, 68, 82, 92], [0.46, 1.13, 1.16, 0.65, 0.29])
            tone[:, :, 1] *= 0.83 + 0.27 * np.sin(0.39 * x + 0.28 * y - 0.11 * z)
        if c.name == "flute":
            shade *= 1.33
        if j == mk.MOSS:
            shade *= 0.39 + 1.26 * c.extra
        if j == mk.FAN:
            shade *= np.interp(c.edge, [-1, 0, 1.15, 2], [0.86, 1.2, 1.41, 0.63])
        if j == mk.AMBER:
            shade *= 0.84 if not far else 1.45
            shade *= 1 - 0.4 * (
                np.cos(0.158 * x + 0.25 * y + 0.31 * z + 0.72 * np.sin(x * 0.26)) ** 14
            )
        if j == mk.EYE:
            shade *= 0.33 + 1.7 * (z - z.min()) / max(np.ptp(z), 0.01)
        rows.append((p.P.reshape(-1, 3), (tone * shade[:, :, None]).reshape(-1, 3)))
    lookup = {}
    for pts, col in rows:
        for pt, value in zip(np.round(pts * 1000).astype(int), col):
            lookup[tuple(pt)] = value
    mask = np.ones((len(data.vertices), 4), "f")
    xyz = np.array([v.co[:] for v in data.vertices])
    for n, pt in enumerate(np.round(xyz * 1000).astype(int)):
        mask[n, :3] = lookup.get(tuple(pt), [0.312, 0.205, 0.117])
    mask[:, :3] *= np.clip(0.6 + xyz[:, 2:3] * 0.009, 0.61, 1)
    data.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", np.clip(mask, 0, 1).ravel())
    data.uv_layers[0].name = "Stock"
    data.update()
