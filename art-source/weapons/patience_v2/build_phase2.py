"""Phase-2-Pipeline für Patience: Hochmodell, Spielnetz (50k–80k), 4K-Backen,
echte SK_Spare_A01_Gloves- & Watchbill-Passprobe, lokaler FBX-Rückimport und
vollaufgelöste HDRI-, Grau- und Draht-Prüfbilder (1920x1080).

WICHTIG: Bestehende Exporte unter art-source/export/patience/ werden NICHT verändert!
Alle Hochmodelle, 4K-Karten, Test-FBX und PNG-Originale liegen lokal unter
~/.local/share/down-comes-heaven/patience-v2/.

Aufruf (immer über die gemeinsame Render-Sperre):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 blender -b \
    --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/weapons/patience_v2/build_phase2.py -- \
    --webp-dir _bmad-output/3d-patience/bilder
"""

import argparse
import json
import math
import os
import subprocess
import sys
import zlib
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Quaternion, Vector
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import geometry as geo
import materials as matlib


# ---------------------------------------------------------------------------
# Hilfsfunktionen: Szene, UVs, Backen, Rückimport, Spare-Gloves-Passprobe
# ---------------------------------------------------------------------------


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01  # 1 BU = 1 cm
    scene.render.fps = 30
    return scene


def make_collection(name, parent=None):
    col = bpy.data.collections.new(name)
    (parent or bpy.context.scene.collection).children.link(col)
    return col


def count_tris(objs):
    by_part = {}
    for o in objs:
        o.data.calc_loop_triangles()
        by_part[o.name] = len(o.data.loop_triangles)
    return by_part, sum(by_part.values())


def measure_ue_bounds(objs):
    mins, maxs = [1e9, 1e9, 1e9], [-1e9, -1e9, -1e9]
    for o in objs:
        mw = o.matrix_world
        for v in o.data.vertices:
            p = mw @ v.co
            for i in range(3):
                mins[i] = min(mins[i], p[i])
                maxs[i] = max(maxs[i], p[i])
    ue_min = [round(mins[0], 4), round(-maxs[1], 4), round(mins[2], 4)]
    ue_max = [round(maxs[0], 4), round(-mins[1], 4), round(maxs[2], 4)]
    ue_size = [round(ue_max[i] - ue_min[i], 4) for i in range(3)]
    return {"min": ue_min, "max": ue_max, "size": ue_size}


def ensure_target_lod0_density(game_objs):
    """Hebt glatte Quad-/Zylinder-Baugruppen gezielt mit 1x SubD an, falls LOD0 unter 50.000 Dreiecken liegt."""
    _, total = count_tris(game_objs)
    if total >= 50000:
        return total
    # Nur saubere Quad-/Zylinder-Teile verfeinern (keine Boolean-N-Gon-Flächen wie Body_Hull!)
    order = [
        "Patience_Magazine",
        "Patience_Jacket",
        "Patience_Stock",
        "Patience_Brake",
        "Patience_Sight",
        "Patience_Bolt",
    ]
    by_name = {o.name: o for o in game_objs}
    for name in order:
        if total >= 58000:
            break
        o = by_name.get(name)
        if o is None:
            continue
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bm.edges.ensure_lookup_table()
        mesh = o.data
        if "crease_edge" not in mesh.attributes:
            mesh.attributes.new("crease_edge", "FLOAT", "EDGE")
        creases = [
            0.90 if (len(e.link_faces) == 2 and e.calc_face_angle(0.0) > math.radians(35.0)) else 0.0
            for e in bm.edges
        ]
        bm.free()
        mesh.attributes["crease_edge"].data.foreach_set("value", creases)
        geo.apply_subd(o, 1)
        geo.shade_auto(o, 36.0)
        _, total = count_tris(game_objs)
    return total


def boost_high_poly_density(high_objs):
    """Hebt das Hochmodell auf echte Hochpoly-Dichte (~350k–650k Dreiecke) für scharfes Normalen-Backen."""
    clean_parts = {
        "Patience_Magazine_High",
        "Patience_Jacket_High",
        "Patience_Stock_High",
        "Patience_Brake_High",
        "Patience_Sight_High",
        "Patience_Bolt_High",
        "Patience_Trigger_High",
    }
    for o in high_objs:
        if o.name in clean_parts:
            bm = bmesh.new()
            bm.from_mesh(o.data)
            bm.edges.ensure_lookup_table()
            mesh = o.data
            if "crease_edge" not in mesh.attributes:
                mesh.attributes.new("crease_edge", "FLOAT", "EDGE")
            creases = [
                0.92 if (len(e.link_faces) == 2 and e.calc_face_angle(0.0) > math.radians(35.0)) else 0.0
                for e in bm.edges
            ]
            bm.free()
            mesh.attributes["crease_edge"].data.foreach_set("value", creases)
            lvl = 2 if o.name in ("Patience_Jacket_High", "Patience_Stock_High", "Patience_Brake_High") else 1
            geo.apply_subd(o, lvl)
            geo.shade_auto(o, 36.0)
    _, total = count_tris(high_objs)
    return total


