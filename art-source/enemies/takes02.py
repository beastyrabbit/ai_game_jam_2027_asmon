"""Compact FBX clips on the shared beetle rig."""

import bpy, numpy as np


def export_takes(arm, path):
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    # Keep both boundaries of each varying channel. Blender's all-actions exporter
    # otherwise writes endpoints even for identity scale/translation on every bone.
    from io_scene_fbx import fbx_utils

    original = fbx_utils.AnimationCurveNodeWrapper.simplify

    def compact(self, fac, step, force_keep=False):
        original(self, fac, step, False)
        for row, values, default in zip(
            self._frame_write_mask_array, self._frame_values_array, self.default_values
        ):
            if np.max(abs(values - default)) < 0.00008:
                row[:] = False
            else:
                row[0] = row[-1] = True

    fbx_utils.AnimationCurveNodeWrapper.simplify = compact
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        object_types={"ARMATURE"},
        add_leaf_bones=False,
        axis_forward="-Z",
        axis_up="Y",
        bake_anim=True,
        bake_anim_use_all_actions=True,
        bake_anim_use_nla_strips=False,
        bake_anim_use_all_bones=False,
        bake_anim_force_startend_keying=False,
        bake_anim_simplify_factor=0.001,
        path_mode="STRIP",
    )
    fbx_utils.AnimationCurveNodeWrapper.simplify = original
