"""Small control pictures of the gray rooms: plan, cut and player views. For checking only."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy

import build_graybox
import common

out = os.path.join(common.NOTES, "pruefbilder")
scene = common.reset()
_, markers, groups = build_graybox.build_objects()
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.light = "STUDIO"
scene.display.shading.color_type = "MATERIAL"
scene.display.shading.show_cavity = True
scene.display.shading.show_shadows = True
scene.render.image_settings.file_format = "WEBP"
scene.render.image_settings.quality = 80
scene.render.use_stamp = False
mat = common.material("M_Mensch", (0.9, 0.1, 0.1))
for i, (x, y, z) in enumerate([(-38, 58, 0), (-16, 37, 0), (4, 38, 0), (-3, -3, 0), (17, 9, 6), (-40, 2, 0), (-60, 0, -6), (-34, -18, -26)]):
    v = [(x + a * 0.25, y + b * 0.25, z + c * 1.8) for c in (0, 1) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    common.mesh_object(f"mensch{i}", v, build_graybox.FACES, [mat])


def show(name, loc, target, lens=20, ortho=None, hide=(), size=(1280, 720)):
    for zone, (obj, _) in groups.items():
        obj.hide_render = any(h in zone for h in hide)
    common.camera(scene, loc, target, lens, ortho)
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.filepath = os.path.join(out, name + ".webp")
    bpy.ops.render.render(write_still=True)


show("grau-plan-oben", (-28, 32, 100), (-28, 32.01, 0), ortho=128, hide=("_decke", "nest"), size=(1280, 1280))
show("grau-plan-nest", (-38, -18, 60), (-38, -17.99, -20), ortho=92, hide=("decke", "raum", "vorplatz", "sperre", "letzte", "tuer", "rueckweg", "bodenplatte"), size=(1280, 720))
r = lambda a, d, z: (d * math.cos(math.radians(a)), d * math.sin(math.radians(a)), z)
show("grau-hof", r(262, 21, 2.3), (0, 3, 4.5), 18, hide=("sperre",))
show("grau-hof-eingang", r(60, 23, 2.0), (-12, 0, 2), 18)
show("grau-halle1", (-38, 66, 2), (-37, 40, 4), 20, hide=("tuer",))
show("grau-hoehle", (-44, -18, -24), (-22, -18, -19), 16)
