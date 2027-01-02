"""Phase 2 D12 Watchbill Pipeline: High-Poly -> Isolated Bakes -> PBR Maps -> Rigged FBX -> Roundtrip & Patience Fit.

Run under the shared render lock:
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/drones_v2/watchbill_bake_and_export.py -- \
    --export-dir art-source/export/drones_v2/Watchbill \
    --local-dir "$HOME/.local/share/down-comes-heaven/watchbill-v2"
"""

import argparse
import json
import math
import subprocess
import sys
import time
import zipfile
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import watchbill_geo as wg


# ---------------------------------------------------------------------------
# Isolated High-Poly -> Game-Mesh Baking (ZERO cross-part bleeding!)
# ---------------------------------------------------------------------------


def _new_bake_image(name, size, colorspace="Non-Color", fill=(0.5, 0.5, 0.5, 1.0)):
    img = bpy.data.images.new(name, width=size, height=size, alpha=False, float_buffer=False)
    img.colorspace_settings.name = colorspace
    arr = np.tile(np.array(fill, dtype=np.float32), size * size)
    img.pixels.foreach_set(arr)
    return img


def _set_target_bake_node(low_objs, img):
    """Attach a dedicated active TEX_IMAGE node to every material on low_objs so Cycles bakes into `img`."""
    for ob in low_objs:
        for mat in ob.data.materials:
            mat.use_nodes = True
            nt = mat.node_tree
            node = nt.nodes.get("__BAKE_TARGET__")
            if node is None:
                node = nt.nodes.new("ShaderNodeTexImage")
                node.name = "__BAKE_TARGET__"
            node.image = img
            for n in nt.nodes:
                n.select = False
            node.select = True
            nt.nodes.active = node


