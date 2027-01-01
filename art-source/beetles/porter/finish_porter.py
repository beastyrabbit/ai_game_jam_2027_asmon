"""One panel-sized non-tiling hazard mask and separate limestone, scar and metal stocks."""

import numpy as np
import bpy
import coating
import sculpt as sc

names = [
    "Calcite",
    "Chitin",
    "Skin",
    "Lens",
    "Amber",
    "Moss",
    "Steel",
    "Oxide",
    "Gate",
    "Mouth",
]


def maps(i):
    n = (
        768
        if i in (sc.stone, sc.paint)
        else 256
        if i in (sc.cuticle, sc.fold, sc.moss, sc.rust)
        else 64
    )
    if sc.compact:
        n = {
            sc.stone: 512,
            sc.fold: 384,
            sc.cuticle: 192,
            sc.paint: 320,
            sc.iron: 192,
            sc.moss: 192,
        }.get(i, min(112, n))
    v, u = np.indices((n, n)) / n
    rng = np.random.default_rng(855 + i)

    def noise(h, w=None):
        w = w or h
        grid = rng.standard_normal((h, w))
        y, x = (h * v).astype(int), (w * u).astype(int)
        a, b = h * v - y, w * u - x
        a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
        return (grid[y, x] * (1 - b) + grid[y, (x + 1) % w] * b) * (1 - a) + (
            grid[(y + 1) % h, x] * (1 - b) + grid[(y + 1) % h, (x + 1) % w] * b
        ) * a

    grain = noise(n)
    cloud = noise(9) + 0.32 * noise(36) + 0.18 * noise(82)
    pits = np.clip((-grain - 1.42) * 0.55, 0, 1)
    metal = np.zeros_like(u)
    rough = 0.59 + 0.05 * cloud
    h = 0.057 * grain - 0.37 * pits

    def tint(c, k):
        return k[..., None] * np.array(c)

    if i == sc.stone:
        # Fracture ridges from warped Voronoi boundaries with intermittent hairline branches.
        a = u * 6 + 0.066 * noise(18) + 0.019 * noise(73)
        b = v * 6 + 0.07 * noise(14) + 0.018 * noise(66)
        cells = rng.random((6, 6, 2))
        d, e = u * 0 + 10, u * 0 + 10
        for x in (-1, 0, 1):
            for y in (-1, 0, 1):
                ix, iy = np.floor(a).astype(int) + x, np.floor(b).astype(int) + y
                offset = cells[iy % 6, ix % 6]
                f = np.hypot(a - ix - offset[..., 0], b - iy - offset[..., 1])
                e = np.minimum(e, np.maximum(d, f))
                d = np.minimum(d, f)
        split = e - d
        mask = np.clip(noise(5) + 0.84, 0, 1)
        crack = np.exp(-((split / 0.031) ** 2)) * mask
        lip = np.exp(-(((split - 0.039) / 0.023) ** 2)) * mask
        h += -1.41 * crack + 0.41 * lip + 0.064 * noise(128)
        col = tint(
            (0.397, 0.294, 0.218),
            1 + 0.24 * cloud + 0.145 * grain - 0.66 * crack + 0.23 * lip - 0.62 * pits,
        )
        rough = 0.503 + 0.066 * cloud + 0.145 * crack
    elif i in (sc.fold, sc.cuticle):
        ring = np.exp(-((np.sin(np.pi * (v * 13 + 0.2 * cloud)) / 0.32) ** 2))
        h += 0.24 * ring
        col = tint(
            (0.096, 0.057, 0.032) if i == sc.fold else (0.224, 0.132, 0.066),
            1 + 0.147 * cloud - 0.176 * ring - 0.38 * pits,
        )
        rough = (0.78 if sc.compact and i == sc.fold else 0.54) + 0.07 * cloud
    elif i == sc.moss:
        h += 0.39 * noise(75)
        col = tint((0.116, 0.113, 0.014), 1 + 0.37 * cloud + 0.23 * grain)
        rough = 0.89 + 0.017 * grain
    elif i == sc.iron:
        ox = np.clip(0.77 * cloud + 0.57 * grain + 0.54 * noise(38) - 0.31, 0, 1)
        bare = tint((0.17, 0.155, 0.133), 0.84 + 0.23 * cloud + 0.14 * grain)
        col = bare * (1 - ox[..., None]) + tint((0.266, 0.091, 0.022), ox)
        metal = 1 - ox
        rough = 0.42 + 0.31 * ox + 0.05 * cloud
        h += 0.31 * grain - 0.47 * ox - 0.64 * pits
    elif i in (sc.paint, sc.rust):
        dirt = np.clip(0.21 * cloud + 0.19 * grain + 0.21, 0, 1)
        edge = np.minimum.reduce([u, v, 1 - u, 1 - v])
        decay = np.clip(
            0.68 * cloud + 0.53 * grain + 1.8 * np.exp(-edge * 11) - 0.89, 0, 1
        )
        col = tint((0.193, 0.079, 0.023), 0.88 + 0.34 * cloud + 0.26 * grain)
        h += 0.16 * grain
        if i == sc.paint:
            damage = 0.007 * cloud + 0.014 * grain + 0.018 * noise(95)
            stripe = ((u * 4 - v * 1.72 + damage) % 1 < 0.52) & (
                abs(v - 0.47 + damage * 0.29) < 0.186
            )
            yellow = stripe * np.clip(
                0.87 - dirt * 1.21 - 1.5 * pits + 0.17 * noise(120), 0, 1
            )
            bare = tint((0.096, 0.092, 0.084), 1 + 0.22 * cloud + 0.098 * grain)
            base = bare * (1 - yellow[..., None]) + tint((0.54, 0.258, 0.056), yellow)
            col = base * (1 - decay[..., None]) + col * decay[..., None]
            h += 0.36 * yellow - 0.61 * decay
            metal = (1 - yellow) * (1 - decay)
        rough = 0.64 + 0.13 * dirt
    else:
        col = tint(
            {
                sc.glow: (1, 0.283, 0.003),
                sc.eye: (0.106, 0.037, 0.009),
                sc.shadow: (0.012, 0.006, 0.003),
            }[i],
            1 + 0.19 * cloud,
        )
        h *= 0.035
        rough = 0.15 + 0.036 * cloud if i != sc.shadow else 0.56 + 0.05 * cloud
    if sc.compact and i in (sc.stone, sc.fold, sc.cuticle):
        # Integrate the normal field of a twice-resolution height relief.
        # Deliberately keep micron-scale detail off the animation mesh.
        v, u = np.indices((2 * n, 2 * n)) / (2 * n)
        warp = noise(6, 7) + 0.21 * noise(17, 19)
        pores = np.exp(-((noise(132) / 0.21) ** 2)) * np.maximum(0, noise(65))
        if i == sc.stone:
            fine = 0.088 * noise(160) + 0.12 * noise(80) - 0.36 * pores
            fine += 0.11 * np.sin(2 * np.pi * (31 * v + 0.3 * warp))
        else:
            folds = np.sin(
                2 * np.pi * (4 * v + 0.31 * warp + 0.46 * np.sin(2 * np.pi * u))
            )
            grooves = np.exp(-((folds / 0.27) ** 2))
            sinews = (
                0.5 + 0.5 * np.cos(2 * np.pi * (11 * u + 0.32 * warp + 1.6 * v))
            ) ** 3
            fine = (
                2.1 * folds
                - 2.8 * grooves
                + 0.68 * sinews
                - 0.55 * pores
                + 0.06 * noise(150)
            )
            relief = (
                (0.79 - 0.38 * grooves + 0.21 * sinews - 0.19 * pores)
                .reshape(n, 2, n, 2)
                .mean((1, 3))
            )
            col *= relief[..., None] * (0.62 if i == sc.fold else 0.82)
            rough = 0.39 + 0.041 * cloud + 0.075 * (1 - relief)
        high = h.repeat(2, 0).repeat(2, 1) + fine
        dx, dy = [0.5 * (np.roll(high, -1, a) - np.roll(high, 1, a)) for a in (1, 0)]
        detail = (
            sc.norm(np.stack([-dx, dy, np.ones_like(u)], 2))
            .reshape(n, 2, n, 2, 3)
            .mean((1, 3))
        )
        normal = sc.norm(detail) * 0.5 + 0.5
        orm = np.stack(
            [np.clip(1 + h * 0.22, 0.44, 1), np.clip(rough, 0.09, 0.96), metal], 2
        )
        return np.clip(col, 0, 1), normal, orm
    dx, dy = [0.5 * (np.roll(h, -1, a) - np.roll(h, 1, a)) for a in (1, 0)]
    normal = sc.norm(np.stack([-dx, dy, np.ones_like(u)], 2)) * 0.5 + 0.5
    orm = np.stack(
        [np.clip(1 + h * 0.22, 0.44, 1), np.clip(rough, 0.09, 0.96), metal], 2
    )
    return np.clip(col, 0, 1), normal, orm


