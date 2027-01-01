"""Show the mixed outfits in the same static poses as the contact test."""

import sys
from pathlib import Path
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import check_kit as ck
import blkit as bk
import portrait, kit

source, output = (Path(s).resolve() for s in sys.argv[sys.argv.index("--") + 1 :])
output.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(source))
arm = bpy.data.objects["Armature"]
arm.animation_data_clear()
portrait.studio((1120, 760), 16)
with bpy.data.libraries.load(str(HERE.parent / "weapons/rifle.blend")) as (data, dest):
    dest.materials = ["M_Field", "M_Ammo_Rifle"]
gun_arm, rifle = ck.import_fbx(HERE.parent / "export/rifle/SK_Rifle.fbx")
for ob in rifle:
    for m in ob.material_slots:
        m.material = bpy.data.materials[m.material.name.split(".")[0]]
for name, pose, gun in ck.samples():
    for ob in rifle:
        ob.hide_render = gun is None
    if gun is not None:
        gun_arm.matrix_world = gun
    if name not in ("crouch", "resting", "run", "dodge", "prone", "aim"):
        continue
    for code, prefix in [(kit.TRIAL, "trial-"), ("13113", "")]:
        if not prefix and name not in ("crouch", "resting"):
            continue
        for slot, state in zip(kit.SLOTS, map(int, code)):
            arm[slot] = state
        arm.update_tag()
        bpy.context.view_layer.update()
        for b in arm.pose.bones:
            b.matrix = pose[b.name] @ b.bone.matrix_local
            bpy.context.view_layer.update()
        for b in arm.pose.bones:
            assert max(abs(x) for r in b.matrix - pose[b.name] @ b.bone.matrix_local for x in r) < 0.001
        # Position the floor only for the illustration, without changing joint angles.
        deps = bpy.context.evaluated_depsgraph_get()
        vertices = [
            arm.matrix_world @ v.co
            for ob in bpy.context.scene.objects
            if ob.type == "MESH" and ob.parent == arm and not ob.hide_render
            for v in ob.evaluated_get(deps).data.vertices
        ]
        low = min(p.z for p in vertices)
        bpy.data.objects["floor"].location.z = low - 0.05
        center = Vector([(max(p[i] for p in vertices) + min(p[i] for p in vertices)) * 0.5 for i in range(3)])
        offset = Vector((255, -490, 92) if name in ("crouch", "run", "dodge") else (160, -490, 221))
        bk.camera(center + offset, center, ortho={"crouch": 264, "resting": 239, "prone": 258}.get(name, 325))
        if name == "aim":
            target = Vector((23, 9, 150))
            bk.camera(target + Vector((415, -327, 115)), target, ortho=155)
        bk.shot(str(output / f"{prefix}{name}.png"))
