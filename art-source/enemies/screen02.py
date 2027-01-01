"""Playback studio and calibrated range test. Render the saved rig and actions."""

import bpy, numpy as np, sys
from pathlib import Path
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import workshop as workshop, blkit as bk, rigkit

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[1]).resolve()
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.open_mainfile(filepath=str(Path(args[0]).resolve()))
scene = bpy.context.scene
rig = bpy.data.objects["Armature"]


def lighting(samples, size, floor=True):
    bk.studio(size, samples, (0.54, 0.522, 0.48), floor, sun=0, strength=0.51)
    scene.cycles.device = "CPU"
    scene.cycles.max_bounces = 4
    for pos, power, width, height, color in [
        ((167, -105, 242), 494000, 85, 80, (1, 0.881, 0.734)),
        ((-117, 121, 209), 448000, 72, 108, (0.841, 0.919, 1)),
        ((162, 117, 127), 172000, 60, 106, (0.82, 0.91, 1)),
        ((139, -11, 78), 24000, 62, 18, (1, 0.79, 0.64)),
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
        obj.rotation_euler = (
            (Vector((10, 0, 96)) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
        )


def pose(k, i):
    rigkit.play(rig, bpy.data.actions[k])
    scene.frame_set(i)


def shot(k, i, target, angle, width):
    pose(k, i)
    bk.camera(np.array(target) + np.array(angle) * 5, target, 50, width)
    bk.shot(out / (k + str(i) + ".png"))


if "poses" in args:
    lighting(4, (726, 570))
    shot("Revive", 32, (42, 15, 84), (66, 100, 14), 245)
    shot("Attack", 29, (40, 15, 84), (75, -100, 16), 250)
    shot("Walk", 10, (12, 10, 77), (100, -36, 12), 235)
    shot("Death", 47, (-49, 0, 48), (48, -100, 31), 263)
    shot("Idle", 40, (41, 0, 115), (100, -13, 6), 68)

if "film" in args:
    lighting(4, (720, 540))
    scene.render.use_persistent_data = True
    scene.cycles.max_bounces = 4
    n = 0
    for clip, begin, end, target, angle, width in [
        ("Idle", 20, 53, (30, 9, 116), (100, -31, 9), 103),
        ("Walk", 0, 32, (9, 5, 81), (100, -22, 13), 239),
        ("Run", 0, 18, (9, 5, 81), (100, -22, 13), 239),
        ("Revive", 0, 52, (43, 12, 83), (50, 100, 14), 251),
        ("Cancel", 0, 23, (43, 12, 83), (50, 100, 14), 251),
        ("Attack", 0, 56, (30, 13, 85), (91, -77, 14), 254),
    ]:
        for i in range(begin, end, 2):
            pose(clip, i)
            bk.camera(np.array(target) + np.array(angle) * 5, target, 50, width)
            name = out / ("%04d.png" % n)
            if not name.exists():
                bk.shot(name)
            n += 1

if "gun" in args:
    lighting(6, (860, 680))
    shot("Idle", 0, (51, -6, 67), (80, -132, 16), 219)
    shot("Aim", 32, (45, -6, 70), (75, -135, 14), 219)
    shot("Shot", 2, (50, -6, 65), (89, 134, 15), 226)
    shot("Reload", 30, (51, -6, 74), (85, -120, 12), 216)
    shot("Death", 47, (-54, 0, 85), (33, -155, 40), 264)

if "gun-film" in args:
    lighting(3, (640, 464))
    scene.render.use_persistent_data = True
    scene.cycles.max_bounces = 3
    n = 0
    for clip, begin, end, angle in [
        ("Idle", 20, 48, (78, -124, 14)),
        ("Walk", 0, 32, (104, -49, 19)),
        ("Run", 0, 18, (104, -49, 19)),
        ("Cover", 0, 20, (104, -49, 19)),
        ("Aim", 0, 32, (84, -136, 18)),
        ("Shot", 0, 12, (84, -136, 18)),
        ("Reload", 0, 54, (84, -136, 18)),
    ]:
        for i in range(begin, end, 2):
            pose(clip, i)
            target = np.array((45, -8, 68))
            bk.camera(target + np.array(angle) * 5, target, 50, 221)
            path = out / ("%04d.png" % n)
            if not path.exists():
                bk.shot(path)
            n += 1
