"""Lighting shared by the test pieces and action photos."""

import sys
from pathlib import Path
import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import workshop as w, blkit as bk, rigkit


def show(out, label, center, size, angle=-0.31, up=0.126, wide=False):
    scene = bpy.context.scene
    probe = label == "probe"
    fast = "quick" in sys.argv
    res = (920, 790) if wide else (800, 870)
    bk.studio(
        res if fast else tuple(int(x * 1.65) for x in res),
        6 if fast else 14,
        (0.78, 0.685, 0.613),
        not probe,
        sun=0,
        strength=0.62,
    )
    scene.cycles.device = "CPU"
    for pos, power, width, height, color in [
        ((151, -96, 251), 421000, 116, 76, (1, 0.87, 0.73)),
        ((-100, 103, 198), 378000, 97, 48, (0.86, 0.94, 1)),
        ((139, 117, 127), 149000, 52, 98, (0.79, 0.88, 1)),
        ((153, 7, 82), 27600, 43, 20, (1, 0.75, 0.56)),
    ]:
        area = bpy.data.lights.new("Box", "AREA")
        area.shape = "RECTANGLE"
        area.energy = power
        area.size = width
        area.size_y = height
        area.color = color
        ob = bpy.data.objects.new("Box", area)
        scene.collection.objects.link(ob)
        ob.location = pos
        ob.rotation_euler = (
            (Vector(center) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
        )
    bk.camera(w.A(center) + w.A([400, angle * 400, up * 400]), center, 50, size)
    bk.shot(out / (label + ".png"))


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :]
    out = Path(args[0]).resolve()
    bpy.ops.wm.open_mainfile(filepath=str(out / (out.name + ".blend")))
    arm = bpy.data.objects["Armature"]
    clip = args[1]
    rigkit.play(arm, bpy.data.actions[clip])
    bpy.context.scene.frame_set(int(args[2]))
    if out.name == "Shepherd":
        if clip == "Revive":
            show(out, clip, (31, 18, 80), 214, 1.81, 0.22, True)
        else:
            show(out, clip, (0, 7, 82), 184)
