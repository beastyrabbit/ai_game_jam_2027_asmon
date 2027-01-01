"""Static studies of the particle meshes and southern landmark."""

import bpy, sys
from math import sin, cos, tau, pi
from random import Random
from pathlib import Path
from mathutils import Vector as V

src = Path(__file__).resolve().parent
docs = src.parents[1] / "_bmad-output/pflanzen"
scene = bpy.context.scene


def link(name, data):
    ob = bpy.data.objects.new(name, data)
    scene.collection.objects.link(ob)
    return ob


exec((src / "render.py").read_text().split('if "evening" in sys.argv')[0])
for ob in list(scene.objects):
    if ob.type == "LIGHT":
        ob.hide_render = True
sun((0.62, 0.49, -0.55), 4.8, (1, 0.68, 0.39))
sun((-0.36, -0.87, -0.25), 8, (1, 0.55, 0.25))
scene.world.color = (0.32, 0.26, 0.34)
scene.render.resolution_x = 1400
scene.render.resolution_y = 550
scene.cycles.samples = 6


def shot(title):
    scene.render.filepath = str(docs / "bilder" / (title + ".png"))
    bpy.ops.render.render(write_still=True)


if "air" in sys.argv:
    scene.objects["SM_Luft_Haut"].rotation_euler.z = -1.24
    f = scene.objects["SM_Luft_Faden"]
    f.location.x = 14
    f.rotation_euler.x = 0.9
    for i in range(7):
        o = link("Spore", scene.objects["SM_Luft_Spore_LOD0"].data)
        o.location = (26 + i * 2, 0, (3 * i) % 8 - 4)
        o.scale = (2.6,) * 3
    camera((0, -140, 17), (0, 0, 0), 100)
    shot("Luft")
elif "fall" in sys.argv:
    models = []
    exec((src / "evening.py").read_text())
else:
    exec((src / "landmark_view.py").read_text())
