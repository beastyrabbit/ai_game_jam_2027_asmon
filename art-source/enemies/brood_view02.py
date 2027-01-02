"""Render reference animals at a common angle and normalized studio size."""

from pathlib import Path
import bpy, sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from carapace02 import studio, picture

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[1]).resolve()
for name, file, scale in [
    ("Runner", here / "Runner02.blend", 1),
    ("Mater", Path(args[0]), 0.124),
]:
    bpy.ops.wm.open_mainfile(filepath=str(file))
    sc = bpy.context.scene
    arm = bpy.data.objects["Armature"]
    arm.animation_data_clear()
    for b in arm.pose.bones:
        b.matrix_basis.identity()
    arm.scale = [scale] * 3
    arm.location = (51, 0, 0) if name == "Mater" else (0, 0, 0)
    sc.frame_set(0)
    studio(7, (656, 478))
    sc.cycles.transparent_max_bounces = 12
    picture(
        "Runner",
        (0, 0, 58 if name == "Mater" else 83),
        302,
        out / (name + ".png"),
        (487, 576, 292),
    )
