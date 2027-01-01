"""Build and preview static world kits from local coordinates."""

import math

import bpy
import common
import finish
import machine
from forms import Part
from mathutils import Matrix

PALETTE = {
    "Keramik": ((0.82, 0.75, 0.61), 0.74, 0.0, 0),
    "Stein": ((0.095, 0.108, 0.12), 0.84, 0.0, 0),
    "Kante": ((0.52, 0.38, 0.20), 0.59, 0.68, 0),
    "Licht": ((0.29, 1, 0.76), 0.2, 0.25, 6.0),
    "Harz": ((0.40, 0.147, 0.024), 0.19, 0.38, 0),
    "Glas": ((0.019, 0.044, 0.058), 0.135, 0.66, 0),
    "Rille": ((0.063, 0.075, 0.075), 0.81, 0.0, 0),
    "Erde": ((0.09, 0.07, 0.04), 0.84, 0, 0),
    "Altmetall": ((0.23, 0.14, 0.065), 0.42, 0.65, 0),
    "Splitterglas": ((0.04, 0.085, 0.12), 0.29, 0.53, 0),
    "Bruchkern": ((0.25, 0.19, 0.13), 0.89, 0, 0),
}


def materials(palette=PALETTE):
    result = {}
    for key, (color, rough, metal, glow) in palette.items():
        m = common.material("M_" + key, color, rough, metal, glow)
        result[key] = m
        if glow or key in finish.RECIPES:
            continue
        tree = m.node_tree
        bs = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")

        def node(kind, tree=tree):
            return tree.nodes.new("ShaderNode" + kind)

        link = tree.links.new
        coord = node("TexCoord")
        noise = node("TexNoise")
        noise.inputs["Scale"].default_value = 1.25
        noise.inputs["Detail"].default_value = 7
        noise.inputs["Roughness"].default_value = 0.73
        link(coord.outputs["Object"], noise.inputs["Vector"])
        ramp = node("ValToRGB")
        a, b = ramp.color_ramp.elements
        a.position, b.position = 0.21, 0.82
        a.color, b.color = (*[v * 0.46 for v in color], 1), (*[v * 1.29 for v in color], 1)
        link(noise.outputs["Fac"], ramp.inputs[0])
        link(ramp.outputs[0], bs.inputs["Base Color"])
        bump = node("Bump")
        bump.inputs["Strength"].default_value = 0.32
        bump.inputs["Distance"].default_value = 0.016 if key == "Stein" else 0.005
        link(noise.outputs["Fac"], bump.inputs["Height"])
        link(bump.outputs[0], bs.inputs["Normal"])
        gloss = node("MapRange")
        # The underside of the floor module is also the ceiling in the living quarters.
        low, high = (0.90, 1.10) if key in ("Kante", "Rille") else (0.55, 1.25)
        for i, v in enumerate((0.34, 0.7, rough * low, rough * high)):
            gloss.inputs[i + 1].default_value = v
        link(noise.outputs["Fac"], gloss.inputs[0])
        link(gloss.outputs[0], bs.inputs["Roughness"])
    if palette is PALETTE:
        finish.apply(result)
    return result


def pose(pos, angles):
    # Outer tilt must be shared by every sector of a floating ring.
    x, y, z = [math.radians(a) for a in angles]
    return (
        Matrix.Translation(pos)
        @ Matrix.Rotation(y, 4, "Y")
        @ Matrix.Rotation(z, 4, "Z")
        @ Matrix.Rotation(x, 4, "X")
    )


def create(kit, mats, lod=0):
    parts = {}
    for name, builder in kit.items():
        p = Part(lod)
        builder(p)
        obj = p.object(name + "_source" + str(lod), mats)
        obj.hide_render = True
        obj.hide_set(True)
        parts[name] = (obj, p.hulls)
    return parts


def place(parts, layout):
    objects = []
    for name, pos, angles in layout:
        obj = bpy.data.objects.new(name, parts[name][0].data)
        bpy.context.scene.collection.objects.link(obj)
        obj.rotation_mode = "XZY"
        obj.matrix_world = pose(pos, angles)
        objects.append((name, obj))
    machine.animate(objects)
