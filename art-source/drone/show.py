"""Flight camera, delivery close-up and front view, in centimetres."""

import bpy, sys
from pathlib import Path
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
import blkit as bk, rigkit

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
bpy.ops.wm.open_mainfile(filepath=str(out / "Rescue.blend"))
scene = bpy.context.scene
quick = "quick" in sys.argv
bk.studio(
    (960, 680) if quick else (1680, 1190),
    12 if quick else 52,
    (0.13, 0.14, 0.18),
    floor=True,
    sun=0,
    strength=0.62,
)
scene.cycles.max_bounces = 8
scene.cycles.transmission_bounces = 6
for pos, target, power, width, height, color in [
    ((-42, 39, 89), (0, 0, 20), 52300, 46, 54, (1, 0.84, 0.69)),
    ((51, -47, 62), (0, 0, 17), 106000, 56, 13, (1, 0.63, 0.31)),
    ((-35, -63, 42), (0, 0, 16), 39700, 20, 47, (0.68, 0.78, 1)),
    ((35, 19, 77), (0, 0, 24), 33500, 58, 8, (1, 0.86, 0.69)),
    ((-59, 13, 16), (-18, 0, 8), 8870, 22, 25, (1, 0.83, 0.68)),
]:
    area = bpy.data.lights.new("Softbox", "AREA")
    area.shape = "RECTANGLE"
    area.energy = power
    area.size = width
    area.size_y = height
    area.color = color
    o = bpy.data.objects.new("Light", area)
    scene.collection.objects.link(o)
    o.location = pos
    o.rotation_euler = (V(target) - V(pos)).to_track_quat("-Z", "Y").to_euler()
arm = bpy.data.objects["Armature"]
if "movie" in sys.argv:
    scene.render.resolution_x, scene.render.resolution_y = 896, 560
    scene.render.use_persistent_data = False
    scene.render.use_motion_blur = True
    scene.render.motion_blur_shutter = 0.72
    scene.cycles.samples = 5
    for act, pos, target, lens in [
        ("Hover", (-118, -6, 86), (0, 0, 24), 57),
        ("Bank", (-118, -6, 86), (0, 0, 24), 57),
        ("Land", (-93, -62, 56), (0, 0, 18), 48),
        ("Serum", (-65, -42, 33), (-18, 0, 12.5), 44),
    ]:
        clip = bpy.data.actions["I6_" + act]
        rigkit.play(arm, clip)
        scene.frame_start = 0
        scene.frame_end = int(clip.frame_range[1]) - 1
        scene.render.filepath = str(out / act / "frame")
        bk.camera(pos, target, lens)
        bpy.ops.render.render(animation=True)
for name, act, frame, pos, target, lens in (
    []
    if "movie" in sys.argv
    else [
        ("flight", "Hover", 0, (-116, -6, 86), (0, 0, 24), 57),
        ("aid", "Serum", 45, (-65, -42, 33), (-18, 0, 12.5), 44),
        ("front", "Bank", 13, (88, 79, 71), (0, 0, 24), 51),
    ]
):
    rigkit.play(arm, bpy.data.actions["I6_" + act])
    scene.frame_set(frame)
    bk.camera(pos, target, lens)
    bk.shot(str(out / (name + ".png")))
