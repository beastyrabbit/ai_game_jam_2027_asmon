"""Identical neutral lighting for both helmet studies."""

import bpy
import blkit as bk
from mathutils import Vector


def studio(scene, target, quick):
    size = (900, 820) if quick else (1280, 1160)
    bk.studio(size, 12 if quick else 40, (0.31, 0.31, 0.31), strength=0.48, floor=False, sun=0)
    world = scene.world.node_tree
    camera = world.nodes.new("ShaderNodeLightPath")
    mix = world.nodes.new("ShaderNodeMixShader")
    bg = world.nodes.new("ShaderNodeBackground")
    bg.inputs[0].default_value = (0.105, 0.105, 0.105, 1)
    world.links.new(camera.outputs["Is Camera Ray"], mix.inputs[0])
    world.links.new(world.nodes["Background"].outputs[0], mix.inputs[1])
    world.links.new(bg.outputs[0], mix.inputs[2])
    world.links.new(mix.outputs[0], world.nodes["World Output"].inputs[0])
    for pos, power, w, h in [
        ((39, -52, 65), 71000, 59, 48),
        ((59, 48, 13), 36000, 25, 65),
        ((-56, 20, 45), 96000, 70, 23),
        ((-32, -62, 0), 22000, 11, 45),
        ((37, -12, -30), 7300, 35, 22),
    ]:
        data = bpy.data.lights.new("Softbox", "AREA")
        data.shape = "RECTANGLE"
        data.energy = power
        data.size = w
        data.size_y = h
        lamp = bpy.data.objects.new("Softbox", data)
        scene.collection.objects.link(lamp)
        lamp.location = target + Vector(pos)
        lamp.rotation_euler = (target - lamp.location).to_track_quat("-Z", "Y").to_euler()
