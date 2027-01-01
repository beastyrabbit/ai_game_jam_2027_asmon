"""Orthographic study, eye level detail and the original family preview camera."""

import bpy, sys
from pathlib import Path
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "lib"))
import blkit as bk

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
whole = (out / "Porter02.blend").exists()
bpy.ops.wm.open_mainfile(
    filepath=str(out / ("Porter02.blend" if whole else "PorterFront.blend"))
)
scene = bpy.context.scene
quick = "quick" in sys.argv
bk.studio(
    (904, 648) if quick else (1674, 1200),
    9 if quick else 42,
    (0.55, 0.53, 0.51),
    True,
    sun=0,
    strength=0.62,
)
for pos, target, power, width, height, color in [
    *(
        [
            ((-518, 416, 235), (-95, 0, 118), 2130000, 261, 283, (1, 0.89, 0.77)),
            ((26, 495, 59), (5, 175, 69), 630000, 309, 94, (0.86, 0.89, 1)),
        ]
        if whole
        else []
    ),
    ((508, -316, 546), (152, 0, 124), 3890000, 321, 312, (1, 0.86, 0.72)),
    ((-160, 163, 422), (100, 0, 160), 3880000, 320, 111, (1, 0.78, 0.54)),
    ((306, 385, 230), (135, 60, 152), 1240000, 130, 243, (0.66, 0.82, 1)),
    ((442, 12, 69), (176, 0, 75), 366000, 158, 74, (1, 0.81, 0.63)),
]:
    area = bpy.data.lights.new("Box", "AREA")
    area.shape = "RECTANGLE"
    area.energy = power
    area.size = width
    area.size_y = height
    area.color = color
    obj = bpy.data.objects.new("Box", area)
    scene.collection.objects.link(obj)
    obj.location = pos
    obj.rotation_euler = (V(target) - V(pos)).to_track_quat("-Z", "Y").to_euler()
if "film" in sys.argv:
    scene.render.resolution_x, scene.render.resolution_y = 896, 504
    scene.render.use_persistent_data = True
    scene.cycles.samples = 6
    scene.cycles.max_bounces = 2
    bk.camera((638, 198, 103), (175, 65, 99), 45)
    frames = out / "film"
    frames.mkdir(exist_ok=True)
    if whole:
        import rigkit

        arm = bpy.data.objects["Armature"]
        index = 0
        for action, pos, focus, lens, sequence in [
            ("Walk", (740, 821, 305), (0, 0, 131), 44, list(range(0, 28, 2)) * 3),
            ("Snap", (561, 58, 79), (166, 0, 87), 43, range(27)),
            ("RamStuck", (-810, 387, 360), (-116, 0, 162), 43, range(0, 55, 2)),
        ]:
            rigkit.play(arm, bpy.data.actions[action])
            bk.camera(pos, focus, lens)
            for f in sequence:
                scene.frame_set(f)
                bk.shot(frames / f"{index:03}.png")
                index += 1
        assert index == 97
    for i in range(52 if "foot-only" in sys.argv else 0, 0 if whole else 72):
        if i == 52:
            bk.camera((568, 341, 87), (190, 118, 62), 46)
        scene.frame_set(i * 2)
        bk.shot(frames / f"{i:03}.png")

for name, pos, focus, lens, ortho, f in (
    []
    if "film" in sys.argv
    else [
        ("front", (915, 0, 142), (0, 0, 142), 50, 514, 0),
        ("old", (824.1, 647.8, 373.1), (0, 0, 123), 44, None, 0),
        ("side", (0, 970, 136), (0, 0, 136), 50, 640, 0),
        ("rear", (-915, 0, 142), (0, 0, 142), 50, 514, 0),
        ("back", (-716, 491, 457), (-51, 0, 126), 45, None, 0),
        ("top", (0, 0, 962), (0, 0, 120), 50, 756, 0),
        ("detail", (535, 82, 111), (185, 0, 110), 43, None, 25),
    ]
    if whole
    else [
        ("front", (915, 0, 142), (119, 0, 142), 50, 459, 0),
        ("detail", (514, 89, 116), (181, 0, 119), 44, None, 25),
        ("old", (824.1, 647.8, 373.1), (0, 0, 123), 44, None, 0),
        ("foot", (564, 424, 138), (160, 129, 91), 45, None, 0),
        ("blink", (393, -9, 73), (197, 0, 68), 53, None, 8),
    ]
):
    scene.render.resolution_x, scene.render.resolution_y = (
        (1180, 800) if name == "old" else (904, 648) if quick else (1674, 1200)
    )
    scene.frame_set(f)
    bk.camera(pos, focus, lens, ortho)
    bk.shot(out / (name + ".png"))
