"""Stock-specific tiling albedo, tangent relief and ORM. All texture data is linear."""

import numpy as np
import bpy
import coating
from forms import bell
from meshkit import vnoise

# Linear tint, width of one repeat in cm, resolution, base roughness, bare metal.
RECIPES = {
    "Ceramic": ((0.49, 0.369, 0.257), 14, 256, 0.776, 0),
    "Steel": ((0.132, 0.125, 0.116), 8, 128, 0.695, 1),
    "Rubber": ((0.025, 0.022, 0.021), 6, 128, 0.891, 0),
    "Paint": ((0.43, 0.318, 0.218), 9, 128, 0.741, 0),
    "Brass": ((0.371, 0.221, 0.095), 5, 128, 0.677, 1),
    "Visor": ((0.009, 0.012, 0.014), 18, 128, 0.515, 0),
    "Weave": ((0.062, 0.048, 0.038), 7, 128, 0.927, 0),
    "Hide": ((0.118, 0.060, 0.031), 8, 128, 0.794, 0),
}


def sample(name):
    tint, _, size, base, metal = RECIPES[name]
    rng = np.random.default_rng(375 + list(RECIPES).index(name))
    v, u = np.indices((size, size)) / size

    def noise(h, w=None):
        w = w or h
        grid = rng.standard_normal((h, w))
        i, j = (u * w).astype(int), (v * h).astype(int)
        x, y = u * w - i, v * h - j
        return (grid[j, i] * (1 - x) + grid[j, (i + 1) % w] * x) * (1 - y) + (
            grid[(j + 1) % h, i] * (1 - x) + grid[(j + 1) % h, (i + 1) % w] * x
        ) * y

    cloud, grain = noise(6), noise(size)
    # Independent height, colour and roughness recipes. No baked-in edge chips on stock.
    if name == "Ceramic":
        fleck = np.clip((-grain - 1.6) * 0.61, 0, 1)
        clay = 0.63 * noise(28) + 0.37 * noise(66)
        h = 0.041 * grain + 0.078 * clay - 0.15 * fleck
        value = 1 + 0.068 * cloud + 0.084 * clay - 0.59 * fleck + 0.035 * grain
        rough = base + 0.032 * clay + 0.051 * fleck
    elif name == "Steel":
        # Constant direction across the tile. The wide soft stains affect reflectance,
        # not the brushed normal or the edge wear signal.
        brush = noise(size, 1)
        brush -= 0.5 * (np.roll(brush, 1, 0) + np.roll(brush, -1, 0))
        brush = np.clip(brush, -2, 2)
        oil = np.clip(0.58 * noise(5, 6) + 0.12 * noise(19) - 0.19, 0, 1)
        soot = np.clip(0.48 * noise(4, 5) + 0.17 * noise(12) + 0.04 * grain - 0.16, 0, 1)
        h = 0.009 * brush + 0.003 * grain
        rough = base + 0.014 * brush - 0.072 * oil + 0.083 * soot + 0.008 * grain
        value = 1 + 0.012 * brush + 0.017 * grain - 0.076 * oil - 0.153 * soot
    elif name == "Rubber":
        ribs = np.cos(2 * np.pi * v * 21)
        h = 0.109 * ribs + 0.027 * grain
        value = 1 + 0.092 * ribs + 0.06 * grain + 0.038 * cloud
        rough = base + 0.026 * ribs + 0.025 * grain
    elif name == "Paint":
        peel = noise(48)
        bloom = 0.6 * cloud + 0.4 * noise(17)
        h = 0.039 * peel + 0.016 * grain + 0.024 * bloom
        rough = base + 0.047 * peel + 0.026 * bloom
        value = 1 + 0.069 * bloom + 0.048 * peel + 0.031 * grain
    elif name == "Brass":
        lathe = np.sin(2 * np.pi * (v * 35 + 0.073 * noise(13)))
        tarnish = np.clip(0.23 + 0.35 * noise(11) + 0.13 * grain, 0, 1)
        h = 0.041 * lathe - 0.05 * tarnish
        value = 1 + 0.061 * lathe + 0.044 * grain - 0.47 * tarnish
        rough = base + 0.139 * tarnish + 0.02 * grain
    elif name == "Visor":
        film = noise(34, 5)
        h = 0.0007 * grain + 0.002 * film
        value = 1 + 0.087 * cloud + 0.016 * film
        rough = base + 0.017 * film + 0.017 * cloud
    elif name == "Weave":
        warp, weft = np.cos(u * np.pi * 32), np.cos(v * np.pi * 32)
        over = (np.cos(u * np.pi * 16) * np.cos(v * np.pi * 16)) > 0
        thread = np.where(over, warp, weft)
        h = 0.33 * thread + 0.045 * grain
        value = 1 + 0.31 * thread + 0.094 * grain
        rough = base - 0.05 * thread
    else:
        # Distorted, periodic cell boundaries model pores in the leather grain.
        j = noise(9)
        crease = np.exp(-9 * np.square(noise(21) + 0.41 * j))
        h = -0.135 * crease + 0.031 * grain + 0.052 * j
        rough = base + 0.104 * crease - 0.044 * j
        value = 1 - 0.31 * crease + 0.092 * grain + 0.086 * j
    floor = 0.465 if name == "Visor" else 0.625
    rough = np.clip(rough, floor, 0.98)
    col = np.clip(value[..., None] * tint, 0, 1)
    dx, dy = [0.5 * (np.roll(h, -1, a) - np.roll(h, 1, a)) for a in (1, 0)]
    normal = np.stack([-dx, dy, np.ones_like(h)], -1)
    normal = normal / np.linalg.norm(normal, axis=-1, keepdims=True) * 0.5 + 0.5
    orm = np.stack([np.clip(0.975 + 0.24 * h, 0.71, 1), rough, np.full_like(h, metal)], -1)
    assert np.all(orm[..., 2] == int(name in ("Brass", "Steel")))
    return col, normal, orm


