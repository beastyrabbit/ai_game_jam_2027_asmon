"""Lighted chevron and three etched bars from the game's 4x sight picture."""

import bpy
import math
from mathutils import Vector


def attach(o, center):
    scene = bpy.context.scene
    parts = []
    me = bpy.data.meshes.new("Projected field")
    points = [
        (-6.75, 2.1 * math.cos(-j * math.tau / 64), center.z + 2.1 * math.sin(-j * math.tau / 64))
        for j in range(64)
    ]
    me.from_pydata(points, [], [list(range(len(points)))])
    plane = bpy.data.objects.new("Projected field", me)
    scene.collection.objects.link(plane)
    mat = bpy.data.materials.new("M_PrismField")
    mat.use_nodes = True
    me.materials.append(mat)
    parts.append(plane)
    for idx, (color, strength) in enumerate([((0.008, 0.005, 0.004, 1), 0.47), ((1, 0.009, 0.001, 1), 3.7)]):
        mat = bpy.data.materials.new("Chevron" if idx else "Etching")
        mat.use_nodes = True
        nd = mat.node_tree
        light = nd.nodes.new("ShaderNodeEmission")
        light.inputs[0].default_value = color
        light.inputs[1].default_value = strength
        nd.links.new(light.outputs[0], nd.nodes["Material Output"].inputs[0])

        def shape(profile):
            me = bpy.data.meshes.new("Sight picture")
            me.from_pydata(
                [center + Vector((-0.003 * idx, y * 0.0056, z * 0.0056)) for y, z in profile],
                [],
                [list(range(len(profile)))],
            )
            ob = bpy.data.objects.new("Sight picture", me)
            scene.collection.objects.link(ob)
            me.materials.append(mat)
            parts.append(ob)

        if not idx:
            shape([(-1.6, -40), (1.6, -40), (1.6, -190), (-1.6, -190)])
            for j, lenx in enumerate((34, 26, 18)):
                z = -70 - j * 40
                shape([(-lenx, z + 1.6), (lenx, z + 1.6), (lenx, z - 1.6), (-lenx, z - 1.6)])
        else:
            shape([(-23, -17), (0, 4), (23, -17), (19, -22), (0, -5), (-19, -22)])

    bpy.ops.object.select_all(action="DESELECT")
    for item in parts + [o]:
        item.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.join()