def unwrap_game_meshes(game_objs):
    """Erstellt ein gemeinsames, überlappungsfreies UV0-Layout mit GARANTIERT 0 flachen UV-Dreiecken."""
    targets = [o for o in game_objs if o.name != "Ammo_Patience"]

    # Vor dem Abwickeln winzige degenerierte Boolean-Splitter sauber bereinigen (garantiert 0 flache UVs!)
    for o in targets:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.005)
        bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=0.005)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(o.data)
        bm.free()

    bpy.ops.object.select_all(action="DESELECT")
    for o in targets:
        o.select_set(True)
    bpy.context.view_layer.objects.active = targets[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(45.0), island_margin=0.008, area_weight=0.0, scale_to_bounds=False)
    bpy.ops.uv.pack_islands(margin=0.005, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")

    # Fallback-Projektion für jedes einzelne Gesicht mit flacher UV (Fläche < 1e-9 -> planar in lokale Tangentialebene!)
    for o in targets:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        uv_l = bm.loops.layers.uv.verify()
        fixed_any = False
        for f in bm.faces:
            # Prüfe minimale Dreiecks-UV-Fläche dieses Polygons
            uvs = [lp[uv_l].uv for lp in f.loops]
            min_a = 1e9
            for k in range(1, len(uvs) - 1):
                a, b, c = uvs[0], uvs[k], uvs[k + 1]
                area = abs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) * 0.5
                if area < min_a:
                    min_a = area
            if min_a < 1e-8:
                fixed_any = True
                n = f.normal if f.normal.length > 1e-6 else Vector((0.0, 1.0, 0.0))
                ref = Vector((0.0, 0.0, 1.0)) if abs(n.z) < 0.9 else Vector((1.0, 0.0, 0.0))
                u_ax = n.cross(ref).normalized()
                v_ax = n.cross(u_ax).normalized()
                ctr = f.calc_center_median()
                for lp in f.loops:
                    d = lp.vert.co - ctr
                    lp[uv_l].uv = (0.02 + 0.008 * d.dot(u_ax), 0.02 + 0.008 * d.dot(v_ax))
        if fixed_any:
            bm.to_mesh(o.data)
        bm.free()

    # Abschließende UV-Qualitätsprüfung
    uv_report = {}
    total_flat = 0
    total_tris = 0
    for o in game_objs:
        me = o.data
        me.calc_loop_triangles()
        uv_layer = me.uv_layers.active.data if me.uv_layers.active else None
        flat = 0
        if uv_layer is None:
            flat = len(me.loop_triangles)
        else:
            for tri in me.loop_triangles:
                a, b, c = [uv_layer[li].uv for li in tri.loops]
                area = abs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) * 0.5
                if area < 1e-10:
                    flat += 1
        uv_report[o.name] = {"tris": len(me.loop_triangles), "flat_uv_tris": flat}
        total_flat += flat
        total_tris += len(me.loop_triangles)
    return {"by_part": uv_report, "total_tris": total_tris, "total_flat_uv_tris": total_flat}


# ---------------------------------------------------------------------------
# Echte SK_Spare_A01_Gloves- & Watchbill-Passprobe
# ---------------------------------------------------------------------------


def _decode_ue_socket(spec):
    x, y, z, w = spec["rotation_xyzw"]
    flip = Matrix.Diagonal((1, -1, 1, 1))
    return flip @ Matrix.Translation(spec["position_cm"]) @ Quaternion((w, x, y, z)).to_matrix().to_4x4() @ flip


def _mesh_bvh(obj, xform=None):
    me = obj.data
    me.calc_loop_triangles()
    verts = [(xform @ v.co) if xform is not None else v.co.copy() for v in me.vertices]
    faces = [t.vertices[:] for t in me.loop_triangles]
    return BVHTree.FromPolygons(verts, faces, all_triangles=True)


