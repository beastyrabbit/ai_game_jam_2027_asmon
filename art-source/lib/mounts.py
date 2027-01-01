"""Paired contact frames. Blender uses cm, +X forward, +Y left, +Z up."""

import math
import bpy
from mathutils import Matrix

# Underside of a fore-end rib and inner edge of the rubber butt pad on SK_Rifle.
FORE = Matrix.Translation((29.54, 0, -1.37))
BUTT = Matrix.Translation((-30.7814, 2.10, 2.775))
# First contact on the right pauldron, with 0.4 mm clearance.
SHOULDER = Matrix.Translation((14.653, -24.641, 151.875)) @ Matrix.Rotation(math.radians(55), 4, "Z")


def rifle():
    return {"Grip_R": ("root", Matrix.Identity(4)), "Foregrip_L": ("root", FORE), "Stock": ("root", BUTT)}


def spare(transforms, prop):
    # Reuse the comparison pose only to recover hand offsets. The actual rifle
    # has a deeper fore-end than study 01, so the support glove sits lower.
    support = Matrix.Translation((0, 0, -1.5)) @ prop.inverted() @ transforms["hand_l"]
    return {
        "Weapon_R": ("hand_r", transforms["hand_r"].inverted() @ prop),
        "Palm_L": ("hand_l", support.inverted() @ FORE),
        "Shoulder_R": ("clavicle_r", SHOULDER),
    }


def attach(arm, frames):
    """Keep helpers outside FBX. Supply Unreal frames independent of imported bone roll."""
    flip = Matrix.Diagonal((1, -1, 1, 1))
    result = {}
    for name, (parent, ref) in frames.items():
        bone = arm.data.bones[parent]
        ob = bpy.data.objects.new(name, None)
        bpy.context.scene.collection.objects.link(ob)
        ob.empty_display_type = "ARROWS"
        ob.empty_display_size = 3
        ob.show_in_front = ob.show_name = True
        ob.parent, ob.parent_type, ob.parent_bone = arm, "BONE", parent
        # Blender parents to the tail, whereas the bone frame starts at the head.
        ob.matrix_basis = Matrix.Translation((0, -bone.length, 0)) @ bone.matrix_local.inverted() @ ref
        ue = flip @ ref @ flip
        q = ue.to_quaternion()
        result[name] = {
            "bone": parent,
            "position_cm": [round(x, 5) for x in ue.translation],
            "rotation_xyzw": [round(x, 8) for x in (q.x, q.y, q.z, q.w)],
        }
    return {"ue_reference_sockets": result}
