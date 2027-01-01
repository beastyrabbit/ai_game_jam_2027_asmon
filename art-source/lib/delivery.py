"""Centimetre FBX export and mesh reduction for game props."""

import bpy
import blkit as bk


def decimate(ob, target):
    have = bk.tris(ob)
    if target and have > target:
        m = ob.modifiers.new("d", "DECIMATE")
        m.ratio = target / have
        m.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = ob
        bpy.ops.object.modifier_move_to_index(modifier="d", index=0)
        bpy.ops.object.modifier_apply(modifier="d")


def limit_weights(ob, n=4):
    for v in ob.data.vertices:
        g = sorted(((x.weight, x.group) for x in v.groups), reverse=True)
        keep, s = g[:n], sum(w for w, _ in g[:n])
        for w, i in g[n:]:
            ob.vertex_groups[i].remove([v.index])
        for w, i in keep:
            ob.vertex_groups[i].add([v.index], w / s, "REPLACE")


def fbx(path, objs, kind, anim=False):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    # Export material slots only. Blender otherwise embeds absolute texture paths.
    materials = {m for o in objs if o.type == "MESH" for m in o.data.materials if m.use_nodes}
    images = [(n, n.image) for m in materials for n in m.node_tree.nodes if n.type == "TEX_IMAGE"]
    for node, _ in images:
        node.image = None
    bpy.ops.export_scene.fbx(
        filepath=path,
        use_selection=True,
        object_types=kind,
        apply_unit_scale=True,
        global_scale=1.0,
        apply_scale_options="FBX_SCALE_NONE",
        axis_forward="-Z",
        axis_up="Y",
        mesh_smooth_type="FACE",
        use_mesh_modifiers=False,
        add_leaf_bones=False,
        primary_bone_axis="Y",
        secondary_bone_axis="X",
        use_armature_deform_only=False,
        bake_anim=anim,
        bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True,
        bake_anim_simplify_factor=0.0,
        path_mode="STRIP",
        embed_textures=False,
    )

    for node, img in images:
        node.image = img


def export_set(out, name, arm, parts, actions, ratios, extra=None):
    """Export separately addressable sections on one skeleton and animation-only clips."""
    import os, json, rigkit

    scene = bpy.context.scene
    os.makedirs(out, exist_ok=True)
    report = dict(bones=len(arm.data.bones), lods={}, clips={}, **(extra or {}))
    for ob in parts:
        rigkit.bind(ob, arm)
    for i, ratio in enumerate(ratios):
        objects = []
        for orig in parts:
            ob = orig
            if i:
                ob = orig.copy()
                ob.data = orig.data.copy()
                scene.collection.objects.link(ob)
                ob.name = orig.name + f"_LOD{i}"
                decimate(ob, max(24, round(bk.tris(ob) * ratio)))
                ob.data.validate()
                limit_weights(ob)
            objects.append(ob)
        tag = f"_LOD{i}" if i else ""
        report["lods"][f"LOD{i}"] = {o.name: bk.tris(o) for o in objects}
        fbx(os.path.join(out, f"SK_{name}{tag}.fbx"), [arm, *objects], {"MESH", "ARMATURE"})
        for ob in objects if i else []:
            ob.hide_render = True
            ob.hide_set(True)
    for clip, frames in actions.items():
        act = rigkit.action(arm, clip, frames, False)
        rigkit.play(arm, act)
        scene.frame_start, scene.frame_end = 0, len(frames) - 1
        scene.frame_set(0)
        fbx(os.path.join(out, f"AS_{name}_{clip}.fbx"), [arm], {"ARMATURE"}, True)
        report["clips"][clip] = len(frames)
    scene.frame_set(0)
    report["files_bytes"] = {
        f: os.path.getsize(os.path.join(out, f)) for f in sorted(os.listdir(out)) if f.endswith(".fbx")
    }
    with open(os.path.join(out, name + ".json"), "w") as f:
        json.dump(report, f, indent=2)
    print("REPORT", name, report)
