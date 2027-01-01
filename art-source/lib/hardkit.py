"""Hard-surface building blocks for weapons and gear. Runs inside Blender.

Shapes are side profiles (x forward, z up) extruded to a width, with cut-outs
and bevels. Every part keeps its own name so moving pieces stay separate.
"""

import math

import bmesh
import bpy

CREAM, STEEL, DARK, RED, EDGE, GLASS = range(6)
COLORS = {
    CREAM: (0.56, 0.47, 0.36),
    STEEL: (0.16, 0.145, 0.13),
    DARK: (0.045, 0.042, 0.04),
    RED: (0.33, 0.045, 0.03),
    EDGE: (0.28, 0.26, 0.22),
    GLASS: (0.008, 0.009, 0.013),
}


def materials(grey=False):
    out = []
    for k, c in COLORS.items():
        m = bpy.data.materials.new(f"part{k}")
        m.use_nodes = True
        b = m.node_tree.nodes["Principled BSDF"]
        g = {CREAM: 0.50, STEEL: 0.27, DARK: 0.12, RED: 0.36, EDGE: 0.33, GLASS: 0.45}[k]
        b.inputs["Base Color"].default_value = ((g, g, g) if grey else c) + (1,)
        b.inputs["Roughness"].default_value = 0.55
        out.append(m)
    return out


def _mesh(name, bm, mat):
    me = bpy.data.meshes.new(name)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    o["mat"] = mat
    return o


def prism(name, prof, width, mat, y=0.0, taper=1.0):
    """prof: (x, z) outline. taper narrows the width towards the top of the outline."""
    bm = bmesh.new()
    z0, z1 = min(p[1] for p in prof), max(p[1] for p in prof)
    L, R = [], []
    for x, z in prof:
        w = width / 2 * (1 + (taper - 1) * (z - z0) / max(z1 - z0, 1e-6))
        L.append(bm.verts.new((x, y + w, z)))
        R.append(bm.verts.new((x, y - w, z)))
    bm.faces.new(L)
    bm.faces.new(R[::-1])
    for i in range(len(L)):
        j = (i + 1) % len(L)
        bm.faces.new((L[j], L[i], R[i], R[j]))
    return _mesh(name, bm, mat)


def box(name, x0, x1, z0, z1, width, mat, y=0.0, cut=0.0):
    """Box with clipped corners in the side view."""
    c = cut
    prof = (
        [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
        if not c
        else [
            (x0 + c, z0),
            (x1 - c, z0),
            (x1, z0 + c),
            (x1, z1 - c),
            (x1 - c, z1),
            (x0 + c, z1),
            (x0, z1 - c),
            (x0, z0 + c),
        ]
    )
    return prism(name, prof, width, mat, y)


def bar(name, x0, x1, z, r, mat, sides=8, y=0.0, r1=None):
    """Round or faceted bar along x."""
    bm = bmesh.new()
    rings = []
    for x, rr in ((x0, r), (x1, r1 or r)):
        rings.append(
            [
                bm.verts.new((x, y + rr * math.cos(a), z + rr * math.sin(a)))
                for a in (math.tau * (i + 0.5) / sides for i in range(sides))
            ]
        )
    bm.faces.new(rings[0])
    bm.faces.new(rings[1][::-1])
    for i in range(sides):
        j = (i + 1) % sides
        bm.faces.new((rings[0][j], rings[0][i], rings[1][i], rings[1][j]))
    return _mesh(name, bm, mat)


def _apply(o, m):
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.modifier_apply(modifier=m.name)


def cut(o, *tools):
    for t in tools:
        m = o.modifiers.new("cut", "BOOLEAN")
        m.operation, m.object, m.solver = "DIFFERENCE", t, "EXACT"
        _apply(o, m)
        bpy.data.objects.remove(t)
    return o


def bevel(o, w=0.25, seg=1):
    m = o.modifiers.new("bevel", "BEVEL")
    m.width, m.segments, m.limit_method, m.angle_limit = w, seg, "ANGLE", math.radians(28)
    m.harden_normals = False
    _apply(o, m)
    return o


def finish(name, parts, mats):
    """Join parts to one object; each keeps its material."""
    for o in parts:
        o.data.materials.clear()
        o.data.materials.append(mats[o["mat"]])
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    if len(parts) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = o.data.name = name
    o.data.polygons.foreach_set("use_smooth", [True] * len(o.data.polygons))
    o.data.set_sharp_from_angle(angle=math.radians(30))
    return o