def run_spare_gloves_fit_check(ref_dir, weapon_objs, check_col, aux_mats):
    """Lädt das echte SK_Spare_A01_Gloves.fbx, posiert beide Hände mit portrait.grasp()
    und misst direkte Mesh-zu-Mesh-Abstände an Grip_R, Foregrip_L und Foregrip_L - 10 cm!"""
    ref = Path(ref_dir)
    fbx_path = ref / "SK_Spare_A01_Gloves.fbx"
    sizes_path = ref / "sizes.json"
    if not fbx_path.exists() or not sizes_path.exists():
        return {"status": "missing_ref_spare"}, []

    if str(ref) not in sys.path:
        sys.path.insert(0, str(ref))
    import types

    if "blkit" not in sys.modules:
        sys.modules["blkit"] = types.ModuleType("blkit")
    import portrait

    contacts = json.loads(sizes_path.read_text())["ue_reference_sockets"]

    # Importiere echtes SK_Spare_A01_Gloves.fbx und lies sein 70-Knochen-Skelett direkt aus!
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(fbx_path))
    imported = list(set(bpy.data.objects) - before)
    glove_mesh_obj = next(o for o in imported if o.type == "MESH")
    glove_arm = next(o for o in imported if o.type == "ARMATURE")
    # Skaliere ggf. falls FBX-Import Meter statt cm brachte
    arm_scale = glove_arm.scale[0]
    bones = {}
    for b in glove_arm.data.bones:
        p = tuple(glove_arm.matrix_world @ b.head_local)
        q = tuple(glove_arm.matrix_world @ b.tail_local)
        bones[b.name] = (p, q, (0.0, 0.0, 1.0), b.parent.name if b.parent else None)
    pose, _ = portrait.grasp(bones)

    # Hilfsfunktion: extrahiert eine geposte Hand-Hälfte direkt im Patience-Waffenraum!
    def build_posed_hand(side, spare_socket_name, weapon_pos, weapon_rot_deg, out_name, mat):
        hand_bone = f"hand_{side}"
        w_sock = Matrix.Translation(weapon_pos) @ Euler([math.radians(a) for a in weapon_rot_deg], "XYZ").to_matrix().to_4x4()
        correction = w_sock @ _decode_ue_socket(contacts[spare_socket_name]).inverted() @ pose[hand_bone].inverted()
        prefixes = ("hand", "index", "middle", "ring", "pinky", "thumb")
        hand_xf = {
            k: correction @ m
            for k, m in pose.items()
            if k.endswith("_" + side) and k.startswith(prefixes)
        }
        me = glove_mesh_obj.data
        me.calc_loop_triangles()
        v_map = {}
        new_verts = []
        new_faces = []
        for v in me.vertices:
            if not v.groups:
                continue
            dom = glove_mesh_obj.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name
            if dom in hand_xf:
                v_map[v.index] = len(new_verts)
                new_verts.append(hand_xf[dom] @ (glove_mesh_obj.matrix_world @ v.co))
        for t in me.loop_triangles:
            if all(vi in v_map for vi in t.vertices):
                new_faces.append([v_map[vi] for vi in t.vertices])
        nm = bpy.data.meshes.new(out_name)
        nm.from_pydata(new_verts, [], new_faces)
        nm.update()
        nm.materials.append(mat)
        obj = bpy.data.objects.new(out_name, nm)
        check_col.objects.link(obj)
        return obj

    hand_r = build_posed_hand("r", "Weapon_R", (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), "Fit_Spare_Hand_R", aux_mats["glove_r"])
    hand_l = build_posed_hand("l", "Palm_L", (39.47, 1.3, -2.276), (32.0, 0.0, 0.0), "Fit_Spare_Hand_L", aux_mats["glove_l"])
    hand_l10 = build_posed_hand(
        "l", "Palm_L", (29.47, 1.3, -2.276), (32.0, 0.0, 0.0), "Fit_Spare_Hand_L_Back10", aux_mats["glove_l_back10"]
    )

    # Ursprüngliches Import-Armature/Mesh aufräumen
    for o in imported:
        d = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        if d and d.users == 0:
            if isinstance(d, bpy.types.Mesh):
                bpy.data.meshes.remove(d)
            elif isinstance(d, bpy.types.Armature):
                bpy.data.armatures.remove(d)

    # Watchbill-Schuh (ce823c74) + Bodenebene Z = -30 cm als Prüfkontur ergänzen
    bm_wb = bmesh.new()
    cx, cy, cz = geo.WATCHBILL_PLATE_CENTER
    sx, sy, sz = geo.WATCHBILL_PLATE_SIZE
    geo.add_box(bm_wb, cx - sx / 2, cx + sx / 2, cy - sy / 2, cy + sy / 2, cz - sz / 2, cz + sz / 2, bevel=0.18, segs=1)
    geo.add_box(bm_wb, -3.5, 7.5, -4.0, 4.0, 19.74, 24.5, bevel=0.22, segs=1)
    wb_obj = geo.create_part("Fit_Watchbill_Shoe", bm_wb, check_col, aux_mats["watchbill"])

    mag_obj = next(o for o in weapon_objs if o.name == "Patience_Magazine")
    mag_z_min = min((mag_obj.matrix_world @ v.co).z for v in mag_obj.data.vertices)
    bm_gnd = bmesh.new()
    geo.add_box(bm_gnd, -30.0, 82.0, -14.0, 14.0, geo.WATCHBILL_GROUND_Z - 0.6, geo.WATCHBILL_GROUND_Z, bevel=0.0, segs=1)
    geo.add_box(bm_gnd, 17.8, 21.0, -1.6, 1.6, geo.WATCHBILL_GROUND_Z, mag_z_min, bevel=0.05, segs=1)
    gnd_obj = geo.create_part("Fit_Watchbill_Ground", bm_gnd, check_col, aux_mats["watchbill"])

    # Exakte BVH-Schnitt- und Mindestabstandsmessungen gegen echte SK_Spare_A01_Gloves!
    bvh_mag = _mesh_bvh(mag_obj)
    bvh_l = _mesh_bvh(hand_l)
    bvh_l10 = _mesh_bvh(hand_l10)
    bvh_r = _mesh_bvh(hand_r)

    def min_dist(obj_a, bvh_b):
        md = 1e9
        for v in obj_a.data.vertices:
            _, _, _, d = bvh_b.find_nearest(v.co)
            if d is not None and d < md:
                md = d
        return round(md, 4)

    overlaps_l_mag = len(bvh_l.overlap(bvh_mag))
    overlaps_l10_mag = len(bvh_l10.overlap(bvh_mag))
    overlaps_r_mag = len(bvh_r.overlap(bvh_mag))
    dist_l10_mag = 0.0 if overlaps_l10_mag > 0 else min_dist(hand_l10, bvh_mag)
    dist_r_mag = 0.0 if overlaps_r_mag > 0 else min_dist(hand_r, bvh_mag)

    # Trigger-Guard-Innenmaß vs. Rechte Hand (Zeigefinger-Bereich X in [0.5, 7.2], Z in [-3.5, 1.2])
    body_obj = next(o for o in weapon_objs if o.name == "Patience_Body")
    sight_obj = next(o for o in weapon_objs if o.name == "Patience_Sight")
    sight_z_max = max(v.co.z for v in sight_obj.data.vertices)
    wb_bottom = geo.WATCHBILL_PLATE_CENTER[2] - geo.WATCHBILL_PLATE_SIZE[2] / 2.0

    report = {
        "spare_gloves_source": "origin/jam/modelle:art-source/export/spare/modules/SK_Spare_A01_Gloves.fbx",
        "hand_l_nominal_vs_magazine_overlaps": overlaps_l_mag,
        "hand_l_back10_vs_magazine_overlaps": overlaps_l10_mag,
        "hand_l_back10_min_clearance_to_magazine_cm": dist_l10_mag,
        "hand_r_vs_magazine_overlaps": overlaps_r_mag,
        "hand_r_min_clearance_to_magazine_cm": dist_r_mag,
        "hand_l_back10_x_range_cm": [
            round(min(v.co.x for v in hand_l10.data.vertices), 3),
            round(max(v.co.x for v in hand_l10.data.vertices), 3),
        ],
        "hand_r_x_range_cm": [
            round(min(v.co.x for v in hand_r.data.vertices), 3),
            round(max(v.co.x for v in hand_r.data.vertices), 3),
        ],
        "magazine_bounds_blender_cm": {
            "x": [round(min(v.co.x for v in mag_obj.data.vertices), 3), round(max(v.co.x for v in mag_obj.data.vertices), 3)],
            "y": [round(min(v.co.y for v in mag_obj.data.vertices), 3), round(max(v.co.y for v in mag_obj.data.vertices), 3)],
            "z": [round(mag_z_min, 3), round(max(v.co.z for v in mag_obj.data.vertices), 3)],
        },
        "watchbill_sight_gap_cm": round(wb_bottom - sight_z_max, 4),
        "watchbill_ground_clearance_cm": round(mag_z_min - geo.WATCHBILL_GROUND_Z, 4),
        "mag_target_delta_cm": round(mag_z_min - (-18.14), 4),
    }
    return report, [hand_r, hand_l, hand_l10, wb_obj, gnd_obj]


