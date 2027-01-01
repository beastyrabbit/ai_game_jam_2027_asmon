"""Shared surface set of the beetle family: layout, textures, material."""
import os

import bpy
import numpy as np

import blkit as bk
import texkit
from meshkit import pack

# Extra bodies add their charts here so the whole family shares one image set.
SIZE = 2048


def layout(charts, size=SIZE):
    rects, scale = pack(charts, size, pad=10)
    used = sum(r[2] * r[3] for r in rects.values())
    print(f"ATLAS {size}px  {scale:.2f} texel/cm  {used * 100:.0f}% used  {len(charts)} charts")
    return rects, scale


def _image(name, A, color):
    h, w = A.shape[:2]
    im = bpy.data.images.new(name, w, h, alpha=False)
    im.colorspace_settings.name = "sRGB" if color else "Non-Color"
    px = np.ones((h, w, 4), np.float32)
    px[..., :3] = A
    im.pixels.foreach_set(px.reshape(-1))
    im.update()
    return im


def save_image(im, path):
    im.filepath_raw = os.path.abspath(path)
    im.file_format = "PNG"
    im.save()


def bake_ao(B, rects, size=1024, samples=48):
    """Contact shadows from the whole body onto the one placement that owns each chart."""
    seen, own, rest = set(), [], []
    for p in B.pieces:
        (rest if p.chart.name in seen or p.mirrored else own).append(p)
        seen.add(p.chart.name)
    m = bpy.data.materials.new("ao")
    m.use_nodes = True
    im = bpy.data.images.new("ao", size, size, alpha=False, float_buffer=True)
    im.colorspace_settings.name = "Non-Color"
    im.generated_color = (1, 1, 1, 1)
    nd = m.node_tree.nodes.new("ShaderNodeTexImage")
    nd.image = im
    m.node_tree.nodes.active = nd
    a = bk.to_object("ao_own", own, [m], rects, by_mat=False)
    b = bk.to_object("ao_rest", rest, [m], rects, by_mat=False)
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.samples = samples
    w = s.world or bpy.data.worlds.new("aow")
    s.world = w
    w.light_settings.distance = 45.0
    bpy.ops.object.select_all(action="DESELECT")
    a.select_set(True)
    bpy.context.view_layer.objects.active = a
    bpy.ops.object.bake(type="AO", margin=6)
    A = np.empty(size * size * 4, np.float32)
    im.pixels.foreach_get(A)
    for o in (a, b):
        bpy.data.objects.remove(o)
    bpy.data.images.remove(im)
    return np.clip(A.reshape(size, size, 4)[..., 0], 0, 1)


def _blur(a):
    p = np.pad(a, 1, mode="edge")
    return (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:] + 2 * p[1:-1, 1:-1]) / 6


def textures(B, rects, scale, size=SIZE, ao=True):
    charts = list(B.charts.values())
    col, nor, ore = texkit.render_atlas(charts, rects, scale, size)
    if ao:
        o = _blur(bake_ao(B, rects, size // 2))
        o = np.repeat(np.repeat(o, 2, 0), 2, 1)[:size, :size]
        for c in charts:  # teeth and claws share one chart, so deep shadows must not stick to all of them
            if c.name in ("tooth", "claw", "toe_plate"):
                x, y, w, h, _ = (np.array(rects[c.name]) * size).astype(int)
                sl = (slice(max(y - 4, 0), y + h + 5), slice(max(x - 4, 0), x + w + 5))
                o[sl] = np.maximum(o[sl], 0.8)
        ore[..., 0] = o
        # a little contact shadow in the paint keeps plates readable from afar
        k = (0.64 + 0.36 * np.clip(o * 1.15, 0, 1))[..., None]
        col = col * (k + (1 - k) * np.array([0.10, 0.04, 0.0]))
    return {"D": _image("beetle_D", col, True), "N": _image("beetle_N", nor, False), "ORE": _image("beetle_ORE", ore, False)}


def material(im, glow=3.6, tint=None, name="M_Beetle"):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t = m.node_tree
    N, L = t.nodes, t.links
    b = N["Principled BSDF"]

    def tex(i):
        n = N.new("ShaderNodeTexImage")
        n.image = i
        return n

    d, n, o = tex(im["D"]), tex(im["N"]), tex(im["ORE"])
    nm = N.new("ShaderNodeNormalMap")
    L.new(n.outputs[0], nm.inputs["Color"])
    L.new(nm.outputs[0], b.inputs["Normal"])
    L.new(d.outputs[0], b.inputs["Base Color"])
    sp = N.new("ShaderNodeSeparateColor")
    L.new(o.outputs[0], sp.inputs[0])
    L.new(sp.outputs[1], b.inputs["Roughness"])
    L.new(d.outputs[0], b.inputs["Emission Color"])
    mu = N.new("ShaderNodeMath")
    mu.operation = "MULTIPLY"
    mu.inputs[1].default_value = glow
    L.new(sp.outputs[2], mu.inputs[0])
    L.new(mu.outputs[0], b.inputs["Emission Strength"])
    return m
