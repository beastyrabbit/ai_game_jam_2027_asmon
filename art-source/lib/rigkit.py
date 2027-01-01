"""Skeleton and baked actions in Blender."""
import bpy
import numpy as np
from mathutils import Matrix, Vector


def armature(skel):
    """The object must be called Armature: Unreal then drops it instead of adding a bone."""
    a = bpy.data.armatures.new("Armature")
    o = bpy.data.objects.new("Armature", a)
    bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode="EDIT")
    for k, (h, t, up, par) in skel.items():
        b = a.edit_bones.new(k)
        b.head, b.tail = Vector(h), Vector(t)
        b.align_roll(Vector(up))
        b.use_connect = False
        if par:
            b.parent = a.edit_bones[par]
    bpy.ops.object.mode_set(mode="OBJECT")
    for p in o.pose.bones:
        p.rotation_mode = "QUATERNION"
    return o


def bind(ob, arm):
    ob.parent = arm
    m = ob.modifiers.new("Armature", "ARMATURE")
    m.object = arm


def action(arm, name, frames, loop, complete=False, subset=None):
    """frames: list of {bone: 4x4 rest-to-pose}."""
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = act
    n = len(frames)
    for b in arm.data.bones:
        if subset is not None and b.name not in subset:
            continue
        rest = np.array(b.matrix_local)
        rel = np.linalg.inv(np.array(b.parent.matrix_local)) @ rest if b.parent else rest
        vals = np.zeros((n, 10))
        prev = None
        for i, D in enumerate(frames):
            G = D[b.name] @ rest
            L = np.linalg.inv((D[b.parent.name] @ np.array(b.parent.matrix_local) if b.parent else np.eye(4)) @ rel) @ G
            loc, q, s = Matrix(L.tolist()).decompose()
            if prev is not None and q.dot(prev) < 0:
                q.negate()
            prev = q.copy()
            vals[i] = [*loc, *q, *s]
        path = f'pose.bones["{b.name}"].'
        for prop, off, cnt in (("location", 0, 3), ("rotation_quaternion", 3, 4), ("scale", 7, 3)):
            if not complete and prop == "scale" and np.abs(vals[:, 7:] - 1).max() < 1e-4:
                continue
            if not complete and prop == "location" and np.abs(vals[:, :3]).max() < 1e-4:
                continue
            for c in range(cnt):
                fc = act.fcurve_ensure_for_datablock(arm, path + prop, index=c)
                fc.keyframe_points.add(n)
                co = np.stack([np.arange(n, dtype=float), vals[:, off + c]], 1)
                fc.keyframe_points.foreach_set("co", co.reshape(-1))
                for kp in fc.keyframe_points:
                    kp.interpolation = "LINEAR"
                fc.update()
    act.use_frame_range = True
    act.frame_start, act.frame_end = 0, n - 1
    act.use_cyclic = loop
    return act


def play(arm, act):
    arm.animation_data.action = act
    if act.slots:
        arm.animation_data.action_slot = act.slots[0]


def export_action(arm, action, path):
    """Use bind transforms as FBX defaults without adding a frame to the clip.

    For a standalone action without a mesh, the exporter uses the current pose
    for the default bone transforms. Frame -1 on a temporary copy supplies the
    neutral pose. Only the original frame range is sampled.
    """
    from delivery import fbx

    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = map(int, action.frame_range)
    tmp = action.copy()
    play(arm, tmp)
    try:
        for layer in tmp.layers:
            for strip in layer.strips:
                for channel in strip.channelbags:
                    for curve in channel.fcurves:
                        is_one = curve.data_path.endswith("scale") or (
                            curve.data_path.endswith("quaternion") and curve.array_index == 0
                        )
                        curve.keyframe_points.insert(-1, float(is_one))
        scene.frame_set(-1)
        fbx(path, [arm], {"ARMATURE"}, True)
    finally:
        play(arm, action)
        bpy.data.actions.remove(tmp)
        scene.frame_set(scene.frame_start)
