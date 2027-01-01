"""Blender side: meshes, skeleton, previews. Runs inside Blender 5.2."""
import math
import os

import bpy
import numpy as np
from mathutils import Matrix, Vector

from meshkit import chart_uv

CLAY = {0: (0.60, 0.55, 0.47), 1: (0.17, 0.12, 0.085), 2: (0.035, 0.035, 0.04), 3: (1.0, 0.42, 0.03), 4: (0.01, 0.01, 0.012),
        5: (0.45, 0.47, 0.33), 6: (0.33, 0.26, 0.18), 7: (0.16, 0.20, 0.03), 8: (0.45, 0.30, 0.05), 9: (0.13, 0.09, 0.065)}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.unit_settings.system = "METRIC"
    s.unit_settings.scale_length = 0.01
    s.unit_settings.length_unit = "CENTIMETERS"
    s.render.fps = 30
    return s


def clay_materials():
    out = []
    for k, c in CLAY.items():
        m = bpy.data.materials.new(f"clay{k}")
        m.use_nodes = True
        b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (*c, 1)
        b.inputs["Roughness"].default_value = 0.15 if k == 4 else 0.35 if k == 2 else 0.7
        if k == 3:
            b.inputs["Emission Color"].default_value = (1, 0.35, 0.02, 1)
            b.inputs["Emission Strength"].default_value = 1.2
        out.append(m)
    return out


def arrays(pieces, rects=None):
    """Merge pieces into vertex, face, uv, chart-material and weight arrays."""
    vs, fs, uvs, mats, base, W = [], [], [], [], 0, {}
    for p in pieces:
        a, b = p.P.shape[:2]
        f = p.chart.faces()
        if p.mirrored:
            f = f[:, ::-1]
        vs.append(p.P.reshape(-1, 3))
        uv = chart_uv(p.chart, rects[p.chart.name]) if rects else p.chart.uv
        uvs.append(uv.reshape(-1, 2)[f.reshape(-1)])
        fs.append(f + base)
        mats.append(np.full(len(f), p.chart.mat))
        for k, w in p.weights.items():
            W.setdefault(k, []).append((base, w.reshape(-1)))
        base += a * b
    return np.concatenate(vs), np.concatenate(fs), np.concatenate(uvs), np.concatenate(mats), W


def to_object(name, pieces, materials, rects=None, by_mat=True, angle=42.0):
    v, f, uv, mat, W = arrays(pieces, rects)
    uv = uv.reshape(-1, 4, 2)
    # welded grid tips give triangles; fully collapsed faces are dropped
    key = np.round(v, 4)
    faces, luv, fm = [], [], []
    for q, t, m in zip(f, uv, mat):
        idx, seen = [], set()
        for i in range(4):
            k = tuple(key[q[i]])
            if k not in seen:
                seen.add(k)
                idx.append(i)
        if len(idx) < 3:
            continue
        tri = v[q[idx]]
        ar = np.linalg.norm(np.cross(tri[1] - tri[0], tri[2] - tri[0]))
        if len(idx) == 4:
            ar += np.linalg.norm(np.cross(tri[2] - tri[0], tri[3] - tri[0]))
        if ar < 1e-4:
            continue
        faces.append([int(q[i]) for i in idx])
        luv.extend(t[i] for i in idx)
        fm.append(int(m) if by_mat else 0)
    me = bpy.data.meshes.new(name)
    me.from_pydata(v.tolist(), [], faces)
    lay = me.uv_layers.new(name="UVMap")
    lay.data.foreach_set("uv", np.asarray(luv, np.float32).reshape(-1))
    for m in materials:
        me.materials.append(m)
    me.polygons.foreach_set("material_index", fm)
    me.polygons.foreach_set("use_smooth", [True] * len(faces))
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    for k, lst in W.items():
        g = ob.vertex_groups.new(name=k)
        for b0, w in lst:
            for val in np.unique(np.round(w, 3)):
                if val > 0.002:
                    g.add((np.where(np.abs(w - val) < 0.0006)[0] + b0).tolist(), float(val), "REPLACE")
    # merge tube seams and grid tips so shading is continuous
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(me)
    dl = bm.verts.layers.deform.active
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.002)
    bmesh.ops.delete(bm, geom=[x for x in bm.verts if not x.link_faces], context="VERTS")
    bm.to_mesh(me)
    bm.free()
    me.set_sharp_from_angle(angle=math.radians(angle))
    me.update()
    return ob


