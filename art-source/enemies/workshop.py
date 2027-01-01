"""Shared die, organic sweeps and tile stocks. Centimetres, X forward, Z up."""

from pathlib import Path
import sys
import bpy, bmesh
import numpy as np
from math import pi
from math import cos as cos, sin as sin

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent / "lib"), str(here.parent / "soldiers/helmet01")]
from meshkit import interp
import coating

rng = np.random.default_rng(7067)
A = np.asarray
X, Y, Z = np.eye(3)


def unit(a):
    return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-8)


# linear tint, roughness, metallic, texture span
stocks = {
    "Skin": ((0.268, 0.107, 0.06), 0.36, 0, 31),
    "Brass": ((0.78, 0.41, 0.145), 0.31, 0.84, 19),
    "Plate": ((0.112, 0.177, 0.173), 0.43, 0.68, 24),
    "Hide": ((0.129, 0.061, 0.034), 0.58, 0, 17),
    "Fold": ((0.037, 0.018, 0.012), 0.52, 0, 12),
    "Eye": ((0.013, 0.007, 0.004), 0.105, 0, 9),
    "Amber": ((1, 0.248, 0.007), 0.18, 0, 62),
    "Rubber": ((0.056, 0.044, 0.032), 0.59, 0, 8),
    "Wood": ((0.21, 0.074, 0.026), 0.42, 0, 28),
    "Shell": ((0.25, 0.25, 0.23), 0.36, 0.06, 47),
    "Membrane": ((0.18, 0.088, 0.045), 0.4, 0, 22),
    "Horn": ((0.45, 0.31, 0.17), 0.29, 0, 27),
}


def field(name):
    n = {
        "Skin": 512,
        "Plate": 256,
        "Shell": 384,
        "Amber": 192,
        "Eye": 48,
        "Fold": 64,
    }.get(name, 160)
    r = np.random.default_rng(923 + list(stocks).index(name))
    v, u = np.indices((n, n)) / n

    def noise(h, w):
        a, b = v * h, u * w
        i, j = a.astype(int), b.astype(int)
        f, g = a - i, b - j
        f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g)
        q = r.normal(size=(h, w))
        return (q[i, j] * (1 - g) + q[i, (j + 1) % w] * g) * (1 - f) + (
            q[(i + 1) % h, j] * (1 - g) + q[(i + 1) % h, (j + 1) % w] * g
        ) * f

    fog = noise(5, 7)
    fleck = noise(29, 31)
    grain = r.normal(size=fog.shape)
    pock = np.clip(-grain - 1.42, 0, 1)
    if name == "Skin":
        cell = noise(67, 63) + 0.25 * noise(112, 109)
        warts = np.maximum(0, cell - 0.19) ** 0.74
        thread = np.exp(
            -(((noise(13, 15) + 0.25 * fleck + 0.06 * cell) / 0.096) ** 2)
        ) * np.clip(0.65 + fog, 0, 1)
        h = 1.43 * warts - 0.41 * pock - 0.54 * thread + 0.085 * grain + 0.39 * fleck
        value = (
            0.68
            + 0.12 * fog
            + 0.084 * fleck
            - 0.19 * pock
            + 0.093 * cell
            - 0.25 * thread
        )
    elif name in ["Brass", "Plate"]:
        pits = np.clip(0.54 * fleck + 0.6 * fog + 0.45 * grain - 0.54, 0, 1)
        scuff = noise(81, 6) * np.clip(noise(5, 5) - 0.37, 0, 1)
        h = 0.07 * grain - 0.33 * pits - 0.39 * pock + 0.11 * scuff + 0.14 * fleck
        value = (
            0.76
            - 0.49 * pits
            + 0.046 * grain
            + 0.13 * scuff
            - 0.27 * pock
            + 0.084 * fog
        )
    elif name == "Amber":
        vein = np.exp(-(((fog + 0.31 * fleck + 0.065 * grain) / 0.15) ** 2))
        h = 0.073 * vein + 0.023 * grain
        value = np.clip(0.47 + 0.44 * vein + 0.113 * fog + 0.108 * fleck, 0.27, 0.99)
    elif name == "Wood":
        band = np.sin(2 * pi * (u * 16 + fog * 0.23 + fleck * 0.048))
        value = 0.68 + 0.13 * fog + 0.12 * band + 0.11 * noise(7, 74)
        h = 0.095 * band + 0.06 * grain
    elif name == "Rubber":
        rib = np.cos(2 * pi * v * 10)
        value = 0.57 + 0.18 * rib + 0.067 * grain
        h = 0.73 * rib + 0.06 * grain
    elif name in ("Shell", "Horn"):
        grainline = np.exp(
            -(((noise(10, 9) + 0.21 * fleck + 0.03 * grain) / 0.082) ** 2)
        ) * np.clip(-fog, 0, 1)
        h = 0.2 * fleck - 0.65 * grainline - 0.46 * pock + 0.05 * grain
        value = 0.71 + 0.135 * fog + 0.079 * fleck - 0.39 * grainline - 0.25 * pock
    elif name == "Eye":
        h = 0.003 * grain
        value = 0.78 + 0.12 * fog
    else:
        h = 0.12 * grain + 0.26 * fleck - 0.21 * pock
        value = 0.62 + 0.13 * fog + 0.07 * grain + 0.069 * fleck
    dx, dy = [(np.roll(h, 1, k) - np.roll(h, -1, k)) * 0.5 for k in (1, 0)]
    normal = unit(np.stack([dx, dy, np.ones_like(h)], -1))
    return np.clip(
        np.dstack(
            (
                normal[:, :, :2] * 0.5 + 0.5,
                value,
                stocks[name][1] + 0.045 * fog + 0.11 * pock,
            )
        ),
        0,
        1,
    )


