"""LOD generation and action exports. Keep the two matching neck rings unchanged."""

from pathlib import Path
import json
import numpy as np
from io_scene_fbx import export_fbx_bin
import bpy
import delivery, rigkit, blkit as bk
from motion import CLIPS, pose


def join(parts, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    if len(parts) > 1:
        bpy.ops.object.join()
    ob = parts[0]
    ob.name = ob.data.name = name
    return ob


def export_clip(arm, action, path):
    sc = bpy.context.scene
    # FBX reads the current pose as its default transforms. Write the neutral
    # skeleton outside the take so frame zero stays exactly as animated.
    temp = action.copy()
    rigkit.play(arm, temp)
    for layer in temp.layers:
        for strip in layer.strips:
            for channel in strip.channelbags:
                for curve in channel.fcurves:
                    one = curve.data_path.endswith("scale") or (
                        curve.data_path.endswith("quaternion") and not curve.array_index
                    )
                    curve.keyframe_points.insert(-1, float(one))
    sc.frame_start = 0
    sc.frame_end = int(action.frame_end)
    sc.frame_set(-1)
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    # Keep constant non-rest transforms (e.g. the palms holding the weapon),
    # omit only channels matching the bind pose. Scoped to this Blender process.
    original = export_fbx_bin.AnimationCurveNodeWrapper

    class ActiveChannels(original):
        def set_keyframes(self, times, values):
            if self.force_keying:
                delta = np.abs(values - np.asarray(self.default_values)[:, None])
                if self.fbx_gname[0] == "R":
                    delta = np.abs((delta + 180) % 360 - 180)
                if np.max(delta) < 0.001:
                    values = np.broadcast_to(
                        np.array(self.default_values)[:, None], values.shape
                    )
                    self.force_keying = False
            super().set_keyframes(times, values)

    try:
        export_fbx_bin.AnimationCurveNodeWrapper = ActiveChannels
        bpy.ops.export_scene.fbx(
            filepath=str(path),
            use_selection=True,
            object_types={"ARMATURE"},
            axis_forward="-Z",
            axis_up="Y",
            apply_unit_scale=True,
            add_leaf_bones=False,
            primary_bone_axis="Y",
            secondary_bone_axis="X",
            bake_anim=True,
            bake_anim_use_all_actions=False,
            bake_anim_use_nla_strips=False,
            bake_anim_use_all_bones=True,
            bake_anim_simplify_factor=0.008,
            bake_anim_force_startend_keying=True,
            path_mode="STRIP",
        )
    finally:
        export_fbx_bin.AnimationCurveNodeWrapper = original
    rigkit.play(arm, action)
    bpy.data.actions.remove(temp)
    sc.frame_set(0)


def build(arm, base, grip, out, flags, studio):
    sc = bpy.context.scene
    root = out / "ovid"
    root.mkdir(exist_ok=True)
    objs = [o for o in sc.objects if o.type == "MESH"]
    sources = [
        o
        for o in objs
        if o.name not in ("Dummy_Head", "Ovid_Throat", "Ovid_Oil", "Seal_Source")
    ]
    groups = {
        "Body": sources,
        "Head": [bpy.data.objects["Dummy_Head"], bpy.data.objects["Ovid_Throat"]],
        "Censer": [bpy.data.objects["Ovid_Oil"]],
        "Seal": [bpy.data.objects["Seal_Source"]],
    }
    for o in objs:
        o.hide_set(False)
    report = dict(
        bones=len(arm.data.bones),
        clips={},
        lods={},
        events_seconds={},
        fps=30,
        loops=[],
        neck=dict(bone="neck_02", vertices=20, z_cm=165, radius_cm=7.2),
        weapon=dict(
            bone="offer",
            asset="../patience/SK_Patience.fbx",
            ue_reference_cm=[0, 0, 0],
            ue_reference_rotation_xyzw=[0, 0, 0, 1],
            attach="animated_bone * inverse(reference_bone)",
            hide=["Censer", "Seal"],
        ),
    )

    def anchor(b, p):
        v = arm.data.bones[b].matrix_local.inverted() @ base[b].inverted() @ p
        return dict(bone=b, local_blender_cm=[round(x, 5) for x in v])

    from mathutils import Vector

    report["smoke"] = anchor(
        "censer", grip + Vector((12.92 * 1.23, 0, -19 - 1.5 * 1.23))
    )
    report["seal_center"] = anchor("hand_l", Vector((19.26, 26.26, 92.2)))
    report["walk_cm_per_second"] = 39
    report["surface"] = {
        "Jacquard.png": ["motif", "weave", "wear"],
        "Galloon.png": "embroidered trim",
        "vertex_color": "Workshop",
        "two_sided": True,
        "linear": True,
    }
    report["attachments"] = {
        "Censer": ["Idle", "Walk", "Bless", "Seal"],
        "Seal": {"clip": "Seal", "detach_frame": 53},
        "Patience": {"clip": "Offer", "detach_frame": 61},
    }
    for key in ["smoke", "seal_center"]:
        b = arm.data.bones[report[key]["bone"]]
        point = b.matrix_local @ Vector(report[key].pop("local_blender_cm"))
        report[key]["ue_reference_cm"] = [
            round(v, 5) for v in (point.x, -point.y, point.z)
        ]
    levels = []
    for i, ratio in enumerate((0.605, 0.177, 0.066)):
        meshes = []
        suffix = "" if not i else "_LOD" + str(i)
        for group, items in groups.items():
            batch = []
            for src in items:
                ob = src.copy()
                ob.data = src.data.copy()
                sc.collection.objects.link(ob)
                if src.name not in ("Ovid_Throat", "Ovid_Neck"):
                    q = ratio
                    if "Fan" in src.name or "Hands" in src.name:
                        q = min(0.91, q * 1.28)
                    if "Robe" in src.name:
                        q *= 0.72
                    delivery.decimate(ob, max(48, round(bk.tris(ob) * q)))
                if src.name.startswith("Ovid_Boot"):
                    for v in ob.data.vertices:
                        v.co.z = max(0.01, v.co.z)
                delivery.limit_weights(ob)
                batch.append(ob)
            mesh = join(batch, "Ovid_" + group + suffix)
            meshes.append(mesh)
        report["lods"]["LOD" + str(i)] = {o.name: bk.tris(o) for o in meshes}
        delivery.fbx(
            str(root / ("SK_Ovid" + suffix + ".fbx")),
            [arm, *meshes],
            {"ARMATURE", "MESH"},
        )
        for o in meshes:
            o.hide_set(True)
            o.hide_render = True
        levels.append(meshes)
    for o in objs:
        bpy.data.objects.remove(o, do_unlink=True)
    for o in levels[0]:
        o.hide_set(False)
        o.hide_render = False
    for name, (n, loop, events) in CLIPS.items():
        frames = [pose(arm, base, name, i) for i in range(n + 1)]
        action = rigkit.action(arm, name, frames, loop, complete=True)
        report["clips"][name] = n + 1
        report["events_seconds"][name] = {
            e: round(v / 30, 6) for e, v in events.items()
        }
        if loop:
            report["loops"].append(name)
        export_clip(arm, action, root / ("AS_Ovid_" + name + ".fbx"))
    report["triangles"] = {k: sum(v.values()) for k, v in report["lods"].items()}
    report["bytes"] = {
        p.name: p.stat().st_size
        for p in sorted(root.iterdir())
        if p.suffix in (".png", ".fbx")
    }
    report["total_bytes"] = sum(report["bytes"].values())
    assert report["total_bytes"] < 6_000_000, report
    print(report, sum(report["bytes"].values()), flush=True)
    (root / "Ovid.json").write_text(json.dumps(report, indent=2) + "\n")
    rigkit.play(arm, bpy.data.actions["Idle"])
    sc.frame_start = 0
    sc.frame_end = 90
    sc.frame_set(0)
    levels[0][-1].hide_render = True
    sc.render.filepath = "//"
    bpy.context.preferences.filepaths.save_version = 0
    bpy.data.orphans_purge(do_recursive=True)
    for screen in bpy.data.screens:
        for area in screen.areas:
            for space in area.spaces:
                if space.type == "FILE_BROWSER" and space.params:
                    space.params.directory = b"/" * 1023
                    space.params.directory = b"//"
                if space.type == "VIEW_3D":
                    space.region_3d.view_perspective = "PERSP"
                    space.region_3d.view_location = (0, 0, 114)
                    space.region_3d.view_distance = 323
    bpy.ops.wm.save_as_mainfile(
        filepath=str(out / "Ovid.blend"), compress=True, copy=True, relative_remap=False
    )
    if "shots" in flags:
        studio("quick" in flags)
        movie = out / "frames"
        movie.mkdir(exist_ok=True)
        index = 0
        for name, f in [
            ("Idle", 10),
            ("Walk", 22),
            ("Bless", 38),
            ("Seal", 26),
            ("Seal", 49),
            ("Offer", 52),
        ]:
            rigkit.play(arm, bpy.data.actions[name])
            sc.frame_set(f)
            levels[0][-1].hide_render = name != "Seal"
            levels[0][-2].hide_render = name == "Offer"
            prop = []
            if name == "Offer":
                path = Path(__file__).resolve().parents[2] / "weapons/patience.blend"
                with bpy.data.libraries.load(str(path)) as (lib, dst):
                    dst.objects = [
                        n
                        for n in lib.objects
                        if n.startswith(("Patience_", "Ammo_Patience"))
                        and "LOD" not in n
                    ]
                for o in dst.objects:
                    o.parent = None
                    o.modifiers.clear()
                    sc.collection.objects.link(o)
                    o.matrix_world = (
                        arm.pose.bones["offer"].matrix
                        @ arm.data.bones["offer"].matrix_local.inverted()
                    )
                    prop.append(o)
            bk.camera(
                (460, -165, 140), (0, 0, 111), ortho=241
            ) if name != "Offer" else bk.camera(
                (455, -115, 144), (0, 15, 111), ortho=252
            )
            bk.shot(out / (name + str(f) + ".png"))
            if name == "Seal" and f == 26:
                res = sc.render.resolution_x, sc.render.resolution_y
                sc.render.resolution_x, sc.render.resolution_y = (
                    (960, 656) if "quick" in flags else (1728, 1072)
                )
                bk.camera((111, -37, 156), (8, 2, 142), lens=53)
                bk.shot(out / "close.png")
                sc.render.resolution_x, sc.render.resolution_y = res
            if "movie" in flags and (name != "Seal" or f == 26):
                res = sc.render.resolution_x, sc.render.resolution_y
                samples = sc.cycles.samples
                sc.render.resolution_x, sc.render.resolution_y = 368, 640
                sc.cycles.samples = 4
                bk.camera(
                    (455, -145, 145), (0, 12 if name == "Offer" else 0, 111), ortho=252
                )
                end = {"Idle": 45, "Walk": 78, "Bless": 84, "Seal": 78, "Offer": 63}[
                    name
                ]
                for frame in range(0, end, 3):
                    sc.frame_set(frame % 40 if name == "Walk" else frame)
                    levels[0][-1].hide_render = not (name == "Seal" and frame < 53)
                    for ob in prop:
                        ob.matrix_world = (
                            arm.pose.bones["offer"].matrix
                            @ arm.data.bones["offer"].matrix_local.inverted()
                        )
                    bk.shot(movie / f"{index:04}.png")
                    index += 1
                sc.cycles.samples = samples
                sc.render.resolution_x, sc.render.resolution_y = res
            for o in prop:
                bpy.data.objects.remove(o, do_unlink=True)
