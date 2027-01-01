"""One tile for dirt, polished edge wear, prints and hairline scratches."""

import numpy as np
import bpy
import fieldkit
from model import LENS, RUBBER, BLACK, LINING

# Linear base colour, metallic fraction, roughness
SWATCH = [
    ((0.043, 0.05, 0.057), 0.71, 0.41),
    ((0.185, 0.163, 0.146), 0.83, 0.34),
    ((0.59, 0.48, 0.342), 0.14, 0.42),
    ((0.40, 0.032, 0.016), 0.28, 0.32),
    ((0.47, 0.252, 0.088), 0.85, 0.30),
    ((0.018, 0.020, 0.023), 0.06, 0.65),
    ((0.75, 0.69, 0.56), 0.25, 0.4),
    ((0.045, 0.14, 0.24), 0.03, 0.095),
    ((0.009, 0.008, 0.008), 0.38, 0.69),
]


def tile(out):
    size = 512
    rng = np.random.default_rng(9541)
    y, x = np.indices((size, size))

    def grain(n):
        base = rng.standard_normal((n, n))
        u, v = (x * n / size).astype(int), (y * n / size).astype(int)
        a, b = x * n / size - u, y * n / size - v
        return ((1 - a) * base[v, u] + a * base[v, (u + 1) % n]) * (1 - b) + b * (
            (1 - a) * base[(v + 1) % n, u] + a * base[(v + 1) % n, (u + 1) % n]
        )

    patch = 0.36 * grain(8) + 0.24 * grain(32) + 0.21 * grain(64) + 0.14 * grain(128) + 0.09 * grain(512)
    dirt = 0.4 * grain(16) + 0.27 * grain(128) + 0.27 * grain(512)
    scratches = np.zeros_like(dirt)
    for i in range(330):
        x0, y0 = rng.integers(0, size, 2)
        a = rng.normal(0.36, 0.44) if i % 3 else rng.uniform(-3.14, 3.14)
        t = np.arange(0, 2 + rng.exponential(10), 0.5)
        strength = rng.uniform(0.28, 1)
        scratches[(y0 + t * np.sin(a)).astype(int) % size, (x0 + t * np.cos(a)).astype(int) % size] = (
            strength * np.sin(np.pi * t / (t[-1] + 0.5)) ** 0.45
        )
    finger = np.zeros_like(dirt)
    for cx, cy in [(138, 154), (392, 362)]:
        u = (x - cx) * 0.89 + (y - cy) * 0.45
        v = (y - cy) * 0.89 - (x - cx) * 0.45
        d = np.hypot(u + 0.001 * v**2, v * 0.68)
        finger += (
            np.maximum(0, np.sin(1.48 * d + 0.24 * patch))
            * np.clip(1 - d / 94, 0, 1)
            * np.clip(0.6 + patch, 0, 1)
        )
    rgb = np.clip(np.stack([0.5 + patch * 0.33, 0.5 + 0.18 * dirt + 0.49 * finger, scratches], -1), 0, 1)
    img = fieldkit.image("T_Prism_Surface", np.round(rgb * 31) / 31)
    img.file_format = "PNG"
    img.filepath_raw = str(out / "T_Prism_Surface.png")
    img.save()
    img.pack()
    img.filepath_raw = "//T_Prism_Surface.png"
    for f in img.packed_files:
        f.filepath = img.filepath_raw
    return img