def contact_mask(out, patches, source):
    # Recover the two independent signals that the first study folded into blue.
    # R carries ambient occlusion plus recessed dirt, G curvature, B abrasion, A paint.
    image = bpy.data.images.load(str(source / "T_H01_ACW.png"), check_existing=False)
    image.colorspace_settings.name = "Non-Color"
    image.alpha_mode = "CHANNEL_PACKED"
    raw = np.empty((512, 512, 4), "f")
    image.pixels.foreach_get(raw.ravel())
    bpy.data.images.remove(image)
    for patch in patches:
        x, y, w, h = patch.rect
        p, u, v = patch.grid(w - 6, h - 6)
        area = raw[y + 3 : y + h - 3, x + 3 : x + w - 3].copy()
        ink = np.zeros_like(u)
        if patch.detail:
            patch.detail(p, u, v, np.zeros_like(u), ink)
        if patch.detail and patch.key in ("Shell", "Canister", "Jaw"):
            q, s, t = patch.grid(2 * (w - 7) + 1, 2 * (h - 7) + 1)
            fine = np.zeros_like(s)
            patch.detail(q, s, t, np.zeros_like(s), fine)
            for axis in (0, 1):
                fine = 0.5 * fine + 0.25 * (np.roll(fine, 1, axis) + np.roll(fine, -1, axis))
            ink = fine[::2, ::2]
        ink = np.clip(ink, 0, 1)
        wear = np.maximum(0, area[..., 2] - ink)
        px, py, pz = p.transpose(2, 0, 1)
        contact = np.zeros_like(u)
        if patch.key == "Shell":
            # Small rub arcs at the six brow fasteners, plus a dirt trail below each.
            for cy, cz, r in [(4.75, 183.65, 0.53), (8.88, 184.96, 0.79), (7.71, 182.27, 0.36)]:
                d = np.hypot(abs(py) - cy, pz - cz)
                contact += bell(d - r, 0.23) * (px > 10)
                ink += 0.22 * bell(abs(py) - cy, 0.29) * bell(pz - cz + 0.65, 0.7) * (px > 10)
            contact += 0.32 * bell(v - 0.137, 0.047)
        elif patch.key == "Canister":
            contact += 0.96 * bell(v - 0.824, 0.055) + 0.74 * bell(v - 0.213, 0.04)
        elif patch.key == "Temple":
            contact += 0.7 * bell(v - 0.66, 0.062) + 0.48 * bell(v - 0.43, 0.057)
        elif patch.key == "Chin guard":
            contact += 0.84 * bell(v - 0.36, 0.09)
        elif patch.key in ("Joint", "Hinge", "Intake", "Brow", "Fastener"):
            contact += 0.6 * bell(v - 0.38, 0.14)
        # Keep scuffs clustered and away from grooves.
        stipple = 0.61 * vnoise(p / 0.42, 697) + 0.39 * vnoise(p / 0.15, 321)
        contact *= np.clip(0.51 + stipple * 1.6, 0, 1)
        wear = np.clip(np.maximum(wear, contact) * (1 - ink * 0.85), 0, 1)
        if patch.key in ("Shell", "Canister", "Jaw", "Temple", "Brow"):
            # Directional grazes near stressed edges and along the raised strip.
            rng = np.random.default_rng(42 + sum(map(ord, patch.key)))
            for _ in range(68 if patch.key == "Shell" else 14):
                i, j = rng.integers([0, 0], u.shape)
                if contact[i, j] < 0.04 and not (patch.key == "Shell" and abs(abs(py[i, j]) - 6.3) < 1.9):
                    continue
                q = p - p[i, j]
                d = q @ np.array([0.48, rng.uniform(-0.45, 0.45), 0.97])
                stripe = bell(d, 0.079) * np.exp(-np.sum(q * q, axis=-1) / rng.uniform(0.52, 3.8))
                wear = np.maximum(wear, 0.71 * stripe)
        area[..., 0] *= np.clip(1 - 0.88 * ink, 0.09, 1)
        if patch.key == "Shell":
            area[..., 3] *= 1 - 0.86 * np.clip(wear + np.maximum(stipple - 0.32, 0), 0, 1)
        area[..., 2] = np.round(wear * 31) / 31
        if patch.key == "Lens":
            # Dust at the seal, a few fine wipe tracks across the smoked glass.
            wipe = bell(v - 0.58 - 0.07 * np.sin(10 * u), 0.009) * bell(u - 0.47, 0.073)
            area[..., 2] = np.clip(
                0.14 * wipe + 0.39 * bell(v - 0.17, 0.048) + 0.18 * bell(v - 0.84, 0.04), 0, 1
            )
        raw[y : y + h, x : x + w] = np.pad(area, ((3, 3), (3, 3), (0, 0)), mode="edge")
    # Dedicated neutral pocket for the screw heads. The stamped drive stays dark.
    raw[323:330, 384:392, 0] = np.array([1.0, 1.0, 0.88, 0.96, 0.72, 0.26, 0.12])[:, None]
    return coating.save(out, "T_H01_Contact", raw)


