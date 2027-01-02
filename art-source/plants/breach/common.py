"""One 8 m square in metres. Blender 5.3 headless, see the accompanying sample notes."""

import random
import sys
from functools import lru_cache
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector as V

src = Path(__file__).parent
args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0]).resolve()
assets = root / "assets"
draft = "draft" in args
rng = random.Random(926)
R = rng.uniform
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.samples = 3 if draft else 12
sc.cycles.max_bounces = 4
sc.cycles.use_denoising = True
sc.render.use_persistent_data = True
sc.render.resolution_percentage = 100
sc.render.resolution_x, sc.render.resolution_y = (800, 500) if draft else (1440, 900)
sc.view_settings.look = "AgX - Medium High Contrast"
sc.world = bpy.data.worlds.new("Lichtung")
sc.world.use_nodes = True


def node(name, *inputs):
    n = nt.nodes.new("ShaderNode" + name)
    for i, x in enumerate(inputs):
        if isinstance(x, bpy.types.NodeSocket):
            nt.links.new(x, n.inputs[i])
        else:
            n.inputs[i].default_value = x
    return n


def tex(name, raw=False):
    a = node("TexImage")
    a.image = bpy.data.images.load(str(assets / name), check_existing=True)
    if raw:
        a.image.colorspace_settings.name = "Non-Color"
    elif name.endswith("_ACTR.png"):
        a.image.alpha_mode = "CHANNEL_PACKED"
    return a


nt = sc.world.node_tree
env = node("TexEnvironment")
env.image = bpy.data.images.load(str(assets / "forest_grove_hdri.hdr"))
nt.links.new(env.outputs[0], nt.nodes["Background"].inputs[0])
nt.nodes["Background"].inputs[1].default_value = 0.85


def material(
    key,
    c=(1, 1, 1),
    rough=0.68,
    metal=0,
    scan=None,
    baked=False,
    trans=0,
    scale=48,
    bump=0.001,
):
    global nt
    m = bpy.data.materials.new(key)
    m.use_nodes = True
    nt = m.node_tree
    bs = nt.nodes["Principled BSDF"]

    def setin(k, v):
        if isinstance(v, bpy.types.NodeSocket):
            nt.links.new(v, bs.inputs[k])
        else:
            bs.inputs[k].default_value = v

    pos = node("TexCoord").outputs["Object"]

    def turbulence(rate):
        n = node("TexNoise", pos)
        n.inputs["Scale"].default_value = rate
        n.inputs["Detail"].default_value = 5
        n.inputs["Roughness"].default_value = 0.64
        return n.outputs[0]

    grain = turbulence(scale)
    mult = node(
        "MixRGB", grain, (*(v * 0.37 for v in c), 1), (*(v * 1.52 for v in c), 1)
    ).outputs[0]
    if baked:
        data = tex(key + "_ACTR.png", True)
        data.image.alpha_mode = "CHANNEL_PACKED"
        channels = node("SeparateColor", data.outputs[0])
        occ = node("MixRGB", 1, tex(key + "_Color.png").outputs[0], channels.outputs[0])
        occ.blend_type = "MULTIPLY"
        rgb = occ.outputs[0]
        dx = node("SeparateXYZ", tex(key + "_NormalDX.png", True).outputs[0])
        green = node("Math", 1, dx.outputs[1])
        green.operation = "SUBTRACT"
        norm = node("CombineXYZ", dx.outputs[0], green.outputs[0], dx.outputs[2])
        setin("Normal", node("NormalMap", 0.82, norm.outputs[0]).outputs[0])
        rough = data.outputs[1]
    elif scan:

        def box(channel, raw):
            t = tex(scan + "_" + channel + ".jpg", raw)
            t.projection = "BOX"
            t.projection_blend = 0.28
            nt.links.new(pos, t.inputs[0])
            return t.outputs[0]

        rgb = box("Diffuse", False)
        setin("Normal", node("Bump", 0.74, bump, box("Displacement", True)).outputs[0])
    else:
        rgb = node(
            "MixRGB", turbulence(scale * 0.21), (0.29, 0.25, 0.19, 1), (1, 1, 0.95, 1)
        ).outputs[0]
        setin("Normal", node("Bump", 0.53, bump, turbulence(scale * 6)).outputs[0])
    dye = node("MixRGB", 1, rgb, mult)
    dye.blend_type = "MULTIPLY"
    col = dye.outputs[0]
    setin(0, col)
    setin("Roughness", rough)
    setin("Metallic", metal)
    if trans:
        f = trans
        if baked:
            inv = node("Math", 1, channels.outputs[2])
            inv.operation = "SUBTRACT"
            w = node("Math", trans, inv.outputs[0])
            w.operation = "MULTIPLY"
            f = w.outputs[0]
        nt.links.new(
            node(
                "MixShader", f, bs.outputs[0], node("BsdfTranslucent", col).outputs[0]
            ).outputs[0],
            nt.nodes["Material Output"].inputs[0],
        )
    return m