def material(i, out, shared):
    mat = bpy.data.materials.new("M_Porter2_" + names[i])
    mat.use_nodes = True
    nd = mat.node_tree
    link = nd.links.new

    def node(t, x, y):
        a = nd.nodes.new("ShaderNode" + t)
        a.location = (x, y)
        return a

    bs = nd.nodes["Principled BSDF"]
    bs.location = (660, 280)
    nd.nodes["Material Output"].location = (990, 280)
    tex = []
    steel = i == sc.iron and not sc.compact
    layers = [None] * 3 if steel else maps(i)
    for j, key in enumerate(("C", "N", "ORM")):
        t = node("TexImage", -1210, 470 - j * 360)
        if steel:
            f = shared / f"T_Stock_Steel_{key}.png"
            im = bpy.data.images.load(str(f))
            im.name = f.stem
            im.colorspace_settings.name = "Non-Color"
            t.image = coating.packed(im)
        else:
            t.image = coating.save(out, "T_P2_" + names[i] + "_" + key, layers[j])
        tex.append(t.outputs[0])
    base, n, orm = tex
    attr = node("VertexColor", -887, 661)
    attr.layer_name = "Wear"
    color = node("MixRGB", -540, 527)
    color.blend_type = "MULTIPLY"
    color.inputs[0].default_value = 1
    link(base, color.inputs[1])
    link(attr.outputs[0], color.inputs[2])
    if i == sc.stone:
        patina = node("MixRGB", -240, 550)
        patina.inputs[1].default_value = (0.092, 0.083, 0.012, 1)
        if sc.compact:
            growth = node("TexNoise", -1110, 918)
            growth.inputs["Scale"].default_value = 64
            growth.inputs["Detail"].default_value = 4
            link(node("TexCoord", -1330, 893).outputs["UV"], growth.inputs[0])
            strength = node("Math", -780, 874)
            strength.operation = "MULTIPLY_ADD"
            link(growth.outputs[0], strength.inputs[0])
            strength.inputs[1].default_value = 2.6
            strength.inputs[2].default_value = -1.24
            blend = node("Math", -547, 816)
            blend.operation = "ADD"
            blend.use_clamp = True
            link(attr.outputs["Alpha"], blend.inputs[0])
            link(strength.outputs[0], blend.inputs[1])
            link(blend.outputs[0], patina.inputs[0])
            tex = node("TexImage", -880, 1250)
            tex.image = bpy.data.images["T_P2_Moss_C"]
            link(tex.outputs[0], patina.inputs[1])
        else:
            link(attr.outputs["Alpha"], patina.inputs[0])
        link(color.outputs[0], patina.inputs[2])
        link(patina.outputs[0], bs.inputs["Base Color"])
    else:
        link(color.outputs[0], bs.inputs["Base Color"])
    if i == sc.glow:
        link(base, bs.inputs["Emission Color"])
        bs.inputs["Emission Strength"].default_value = 1.65
    if i in (sc.cuticle, sc.eye, sc.fold):
        bs.inputs["Coat Weight"].default_value = (
            0.22 if sc.compact and i == sc.fold else 0.12
        )
        bs.inputs["Coat Roughness"].default_value = 0.18
    split = node("SeparateColor", -770, -378)
    link(orm, split.inputs[0])
    link(split.outputs[1], bs.inputs["Roughness"])
    link(split.outputs[2], bs.inputs["Metallic"])
    flip = node("VectorMath", -735, 16)
    flip.operation = "MULTIPLY_ADD"
    link(n, flip.inputs[0])
    flip.inputs[1].default_value = (1, -1, 1)
    flip.inputs[2].default_value = (0, 1, 0)
    nm = node("NormalMap", -180, -95)
    link(flip.outputs[0], nm.inputs["Color"])
    link(nm.outputs[0], bs.inputs["Normal"])
    return mat