def material(name, img, glass=False):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nd = m.node_tree
    bs = nd.nodes["Principled BSDF"]
    bs.location = (1080, 180)
    nd.nodes["Material Output"].location = (1450, 180)

    def plug(s, val):
        if isinstance(val, bpy.types.NodeSocket):
            nd.links.new(val, s)
        else:
            s.default_value = val

    def node(typ, label, x, y):
        k = nd.nodes.new("ShaderNode" + typ)
        k.location = (x, y)
        k.label = label
        return k

    def op(label, fn, a, b, x, y, c=None, clamp=False):
        k = node("Math", label, x, y)
        k.operation = fn
        k.use_clamp = clamp
        plug(k.inputs[0], a)
        plug(k.inputs[1], b)
        if c is not None:
            plug(k.inputs[2], c)
        return k.outputs[0]

    def blend(label, fn, k, a, b, x, y):
        t = node("MixRGB", label, x, y)
        t.blend_type = fn
        for i, v in enumerate((k, a, b)):
            plug(t.inputs[i], v)
        return t.outputs[0]

    def attr(name, y):
        t = node("VertexColor", name, -1420, y)
        t.layer_name = name
        return t.outputs[0]

    uv = node("TexImage", "Handling marks", -1430, 380)
    uv.image = img
    charts = node("UVMap", "Detail coordinates", -1660, 380)
    charts.uv_map = "Surface"
    plug(uv.inputs[0], charts.outputs[0])
    rgb = node("SeparateColor", "Wear, oil, cuts", -1100, 380)
    plug(rgb.inputs[0], uv.outputs[0])
    wear, oil, scratch = rgb.outputs[:3]
    height = op("Surface", "MULTIPLY_ADD", scratch, -0.64, 70, -480, oil)
    bump = node("Bump", "Microstructure", 690, -330)
    bump.inputs["Distance"].default_value = 0.009 if not glass else 0.0012
    bump.inputs["Strength"].default_value = 0.33
    plug(bump.inputs["Height"], height)
    plug(bs.inputs["Normal"], bump.outputs[0])
    if glass:
        for k, v in [
            ("Base Color", (0.70, 0.868, 0.966, 1)),
            ("Transmission Weight", 0.94),
            ("IOR", 1.47),
            ("Coat Weight", 0.58),
            ("Coat Roughness", 0.067),
            ("Coat Tint", (0.33, 0.64, 1, 1)),
            ("Thin Film Thickness", 395.0),
            ("Thin Film IOR", 1.34),
        ]:
            if k in bs.inputs:
                bs.inputs[k].default_value = v
        plug(bs.inputs["Roughness"], op("Oil film", "MULTIPLY_ADD", oil, 0.26, 335, 385, -0.066, True))
        return m
    coat = attr("Alloy", 850)
    spec = node("SeparateXYZ", "Metal and roughness", -1120, -70)
    params = node("UVMap", "Finish", -1400, -90)
    params.uv_map = "Response"
    plug(spec.inputs[0], params.outputs[0])
    metal, rough = spec.outputs[:2]
    contact = coat.node.outputs["Alpha"]
    abrasion = op("Nicks", "MULTIPLY_ADD", wear, 5, -840, 620, -2.36, True)
    rim = op("Edge wear", "MULTIPLY", contact, abrasion, -603, 645)
    cuts = op("Hairlines", "MULTIPLY", scratch, 0.59, -640, 342)
    chips = op("Exposed", "ADD", rim, cuts, -335, 564, clamp=True)
    grain = op("Mottling", "MULTIPLY_ADD", wear, 0.62, -662, 928, 0.694)
    coat = blend("Mottled coat", "MULTIPLY", 1, coat, grain, -338, 922)
    coat = blend("Exposed alloy", "MIX", chips, coat, (0.34, 0.307, 0.255, 1), 30, 792)
    plug(bs.inputs["Base Color"], coat)
    plug(bs.inputs["Metallic"], op("Raw metal", "MAXIMUM", metal, chips, 223, 445))
    var = op("Fingerprints", "MULTIPLY_ADD", oil, 0.54, -505, 38, -0.278)
    finish = op("Polished edge", "MULTIPLY_ADD", chips, -0.17, -193, 149, rough)
    plug(bs.inputs["Roughness"], op("Grain", "ADD", finish, var, 241, 172, clamp=True))
    return m


def paint(o, materials):
    mesh = o.data
    coords = np.array([v.co[:] for v in mesh.vertices])
    diffuse = np.empty((len(mesh.loops), 4), "f")
    response = np.empty((len(mesh.loops), 2), "f")
    uv = np.empty((len(mesh.loops), 2), "f")
    indices = np.empty(len(mesh.polygons), "i")
    ids = [int(mat.name[4:]) for mat in mesh.materials]
    for f in mesh.polygons:
        k = ids[f.material_index]
        col, metal, rough = SWATCH[k]
        i = slice(f.loop_start, f.loop_start + f.loop_total)
        points = coords[list(f.vertices)]
        axes = sorted(np.argsort(np.abs(f.normal[:]))[:2])
        uv[i] = points[:, axes] / (5.2 if k != LENS else 7.3) + [0.23, 0.47]
        width = f.area / max(0.001, np.linalg.norm(np.ptp(points, axis=0)))
        contact = (0.79 if k in (BLACK, 2, 3) else 0.39) * np.clip(1.1 - width * 8, 0, 1)
        if k == 2:
            # Scuffs are strongest on the raised corners of the ceramic cover.
            edge = np.max(np.abs(points[:, 1:] - [0, 4.52]), axis=1)
            contact = max(contact, 0.65 * np.clip((edge.mean() - 2.53) * 5, 0, 1))
        if k in (RUBBER, LINING):
            contact *= 0.09
        diffuse[i] = [*col, contact]
        response[i] = [metal, rough]
        indices[f.index] = int(k == LENS)
    mesh.color_attributes.new(name="Alloy", type="BYTE_COLOR", domain="CORNER").data.foreach_set(
        "color", diffuse.ravel()
    )
    mesh.uv_layers.new(name="Surface").data.foreach_set("uv", uv.ravel())
    mesh.uv_layers.new(name="Response").data.foreach_set("uv", response.ravel())
    mesh.uv_layers.active_index = 0
    mesh.materials.clear()
    for mat in materials:
        mesh.materials.append(mat)
    mesh.polygons.foreach_set("material_index", indices)
    mesh.update()