def obj(name, data):
    o = bpy.data.objects.new(name, data)
    sc.collection.objects.link(o)
    return o


sun = obj("Streiflicht", bpy.data.lights.new("Morgen", "SUN"))
sun.data.energy = 2.45
sun.data.color = (1, 0.79, 0.55)
sun.data.angle = 0.13
sun.rotation_euler = V((0.7, 0.32, -0.79)).to_track_quat("-Z", "Y").to_euler()


def mesh(name, verts, faces, mat, uv=None, smooth=True):
    me = bpy.data.meshes.new(name)
    v = np.asarray(verts, "f").reshape(-1, 3)
    assert np.isfinite(v).all(), name
    f = np.asarray(faces, "i")
    me.vertices.add(len(v))
    me.vertices.foreach_set("co", v.ravel())
    me.loops.add(f.size)
    me.loops.foreach_set("vertex_index", f.ravel())
    me.polygons.add(len(f))
    me.polygons.foreach_set("loop_start", np.arange(len(f), dtype="i") * f.shape[1])
    me.polygons.foreach_set("use_smooth", np.full(len(f), smooth))
    me.update(calc_edges=True)
    if uv is not None:
        me.uv_layers.new().data.foreach_set(
            "uv", np.asarray(uv, "f").reshape(-1, 2)[f.ravel()].ravel()
        )
    me.materials.append(mat)
    return obj(name, me)


def grid(a, b):
    return np.meshgrid(
        np.linspace(0, 1, a + 1, dtype="f"), np.linspace(0, 1, b + 1, dtype="f")
    )


def xyz(x, y, z):
    return np.stack(np.broadcast_arrays(x, y, z), axis=-1)


def patch(name, p, m, u, v, keep=None, reverse=False):
    rows, cols = p.shape[:2]
    k = np.arange(rows * cols, dtype="i").reshape(rows, cols)[:-1, :-1]
    if keep is not None:
        k = k[keep[:-1, :-1]]
    f = k.reshape(-1, 1) + np.array([0, 1, cols + 1, cols])
    return mesh(name, p, f[:, ::-1] if reverse else f, m, np.stack((u, v), axis=-1))


@lru_cache(None)
def raster(key):
    return np.load(assets / (key + ".npy"), mmap_mode="r")


def height(key, u, v):
    a = raster(key)
    return a[
        np.int32(np.clip(1 - v, 0, 1) * (len(a) - 1)),
        np.int32(np.clip(u, 0, 1) * (len(a) - 1)),
    ]


def ground(x, y):
    return height("Boden", x / 8 + 0.5, y / 8 + 0.5)


def rod(name, pts, r, m, steps=8):
    a = bpy.data.curves.new(name, "CURVE")
    a.dimensions = "3D"
    a.bevel_depth = r
    a.bevel_resolution = steps // 4
    a.use_fill_caps = True
    s = a.splines.new("POLY")
    s.points.add(len(pts) - 1)
    for p, q in zip(s.points, pts):
        p.co = (*q[:3], 1)
        if len(q) == 4:
            p.radius = q[3]
    a.materials.append(m)
    return obj(name, a)


@lru_cache(None)
def pebble(m, seed):
    rr = random.Random(seed)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3)
    o = bpy.context.object
    aggregate = m.get("aggregate", False)
    cuts = [
        (
            V((rr.uniform(-1, 1), rr.uniform(-1, 1), rr.uniform(-1, 1))).normalized(),
            rr.uniform(0.44, 0.9),
        )
        for _ in range(13)
    ]
    for v in o.data.vertices:
        if aggregate:
            # Fracture planes, with just enough grain to catch glancing light.
            v.co *= min(
                1, min(offset / max(0.001, v.co.dot(normal)) for normal, offset in cuts)
            ) * rr.uniform(0.94, 1.05)
        else:
            v.co *= rr.uniform(0.9, 1.09)
    o.data.materials.append(m)
    for face in o.data.polygons:
        face.use_smooth = not aggregate
    data = o.data
    bpy.data.objects.remove(o, do_unlink=True)
    return data


def rock(p, size, m):
    o = obj(m.name, pebble(m, rng.randrange(9)))
    o.location = p
    o.scale = size
    o.rotation_euler = (R(-0.26, 0.26), R(-0.4, 0.4), R(0, 6.28))
    return o