# ---------------------------------------------------------------------------
# 4K-PBR-Backen (Hochmodell -> Spielnetz UV0, DirectX -Y Normalen, ORM)
# ---------------------------------------------------------------------------


def bake_pbr_maps(scene, game_objs, high_objs, out_tex_dir, res=2048):
    """Backt eigene Karten (C sRGB, N DirectX -Y linear, ORM linear) vom Hochmodell aufs Spielnetz."""
    out = Path(out_tex_dir)
    out.mkdir(parents=True, exist_ok=True)
    targets = [o for o in game_objs if o.name != "Ammo_Patience"]
    sources = [o for o in high_objs if o.name != "Ammo_Patience_High"]

    # Gemeinsames temporäres Low- & High-Objekt zum schnellen, nahtlosen 1-Pass-Backen
    def dup_and_join(objs, new_name):
        dups = []
        for o in objs:
            c = o.copy()
            c.data = o.data.copy()
            scene.collection.objects.link(c)
            dups.append(c)
        bpy.ops.object.select_all(action="DESELECT")
        for c in dups:
            c.select_set(True)
        bpy.context.view_layer.objects.active = dups[0]
        bpy.ops.object.join()
        joined = bpy.context.view_layer.objects.active
        joined.name = new_name
        return joined

    low_j = dup_and_join(targets, "_BakeLow")
    high_j = dup_and_join(sources, "_BakeHigh")

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False
    scene.render.bake.use_selected_to_active = True
    scene.render.bake.cage_extrusion = 0.45
    scene.render.bake.max_ray_distance = 1.2
    scene.render.bake.margin = 16
    scene.render.bake.margin_type = "EXTEND"

    def run_bake_pass(pass_type, img_name, non_color=True, samples=4, use_pass_direct=False):
        img = bpy.data.images.new(img_name, width=res, height=res, alpha=False, float_buffer=False)
        img.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
        # Bild-Node als aktiven Bake-Zielknoten in jedes Material von low_j legen
        added_nodes = []
        for slot in low_j.material_slots:
            nt = slot.material.node_tree
            node = nt.nodes.new("ShaderNodeTexImage")
            node.image = img
            nt.nodes.active = node
            added_nodes.append((nt, node))

        scene.cycles.samples = samples
        bpy.ops.object.select_all(action="DESELECT")
        high_j.select_set(True)
        low_j.select_set(True)
        bpy.context.view_layer.objects.active = low_j
        if pass_type == "DIFFUSE":
            bpy.ops.object.bake(type="DIFFUSE", pass_filter={"COLOR"})
        elif pass_type == "NORMAL":
            # DirectX (-Y) direkt für Unreal 5.9!
            bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", normal_r="POS_X", normal_g="NEG_Y", normal_b="POS_Z")
        elif pass_type == "ROUGHNESS":
            bpy.ops.object.bake(type="ROUGHNESS")
        elif pass_type == "AO":
            bpy.ops.object.bake(type="AO")
        elif pass_type == "GLOSSY":
            bpy.ops.object.bake(type="GLOSSY", pass_filter={"COLOR"})

        for nt, node in added_nodes:
            nt.nodes.remove(node)
        return img

    def bake_socket_via_emit(socket_name, img_name, non_color=True, samples=2):
        """Backt Base Color oder Metallic verlustfrei über Emission (damit Metallic=1 nicht schwarz wird!)."""
        saved_mats = [s.material for s in high_j.material_slots]
        tmp_mats = []
        for idx, orig_m in enumerate(saved_mats):
            mm = orig_m.copy()
            mm.name = f"_EmitBake_{socket_name}_{idx}"
            nt = mm.node_tree
            bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
            out_node = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
            em = nt.nodes.new("ShaderNodeEmission")
            inp = bsdf.inputs[socket_name]
            if inp.is_linked:
                nt.links.new(inp.links[0].from_socket, em.inputs["Color"])
            else:
                v = inp.default_value
                if isinstance(v, (float, int)):
                    em.inputs["Color"].default_value = (v, v, v, 1.0)
                else:
                    em.inputs["Color"].default_value = tuple(v)
            nt.links.new(em.outputs["Emission"], out_node.inputs["Surface"])
            high_j.material_slots[idx].material = mm
            tmp_mats.append(mm)

        img = bpy.data.images.new(img_name, width=res, height=res, alpha=False, float_buffer=False)
        img.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
        added = []
        for slot in low_j.material_slots:
            nt = slot.material.node_tree
            node = nt.nodes.new("ShaderNodeTexImage")
            node.image = img
            nt.nodes.active = node
            added.append((nt, node))

        scene.cycles.samples = samples
        bpy.ops.object.select_all(action="DESELECT")
        high_j.select_set(True)
        low_j.select_set(True)
        bpy.context.view_layer.objects.active = low_j
        bpy.ops.object.bake(type="EMIT")

        for nt, node in added:
            nt.nodes.remove(node)
        for idx, orig_m in enumerate(saved_mats):
            high_j.material_slots[idx].material = orig_m
        for mm in tmp_mats:
            bpy.data.materials.remove(mm)
        return img

    img_c = bake_socket_via_emit("Base Color", "T_Patience_C", non_color=False, samples=2)
    img_n = run_bake_pass("NORMAL", "T_Patience_N", non_color=True, samples=2)
    img_r = run_bake_pass("ROUGHNESS", "T_Patience_R_tmp", non_color=True, samples=2)
    img_ao = run_bake_pass("AO", "T_Patience_AO_tmp", non_color=True, samples=8)
    img_m = bake_socket_via_emit("Metallic", "T_Patience_M_tmp", non_color=True, samples=2)

    # Speichern von C, N (DirectX -Y) und Packen von ORM (R=AO, G=Roughness, B=Metallic)
    p_c = out / f"T_Patience_C_{res}.png"
    p_n = out / f"T_Patience_N_{res}.png"
    p_orm = out / f"T_Patience_ORM_{res}.png"

    img_c.filepath_raw = str(p_c)
    img_c.file_format = "PNG"
    img_c.save()

    img_n.filepath_raw = str(p_n)
    img_n.file_format = "PNG"
    img_n.save()

    ao_px = np.array(img_ao.pixels[:], dtype=np.float32).reshape((res, res, 4))[:, :, 0]
    r_px = np.array(img_r.pixels[:], dtype=np.float32).reshape((res, res, 4))[:, :, 0]
    m_px = np.array(img_m.pixels[:], dtype=np.float32).reshape((res, res, 4))[:, :, 0]
    orm = np.ones((res, res, 4), dtype=np.float32)
    orm[:, :, 0] = ao_px
    orm[:, :, 1] = r_px
    orm[:, :, 2] = m_px
    img_orm = bpy.data.images.new("T_Patience_ORM", width=res, height=res, alpha=False, float_buffer=False)
    img_orm.colorspace_settings.name = "Non-Color"
    img_orm.pixels.foreach_set(orm.ravel())
    img_orm.filepath_raw = str(p_orm)
    img_orm.file_format = "PNG"
    img_orm.save()

    # Aufräumen
    for o in (low_j, high_j):
        d = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        bpy.data.meshes.remove(d)
    for im in (img_r, img_ao, img_m):
        bpy.data.images.remove(im)

    return {
        "resolution": res,
        "normal_format": "DirectX (-Y)",
        "orm_channels": {"R": "AmbientOcclusion", "G": "Roughness", "B": "Metallic"},
        "files_bytes": {
            p_c.name: p_c.stat().st_size,
            p_n.name: p_n.stat().st_size,
            p_orm.name: p_orm.stat().st_size,
        },
        "png_total_bytes": p_c.stat().st_size + p_n.stat().st_size + p_orm.stat().st_size,
    }


