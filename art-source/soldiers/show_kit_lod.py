"""Player distance comparison. Args: wardrobe.blend modules output_dir [previous.blend]."""

import math
import sys
from pathlib import Path
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib")]
import blkit as bk, portrait, kit
from check_ground import import_fbx

source, root, output, *original = [Path(p).resolve() for p in sys.argv[sys.argv.index("--") + 1 :]]
output.mkdir(parents=True, exist_ok=True)
views = [
    (kit.TRIAL, "front", (1, -0.44, 0.13)),
    (kit.TRIAL, "back", (-1, 0.43, 0.21)),
    ("11111", "front", (1, -0.44, 0.13)),
    ("22222", "front", (1, -0.44, 0.13)),
    ("33333", "front", (1, -0.44, 0.13)),
]
for mode, path in [("source", original[0] if original else source), ("near", source)]:
    bpy.ops.wm.open_mainfile(filepath=str(path))
    scene = bpy.context.scene
    arm = scene.objects["Armature"]
    arm.animation_data_clear()
    if mode == "near":
        for ob in list(scene.objects):
            bpy.data.objects.remove(ob, do_unlink=True)
    portrait.studio((1920, 1080), 16)
    # Centre crop without changing projection or pixel density.
    scene.render.use_border = scene.render.use_crop_to_border = True
    scene.render.border_min_x, scene.render.border_max_x = 0.34375, 0.65625
    scene.render.border_min_y, scene.render.border_max_y = 0.075, 0.925
    bpy.data.materials["M_Health"].node_tree.nodes["Fill"].outputs[0].default_value = 0.67
    for code, view, offset in views:
        if mode == "source":
            for slot, i in zip(kit.SLOTS, code):
                arm[slot] = int(i)
            arm.update_tag()
        else:
            for name in kit.outfit(code):
                _, (part,) = import_fbx(root / f"SK_Spare_{name}.fbx")
                for m in part.material_slots:
                    m.material = bpy.data.materials[m.material.name.split(".")[0]]
        bpy.context.view_layer.update()
        target = Vector((0, 0, 97))
        cam = bk.camera(
            target + Vector(offset).normalized() * 300, target, lens=18 / math.tan(math.radians(40))
        )
        assert abs(math.degrees(cam.data.angle_x) - 80) < 0.001
        bk.shot(str(output / f"{code}-{view}-{mode}.png"))
        if mode == "near":
            for ob in list(scene.objects):
                if ob.type == "ARMATURE" or (ob.type == "MESH" and ob.name != "floor"):
                    bpy.data.objects.remove(ob, do_unlink=True)