def material(name, out):
    tint, rough, metal, _ = stocks[name]
    mat = bpy.data.materials.new("M_Mire_" + name)
    mat.use_nodes = True
    nd = mat.node_tree
    bs = nd.nodes["Principled BSDF"]
    bs.location = (440, 200)
    nd.nodes["Material Output"].location = (770, 180)
    link = nd.links.new

    def node(t, x, y):
        a = nd.nodes.new("ShaderNode" + t)
        a.location = (x, y)
        return a

    t = node("TexImage", -840, 120)
    t.image = coating.save(out, "T_Mire_" + name, field(name))
    sep = node("SeparateColor", -510, 30)
    link(t.outputs[0], sep.inputs[0])
    combine = node("CombineXYZ", -264, 31)
    for i in range(2):
        link(sep.outputs[i], combine.inputs[i])
    combine.inputs[2].default_value = 1
    nm = node("NormalMap", 15, 22)
    link(combine.outputs[0], nm.inputs["Color"])
    link(nm.outputs[0], bs.inputs["Normal"])
    link(t.outputs[1], bs.inputs["Roughness"])
    attr = node("VertexColor", -530, 340)
    attr.layer_name = "Wear"
    base = node("MixRGB", -10, 340)
    base.blend_type = "MULTIPLY"
    base.inputs[0].default_value = 1
    link(attr.outputs[0], base.inputs[1])
    link(sep.outputs[2], base.inputs[2])
    link(base.outputs[0], bs.inputs["Base Color"])
    bs.inputs["Metallic"].default_value = metal
    if name in ("Skin", "Amber", "Eye", "Membrane"):
        bs.inputs["Coat Weight"].default_value = 0.168 if name == "Skin" else 0.73
        bs.inputs["Coat Roughness"].default_value = 0.168 if name == "Skin" else 0.078
    if name == "Amber":
        link(base.outputs[0], bs.inputs["Emission Color"])
        bs.inputs["Emission Strength"].default_value = 2.6
    return mat


parts = []