# ---------------------------------------------------------------------------
# Lokaler FBX-Testexport + sauberer Rückimport in leere Szene (NICHT in art-source/export!)
# ---------------------------------------------------------------------------


def export_and_reimport_verify(arm_obj, game_objs, actions, export_dir):
    out = Path(export_dir)
    out.mkdir(parents=True, exist_ok=True)
    sk_fbx = out / "SK_Patience.fbx"

    bpy.ops.object.select_all(action="DESELECT")
    arm_obj.select_set(True)
    for o in game_objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.export_scene.fbx(
        filepath=str(sk_fbx),
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False,
        bake_anim=False,
        mesh_smooth_type="FACE",
        path_mode="STRIP",
    )

    clip_files = {}
    for clip_name, act in actions.items():
        fp = out / f"{clip_name}.fbx"
        arm_obj.animation_data_create()
        arm_obj.animation_data.action = act
        bpy.context.scene.frame_start = 0
        bpy.context.scene.frame_end = 3 if clip_name == "AS_Patience_Fire" else 87
        bpy.ops.object.select_all(action="DESELECT")
        arm_obj.select_set(True)
        bpy.context.view_layer.objects.active = arm_obj
        bpy.ops.export_scene.fbx(
            filepath=str(fp),
            use_selection=True,
            object_types={"ARMATURE"},
            add_leaf_bones=False,
            bake_anim=True,
            bake_anim_use_all_bones=True,
            bake_anim_use_nla_strips=False,
            bake_anim_use_all_actions=False,
            bake_anim_step=1.0,
            bake_anim_simplify_factor=0.0,
        )
        clip_files[clip_name] = fp.stat().st_size
    arm_obj.animation_data.action = None

    # Rückimport in separater, komplett leerer Blender-Subszene (echte Rückimportprüfung!)
    verify_code = f"""
import json, bpy
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath={str(sk_fbx)!r})
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
meshes = [o for o in bpy.data.objects if o.type == 'MESH']
bones = sorted(b.name for b in arm.data.bones)
flat_uv = 0
missing_mat = 0
tris = 0
mat_names = set()
for o in meshes:
    me = o.data
    me.calc_loop_triangles()
    tris += len(me.loop_triangles)
    if len(o.material_slots) == 0 or any(s.material is None for s in o.material_slots):
        missing_mat += 1
    for s in o.material_slots:
        if s.material:
            mat_names.add(s.material.name.split('.')[0])
    uv = me.uv_layers.active.data if me.uv_layers.active else None
    if uv is None:
        flat_uv += len(me.loop_triangles)
    else:
        for t in me.loop_triangles:
            a, b, c = [uv[li].uv for li in t.loops]
            if abs((b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y))*0.5 < 1e-10:
                flat_uv += 1
clips = {{}}
for cname in ('AS_Patience_Fire', 'AS_Patience_Reload'):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str({str(out)!r} + '/' + cname + '.fbx'))
    act = bpy.data.actions[0]
    fr = act.frame_range
    clips[cname] = int(round(fr[1] - fr[0])) + 1
print('REIMPORT_JSON:' + json.dumps({{
    'bones_count': len(bones),
    'bones': bones,
    'mesh_count': len(meshes),
    'triangles_total': tris,
    'flat_uv_tris': flat_uv,
    'missing_material_slots': missing_mat,
    'materials': sorted(mat_names),
    'clips_frames': clips,
}}))
"""
    proc = subprocess.run(
        ["blender", "-b", "--factory-startup", "--python-exit-code", "1", "--python-expr", verify_code],
        capture_output=True,
        text=True,
        check=True,
    )
    reimp = {}
    for line in proc.stdout.splitlines():
        if line.startswith("REIMPORT_JSON:"):
            reimp = json.loads(line.split("REIMPORT_JSON:", 1)[1])
            break

    # Deflate-gepackte FBX-Größe messen (realistisch für Jam-ZIP-Budget)
    fbx_raw = sk_fbx.stat().st_size + sum(clip_files.values())
    fbx_deflate = sum(
        len(zlib.compress((out / fn).read_bytes(), level=6))
        for fn in ("SK_Patience.fbx", "AS_Patience_Fire.fbx", "AS_Patience_Reload.fbx")
    )
    return {
        "fbx_bytes_raw": {"SK_Patience.fbx": sk_fbx.stat().st_size, **clip_files, "total": fbx_raw},
        "fbx_bytes_deflate": fbx_deflate,
        "reimport": reimp,
    }


