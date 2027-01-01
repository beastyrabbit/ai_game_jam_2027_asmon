"""Render reimported armour at one LOD. Args: wardrobe.blend modules output_dir level."""

import sys
from pathlib import Path
import bpy

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib")]
import blkit as bk, portrait, kit
from check_ground import import_fbx

source, root, output, level = sys.argv[sys.argv.index("--") + 1 :]
root, output = Path(root).resolve(), Path(output).resolve()
output.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(Path(source).resolve()))
for ob in list(bpy.context.scene.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
portrait.studio((760, 1152), 16)
for kind, parts in [
    ("trial", kit.outfit(kit.TRIAL)),
    *((k, [k + "_" + s for s in kit.SLOTS]) for k in kit.SETS[1:]),
]:
    for name in parts:
        suffix = "_LOD" + level if level != "0" else ""
        arm, (part,) = import_fbx(root / f"SK_Spare_{name}{suffix}.fbx")
        for m in part.material_slots:
            m.material = bpy.data.materials[m.material.name.split(".")[0]]
    bk.camera((515, -179, 119), (0, 0, 97), ortho=213)
    bk.shot(str(output / f"{kind}-lod{level}.png"))
    for ob in list(bpy.context.scene.objects):
        if ob.type == "ARMATURE" or (ob.type == "MESH" and ob.name != "floor"):
            bpy.data.objects.remove(ob, do_unlink=True)
