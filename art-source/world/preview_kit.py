"""Locked reference camera and lighting for the courtyard states."""

import json
import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy
import common
import fixtures
import hoch
import kit
import machine
from forms import Part, polar
from mathutils import Vector

CAMERA = ((-6.86, -18.36, 1.65), (-6.25, 0, 5.1), 18.6)


DETAILS = {
    "treppe": ((-6.64, -13.29, 1.37), (-8.57, -10.7, 0.76), 34),
    "stuetze": ((-9.24, -11.89, 1.52), (-12.49, -12.58, 2.2), 27),
    "schutt": ((-6.33, -16.71, 2.32), (-2.44, -14, 0.61), 29),
}


def light(kind, loc, target, color, power, size):
    data = bpy.data.lights.new(kind, kind)
    data.energy, data.color = power, color
    if kind == "AREA":
        data.shape = "DISK"
        data.size = size
    else:
        data.angle = size
    obj = bpy.data.objects.new(kind, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = loc
    obj.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return obj


def lighting(scene, mats):
    world = bpy.data.worlds.new("Himmel")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.24, 0.35, 0.47, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.49
    scene.world = world
    light("SUN", (12, 2, 21), (0, 0, 0), (1, 0.75, 0.49), 7.5, 0.034)
    for name, position, target, color, power, reach, size in machine.lights():
        source = light("AREA", position, target, color, power, size)
        source.name = "Licht_" + name
        source.data.use_custom_distance = True
        source.data.cutoff_distance = reach
    # Backlight at the far end of each passage. Preview scenery only.
    mats["Sonne"] = common.material("Hintergrund", (1, 0.65, 0.32), emission=6)
    p = Part(0)
    for a in (60, 180):
        p.box("Sonne", polar(30, a, 4), (0.1, 9, 16), a)
    for a in (75, 285):
        p.box("Rille", polar(26, a, 9), (0.25, 10, 9), a)
        p.box("Rille", polar(25.8, a, 8), (0.09, 1, 0.04), a)
    for a in range(0, 360, 15):
        p.lathe("Rille", [(12, 20), (5.5, 21), (5.5, 21.5), (12, 20.5)], a - 7.5, a + 7.5, 6)
    for a in range(0, 360, 10):
        p.arc("Kante", 5.45, 5.53, 21, 21.32, a, a + 10, 5)
    for a in (60, 105):
        for i in (-6, -4, 1, 6):
            p.box("Rille", polar(16.5, a + i, 18.3), (10.9, 0.26, 0.23), a + i, -21)
    p.object("Lichthof", mats)
    fog = common.material("Staub", (0.6, 0.7, 0.8))
    nodes = fog.node_tree.nodes
    out = next(n for n in nodes if n.type == "OUTPUT_MATERIAL")
    nodes.remove(next(n for n in nodes if n.type == "BSDF_PRINCIPLED"))
    scatter = nodes.new("ShaderNodeVolumeScatter")
    scatter.inputs["Density"].default_value = 0.0038
    scatter.inputs["Color"].default_value = (0.58, 0.76, 0.87, 1)
    scatter.inputs["Anisotropy"].default_value = 0.38
    fog.node_tree.links.new(scatter.outputs[0], out.inputs["Volume"])
    p = Part(0)
    p.box("fog", (0, 0, 10), (53, 53, 24))
    p.object("Staub", {"fog": fog})


def render(scene, name, width, samples):
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.max_bounces = 5
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = width, round(width * 9 / 16)
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = name
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.render.use_stamp = False
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :]
    scene = common.reset()
    mats = kit.materials()
    parts = kit.create(hoch.KIT, mats)
    kit.place(parts, hoch.courtyard())
    lighting(scene, mats)
    fixtures.preview(json.loads((Path(common.EXPORT) / "hochkultur/hof.json").read_text()))
    cam = common.camera(scene, *CAMERA)
    for name in args[3:] or ["hof"]:
        eye, aim, lens = CAMERA if name == "hof" else DETAILS[name]
        cam.location = eye
        cam.rotation_euler = (Vector(aim) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
        cam.data.lens = lens
        render(scene, args[0].replace("{name}", name), int(args[1]), int(args[2]))