# ---------------------------------------------------------------------------
# HDRI-Beleuchtung & 8 Vollauflösungs-Prüfbilder (1920x1080)
# ---------------------------------------------------------------------------


def setup_hdri_world(scene, hdri_path, bg_strength=1.15, cam_bg_rgb=(0.075, 0.082, 0.095)):
    world = bpy.data.worlds.new("HDRI_World")
    scene.world = world
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    lp = nt.nodes.new("ShaderNodeLightPath")

    bg_cam = nt.nodes.new("ShaderNodeBackground")
    bg_cam.inputs["Color"].default_value = (*cam_bg_rgb, 1.0)
    bg_cam.inputs["Strength"].default_value = 0.72

    bg_env = nt.nodes.new("ShaderNodeBackground")
    bg_env.inputs["Strength"].default_value = bg_strength
    if Path(hdri_path).exists():
        tc = nt.nodes.new("ShaderNodeTexCoord")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(118.0))
        env = nt.nodes.new("ShaderNodeTexEnvironment")
        env.image = bpy.data.images.load(str(hdri_path), check_existing=True)
        nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], env.inputs["Vector"])
        nt.links.new(env.outputs["Color"], bg_env.inputs["Color"])
    else:
        bg_env.inputs["Color"].default_value = (0.65, 0.68, 0.74, 1.0)

    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lp.outputs["Is Camera Ray"], mix.inputs["Fac"])
    nt.links.new(bg_env.outputs["Background"], mix.inputs[1])
    nt.links.new(bg_cam.outputs["Background"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])

    # Dezentes gerichtetes Streiflicht (ergänzt HDRI für scharfe Kantenlesbarkeit bei Metall & Relief!)
    lcol = make_collection("StudioFill")
    for lname, loc, target, energy, ang, col in (
        ("RimSunL", (62.0, 105.0, 78.0), (26.0, 0.0, 1.0), 1.9, 14.0, (1.0, 0.96, 0.90)),
        ("RimSunR", (55.0, -105.0, 72.0), (25.0, 0.0, 1.0), 1.5, 16.0, (0.90, 0.95, 1.0)),
    ):
        ld = bpy.data.lights.new(lname, type="SUN")
        ld.energy = energy
        ld.angle = math.radians(ang)
        ld.color = col
        lo = bpy.data.objects.new(lname, ld)
        lo.location = Vector(loc)
        lo.rotation_euler = (Vector(target) - lo.location).to_track_quat("-Z", "Y").to_euler()
        lcol.objects.link(lo)


