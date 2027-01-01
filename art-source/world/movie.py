"""Silent 12-second real-time camera hold. One full render per frame."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import common
import kit
import hoch
from preview_kit import CAMERA, lighting

args = sys.argv[sys.argv.index("--") + 1 :]
directory, width, quality, end = args
scene = common.reset()
mats = kit.materials()
parts = kit.create(hoch.KIT, mats)
kit.place(parts, hoch.courtyard())
lighting(scene, mats)
common.camera(scene, CAMERA[0], (-6.25, 0, 6.52), 17.8)
scene.render.engine = "BLENDER_EEVEE"
scene.eevee.taa_render_samples = int(quality)
scene.render.resolution_x = int(width)
scene.render.resolution_y = int(width) * 9 // 16
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.compression = 15
scene.render.filepath = os.path.join(directory, "hof-")
scene.view_settings.look = "AgX - Medium High Contrast"
scene.frame_end = int(end)
scene.render.use_stamp = False
bpy.ops.render.render(animation=True)
