"""Close light test in a workshop, built from original shapes in centimetres."""

import bpy
from mathutils import Vector as V
import blkit as bk


def test(out, fast):
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = (
        (1152, 768) if fast else (2160, 1440)
    )
    sc.cycles.samples = 8 if fast else 42
    sc.world.node_tree.nodes["Background"].inputs[1].default_value = 0.117
    for o in sc.objects:
        if o.type == "LIGHT":
            o.hide_render = True

    def material(name, col, metal=0, emit=0):
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        t = m.node_tree
        b = t.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (*col, 1)
        b.inputs["Roughness"].default_value = 0.5
        b.inputs["Metallic"].default_value = metal
        if emit:
            b.inputs["Emission Color"].default_value = (*col, 1)
            b.inputs["Emission Strength"].default_value = emit
        else:
            coord = t.nodes.new("ShaderNodeTexCoord")
            noise = t.nodes.new("ShaderNodeTexNoise")
            noise.inputs["Scale"].default_value = 0.26
            noise.inputs["Detail"].default_value = 5
            t.links.new(coord.outputs["Object"], noise.inputs["Vector"])
            bump = t.nodes.new("ShaderNodeBump")
            bump.inputs["Distance"].default_value = 0.153
            t.links.new(noise.outputs["Fac"], bump.inputs["Height"])
            t.links.new(bump.outputs[0], b.inputs["Normal"])
        return m

    iron = material("Blued iron", (0.045, 0.066, 0.073), 0.72)
    slab = material("Slate", (0.098, 0.119, 0.125))
    paint = material("Worn green", (0.088, 0.133, 0.107), 0.38)
    brass = material("Latch", (0.325, 0.167, 0.044), 0.69)
    amber = material("Hot coil", (1, 0.23, 0.043), 0, 11)
    blue = material("Yard", (0.42, 0.64, 0.92), 0, 1.76)

    def box(pos, span, m, bevel=0.6):
        x, y, z = span
        v = [
            (a * x / 2, b * y / 2, c * z / 2)
            for c in (-1, 1)
            for a, b in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
        ]
        me = bpy.data.meshes.new("Workshop")
        me.from_pydata(
            v,
            [],
            [(3, 2, 1, 0), (4, 5, 6, 7)]
            + [(i, (i + 1) % 4, (i + 1) % 4 + 4, i + 4) for i in range(4)],
        )
        me.materials.append(m)
        o = bpy.data.objects.new("Workshop", me)
        sc.collection.objects.link(o)
        o.location = pos
        if bevel:
            mod = o.modifiers.new("Edge", "BEVEL")
            mod.width = bevel
            mod.segments = 2
        return o

    def pipe(pos, r, h, m):
        bpy.ops.mesh.primitive_cylinder_add(
            vertices=24, radius=r, depth=h, location=pos
        )
        o = bpy.context.object
        o.data.materials.append(m)
        return o

    box((-308, 45, 144), (12, 850, 338), slab)
    box((-30, 0, -6), (850, 1040, 12), slab)
    for y in range(-260, 440, 64):
        box((-292, y, 142), (9, 60, 292), iron)
        box((-285, y, 145), (9, 54, 279), paint)
        for z in (60, 142, 234):
            box((-279, y, z), (8, 52, 5), iron)
    for y in (-40, 39, 117, 166, 231, 347):
        box((-240, y, 149), (37, 19, 306), slab, 2.4)
        box((-218, y, 149), (8, 13, 306), iron, 1.3)
        for z in (47, 221):
            box((-222, y, z), (29, 27, 19), iron, 2.1)
            box((-206, y, z), (6, 19, 3), brass)
    for y in (-17, 6, 20, 127, 145, 192, 206, 293):
        pipe((-222, y, 148), 4.3, 314, iron if y % 2 else brass)
        for z in (94, 104, 224):
            pipe((-222, y, z), 5.2, 3.6, iron)
    for y in (58, 82, 106, 259, 283, 307):
        box((-258, y, 185), (4, 18, 123), blue)
        for z in (143, 160, 197, 228):
            box((-254, y, z), (8, 24, 3), iron)
    for y in (-4, 180):
        box((-128, y, 82), (72, 132, 9), iron, 1.4)
        box((-128, y, 79), (75, 134, 2), brass)
        box((-128, y, 47), (59, 122, 61), paint)
        for z in (31, 49, 67):
            box((-96, y, z), (5, 112, 15), iron)
            box((-91, y, z), (5, 22, 3), brass)
        for i in range(5):
            cy = y - 52 + i * 12
            h = 17 + (i * 17) % 19
            pipe((-131, cy, 87 + h / 2), 5, h, iron)
            pipe((-131, cy, 87 + h), 5.7, 2, brass)
            pipe((-131, cy, 91 + h), 2.65, 7, paint)
        box((-145, y + 36, 104), (45, 42, 35), paint, 2)
        box((-121, y + 36, 107), (4, 37, 8), iron)
        for i in range(4):
            box((-118, y + 25 + i * 6, 107), (2, 2, 2), amber)
        for z in (147, 193):
            box((-192, y + 26, z), (13, 56, 10), iron)
            box((-184, y + 26, z - 2), (4, 47, 3), amber)
            for i in range(-2, 3):
                box((-181, y + 26 + i * 9, z - 2), (1, 1, 5), iron)

    def area(pos, goal, size, power, col):
        l = bpy.data.lights.new("Strip", "AREA")
        l.shape = "DISK"
        l.energy = power
        l.color = col
        l.size = size
        ob = bpy.data.objects.new("Strip", l)
        sc.collection.objects.link(ob)
        ob.location = pos
        ob.rotation_euler = (V(goal) - V(pos)).to_track_quat("-Z", "Y").to_euler()

    area((51, -162, 201), (0, 0, 113), 15, 329000, (1, 0.785, 0.53))
    area((-109, 137, 205), (0, 0, 135), 64, 268000, (0.56, 0.728, 1))
    area((143, 33, 145), (0, 0, 126), 95, 46000, (0.7, 0.795, 1))
    area((-117, -21, 229), (-182, 60, 90), 84, 159000, (0.36, 0.62, 0.92))
    for y in (22, 201):
        area((-173, y, 147), (-118, y, 91), 22, 27500, (1, 0.25, 0.054))
    target = V((12, -16, 123))
    cam = bk.camera((184, -132, 132), target, lens=62)
    cam.data.dof.use_dof = True
    cam.data.dof.focus_distance = (cam.location - target).length
    # In a centimetre scene Blender's physical aperture must be scaled to scene units.
    cam.data.dof.aperture_fstop = 0.042
    sc.view_settings.exposure = -0.14
    bk.shot(out / "workshop.png")