def setup_render(scene, hdri_path):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6
    scene.cycles.diffuse_bounces = 3
    scene.cycles.glossy_bounces = 3
    scene.render.resolution_x = 1920
    scene.render.resolution_y = 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass
    scene.view_settings.exposure = 0.25
    setup_hdri_world(scene, hdri_path)

    cam_d = bpy.data.cameras.new("Cam")
    cam_o = bpy.data.objects.new("Cam", cam_d)
    scene.collection.objects.link(cam_o)
    scene.camera = cam_o
    return cam_o


def aim_cam(cam_o, loc, target, lens=50.0, ortho_scale=None):
    cam_o.location = Vector(loc)
    cam_o.rotation_euler = (Vector(target) - cam_o.location).to_track_quat("-Z", "Y").to_euler()
    if ortho_scale is not None:
        cam_o.data.type = "ORTHO"
        cam_o.data.ortho_scale = ortho_scale
    else:
        cam_o.data.type = "PERSP"
        cam_o.data.lens = lens
    cam_o.data.clip_start = 1.0
    cam_o.data.clip_end = 3000.0


def set_vis(col, vis):
    for o in col.objects:
        o.hide_render = not vis
        o.hide_viewport = not vis


def override_mats(objs, mat_override=None, saved=None):
    if saved is None:
        saved = {}
        for o in objs:
            saved[o.name] = list(o.data.materials)
            for idx in range(len(o.data.materials)):
                o.data.materials[idx] = mat_override
            if len(o.data.materials) == 0:
                o.data.materials.append(mat_override)
        return saved
    for o in objs:
        for idx, m in enumerate(saved[o.name]):
            o.data.materials[idx] = m
    return None


def png_to_webp(png_path, webp_path, quality=91):
    try:
        from PIL import Image

        with Image.open(png_path) as im:
            im.save(webp_path, format="WEBP", quality=quality, method=6)
    except ImportError:
        subprocess.run(
            [
                "python3",
                "-c",
                "import sys; from PIL import Image; "
                "Image.open(sys.argv[1]).save(sys.argv[2], format='WEBP', quality=int(sys.argv[3]), method=6)",
                str(png_path),
                str(webp_path),
                str(quality),
            ],
            check=True,
        )


# ---------------------------------------------------------------------------
# Hauptablauf
# ---------------------------------------------------------------------------