def grid(key, mat, p, shade=1, tint=None):
    n, m = p.shape[:2]
    w = m - 1
    ids = np.arange(n * w).reshape(n, w)
    ids = np.c_[ids, ids[:, 0]]

    def cell(a):
        return np.stack((a[:-1, :-1], a[:-1, 1:], a[1:, 1:], a[1:, :-1]), axis=2)

    fs = cell(ids).reshape(-1, 4).tolist()
    length = np.linalg.norm(np.diff(p, axis=0), axis=-1).mean(axis=1)
    circum = np.linalg.norm(np.diff(p, axis=1), axis=-1).sum(axis=1).max()
    size = stocks[mat][3]
    a = np.linspace(0, max(1, round(circum / size)), m)
    b = np.cumsum(np.r_[0, length]) / size
    uv = np.stack(np.meshgrid(a, b), axis=-1) + rng.random(2)
    tex = cell(uv).reshape(-1, 2).tolist()
    for i in [0, -1]:
        fs.append(ids[i, :w].tolist())
        phi = np.arange(w) * 2 * pi / w
        tex.extend(np.stack([np.cos(phi), np.sin(phi)], 1) * 0.025 + 0.4)
    colors = (
        np.ones((n, m, 3))
        * (stocks[mat][0] if tint is None else tint)
        * A(shade)[..., None]
    )
    parts.append(
        (key, mat, p[:, :w].reshape(-1, 3), fs, tex, colors[:, :w].reshape(-1, 3))
    )


def sweep(key, mat, rows, m=10, n=None, guide=Y, shade=1, tint=None, rough=0):
    q = A(rows, float)
    if n:
        q = interp(q, np.linspace(0, 1, n))
    c = q[:, :3]
    tangent = unit(np.gradient(c, axis=0))
    side = unit(np.cross(tangent, guide))
    assert np.min(np.linalg.norm(side, axis=1)) > 0.9, (key, rows)
    face = np.cross(side, tangent)
    phi = np.linspace(0, 2 * pi, m + 1)[None, :, None]
    off = side[:, None] * np.cos(phi) * np.maximum(0.01, q[:, None, 3:4]) + face[
        :, None
    ] * np.sin(phi) * np.maximum(0.01, q[:, None, -1:])
    wav = np.sin(3 * phi + np.arange(len(q))[:, None, None] * 1.62)
    grid(
        key,
        mat,
        c[:, None] + off * (1 + rough * wav),
        shade * (0.965 + 0.035 * wav[:, :, 0]),
        tint,
    )


def oval(k, mat, c, r, m=12, n=7, shade=1, tint=None, power=1, rough=0):
    a, b = np.meshgrid(np.linspace(0, 2 * pi, m + 1), np.linspace(-1.51, 1.51, n))
    p = np.stack([np.cos(a) * np.cos(b), np.sin(a) * np.cos(b), np.sin(b)], -1)
    p = np.sign(p) * np.abs(p) ** power
    var = np.sin(5 * a + 3 * b) * np.cos(8 * b - a)
    grid(
        k,
        mat,
        c + p * r * (1 + rough * var[..., None]),
        shade * (0.9 + 0.08 * np.sin(b) + rough * var * 2),
        tint,
    )


def rod(k, mat, a, b, r, m=10, **kw):
    d = unit(A(b) - a)
    sweep(k, mat, [(*a, r), (*b, r)], m, guide=Y if abs(d[1]) < 0.9 else Z, **kw)


def mesh(name, output, finish=material):
    verts = []
    faces = []
    uv = []
    colors = []
    idx = []
    binding = {}
    mats = list(dict.fromkeys(x[1] for x in parts))
    for k, mat, p, fs, tex, c in parts:
        b = len(verts)
        binding.setdefault(k, []).extend(range(b, b + len(p)))
        verts.extend(p.tolist())
        faces.extend([[b + j for j in f] for f in fs])
        uv.extend(tex)
        colors.extend(c.tolist())
        idx.extend([mats.index(mat)] * len(fs))
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    for mat in mats:
        me.materials.append(finish(mat, output))
    me.polygons.foreach_set("material_index", np.array(idx, "i"))
    me.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    me.uv_layers.new(name="Stock").data.foreach_set("uv", np.array(uv, "f").ravel())
    mask = np.ones((len(verts), 4), "f")
    mask[:, :3] = np.clip(colors, 0, 1)
    me.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", mask.ravel())
    assert not me.validate()
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(me)
    bm.free()
    me.update()
    me.set_sharp_from_angle(angle=0.89)
    ob = bpy.data.objects.new("SK_" + name, me)
    bpy.context.scene.collection.objects.link(ob)
    for k, vs in binding.items():
        ob.vertex_groups.new(name=k).add(vs, 1, "REPLACE")
    return ob