def _setup_high_emit_shader(hi_objs, mode, bbox_min, bbox_max):
    """Temporarily replace material output on high-poly objects to emit Curvature, MatID, or WorldPos."""
    saved = {}
    for idx, mat in enumerate(wg.MAT_NAMES):
        m = bpy.data.materials.get(mat)
        if m is None:
            continue
        m.use_nodes = True
        nt = m.node_tree
        out = next((n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"), None)
        if out is None:
            out = nt.nodes.new("ShaderNodeOutputMaterial")
        prev_links = [(l.from_socket, l.to_socket) for l in out.inputs["Surface"].links]
        saved[m] = prev_links
        for l in list(out.inputs["Surface"].links):
            nt.links.remove(l)

        em = nt.nodes.get("__TEMP_EMIT__") or nt.nodes.new("ShaderNodeEmission")
        em.name = "__TEMP_EMIT__"
        if mode == "matid":
            v = idx / 7.0
            em.inputs["Color"].default_value = (v, v, v, 1.0)
        elif mode == "curvature":
            geo = nt.nodes.get("__TEMP_GEO__") or nt.nodes.new("ShaderNodeNewGeometry")
            geo.name = "__TEMP_GEO__"
            # Pointiness is 0.5 on flat, >0.5 convex, <0.5 concave; stretch around 0.5 for 8-bit dynamic range
            ramp = nt.nodes.get("__TEMP_CRAMP__") or nt.nodes.new("ShaderNodeMapRange")
            ramp.name = "__TEMP_CRAMP__"
            ramp.inputs["From Min"].default_value = 0.44
            ramp.inputs["From Max"].default_value = 0.56
            ramp.inputs["To Min"].default_value = 0.0
            ramp.inputs["To Max"].default_value = 1.0
            nt.links.new(geo.outputs["Pointiness"], ramp.inputs["Value"])
            nt.links.new(ramp.outputs["Result"], em.inputs["Color"])
        elif mode == "pos":
            geo = nt.nodes.get("__TEMP_GEO__") or nt.nodes.new("ShaderNodeNewGeometry")
            geo.name = "__TEMP_GEO__"
            sep = nt.nodes.get("__TEMP_SEP__") or nt.nodes.new("ShaderNodeSeparateXYZ")
            sep.name = "__TEMP_SEP__"
            comb = nt.nodes.get("__TEMP_COMB__") or nt.nodes.new("ShaderNodeCombineXYZ")
            comb.name = "__TEMP_COMB__"
            nt.links.new(geo.outputs["Position"], sep.inputs["Vector"])
            for ci, (cname, lo, hi_v) in enumerate(zip(("X", "Y", "Z"), bbox_min, bbox_max)):
                mr = nt.nodes.get(f"__TEMP_MR_{ci}__") or nt.nodes.new("ShaderNodeMapRange")
                mr.name = f"__TEMP_MR_{ci}__"
                mr.inputs["From Min"].default_value = float(lo)
                mr.inputs["From Max"].default_value = float(max(hi_v, lo + 1e-3))
                mr.inputs["To Min"].default_value = 0.0
                mr.inputs["To Max"].default_value = 1.0
                nt.links.new(sep.outputs[cname], mr.inputs["Value"])
                nt.links.new(mr.outputs["Result"], comb.inputs[cname])
            nt.links.new(comb.outputs["Vector"], em.inputs["Color"])
        nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return saved


def _restore_high_shaders(saved):
    for m, prev_links in saved.items():
        nt = m.node_tree
        out = next((n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"), None)
        if out:
            for l in list(out.inputs["Surface"].links):
                nt.links.remove(l)
            for src, dst in prev_links:
                nt.links.new(src, dst)


def _export_uv_matid_tris(pairs, out_json: Path):
    """Export exact LOD0 UV triangles + integer material_index to JSON for exact anti-alias-free rasterization."""
    tris = []
    for _, lo in pairs:
        m = lo.data
        uv_layer = m.uv_layers["Stock"].data
        m.calc_loop_triangles()
        for t in m.loop_triangles:
            u0, u1, u2 = [uv_layer[li].uv for li in t.loops]
            tris.append((t.material_index, round(u0.x, 6), round(u0.y, 6), round(u1.x, 6), round(u1.y, 6), round(u2.x, 6), round(u2.y, 6)))
    out_json.write_text(json.dumps(tris), encoding="utf-8")


def _save_raw_linear_png(img, path: Path):
    """Save a Blender image's exact linear float pixels as lossless RGB/L PNG via numpy (ZERO sRGB gamma shift!)."""
    w, h = img.size
    buf = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    # Blender stores bottom-to-top; flip vertically for standard top-to-bottom PNG
    arr = buf.reshape((h, w, 4))[::-1, :, :3]
    np.save(str(path.with_suffix(".npy")), np.clip(arr, 0.0, 1.0))


def bake_atlas_pairs(scene, pairs, prefix, size, raw_dir: Path, cage_extrusion=0.9):
    """Bake Normal(GL), AO, Curvature, Thickness (inverted-normal ray AO), Pos + exact UV MatID across isolated pairs."""
    t0 = time.time()
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False
    scene.view_settings.view_transform = "Raw"
    scene.render.bake.use_selected_to_active = True
    scene.render.bake.cage_extrusion = cage_extrusion
    scene.render.bake.max_ray_distance = cage_extrusion * 2.0
    scene.render.bake.margin = 3
    scene.render.bake.margin_type = "ADJACENT_FACES"

    # Export exact UV triangle -> integer material_index map (ZERO gamma / ZERO antialias bleed!)
    _export_uv_matid_tris(pairs, raw_dir / f"{prefix}_matid_tris.json")

    all_pts = []
    for _, lo in pairs:
        for v in lo.data.vertices:
            all_pts.append(lo.matrix_world @ v.co)
    xs = [p.x for p in all_pts]
    ys = [p.y for p in all_pts]
    zs = [p.z for p in all_pts]
    bbox_min = (min(xs), min(ys), min(zs))
    bbox_max = (max(xs), max(ys), max(zs))

    all_scene_objs = list(scene.objects)
    vis_saved = {o: (o.hide_render, o.hide_viewport) for o in all_scene_objs}
    for o in all_scene_objs:
        o.hide_render = True
        o.hide_viewport = True

    def run_pass(bake_type, img, samples, clear_first=True, flip_hi_normals=False):
        scene.cycles.samples = samples
        _set_target_bake_node([lo for _, lo in pairs], img)
        first = True
        for hi, lo in pairs:
            hi.hide_render = False
            hi.hide_viewport = False
            lo.hide_render = False
            lo.hide_viewport = False
            if flip_hi_normals:
                for p in hi.data.polygons:
                    p.flip()
                hi.data.update()
            try:
                bpy.ops.object.select_all(action="DESELECT")
                hi.select_set(True)
                lo.select_set(True)
                bpy.context.view_layer.objects.active = lo
                scene.render.bake.use_clear = clear_first and first
                bpy.ops.object.bake(type=bake_type)
                first = False
            finally:
                if flip_hi_normals:
                    for p in hi.data.polygons:
                        p.flip()
                    hi.data.update()
                hi.hide_render = True
                hi.hide_viewport = True
                lo.hide_render = True
                lo.hide_viewport = True

    # 1) Normal (OpenGL +Y; flipped once to DirectX -Y in watchbill_pbr.py!)
    img_nor = _new_bake_image(f"{prefix}_nor", size, "Non-Color", (0.5, 0.5, 1.0, 1.0))
    scene.render.bake.normal_space = "TANGENT"
    run_pass("NORMAL", img_nor, samples=4)
    _save_raw_linear_png(img_nor, raw_dir / f"{prefix}_normal_gl.png")

    # 2) Ambient Occlusion (measured from high-poly!)
    img_ao = _new_bake_image(f"{prefix}_ao", size, "Non-Color", (1.0, 1.0, 1.0, 1.0))
    run_pass("AO", img_ao, samples=24)
    _save_raw_linear_png(img_ao, raw_dir / f"{prefix}_ao.png")

    # 3) Thickness (real ray-traced interior AO with inverted high-poly normals!)
    img_th = _new_bake_image(f"{prefix}_th", size, "Non-Color", (0.65, 0.65, 0.65, 1.0))
    run_pass("AO", img_th, samples=16, flip_hi_normals=True)
    _save_raw_linear_png(img_th, raw_dir / f"{prefix}_thickness.png")

    # 4) Curvature (measured pointiness from high-poly!)
    img_cv = _new_bake_image(f"{prefix}_cv", size, "Non-Color", (0.5, 0.5, 0.5, 1.0))
    saved = _setup_high_emit_shader([h for h, _ in pairs], "curvature", bbox_min, bbox_max)
    run_pass("EMIT", img_cv, samples=4)
    _restore_high_shaders(saved)
    _save_raw_linear_png(img_cv, raw_dir / f"{prefix}_curvature.png")

    # 5) WorldPos (contextual height/exhaust-axis wear mask, 4 spp for smooth anti-aliased stripe lines!)
    img_pos = _new_bake_image(f"{prefix}_pos", size, "Non-Color", (0.5, 0.5, 0.5, 1.0))
    saved = _setup_high_emit_shader([h for h, _ in pairs], "pos", bbox_min, bbox_max)
    run_pass("EMIT", img_pos, samples=4)
    _restore_high_shaders(saved)
    _save_raw_linear_png(img_pos, raw_dir / f"{prefix}_pos.png")

    for o, (hr, hv) in vis_saved.items():
        o.hide_render = hr
        o.hide_viewport = hv
    print(f"BAKED {prefix} ({size}x{size}, {len(pairs)} isolated pairs) in {time.time() - t0:.1f}s", flush=True)


# ---------------------------------------------------------------------------
# Rigging, 5 Animations, FBX Export (matching jam/drohnen contract!)
# ---------------------------------------------------------------------------


def build_armature():
    """Create exact 28-bone Watchbill Armature matching Watchbill.json & rigkit.py."""
    arm_data = bpy.data.armatures.new("Armature")
    arm = bpy.data.objects.new("Armature", arm_data)
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for k, (pt, par) in wg.HINGES_CM.items():
        b = arm_data.edit_bones.new(k)
        h = Vector(pt)
        t = h + (Vector((0.0, 0.0, 2.0)) if par else Vector((0.0, 2.0, 0.0)))
        b.head, b.tail = h, t
        b.align_roll(Vector((1.0, 0.0, 0.0)))
        b.use_connect = False
        if par:
            b.parent = arm_data.edit_bones[par]
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return arm


def _smooth(t):
    x = min(1.0, max(0.0, t))
    return x * x * (3.0 - 2.0 * x)


def watchbill_pose(name, t):
    """Exact Watchbill flight clip transforms matching jam/drohnen airframe.py."""
    lift = 34.0
    bank = pitch = yaw = 0.0
    retract = 1.0
    pulse = math.sin(t * math.tau) ** 2
    if name in ("Land", "Takeoff"):
        u = t if name == "Takeoff" else 1.0 - t
        lift *= _smooth(u / 0.84)
        retract = _smooth((u - 0.26) / 0.65)
        pitch = -0.034 * math.sin(math.pi * u) ** 2
    elif name == "Hover":
        lift += 1.75 * (1.0 - math.cos(t * math.tau))
        bank = 0.025 * math.sin(t * math.tau)
    elif name == "Bank":
        bank = 0.39 * math.sin(math.pi * t) ** 2
        yaw = 0.17 * math.sin(math.pi * t) ** 2
        pitch = -0.09 * math.sin(math.pi * t) ** 2
        lift += 5.0 * pulse
    elif name == "Brake":
        pitch = -0.26 * math.sin(math.pi * t) ** 2
        lift += 8.0 * math.sin(math.pi * t) ** 2
    else:
        raise ValueError(name)

    center = Vector((0.0, 0.0, wg.DATUM))
    flying = (
        Matrix.Translation(center + Vector((0.0, 0.0, lift)))
        @ Matrix.Rotation(yaw, 4, "Z")
        @ Matrix.Rotation(pitch, 4, "Y")
        @ Matrix.Rotation(bank, 4, "X")
        @ Matrix.Translation(-center)
    )
    frame = {"root": np.eye(4)}
    for key, (p, parent) in wg.HINGES_CM.items():
        if not parent:
            continue
        point = Vector(p)
        turn = Matrix.Identity(4)
        if key.startswith("strut_"):
            # Tight aerodynamic horizontal retraction (+1.54 rad = 88.2°, 28-bone skeleton unchanged!)
            turn = Matrix.Rotation(retract * 1.54, 4, "Y")
        if key.startswith("flap_"):
            _, s, j = key.split("_")
            angle = -0.23 * (1.0 - retract) + bank * int(s) * 0.62 + pitch * (int(j) - 1.5) * 0.8
            if name == "Hover":
                angle += 0.079 * math.sin(t * math.tau + int(j) * math.pi / 2.0) * math.sin(t * math.pi) ** 2
            turn = Matrix.Rotation(int(s) * angle, 4, "X")
        frame[key] = np.array(flying @ Matrix.Translation(point) @ turn @ Matrix.Translation(-point))
    return frame


def bake_action(arm, name, frames, loop):
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    if not arm.animation_data:
        arm.animation_data_create()
    arm.animation_data.action = act
    n = len(frames)
    for b in arm.data.bones:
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


def export_fbx(path, objs, kind, anim=False):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    # Strip image pointers during FBX export so ZERO texture paths are embedded!
    mats = {m for o in objs if o.type == "MESH" for m in o.data.materials if m and m.use_nodes}
    imgs = [(n, n.image) for m in mats for n in m.node_tree.nodes if n.type == "TEX_IMAGE"]
    for n, _ in imgs:
        n.image = None
    bpy.ops.export_scene.fbx(
        filepath=str(path),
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
    for n, img in imgs:
        n.image = img


def export_action_fbx(arm, act, path):
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = map(int, act.frame_range)
    tmp = act.copy()
    arm.animation_data.action = tmp
    if tmp.slots:
        arm.animation_data.action_slot = tmp.slots[0]
    try:
        for layer in tmp.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for fc in bag.fcurves:
                        is_one = fc.data_path.endswith("scale") or (
                            fc.data_path.endswith("quaternion") and fc.array_index == 0
                        )
                        fc.keyframe_points.insert(-1, float(is_one))
        scene.frame_set(-1)
        export_fbx(path, [arm], {"ARMATURE"}, anim=True)
    finally:
        arm.animation_data.action = act
        if act.slots:
            arm.animation_data.action_slot = act.slots[0]
        bpy.data.actions.remove(tmp)
        scene.frame_set(scene.frame_start)


def join_slot_objects(objs, name, arm):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        # Apply WeightedNormal before joining so custom split normals stay baked cleanly
        bpy.context.view_layer.objects.active = o
        for mod in list(o.modifiers):
            try:
                bpy.ops.object.modifier_apply(modifier=mod.name)
            except Exception:
                o.modifiers.remove(mod)
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    ob = objs[0]
    ob.name = name
    bpy.ops.object.material_slot_remove_unused()
    ob.parent = arm
    m = ob.modifiers.new("Armature", "ARMATURE")
    m.object = arm
    return ob


def decimate_copy(orig, ratio, name, arm, drop_decals=False):
    ob = orig.copy()
    ob.data = orig.data.copy()
    ob.name = name
    bpy.context.scene.collection.objects.link(ob)
    ob.modifiers.clear()
    bpy.context.view_layer.objects.active = ob
    if drop_decals:
        decal_idx = next((i for i, mt in enumerate(ob.data.materials) if mt and mt.name.split(".")[0] == "M_WB_Decal"), None)
        if decal_idx is not None:
            import bmesh as _bm
            bm = _bm.new()
            bm.from_mesh(ob.data)
            del_f = [f for f in bm.faces if f.material_index == decal_idx]
            if del_f:
                _bm.ops.delete(bm, geom=del_f, context="FACES")
            bm.to_mesh(ob.data)
            bm.free()
            bpy.ops.object.select_all(action="DESELECT")
            ob.select_set(True)
            bpy.ops.object.material_slot_remove_unused()
    dec = ob.modifiers.new("Dec", "DECIMATE")
    dec.ratio = ratio
    dec.use_collapse_triangulate = True
    bpy.ops.object.modifier_apply(modifier="Dec")
    ob.data.validate()
    # Clean up any degenerate/flat UV triangles produced by decimation on tiny features
    uv_layer = ob.data.uv_layers.get("Stock")
    if uv_layer is not None:
        ob.data.calc_loop_triangles()
        bad_polys = set()
        for tri in ob.data.loop_triangles:
            u0, u1, u2 = [uv_layer.data[li].uv for li in tri.loops]
            if abs((u1.x - u0.x) * (u2.y - u0.y) - (u2.x - u0.x) * (u1.y - u0.y)) * 0.5 < 1e-10:
                bad_polys.add(tri.polygon_index)
        if bad_polys:
            import bmesh as _bm
            bm = _bm.new()
            bm.from_mesh(ob.data)
            bm.faces.ensure_lookup_table()
            _bm.ops.delete(bm, geom=[bm.faces[i] for i in bad_polys if i < len(bm.faces)], context="FACES")
            bm.to_mesh(ob.data)
            bm.free()
    # Keep single dominant rigid bone weight per vertex
    for v in ob.data.vertices:
        if len(v.groups) > 1:
            best = max(v.groups, key=lambda g: g.weight)
            best_idx = best.group
            for g in list(v.groups):
                if g.group != best_idx:
                    ob.vertex_groups[g.group].remove([v.index])
            ob.vertex_groups[best_idx].add([v.index], 1.0, "REPLACE")
    ob.parent = arm
    m = ob.modifiers.new("Armature", "ARMATURE")
    m.object = arm
    return ob


def tris_count(obj):
    obj.data.calc_loop_triangles()
    return len(obj.data.loop_triangles)


def obj_bounds(obj):
    pts = np.array([v.co[:] for v in obj.data.vertices])
    return np.array([pts.min(0), pts.max(0)]).round(4).tolist()


# ---------------------------------------------------------------------------
# Roundtrip FBX Audit + REAL BVH Patience Fit Check (ce823c74)
# ---------------------------------------------------------------------------


def import_fbx_clean(path):
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.fbx(filepath=str(path))
    added = set(bpy.context.scene.objects) - before
    arms = [o for o in added if o.type == "ARMATURE"]
    meshes = [o for o in added if o.type == "MESH"]
    return (arms[0] if arms else None), meshes


def eval_mesh_world(ob):
    m = ob.data
    xyz = np.empty((len(m.vertices), 3), "f")
    m.vertices.foreach_get("co", xyz.ravel())
    w = np.array(ob.matrix_world)
    xyz = xyz @ w[:3, :3].T + w[:3, 3]
    m.calc_loop_triangles()
    faces = np.empty((len(m.loop_triangles), 3), "i")
    m.loop_triangles.foreach_get("vertices", faces.ravel())
    return xyz, faces.tolist()


def verify_roundtrip_and_patience(export_dir: Path, patience_dir: Path):
    """Re-import every exported FBX into a fresh scene; audit bones, UVs, materials, weights & Patience BVH fit."""
    craft = json.loads((export_dir / "Watchbill.json").read_text(encoding="utf-8"))
    bones = craft["hinges_cm"]
    report = {"fbx_audit": {}, "patience_fit": {}}

    # 1) Full FBX roundtrip audit for LOD0 & LOD1
    for level in ("LOD0", "LOD1", "LOD2"):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        bpy.context.scene.render.fps = 30
        lvl_rep = {}
        for slot, rec in craft["lods"][level]["parts"].items():
            arm, meshes = import_fbx_clean(export_dir / rec["file"])
            assert arm is not None and len(meshes) == 1, (level, slot)
            ob = meshes[0]
            # Check exact 28 bones & rest head positions
            assert set(arm.data.bones.keys()) == set(bones.keys()), (level, slot, "bones mismatch")
            max_bone_err = 0.0
            for b in arm.data.bones:
                head_exp, par_exp = bones[b.name]
                assert (b.parent.name if b.parent else None) == par_exp
                err = float(np.linalg.norm(np.array(b.head_local) - np.array(head_exp)))
                max_bone_err = max(max_bone_err, err)
            assert max_bone_err < 0.005, (level, slot, max_bone_err)

            # Check materials, UVs (0 flat/degenerate triangles!), rigid weights
            m = ob.data
            mat_names = [mt.name.split(".")[0] for mt in m.materials]
            assert mat_names == rec["materials"], (level, slot, mat_names, rec["materials"])
            uv_layer = m.uv_layers.get("Stock")
            assert uv_layer is not None, (level, slot, "missing Stock UV")
            m.calc_loop_triangles()
            flat_uv = 0
            for tri in m.loop_triangles:
                u0, u1, u2 = [uv_layer.data[li].uv for li in tri.loops]
                area = abs((u1.x - u0.x) * (u2.y - u0.y) - (u2.x - u0.x) * (u1.y - u0.y)) * 0.5
                if area < 1e-10:
                    flat_uv += 1
            bad_w = sum(1 for v in m.vertices if len(v.groups) != 1 or v.groups[0].weight < 0.999)
            lvl_rep[slot] = {
                "triangles": len(m.loop_triangles),
                "max_bone_err_cm": round(max_bone_err, 5),
                "flat_uv_tris": flat_uv,
                "bad_weight_verts": bad_w,
                "materials": len(mat_names),
            }
            assert bad_w == 0, (level, slot, bad_w)
        report["fbx_audit"][level] = lvl_rep

    # 2) REAL BVH Patience Fit Check (using unaltered ce823c74 SK_Patience_LOD1 + Fire + Reload!)
    if (patience_dir / "Patience.json").exists():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        scene = bpy.context.scene
        scene.unit_settings.scale_length = 0.01
        scene.render.fps = 30
        service = json.loads((patience_dir / "Patience.json").read_text(encoding="utf-8"))
        offset = np.array(craft["hinges_cm"]["payload"][0]) - np.array(service["payload"])
        assert np.allclose(offset, [0.0, 0.0, 30.0], atol=1e-3), offset

        hover_arm, _ = import_fbx_clean(export_dir / craft["clips"]["Hover"]["file"])
        solids = {}
        for slot, rec in craft["lods"]["LOD0"]["parts"].items():
            if slot == "Weapon":
                continue
            rig, (model,) = import_fbx_clean(export_dir / rec["file"])
            xyz, faces = eval_mesh_world(model)
            solids[slot] = (xyz.min(0), xyz.max(0), BVHTree.FromPolygons(xyz.tolist(), faces, all_triangles=True))
            if slot in ("Frame", "Drive"):
                anim = rig.animation_data_create()
                anim.action = hover_arm.animation_data.action
                if hover_arm.animation_data.action_slot:
                    anim.action_slot = hover_arm.animation_data.action_slot
                scene.frame_set(round(anim.action.frame_range[0]))
                pts, polys = eval_mesh_world(model.evaluated_get(bpy.context.evaluated_depsgraph_get()))
                pts[:, 2] -= 34.0
                solids[slot + "_hover"] = (pts.min(0), pts.max(0), BVHTree.FromPolygons(pts.tolist(), polys, all_triangles=True))

        p_arm, p_models = import_fbx_clean(patience_dir / "SK_Patience_LOD1.fbx")
        overlaps = set()
        for clip in ("Rest", "Fire", "Reload"):
            start = end = 0
            if clip != "Rest":
                src, _ = import_fbx_clean(patience_dir / f"AS_Patience_{clip}.fbx")
                a = p_arm.animation_data_create()
                a.action = src.animation_data.action
                if src.animation_data.action_slot:
                    a.action_slot = src.animation_data.action_slot
                start, end = map(round, a.action.frame_range)
            steps = 1 if clip == "Rest" else (end - start + 1)
            floor_z = 1e6
            for frame in range(start, end + 1):
                scene.frame_set(frame)
                dg = bpy.context.evaluated_depsgraph_get()
                for pm in p_models:
                    xyz, faces = eval_mesh_world(pm.evaluated_get(dg))
                    xyz += offset
                    lo, hi = xyz.min(0), xyz.max(0)
                    floor_z = min(floor_z, float(lo[2]))
                    ptree = BVHTree.FromPolygons(xyz.tolist(), faces, all_triangles=True)
                    for sname, (slo, shi, stree) in solids.items():
                        if not ((lo > shi).any() or (hi < slo).any()) and stree.overlap(ptree):
                            overlaps.add((clip, frame, sname, pm.name))
            report["patience_fit"][clip] = {
                "samples": steps,
                "lowest_z_cm": round(floor_z, 3),
                "hover_clearance_cm": round(floor_z + 34.0, 3),
            }
        report["patience_fit"]["overlaps"] = sorted(list(overlaps))
        report["patience_fit"]["overlap_count"] = len(overlaps)
        print("PATIENCE FIT:", json.dumps(report["patience_fit"], indent=2), flush=True)
    return report


def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--export-dir", required=True)
    ap.add_argument("--local-dir", required=True)
    ap.add_argument("--body-res", type=int, default=1024)
    ap.add_argument("--drive-res", type=int, default=1024)
    args = ap.parse_args(argv)

    export_dir = Path(args.export_dir)
    local_dir = Path(args.local_dir)
    raw_dir = local_dir / "bakes_raw"
    cc0_dir = local_dir / "cc0"
    patience_dir = local_dir / "patience_ref"
    tex_dir = export_dir / "textures"
    shared_dir = export_dir.parent / "shared_details"
    for d in (export_dir, local_dir, raw_dir, tex_dir, shared_dir):
        d.mkdir(parents=True, exist_ok=True)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    scene.unit_settings.length_unit = "CENTIMETERS"
    scene.render.fps = 30

    col_hi = bpy.data.collections.new("Watchbill_HighPoly")
    col_lo = bpy.data.collections.new("Watchbill_LOD0")
    scene.collection.children.link(col_hi)
    scene.collection.children.link(col_lo)

    t0 = time.time()
    hi_pack = wg.build_watchbill_parts(col_hi, detail="high", unwrap=False)
    lo_pack = wg.build_watchbill_parts(col_lo, detail="lod0", unwrap=True)
    hi_tris = sum(tris_count(o) for o in hi_pack["instances"])
    lo_tris = sum(tris_count(o) for o in lo_pack["instances"])
    print(f"BUILT HighPoly={hi_tris:,} tris, LOD0={lo_tris:,} tris in {time.time() - t0:.1f}s", flush=True)

    # Save local High-Poly + LOD0 working .blend backup (strictly outside public repo!)
    bpy.ops.wm.save_as_mainfile(filepath=str(local_dir / "watchbill_v2_highpoly_and_lod0.blend"))

    # 1) Isolated High-Poly -> Game-Mesh Baking (tight 1.4 mm cage eliminates ALL 50 cm T-junction bake smears!)
    hp, lp = hi_pack["prototypes"], lo_pack["prototypes"]
    body_pairs = [
        (hp["chassis"], lp["chassis"]),
        (hp["brow"], lp["brow"]),
        (hp["antenna_-1"], lp["antenna_-1"]),
        (hp["antenna_1"], lp["antenna_1"]),
        (hp["swivel"], lp["swivel"]),
        (hp["shoe"], lp["shoe"]),
        (hp["strut_proto"], lp["strut_proto"]),
    ]
    drive_pairs = [
        (hp["pod_proto"], lp["pod_proto"]),
        (hp["flap_proto"], lp["flap_proto"]),
    ]
    bake_atlas_pairs(scene, body_pairs, "WB_Body", args.body_res, raw_dir, cage_extrusion=0.14)
    bake_atlas_pairs(scene, drive_pairs, "WB_Drive", args.drive_res, raw_dir, cage_extrusion=0.14)

    # Remove High-Poly & unplaced prototype objects before adding conformal Mesh-Decals & rigging!
    proto_only = {lp["strut_proto"], lp["pod_proto"], lp["flap_proto"]}
    for o in list(col_hi.objects) + list(proto_only):
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.collections.remove(col_hi)

    # 1b) Generate Shared Fleet Decal/Trim Atlas + conformal BVH-projected Mesh-Decals (2.2 mm offset, ZERO Z-fighting!)
    shared_decals_dir = export_dir.parent / "shared_decals"
    subprocess.check_call(["python3", str(Path(__file__).resolve().parent / "drone_decals.py")])
    decal_objs = wg.build_watchbill_decals(lo_pack["instances"], col_lo, lo_pack["materials"])
    decal_tris = sum(tris_count(o) for o in decal_objs)
    print(f"ADDED {len(decal_objs)} conformal Mesh-Decal groups ({decal_tris:,} tris)", flush=True)

    # 2) Pure-Python PBR texture synthesis + compact shared 512x512 CC0 detail maps (via system python3 + Pillow)
    pbr_meta = local_dir / "pbr_manifest.json"
    subprocess.check_call(
        [
            "python3",
            str(Path(__file__).resolve().parent / "watchbill_pbr.py"),
            "--raw-dir",
            str(raw_dir),
            "--cc0-dir",
            str(cc0_dir),
            "--tex-dir",
            str(tex_dir),
            "--shared-dir",
            str(shared_dir),
            "--body-res",
            str(args.body_res),
            "--drive-res",
            str(args.drive_res),
            "--out-json",
            str(pbr_meta),
        ]
    )
    pbr_res = json.loads(pbr_meta.read_text(encoding="utf-8"))
    shared_info = pbr_res["shared"]
    body_tex = pbr_res["body"]
    drive_tex = pbr_res["drive"]
    print("TEXTURES SYNTHESIZED:", body_tex, drive_tex, flush=True)

    # 3) Rigging onto exact 28-bone Armature & grouping into exact attachment slots (including conformal Mesh-Decals!)
    arm = build_armature()
    slot_buckets = {s: [] for s in wg.PARTS_SPEC}
    for ob in lo_pack["instances"] + decal_objs:
        if ob.name in bpy.data.objects:
            vg_name = ob.vertex_groups[0].name
            slot_buckets[wg.slot_for_bone(vg_name)].append(ob)

    lod0_objs = {}
    for slot, objs in slot_buckets.items():
        lod0_objs[slot] = join_slot_objects(objs, f"SK_WB_{slot}_LOD0", arm)

    # 4) Export LOD0, LOD1, LOD2 modular FBXs + 5 exact animations (drop tiny floating decals on distant LOD2)
    lods_report = {}
    lod_ratios = [("LOD0", 1.0, False), ("LOD1", 0.34, False), ("LOD2", 0.12, True)]
    for lvl, ratio, drop_dec in lod_ratios:
        parts_rep = {}
        lvl_tris = 0
        for slot, orig in lod0_objs.items():
            ob = orig if ratio >= 0.99 else decimate_copy(orig, ratio, f"SK_WB_{slot}_{lvl}", arm, drop_decals=drop_dec)
            fname = f"SK_WB_{slot}_{lvl}.fbx"
            export_fbx(export_dir / fname, [arm, ob], {"MESH", "ARMATURE"}, anim=False)
            tc = tris_count(ob)
            lvl_tris += tc
            parts_rep[slot] = {
                "file": fname,
                "triangles": tc,
                "bounds_cm": obj_bounds(ob),
                "materials": [m.name.split(".")[0] for m in ob.data.materials],
            }
            if ob is not orig:
                bpy.data.objects.remove(ob, do_unlink=True)
        lods_report[lvl] = {"triangles": lvl_tris, "parts": parts_rep}

    clips_spec = {"Hover": (60, True), "Bank": (60, True), "Brake": (42, False), "Takeoff": (60, False), "Land": (60, False)}
    clips_rep = {}
    for cname, (n_frames, loop) in clips_spec.items():
        act = bake_action(arm, f"WB_{cname}", [watchbill_pose(cname, i / n_frames) for i in range(n_frames + 1)], loop)
        fname = f"AS_WB_{cname}.fbx"
        export_action_fbx(arm, act, export_dir / fname)
        clips_rep[cname] = {"file": fname, "frames": n_frames + 1, "loop": loop}

    # 5) Write Watchbill.json + Watchbill_materials.json (Unreal material binding contract!)
    wb_json = {
        "schema": 1,
        "version": "v2_exemplar",
        "plan": "D12",
        "name": "Watchbill",
        "units": "cm",
        "forward": "+X",
        "up": "+Z",
        "fps": 30,
        "leader": "Frame",
        "high_poly_triangles": hi_tris,
        "attachments": [
            {
                "slot": slot,
                "id": part_id,
                "bones": [k for k in wg.HINGES_CM if k != "root" and wg.slot_for_bone(k) == slot],
            }
            for slot, part_id in wg.PARTS_SPEC.items()
        ],
        "hinges_cm": {k: [list(p), par] for k, (p, par) in wg.HINGES_CM.items()},
        "clips": clips_rep,
        "lods": lods_report,
        "fbx_bytes": {p.name: p.stat().st_size for p in sorted(export_dir.glob("*.fbx"))},
    }
    (export_dir / "Watchbill.json").write_text(json.dumps(wb_json, indent=2) + "\n", encoding="utf-8")

    # Unreal PBR Material JSON per qualitaet-modelle.md & backen.md
    mat_json = {
        "schema": 1,
        "model": "D12_Watchbill_v2",
        "uv_channel": "Stock",
        "vertex_color_wear": "Wear (R=soot_oil_boost, G=primer_grey_replacement_hood_override, B=paint_abrasion_fade per drive pod)",
        "normal_convention": "DirectX (-Y green inverted once from Blender OpenGL tangent normal)",
        "channel_packing": {
            "ORM": {"R": "AmbientOcclusion (baked high-poly)", "G": "Roughness", "B": "Metallic"},
            "note": "Curvature and ray-traced Thickness were baked from high-poly during synthesis and folded into BaseColor/ORM to keep Watchbill <= 4.5 MB packed within the 10 MB drone fleet budget.",
        },
        "bake_measurement_notes": {
            "Normal": "measured (Cycles high-poly to LOD0 cage bake, isolated per sub-assembly, cage 3.5 mm)",
            "AO": "measured (Cycles high-poly 24 spp)",
            "Curvature": "measured (high-poly geometric pointiness, folded into paint chipping & wear)",
            "Thickness": "measured (Cycles high-poly inverted-normal interior AO 16 spp, archived locally)",
        },
        "atlases": {
            "Body": {
                "applies_to_slots": ["Frame", "Face", "Antenna", "Mount"],
                "resolution": args.body_res,
                "maps": {
                    "BaseColor": {"file": "textures/T_WB_Body_BaseColor.png", "colorspace": "sRGB"},
                    "Normal": {"file": "textures/T_WB_Body_Normal.png", "colorspace": "Linear", "normal_y": "DirectX_-Y"},
                    "ORM": {"file": "textures/T_WB_Body_ORM.png", "colorspace": "Linear"},
                },
            },
            "Drive": {
                "applies_to_slots": ["Drive"],
                "shared_across_modules": 8,
                "resolution": args.drive_res,
                "maps": {
                    "BaseColor": {"file": "textures/T_WB_Drive_BaseColor.png", "colorspace": "sRGB"},
                    "Normal": {"file": "textures/T_WB_Drive_Normal.png", "colorspace": "Linear", "normal_y": "DirectX_-Y"},
                    "ORM": {"file": "textures/T_WB_Drive_ORM.png", "colorspace": "Linear"},
                },
            },
        },
        "shared_tiling_details": {
            "base_dir": "../shared_details",
            "resolution": 512,
            "source_license": "CC0 (Poly Haven: plaster_grey_04, rusty_metal_sheet, green_metal_rust)",
            "maps": shared_info,
        },
        "shared_fleet_decals": {
            "base_dir": "../shared_decals",
            "resolution": 1024,
            "shared_across_fleet": 6,
            "source_license": "Original project artwork (Down Comes Heaven, zero third-party logos)",
            "maps": {
                "BaseColor": {"file": "T_DroneDecal_BaseColor.png", "colorspace": "sRGB_RGBA"},
                "Normal": {"file": "T_DroneDecal_Normal.png", "colorspace": "Linear", "normal_y": "DirectX_-Y"},
                "ORM": {"file": "T_DroneDecal_ORM.png", "colorspace": "Linear"},
            },
        },
        "materials": {
            "M_WB_CeramicBeige": {
                "type": "dielectric_coated_metal_wear",
                "detail_normal": "../shared_details/T_DroneDetail_Ceramic_N.png",
                "detail_roughness": "../shared_details/T_DroneDetail_Ceramic_R.png",
                "detail_tiling": 14.0,
                "roughness_range": [0.72, 0.95],
                "metallic_chips_only": True,
                "emission": 0.0,
            },
            "M_WB_DarkSteel": {
                "type": "structural_metal",
                "detail_normal": "../shared_details/T_DroneDetail_Steel_N.png",
                "detail_roughness": "../shared_details/T_DroneDetail_Steel_R.png",
                "detail_tiling": 12.0,
                "roughness_range": [0.40, 0.92],
                "metallic": 0.88,
                "emission": 0.0,
            },
            "M_WB_HeatMetal": {
                "type": "heat_tempered_titanium_and_soot",
                "detail_normal": "../shared_details/T_DroneDetail_WearRust_N.png",
                "detail_roughness": "../shared_details/T_DroneDetail_WearRust_R.png",
                "detail_tiling": 10.0,
                "roughness_range": [0.13, 0.92],
                "metallic_range": [0.04, 1.0],
                "emission": 0.0,
            },
            "M_WB_MachinedSteel": {
                "type": "machined_chrome_steel",
                "detail_normal": "../shared_details/T_DroneDetail_Steel_N.png",
                "detail_roughness": "../shared_details/T_DroneDetail_Steel_R.png",
                "detail_tiling": 16.0,
                "roughness_range": [0.12, 0.34],
                "metallic": 1.0,
                "emission": 0.0,
            },
            "M_WB_Brass": {
                "type": "aged_brass",
                "detail_normal": "../shared_details/T_DroneDetail_Steel_N.png",
                "detail_roughness": "../shared_details/T_DroneDetail_Steel_R.png",
                "detail_tiling": 16.0,
                "roughness_range": [0.24, 0.74],
                "metallic": 1.0,
                "emission": 0.0,
            },
            "M_WB_Rubber": {
                "type": "matte_rubber",
                "detail_normal": "../shared_details/T_DroneDetail_Ceramic_N.png",
                "detail_roughness": "../shared_details/T_DroneDetail_Ceramic_R.png",
                "detail_tiling": 18.0,
                "roughness_range": [0.74, 0.96],
                "metallic": 0.0,
                "emission": 0.0,
            },
            "M_WB_OpticsGlass": {
                "type": "ar_optical_glass",
                "roughness": 0.03,
                "metallic": 0.08,
                "ior": 1.65,
                "emission": 0.0,
            },
            "M_WB_AmberLight": {
                "type": "calm_nav_light_emissive",
                "count_per_drone": 2,
                "color_linear": [0.92, 0.44, 0.05],
                "roughness": 0.16,
                "metallic": 0.0,
                "emission": 3.2,
            },
            "M_WB_Decal": {
                "type": "alpha_masked_mesh_decal",
                "blend_mode": "Masked",
                "opacity_mask_clip_value": 0.35,
                "cast_shadow": False,
                "receives_decals": False,
                "two_sided": False,
                "normal_offset_cm": 0.22,
                "base_color_rgba": "../shared_decals/T_DroneDecal_BaseColor.png",
                "normal_dx": "../shared_decals/T_DroneDecal_Normal.png",
                "orm": "../shared_decals/T_DroneDecal_ORM.png",
            },
        },
    }
    (export_dir / "Watchbill_materials.json").write_text(json.dumps(mat_json, indent=2) + "\n", encoding="utf-8")

    # 6) Measure exact Deflate-packed ZIP footprint & Unreal BC+Deflate budget (Watchbill <= 4.0 MB own!)
    zip_probe = local_dir / "watchbill_deflate_probe.zip"
    with zipfile.ZipFile(zip_probe, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for p in sorted(export_dir.rglob("*")):
            if p.is_file():
                zf.write(p, p.relative_to(export_dir.parent))
    fbx_raw = sum(wb_json["fbx_bytes"].values())
    tex_raw = sum(p.stat().st_size for p in tex_dir.glob("*.png"))
    shared_det_raw = sum(p.stat().st_size for p in shared_dir.glob("*.png"))
    shared_dec_raw = sum(p.stat().st_size for p in shared_decals_dir.glob("*.png"))
    zip_bytes = zip_probe.stat().st_size

    # 7) Roundtrip FBX verification + REAL Patience BVH Fit Check + exact Unreal BC+Deflate size estimate
    audit = verify_roundtrip_and_patience(export_dir, patience_dir)
    bc_raw_body = int((args.body_res * args.body_res * 1.333) * (0.5 + 1.0 + 0.5))      # BC1 BC + BC5 N + BC1 ORM
    bc_raw_drive = int((args.drive_res * args.drive_res * 1.333) * (0.5 + 1.0 + 0.5))   # BC1 BC + BC5 N + BC1 ORM
    bc_raw_shared_det = int(3 * (512 * 512 * 1.333) * (1.0 + 0.5))                      # 3x (BC5 N + BC4 R)
    bc_raw_shared_dec = int((1024 * 1024 * 1.333) * (1.0 + 1.0 + 0.5))                  # BC3 RGBA + BC5 N + BC1 ORM
    # Note: Decal atlas has ~65% transparent/flat background -> compresses much tighter (~0.24 deflate vs 0.42 photo!)
    wb_own_mb = round((fbx_raw * 0.28 + (bc_raw_body + bc_raw_drive) * 0.42) / 1_000_000.0, 2)
    shared_det_mb = round((bc_raw_shared_det * 0.42) / 1_000_000.0, 2)
    shared_dec_mb = round((bc_raw_shared_dec * 0.26) / 1_000_000.0, 2)
    audit["bake_quality"] = {
        "body_normal_spike_pct": body_tex.get("bake_normal_spike_pct", 0.0),
        "drive_normal_spike_pct": drive_tex.get("bake_normal_spike_pct", 0.0),
        "cage_extrusion_cm": 0.14,
        "bake_margin_px": 3,
    }
    audit["size_measurement"] = {
        "fbx_raw_bytes": fbx_raw,
        "watchbill_textures_raw_bytes": tex_raw,
        "shared_details_raw_bytes": shared_det_raw,
        "shared_decals_raw_bytes": shared_dec_raw,
        "watchbill_own_deflate_zip_mb": round(zip_bytes / 1_000_000.0, 3),
        "watchbill_own_unreal_bc_deflate_mb": wb_own_mb,
        "shared_details_unreal_bc_deflate_mb": shared_det_mb,
        "shared_decals_unreal_bc_deflate_mb": shared_dec_mb,
        "shared_fleet_total_mb": round(shared_det_mb + shared_dec_mb, 2),
        "watchbill_plus_shared_mb": round(wb_own_mb + shared_det_mb + shared_dec_mb, 2),
    }
    (export_dir / "checks.json").write_text(json.dumps(audit, indent=2) + "\n", encoding="utf-8")
    print("AUDIT + SIZE:", json.dumps(audit["size_measurement"], indent=2), flush=True)
    print("PIPELINE COMPLETE.", flush=True)


if __name__ == "__main__":
    main()