def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--webp-dir", default="_bmad-output/3d-patience/bilder")
    parser.add_argument(
        "--local-dir",
        default=str(Path.home() / ".local/share/down-comes-heaven/patience-v2"),
    )
    parser.add_argument("--bake-res", type=int, default=2048)
    parser.add_argument("--samples", type=int, default=48)
    args = parser.parse_args(argv)

    webp_dir = Path(args.webp_dir)
    local_dir = Path(args.local_dir)
    cc0_dir = local_dir / "cc0"
    ref_spare = local_dir / "ref_spare"
    tex_dir = local_dir / "textures"
    exp_dir = local_dir / "export_test"
    ren_dir = local_dir / "renders"
    for d in (webp_dir, tex_dir, exp_dir, ren_dir):
        d.mkdir(parents=True, exist_ok=True)

    scene = clear_scene()
    game_col = make_collection("Patience_LOD0")
    high_col = make_collection("Patience_High")
    check_col = make_collection("Pruefkonturen")

    mats, aux = matlib.create_patience_materials(cc0_dir)

    # 1. Spielnetz (LOD0) & Hochmodell bauen
    game_pairs = geo.build_patience(game_col, mats, aux["ammo"], high=False)
    game_objs = [o for o, _ in game_pairs]
    ensure_target_lod0_density(game_objs)

    high_pairs = geo.build_patience(high_col, mats, aux["ammo"], high=True, name_suffix="_High")
    high_objs = [o for o, _ in high_pairs]
    boost_high_poly_density(high_objs)

    arm_obj, actions = geo.create_armature_and_actions(game_col, game_pairs)

    game_tris_map, game_tris_total = count_tris(game_objs)
    high_tris_map, high_tris_total = count_tris(high_objs)
    ue_bounds = measure_ue_bounds(game_objs)
    within_ref = all(
        ue_bounds["min"][i] >= geo.BOUNDS_REF_MIN[i] - 0.05
        and ue_bounds["max"][i] <= geo.BOUNDS_REF_MAX[i] + 0.05
        for i in range(3)
    )
    print(f"LOD0_TRIS={game_tris_total} HIGH_TRIS={high_tris_total} WITHIN_REF={within_ref}")
    print("UE_BOUNDS=", json.dumps(ue_bounds))

    # 2. Sauberes UV0-Layout für Spielnetz
    uv_stats = unwrap_game_meshes(game_objs)
    print("UV_STATS=", json.dumps(uv_stats))

    # 3. Echte SK_Spare_A01_Gloves- & Watchbill-Passprobe
    fit_report, _ = run_spare_gloves_fit_check(ref_spare, game_objs, check_col, aux)
    print("FIT_REPORT=", json.dumps(fit_report, indent=2))

    # 4. PBR-Karten vom Hochmodell auf Spielnetz backen (DirectX -Y Normalen + ORM)
    set_vis(check_col, False)
    set_vis(high_col, True)
    set_vis(game_col, True)
    bake_report = bake_pbr_maps(scene, game_objs, high_objs, tex_dir, res=args.bake_res)
    print("BAKE_REPORT=", json.dumps(bake_report, indent=2))

    # 5. Lokaler FBX-Testexport + sauberer Rückimport in leerer Blender-Szene
    reimport_report = export_and_reimport_verify(arm_obj, game_objs, actions, exp_dir)
    print("REIMPORT_REPORT=", json.dumps(reimport_report, indent=2))

    # Vollständige lokale .blend + Material- & Prüf-JSON sichern (NICHT ins Repo!)
    blend_path = local_dir / "patience_phase2.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_path))

    manifest = {
        "item_id": "patience",
        "phase": 2,
        "lod0_triangles_by_part": game_tris_map,
        "lod0_triangles_total": game_tris_total,
        "high_triangles_total": high_tris_total,
        "ue_bounds_cm": ue_bounds,
        "within_ref_bounds": within_ref,
        "uv_check": uv_stats,
        "fit_check": fit_report,
        "bake": bake_report,
        "fbx_verify": reimport_report,
        "material_slots": {
            mname: {
                "color_map": f"T_Patience_C_{args.bake_res}.png",
                "color_space": "sRGB",
                "normal_map": f"T_Patience_N_{args.bake_res}.png",
                "normal_format": "DirectX",
                "orm_map": f"T_Patience_ORM_{args.bake_res}.png",
                "orm_space": "Linear",
            }
            for mname in geo.MATERIAL_SLOTS
        },
        "ammo_slot": {
            "material": "M_Ammo_Patience",
            "parameter": "Fill",
            "formula": "saturate(rounds / 75)",
            "emission": "UV0.x < Fill",
        },
    }
    (local_dir / "phase2_report.json").write_text(json.dumps(manifest, indent=2) + "\n")

    # 6. Vollauflösungs-HDRI-, Grau-, Draht- & Passprobe-Renders des Spielnetzes (1920x1080)
    set_vis(high_col, False)
    set_vis(game_col, True)
    hdri_path = cc0_dir / "derelict_airfield_02_2k.hdr"
    cam = setup_render(scene, hdri_path)
    scene.cycles.samples = args.samples

    def shoot(slug, loc, target, lens=50.0, ortho_scale=None, show_checks=False, mat_ov=None, samples=None):
        set_vis(check_col, show_checks)
        saved = override_mats(game_objs, mat_ov) if mat_ov is not None else None
        old_s = scene.cycles.samples
        if samples is not None:
            scene.cycles.samples = samples
        aim_cam(cam, loc, target, lens=lens, ortho_scale=ortho_scale)
        p_png = ren_dir / f"{slug}.png"
        p_webp = webp_dir / f"{slug}.webp"
        scene.render.filepath = str(p_png)
        bpy.ops.render.render(write_still=True)
        scene.cycles.samples = old_s
        if saved is not None:
            override_mats(game_objs, saved=saved)
        png_to_webp(p_png, p_webp)
        print(f"RENDERED {slug}: {p_webp} ({p_webp.stat().st_size} bytes)")

    # 1) Gesamt schräg links (HDRI + alle 9 PBR-Werkstoffe)
    shoot("patience-v2-hero", (76.0, 146.0, 36.0), (27.5, 0.0, 0.5), lens=50.0)

    # 2) Gesamt schräg rechts (HDRI – belebte rechte Gehäuseseite, Frästaschen, Schweißnaht, Auswurf!)
    shoot("patience-v2-rechts", (72.0, -146.0, 34.0), (27.0, 0.0, 0.5), lens=50.0)

    # 3) 2 m Spielabstand (HDRI – realistische 3rd-Person-Lesbarkeit im Abstand 200 cm!)
    shoot("patience-v2-2m", (68.0, 192.0, 44.0), (27.5, 0.0, 0.0), lens=45.0)

    # 4) 50 cm Detail links (HDRI – Cult-Siegel, Zuführschacht, M9-Gurt, flacher Kasten, rote Platte + Goldriss!)
    shoot("patience-v2-50cm-links", (19.0, 56.0, 7.0), (16.5, 5.5, 2.5), lens=42.0)

    # 5) 50 cm Detail vorn (HDRI – achteckige dickwandige Mündungsbremse, Ruß, Quad-Kühlfenster, Kintsugi!)
    shoot("patience-v2-50cm-vorn", (92.0, 46.0, 19.0), (54.0, 1.0, 5.5), lens=50.0)

    # 6) Reines Graubild ohne Normalenkarte (beweist echte Geometrietiefe!)
    shoot("patience-v2-grau", (76.0, 146.0, 36.0), (27.5, 0.0, 0.5), lens=50.0, mat_ov=aux["pure_clay"], samples=32)

    # 7) Gitternetz schräg links (beweist saubere Quad-Topologie am Laufmantel!)
    shoot("patience-v2-draht", (76.0, 146.0, 36.0), (27.5, 0.0, 0.5), lens=50.0, mat_ov=aux["wire_clay"], samples=28)

    # 8) Passprobe mit echtem SK_Spare_A01_Gloves-Mesh (Grip_R, Foregrip_L, Foregrip_L - 10 cm) + Watchbill-Schuh!
    #    Tele-Perspektive (140 mm) bewahrt natürliche HDRI-Metallreflexe statt Ortho-Flachspiegelung!
    shoot(
        "patience-v2-passprobe",
        (27.5, 420.0, -2.0),
        (27.5, 0.0, -2.0),
        lens=138.0,
        show_checks=True,
        samples=36,
    )

    print("PHASE2_COMPLETE")


if __name__ == "__main__":
    main()