def material(out, name, mask, local):
    col, n, orm = sample(name)
    maps = [
        coating.save(out, "T_Stock_" + name + "_" + key, arr)
        for key, arr in zip(("C", "N", "ORM"), (col, n, orm))
    ]
    mat = bpy.data.materials.new("M_H01_" + name)
    mat.use_nodes = True
    nd = mat.node_tree
    bs = nd.nodes["Principled BSDF"]
    bs.location = (1080, 330)
    nd.nodes["Material Output"].location = (1430, 330)
    link = nd.links.new

    def node(typ, label, x, y):
        a = nd.nodes.new("ShaderNode" + typ)
        a.name = a.label = label
        a.location = (x, y)
        return a

    def plug(i, v):
        if isinstance(v, bpy.types.NodeSocket):
            link(v, i)
        else:
            i.default_value = v

    def mul(label, a, b, x, y, offset=0):
        t = node("Math", label, x, y)
        t.operation = "MULTIPLY_ADD"
        for i, k in enumerate([a, b, offset]):
            plug(t.inputs[i], k)
        return t.outputs[0]

    def blend(label, mode, f, a, b, x, y):
        t = node("MixRGB", label, x, y)
        t.blend_type = mode
        for i, k in enumerate([f, a, b]):
            plug(t.inputs[i], k)
        return t.outputs[0]

    def tex(img, key, x, y):
        uv = node("UVMap", key, x - 240, y)
        uv.uv_map = key
        t = node("TexImage", img.name, x, y)
        t.image = img
        link(uv.outputs[0], t.inputs[0])
        return t.outputs

    def split(t, title, x, y):
        a = node("SeparateColor", title, x, y)
        link(t, a.inputs[0])
        return a.outputs[:3]

    tint = tex(maps[0], "Surface", -1480, 1230)[0]
    relief = tex(maps[1], "Surface", -1480, -340)[0]
    shade, rough, metal = split(tex(maps[2], "Surface", -1480, 450)[0], "Stock ORM", -1130, 440)
    data = tex(mask, "Bake", -1480, 850)
    ao, curve, rub = split(data[0], "Occlusion, curvature, contact", -1130, 850)
    tone = mul("Recess dirt", curve, 0.54, -870, 930, 0.73)
    ink = mul("Stencil", data[1], 2.2, -1140, 1260, -0.6)
    ink.node.use_clamp = True
    base = blend("Mark", "MULTIPLY", ink, tint, (0.46, 0.06, 0.029, 1), -840, 1240)
    bare = {
        "Ceramic": (0.118, 0.08, 0.054),
        "Paint": (0.132, 0.125, 0.116),
        "Steel": (0.265, 0.246, 0.209),
        "Brass": (0.56, 0.36, 0.15),
        "Visor": (0.063, 0.048, 0.033),
    }.get(name, (0.054, 0.043, 0.033))
    base = blend("Contact", "MIX", rub, base, (*bare, 1), -560, 1230)
    base = blend("Curvature", "MULTIPLY", 1, base, tone, -320, 1230)
    shadow = mul("Combined AO", ao, shade, -586, 868)
    base = blend("Crevices", "MULTIPLY", 1, base, shadow, 0, 1020)
    link(base, bs.inputs["Base Color"])
    if name == "Paint":
        # The filter casing alone has a metal substrate under its coating.
        exposed = mul("Chipped paint", rub, 3.8, -520, 573, -1.7)
        exposed.node.use_clamp = True
        metal = exposed
    link(metal, bs.inputs["Metallic"])
    rough = mul("Handling", rub, 0.15 if name == "Visor" else -0.086, -329, 346, rough)
    limit = node("Math", "Minimum roughness", 48, 335)
    limit.operation = "MAXIMUM"
    limit.inputs[1].default_value = 0.46 if name == "Visor" else 0.62
    link(rough, limit.inputs[0])
    link(limit.outputs[0], bs.inputs["Roughness"])
    bs.inputs["Specular IOR Level"].default_value = 0.25 if name == "Visor" else 0.31
    bs.inputs["Coat Weight"].default_value = 0
    macro = tex(local, "Bake", -1480, -10)[0]
    fine = blend("Relief", "SUBTRACT", 1, relief, (0.5, 0.5, 1, 1), -885, -302)
    combined = blend("Sculpt plus grain", "ADD", 0.69, macro, fine, -580, -63)
    flip = node("VectorMath", "DX to GL", -242, -58)
    flip.operation = "MULTIPLY_ADD"
    link(combined, flip.inputs[0])
    flip.inputs[1].default_value = (1, -1, 1)
    flip.inputs[2].default_value = (0, 1, 0)
    nm = node("NormalMap", "Transferred details", 195, -54)
    nm.uv_map = "Bake"
    link(flip.outputs[0], nm.inputs["Color"])
    link(nm.outputs[0], bs.inputs["Normal"])
    return mat, {
        "pixels": len(orm),
        "roughness_range": np.round([orm[..., 1].min(), orm[..., 1].max()], 3).tolist(),
        "metal": int(orm[0, 0, 2]),
        "exposed_steel": name == "Paint",
    }
