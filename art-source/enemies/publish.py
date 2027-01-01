"""FBX export. Keep the takes on one skeleton to pay for its bind data only once."""

import json, bpy, numpy as np
from mathutils import Vector
import blkit as bk, rigkit, delivery


def export(name, out, sk, obj, seq, metadata=None, limits=(16400, 8600), reduce=None):
    scene = bpy.context.scene
    rig = rigkit.armature(sk)
    rigkit.bind(obj, rig)
    report = dict(bones=len(sk), fps=30, lods={}, clips={})
    pts = np.array([v.co[:] for v in obj.data.vertices])
    report["bounds_cm"] = [pts.min(0).tolist(), pts.max(0).tolist()]
    for i, limit in enumerate((0, *limits)):
        ob = obj
        if i:
            ob = obj.copy()
            ob.data = obj.data.copy()
            scene.collection.objects.link(ob)
            ob.name = obj.name + "_LOD" + str(i)
            # Keep the blinking shells rigid and the soles on their original support hull.
            if reduce:
                reduce(ob, limit)
            elif not name.startswith("Beetle"):
                import bmesh

                keep = {
                    v.index
                    for v in ob.data.vertices
                    if ob.vertex_groups[v.groups[0].group].name.startswith(
                        ("lid_", "foot_")
                    )
                }
                for poly in ob.data.polygons:
                    if ob.data.materials[poly.material_index].name.endswith("_Eye"):
                        keep.update(poly.vertices)
                eyes = ob.copy()
                eyes.data = ob.data.copy()
                scene.collection.objects.link(eyes)
                for section, remove in [(ob, True), (eyes, False)]:
                    bm = bmesh.new()
                    bm.from_mesh(section.data)
                    bmesh.ops.delete(
                        bm,
                        geom=[v for v in bm.verts if (v.index in keep) == remove],
                        context="VERTS",
                    )
                    bm.to_mesh(section.data)
                    bm.free()
                    section.data.update()
                delivery.decimate(ob, limit - bk.tris(eyes))
                bpy.ops.object.select_all(action="DESELECT")
                eyes.select_set(True)
                ob.select_set(True)
                bpy.context.view_layer.objects.active = ob
                bpy.ops.object.join()
            else:
                delivery.decimate(ob, limit)
            soles = pts[pts[:, 2] < 17]
            for v in ob.data.vertices:
                if v.co.z < 13 and not reduce:
                    p = np.array(v.co)
                    nearest = soles[np.sum((soles - p) ** 2, axis=1).argmin()]
                    v.co = 0.99 * nearest + 0.01 * p
            for v in ob.data.vertices:
                if v.co.z < 0.08:
                    v.co.z = max(0, v.co.z)
            ob.data.validate()
            ob.data.update()
        report["lods"]["LOD" + str(i)] = bk.tris(ob)
        delivery.fbx(str(out / (ob.name + ".fbx")), [rig, ob], {"MESH", "ARMATURE"})
        if i:
            bpy.data.objects.remove(ob, do_unlink=True)
    for k, frames in seq.items():
        loop = k in ("Idle", "Walk", "Run", "Cover", "ChargeRun")
        rigkit.action(rig, k, frames, loop, complete=True)
        report["clips"][k] = dict(frames=len(frames) - 1, loop=loop)
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    rig.animation_data.action = None
    for p in rig.pose.bones:
        p.matrix_basis.identity()
    scene.frame_set(0)
    bpy.ops.export_scene.fbx(
        filepath=str(out / ("AS_" + name + ".fbx")),
        use_selection=True,
        object_types={"ARMATURE"},
        add_leaf_bones=False,
        axis_forward="-Z",
        axis_up="Y",
        bake_anim=True,
        bake_anim_use_all_actions=True,
        bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True,
        bake_anim_simplify_factor=0.001,
        path_mode="STRIP",
    )
    rigkit.play(rig, bpy.data.actions["Idle"])
    scene.frame_start = 0
    scene.frame_end = len(seq["Idle"]) - 1
    scene.frame_set(0)
    scene.render.filepath = "//"
    for screen in bpy.data.screens:
        for area in screen.areas:
            s = area.spaces.active
            if area.type == "FILE_BROWSER" and s.params:
                s.params.directory = b"/" * 1023
                s.params.directory = b"//"
            if area.type == "VIEW_3D":
                s.overlay.show_overlays = False
                s.region_3d.view_distance = 305
                s.region_3d.view_location = (0, 0, 80)
                s.region_3d.view_rotation = Vector((-1, 0.25, -0.1)).to_track_quat(
                    "-Z", "Y"
                )
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(
        filepath=str(out / (name + ".blend")),
        compress=True,
        copy=True,
        relative_remap=False,
    )
    report["fbx_bytes"] = {f.name: f.stat().st_size for f in sorted(out.glob("*.fbx"))}
    if metadata:
        report.update(metadata)
    (out / (name + ".json")).write_text(json.dumps(report, indent=2) + "\n")
    print(report, flush=True)