def tris(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


# ---------------------------------------------------------------- previews
def studio(res=(900, 700), samples=24, bg=(0.62, 0.62, 0.62), floor=True, engine="CYCLES", sun=3.2, strength=0.55):
    s = bpy.context.scene
    s.render.engine = engine
    s.render.resolution_x, s.render.resolution_y = res
    s.render.image_settings.file_format = "PNG"
    s.view_settings.view_transform = "AgX"
    s.view_settings.look = "AgX - Medium High Contrast"
    if engine == "CYCLES":
        s.cycles.samples = samples
        s.cycles.use_denoising = True
        s.cycles.max_bounces = 4
        try:
            pr = bpy.context.preferences.addons["cycles"].preferences
            pr.compute_device_type = "METAL"
            pr.get_devices()
            for d in pr.devices:
                d.use = d.type == "METAL"
            s.cycles.device = "GPU"
        except Exception as e:  # CPU works too, only slower
            print("GPU not used:", e)
    w = bpy.data.worlds.new("w")
    s.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (*bg, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = strength
    for nm, rot, e, col, ang in [("key", (48, 8, 35), sun, (1, 0.95, 0.86), 4), ("rim", (62, 0, 205), sun * 0.55, (0.75, 0.87, 1), 10)]:
        l = bpy.data.lights.new(nm, "SUN")
        l.energy, l.color, l.angle = e, col, math.radians(ang)
        o = bpy.data.objects.new(nm, l)
        o.rotation_euler = [math.radians(a) for a in rot]
        s.collection.objects.link(o)
    if floor:
        me = bpy.data.meshes.new("floor")
        k = 30000
        me.from_pydata([(-k, -k, 0), (k, -k, 0), (k, k, 0), (-k, k, 0)], [], [(0, 1, 2, 3)])
        o = bpy.data.objects.new("floor", me)
        m = bpy.data.materials.new("floor")
        m.use_nodes = True
        m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*[c * 0.55 for c in bg], 1)
        m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.9
        me.materials.append(m)
        s.collection.objects.link(o)


def camera(loc, target, lens=50, ortho=None):
    s = bpy.context.scene
    c = s.camera
    if c is None:
        d = bpy.data.cameras.new("cam")
        c = bpy.data.objects.new("cam", d)
        s.collection.objects.link(c)
        s.camera = c
    c.data.clip_end = 100000
    c.data.clip_start = 1
    c.data.lens = lens
    c.data.type = "ORTHO" if ortho else "PERSP"
    if ortho:
        c.data.ortho_scale = ortho
    c.location = loc
    c.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return c


def shot(path):
    s = bpy.context.scene
    s.render.filepath = os.path.abspath(path)
    bpy.ops.render.render(write_still=True)


def sheet(paths, out, cols=2):
    """Join equally sized PNGs into one image."""
    ims = []
    for p in paths:
        im = bpy.data.images.load(os.path.abspath(p))
        w, h = im.size
        a = np.empty(w * h * 4, np.float32)
        im.pixels.foreach_get(a)
        ims.append(a.reshape(h, w, 4)[::-1])
    while len(ims) % cols:
        ims.append(np.ones_like(ims[0]))
    rows = [np.concatenate(ims[i:i + cols], 1) for i in range(0, len(ims), cols)]
    A = np.concatenate(rows, 0)[::-1]
    im = bpy.data.images.new("sheet", A.shape[1], A.shape[0])
    im.pixels.foreach_set(A.astype(np.float32).reshape(-1))
    im.filepath_raw = os.path.abspath(out)
    im.file_format = "PNG"
    im.save()
