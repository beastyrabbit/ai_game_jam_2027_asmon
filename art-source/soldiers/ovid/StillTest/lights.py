import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import bpy, source, root
import blkit as bk
import workshop, types
from mathutils import Vector


def views(label):
    from common import metal

    metal()
    sc = bpy.context.scene
    # Reuse the study's exact world and workshop without adding its props to the FBX.
    workshop.bk = types.SimpleNamespace(camera=bk.camera, shot=lambda path: None)
    workshop.test(root, False)
    fast = "quick" in sys.argv
    sc.render.resolution_x, sc.render.resolution_y = (
        (900, 900) if fast else (1800, 1800)
    )
    sc.cycles.samples = 6 if fast else 32
    sc.render.use_persistent_data = True
    sc.cycles.use_denoising = True
    sc.render.use_compositing = False
    ray = Vector((172, -116, 9)).normalized()
    for title, goal, d, lens in [
        ("body", (12, -13, 124), 200, 76),
        ("hand", (14, -29, 102), 50, 45),
        ("shoulder", (15, -17, 140), 50, 43),
    ]:
        target = Vector(goal)
        direction = (
            Vector((0.55, -0.835, 0.045)).normalized() if title == "hand" else ray
        )
        cam = bk.camera(target + direction * d, target, lens=lens)
        cam.data.dof.focus_distance = d
        cam.data.dof.aperture_fstop = 0.11 if d == 50 else 0.042
        bk.shot(root / (label + "-" + title + ".png"))


if __name__ == "__main__":
    source()
    views("source")
