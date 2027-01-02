"""Phase-2-Pipeline (Rev 2) für Patience: Hochmodell, Spielnetz (LOD0 50k–80k +
Watchbill LOD1 ~25k / LOD2 ~9k), 2K-Backen + gemeinsame 512er Detailkarten
(inkl. direktem 50-cm-Vergleich 2K+Detail vs. 4K), echte SK_Spare_A01_Gloves- &
Watchbill-Passprobe, lokaler FBX-Rückimport aller 3 LODs + 2 Clips und
vollaufgelöste HDRI-, Grau-, Draht-, Passprobe- & Vergleichsbilder (1920x1080).

WICHTIG: Bestehende Exporte unter art-source/export/patience/ werden NICHT verändert!
Alle Hochmodelle, Texturkarten, Test-FBX und PNG-Originale liegen lokal unter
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
# Hilfsfunktionen: Szene, Geometrie-Dichte, garantiert 0 flache UVs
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


def _crease_and_subd(obj, levels, angle_deg=35.0, crease_val=0.90):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.edges.ensure_lookup_table()
    mesh = obj.data
    if "crease_edge" not in mesh.attributes:
        mesh.attributes.new("crease_edge", "FLOAT", "EDGE")
    creases = [
        crease_val if (len(e.link_faces) == 2 and e.calc_face_angle(0.0) > math.radians(angle_deg)) else 0.0
        for e in bm.edges
    ]
    bm.free()
    mesh.attributes["crease_edge"].data.foreach_set("value", creases)
    geo.apply_subd(obj, levels)
    geo.shade_auto(obj, 36.0)


def ensure_target_lod0_density(game_objs):
    """Hebt glatte Quad-/Zylinder-Baugruppen gezielt mit 1x SubD an, falls LOD0 unter 50.000 Dreiecken liegt."""
    _, total = count_tris(game_objs)
    if total >= 50000:
        return total
    order = [
        "Patience_Magazine",
        "Patience_Jacket",
        "Patience_Stock",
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
        _crease_and_subd(o, 1, angle_deg=35.0, crease_val=0.90)
        _, total = count_tris(game_objs)
    return total


def boost_high_poly_density(high_objs):
    """Hebt das Hochmodell sauber auf echte Hochpoly-Dichte (~200k–450k Dreiecke) für scharfes Normalen-Backen."""
    # Patience_Brake_High NICHT subdividen (Boolean-Kanten bleiben exakt deckungsgleich zum Spielnetz!)
    subd_plan = {
        "Patience_Magazine_High": 1,
        "Patience_Jacket_High": 2,
        "Patience_Stock_High": 2,
        "Patience_Sight_High": 1,
        "Patience_Bolt_High": 2,
        "Patience_Trigger_High": 2,
    }
    for o in high_objs:
        lvl = subd_plan.get(o.name, 0)
        if lvl > 0:
            _crease_and_subd(o, lvl, angle_deg=35.0, crease_val=0.92)
    _, total = count_tris(high_objs)
    return total


def _count_flat_uvs_on_obj(obj, eps=1e-10):
    me = obj.data
    me.calc_loop_triangles()
    uv_layer = me.uv_layers.active.data if me.uv_layers.active else None
    if uv_layer is None:
        return len(me.loop_triangles), len(me.loop_triangles), set()
    flat = 0
    bad_polys = set()
    for tri in me.loop_triangles:
        a, b, c = [uv_layer[li].uv for li in tri.loops]
        area = abs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) * 0.5
        if area < eps:
            flat += 1
            bad_polys.add(tri.polygon_index)
    return len(me.loop_triangles), flat, bad_polys


def _fix_flat_uvs_on_obj(obj):
    """Repariert JEDES einzelne flache UV-Dreieck direkt über me.loop_triangles bis 0 übrig sind."""
    for _attempt in range(3):
        _, flat, bad_polys = _count_flat_uvs_on_obj(obj, eps=1e-9)
        if flat == 0:
            break
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        bm.faces.ensure_lookup_table()
        uv_l = bm.loops.layers.uv.verify()
        to_delete = []
        for pidx in sorted(bad_polys):
            if pidx >= len(bm.faces):
                continue
            f = bm.faces[pidx]
            # Prüfe ob die 3D-Fläche selbst degeneriert/kollinear ist
            if f.calc_area() < 1e-4:
                to_delete.append(f)
                continue
            n = f.normal if f.normal.length > 1e-6 else Vector((0.0, 1.0, 0.0))
            ref = Vector((0.0, 0.0, 1.0)) if abs(n.z) < 0.9 else Vector((1.0, 0.0, 0.0))
            u_ax = n.cross(ref).normalized()
            v_ax = n.cross(u_ax).normalized()
            ctr = f.calc_center_median()
            for lp in f.loops:
                d = lp.vert.co - ctr
                lp[uv_l].uv = (0.015 + 0.008 * d.dot(u_ax), 0.015 + 0.008 * d.dot(v_ax))
        if to_delete:
            bmesh.ops.delete(bm, geom=to_delete, context="FACES")
        # Falls noch N-Gons mit degenerierten inneren Teildreiecken existieren -> diese einzelnen Polygone sauber triangulieren
        if _attempt >= 1:
            bm.faces.ensure_lookup_table()
            ngons = [bm.faces[i] for i in bad_polys if i < len(bm.faces) and len(bm.faces[i].verts) > 3]
            if ngons:
                bmesh.ops.triangulate(bm, faces=ngons, quad_method="BEAUTY", ngon_method="BEAUTY")
                # Nach Triangulierung winzige kollineare Dreiecke entfernen
                tiny = [f for f in bm.faces if f.calc_area() < 1e-4]
                if tiny:
                    bmesh.ops.delete(bm, geom=tiny, context="FACES")
        bm.to_mesh(obj.data)
        bm.free()
        obj.data.update()


def unwrap_game_meshes(game_objs):
    """Erstellt ein hocheffizientes, überlappungsfreies UV0-Layout (>50% Belegung, 0 flache UV-Dreiecke)."""
    targets = [o for o in game_objs if o.name != "Ammo_Patience"]
    bool_parts = {"Patience_Brake", "Patience_Body", "Patience_Sight"}

    # Vor dem Abwickeln Boolean-N-Gons sauber triangulieren & degenerierte Splitter entfernen!
    for o in targets:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.008)
        bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=0.008)
        if o.name in bool_parts:
            ngons = [f for f in bm.faces if len(f.verts) > 4]
            if ngons:
                bmesh.ops.triangulate(bm, faces=ngons, quad_method="BEAUTY", ngon_method="BEAUTY")
        tiny = [f for f in bm.faces if f.calc_area() < 1e-4]
        if tiny:
            bmesh.ops.delete(bm, geom=tiny, context="FACES")
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(o.data)
        bm.free()

    # 1. Smart UV Project (66° Winkel hält Fasen & Rundungen in großen zusammenhängenden Inseln!)
    bpy.ops.object.select_all(action="DESELECT")
    for o in targets:
        o.select_set(True)
    bpy.context.view_layer.objects.active = targets[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.002, area_weight=0.0, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")

    # 2. Eventuelle flache UV-Dreiecke VOR dem Packen reparieren (damit NICHTS überlappt!)
    for o in targets:
        _fix_flat_uvs_on_obj(o)

    # 3. Einheitliche Texeldichte + enges, verlustfreies Packen (>55% Atlas-Ausnutzung!)
    bpy.ops.object.select_all(action="DESELECT")
    for o in targets:
        o.select_set(True)
    bpy.context.view_layer.objects.active = targets[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    try:
        bpy.ops.uv.pack_islands(margin=0.001, rotate=True, shape_method="CONCAVE", margin_method="FRACTION")
    except TypeError:
        bpy.ops.uv.pack_islands(margin=0.001, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")

    uv_report = {}
    total_flat = 0
    total_tris = 0
    total_uv_area = 0.0
    for o in game_objs:
        tris, flat, _ = _count_flat_uvs_on_obj(o, eps=1e-10)
        uv_area = 0.0
        if o.name != "Ammo_Patience" and o.data.uv_layers.active:
            uv_l = o.data.uv_layers.active.data
            for tri in o.data.loop_triangles:
                a, b, c = [uv_l[li].uv for li in tri.loops]
                uv_area += abs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) * 0.5
        total_uv_area += uv_area
        uv_report[o.name] = {"tris": tris, "flat_uv_tris": flat, "uv_area": round(uv_area, 4)}
        total_flat += flat
        total_tris += tris
    assert total_flat == 0, f"Unerwartete flache UV-Dreiecke verblieben: {uv_report}"
    assert total_uv_area >= 0.30, f"UV-Packdichte zu gering ({total_uv_area:.3f}): {uv_report}"
    return {
        "by_part": uv_report,
        "total_tris": total_tris,
        "total_flat_uv_tris": total_flat,
        "uv_pack_coverage": round(total_uv_area, 4),
    }


# ---------------------------------------------------------------------------
# Echte SK_Spare_A01_Gloves- & Watchbill-Passprobe (-8 cm Pflicht + Grenzmaß)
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
    und misst direkte Mesh-zu-Mesh-Abstände an Grip_R, Foregrip_L und Foregrip_L - 8 cm (plus Maximal-Rückzug)."""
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

    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(fbx_path))
    imported = list(set(bpy.data.objects) - before)
    glove_mesh_obj = next(o for o in imported if o.type == "MESH")
    glove_arm = next(o for o in imported if o.type == "ARMATURE")
    bones = {}
    for b in glove_arm.data.bones:
        p = tuple(glove_arm.matrix_world @ b.head_local)
        q = tuple(glove_arm.matrix_world @ b.tail_local)
        bones[b.name] = (p, q, (0.0, 0.0, 1.0), b.parent.name if b.parent else None)
    pose, _ = portrait.grasp(bones)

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
    hand_l8 = build_posed_hand(
        "l", "Palm_L", (31.47, 1.3, -2.276), (32.0, 0.0, 0.0), "Fit_Spare_Hand_L_Back8", aux_mats["glove_l_back8"]
    )

    for o in imported:
        d = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        if d and d.users == 0:
            if isinstance(d, bpy.types.Mesh):
                bpy.data.meshes.remove(d)
            elif isinstance(d, bpy.types.Armature):
                bpy.data.armatures.remove(d)

    # Watchbill-Schuh (ce823c74) + Bodenebene Z = -30 cm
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
    geo.add_box(bm_gnd, 14.8, 17.8, -1.5, 1.5, geo.WATCHBILL_GROUND_Z, mag_z_min, bevel=0.05, segs=1)
    gnd_obj = geo.create_part("Fit_Watchbill_Ground", bm_gnd, check_col, aux_mats["watchbill"])

    # Exakte BVH-Schnitt- und Mindestabstandsmessungen
    bvh_mag = _mesh_bvh(mag_obj)
    bvh_l = _mesh_bvh(hand_l)
    bvh_l8 = _mesh_bvh(hand_l8)
    bvh_r = _mesh_bvh(hand_r)

    def min_dist(obj_a, bvh_b, shift_x=0.0):
        md = 1e9
        dx = Vector((shift_x, 0.0, 0.0))
        for v in obj_a.data.vertices:
            _, _, _, d = bvh_b.find_nearest(v.co + dx)
            if d is not None and d < md:
                md = d
        return round(md, 4)

    overlaps_l_mag = len(bvh_l.overlap(bvh_mag))
    overlaps_l8_mag = len(bvh_l8.overlap(bvh_mag))
    overlaps_r_mag = len(bvh_r.overlap(bvh_mag))
    dist_l8_mag = 0.0 if overlaps_l8_mag > 0 else min_dist(hand_l8, bvh_mag)
    dist_r_mag = 0.0 if overlaps_r_mag > 0 else min_dist(hand_r, bvh_mag)

    # Maximalen kollisionsfreien Rückzug in 0,1-cm-Schritten bestimmen
    max_free_pullback = 0.0
    for step_mm in range(0, 110):
        pb = step_mm * 0.1
        bvh_test = _mesh_bvh(hand_l, Matrix.Translation((-pb, 0.0, 0.0)))
        if len(bvh_test.overlap(bvh_mag)) == 0:
            max_free_pullback = round(pb, 2)
        else:
            break

    sight_obj = next(o for o in weapon_objs if o.name == "Patience_Sight")
    sight_z_max = max(v.co.z for v in sight_obj.data.vertices)
    wb_bottom = geo.WATCHBILL_PLATE_CENTER[2] - geo.WATCHBILL_PLATE_SIZE[2] / 2.0
    mag_xs = [v.co.x for v in mag_obj.data.vertices]
    mag_ys = [v.co.y for v in mag_obj.data.vertices]
    mag_zs = [v.co.z for v in mag_obj.data.vertices]

    report = {
        "spare_gloves_source": "origin/jam/modelle:art-source/export/spare/modules/SK_Spare_A01_Gloves.fbx",
        "hand_l_nominal_vs_magazine_overlaps": overlaps_l_mag,
        "hand_l_back8_vs_magazine_overlaps": overlaps_l8_mag,
        "hand_l_back8_min_clearance_to_magazine_cm": dist_l8_mag,
        "max_collision_free_pullback_cm": max_free_pullback,
        "hand_r_vs_magazine_overlaps": overlaps_r_mag,
        "hand_r_min_clearance_to_magazine_cm": dist_r_mag,
        "hand_l_back8_x_range_cm": [
            round(min(v.co.x for v in hand_l8.data.vertices), 3),
            round(max(v.co.x for v in hand_l8.data.vertices), 3),
        ],
        "hand_r_x_range_cm": [
            round(min(v.co.x for v in hand_r.data.vertices), 3),
            round(max(v.co.x for v in hand_r.data.vertices), 3),
        ],
        "magazine_bounds_blender_cm": {
            "x": [round(min(mag_xs), 3), round(max(mag_xs), 3)],
            "y": [round(min(mag_ys), 3), round(max(mag_ys), 3)],
            "z": [round(min(mag_zs), 3), round(max(mag_zs), 3)],
            "size_l_w_h_cm": [
                round(max(mag_xs) - min(mag_xs), 2),
                round(max(mag_ys) - min(mag_ys), 2),
                round(max(mag_zs) - min(mag_zs), 2),
            ],
        },
        "watchbill_sight_gap_cm": round(wb_bottom - sight_z_max, 4),
        "watchbill_ground_clearance_cm": round(mag_z_min - geo.WATCHBILL_GROUND_Z, 4),
        "mag_target_delta_cm": round(mag_z_min - (-18.14), 4),
    }
    return report, [hand_r, hand_l, hand_l8, wb_obj, gnd_obj]


# ---------------------------------------------------------------------------
# Gemeinsame 512er Detailkarten (CC0 Poly Haven -> 512x512 DirectX -Y + Rough)
# ---------------------------------------------------------------------------


def generate_shared_detail_maps(cc0_dir, detail_dir):
    """Erzeugt 3 wiederverwendbare 512x512-Detailkartenpaare (DirectX -Y Normale + lineare Rauheit)."""
    cc0 = Path(cc0_dir)
    out = Path(detail_dir)
    out.mkdir(parents=True, exist_ok=True)

    # NUR echte gewalzte/verwitterte CC0-Scans (KEIN Riffelblech!)
    pairs = [
        ("Metal", "green_metal_rust_nor_gl_1k.png", "green_metal_rust_rough_1k.png"),
        ("Ceramic", "plaster_grey_04_nor_gl_1k.png", "plaster_grey_04_rough_1k.png"),
        ("Rubber", "leather_brown_leather_nor_gl.png", "leather_brown_leather_Rough.png"),
    ]
    script = """
import json, sys, zlib
from pathlib import Path
from PIL import Image
import numpy as np

cc0 = Path(sys.argv[1])
out = Path(sys.argv[2])
pairs = json.loads(sys.argv[3])
files = {}
deflate_total = 0
for label, n_in, r_in in pairs:
    # Normale: 512x512 + OpenGL (+Y) -> DirectX (-Y) durch G-Invertierung
    im_n = Image.open(cc0 / n_in).convert("RGB").resize((512, 512), Image.Resampling.LANCZOS)
    arr = np.array(im_n, dtype=np.uint8)
    arr[:, :, 1] = 255 - arr[:, :, 1]
    p_n = out / f"T_Detail_{label}_512_N.png"
    Image.fromarray(arr).save(p_n, optimize=True)
    files[p_n.name] = p_n.stat().st_size
    deflate_total += len(zlib.compress(p_n.read_bytes(), level=6))

    # Rauheit: 512x512 linear Graustufe (16-Bit-PNGs wie green_metal_rust sauber auf 8-Bit skalieren!)
    im_r_raw = Image.open(cc0 / r_in)
    arr_r = np.array(im_r_raw)
    if arr_r.dtype == np.uint16 or im_r_raw.mode.startswith("I"):
        arr_r = np.clip(arr_r.astype(np.float32) / 65535.0 * 255.0, 0, 255).astype(np.uint8)
        im_r = Image.fromarray(arr_r, mode="L").resize((512, 512), Image.Resampling.LANCZOS)
    else:
        im_r = im_r_raw.convert("L").resize((512, 512), Image.Resampling.LANCZOS)
    p_r = out / f"T_Detail_{label}_512_R.png"
    im_r.save(p_r, optimize=True)
    files[p_r.name] = p_r.stat().st_size
    deflate_total += len(zlib.compress(p_r.read_bytes(), level=6))

print("DETAIL_JSON:" + json.dumps({
    "resolution": 512,
    "normal_format": "DirectX (-Y)",
    "files_bytes": files,
    "png_total_bytes": sum(files.values()),
    "deflate_total_bytes": deflate_total,
}))
"""
    proc = subprocess.run(
        ["python3", "-c", script, str(cc0), str(out), json.dumps(pairs)],
        capture_output=True,
        text=True,
        check=True,
    )
    for line in proc.stdout.splitlines():
        if line.startswith("DETAIL_JSON:"):
            return json.loads(line.split("DETAIL_JSON:", 1)[1])
    raise RuntimeError(f"Detail-Generator fehlgeschlagen: {proc.stdout}\n{proc.stderr}")


# ---------------------------------------------------------------------------
# PBR-Backen (Hochmodell -> Spielnetz UV0, DirectX -Y Normalen, ORM)
# ---------------------------------------------------------------------------


def bake_pbr_maps(scene, game_objs, high_objs, out_tex_dir, res=2048):
    """Backt eigene Karten (C sRGB, N DirectX -Y linear, ORM linear) vom Hochmodell aufs Spielnetz."""
    out = Path(out_tex_dir)
    out.mkdir(parents=True, exist_ok=True)
    targets = [o for o in game_objs if o.name != "Ammo_Patience"]
    sources = [o for o in high_objs if o.name != "Ammo_Patience_High"]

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
    scene.render.bake.cage_extrusion = 0.22
    scene.render.bake.max_ray_distance = 0.65
    scene.render.bake.margin = 6 if res >= 2048 else 4
    scene.render.bake.margin_type = "EXTEND"

    def run_bake_pass(pass_type, img_name, non_color=True, samples=4):
        img = bpy.data.images.new(img_name, width=res, height=res, alpha=False, float_buffer=False)
        img.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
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
        if pass_type == "NORMAL":
            bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", normal_r="POS_X", normal_g="NEG_Y", normal_b="POS_Z")
        elif pass_type == "ROUGHNESS":
            bpy.ops.object.bake(type="ROUGHNESS")
        elif pass_type == "AO":
            bpy.ops.object.bake(type="AO")

        for nt, node in added_nodes:
            nt.nodes.remove(node)
        return img

    def bake_socket_via_emit(socket_name, img_name, non_color=True, samples=2):
        saved_mats = [s.material for s in high_j.material_slots]
        tmp_mats = []
        for idx, orig_m in enumerate(saved_mats):
            mm = orig_m.copy()
            mm.name = f"_EmitBake_{socket_name}_{res}_{idx}"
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

    img_c = bake_socket_via_emit("Base Color", f"T_Patience_C_{res}", non_color=False, samples=6)
    img_n = run_bake_pass("NORMAL", f"T_Patience_N_{res}", non_color=True, samples=4)
    img_r = run_bake_pass("ROUGHNESS", f"T_Patience_R_{res}_tmp", non_color=True, samples=4)
    img_ao = run_bake_pass("AO", f"T_Patience_AO_{res}_tmp", non_color=True, samples=8)
    img_m = bake_socket_via_emit("Metallic", f"T_Patience_M_{res}_tmp", non_color=True, samples=4)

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
    img_orm = bpy.data.images.new(f"T_Patience_ORM_{res}", width=res, height=res, alpha=False, float_buffer=False)
    img_orm.colorspace_settings.name = "Non-Color"
    img_orm.pixels.foreach_set(orm.ravel())
    img_orm.filepath_raw = str(p_orm)
    img_orm.file_format = "PNG"
    img_orm.save()

    for o in (low_j, high_j):
        d = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        bpy.data.meshes.remove(d)
    for im in (img_c, img_n, img_r, img_ao, img_m, img_orm):
        bpy.data.images.remove(im)

    png_bytes = {p.name: p.stat().st_size for p in (p_c, p_n, p_orm)}
    deflate_bytes = sum(len(zlib.compress(p.read_bytes(), level=6)) for p in (p_c, p_n, p_orm))
    # Unreal Engine BC1 (C: 0.5 B/px) + BC5 (N: 1.0 B/px) + BC1 (ORM: 0.5 B/px) inkl. ~33% Mips
    ue_bc_mips_bytes = int(round((res * res) * (0.5 + 1.0 + 0.5) * 1.3333))
    return {
        "resolution": res,
        "normal_format": "DirectX (-Y)",
        "orm_channels": {"R": "AmbientOcclusion", "G": "Roughness", "B": "Metallic"},
        "paths": {"C": str(p_c), "N": str(p_n), "ORM": str(p_orm)},
        "files_bytes": png_bytes,
        "png_total_bytes": sum(png_bytes.values()),
        "deflate_total_bytes": deflate_bytes,
        "ue_bc_with_mips_est_bytes": ue_bc_mips_bytes,
    }


# ---------------------------------------------------------------------------
# Watchbill-LODs (LOD1 ~25k, LOD2 ~9k) + lokaler FBX-Testexport & Rückimport
# ---------------------------------------------------------------------------


def build_lod_meshes(game_objs, arm_obj, lod_col, suffix, target_tris):
    """Leitet ein sauberes Skelett-LOD ab (bewahrt alle 8 Knochen-Gewichte, Material-Slots & Ammo_Patience=4 Tris)."""
    _, base_total = count_tris(game_objs)
    ratio = max(0.06, min(0.95, (target_tris - 4) / max(1, base_total - 4)))
    lod_objs = []
    deps = bpy.context.evaluated_depsgraph_get()
    for o in game_objs:
        c = o.copy()
        c.data = o.data.copy()
        c.name = f"{o.name}{suffix}"
        lod_col.objects.link(c)
        c.parent = arm_obj
        for m in list(c.modifiers):
            if m.type == "ARMATURE":
                m.object = arm_obj
        if o.name != "Ammo_Patience":
            # Nur Dezimierung anwenden, Armature-Modifier temporär deaktivieren
            arm_mods = [m for m in c.modifiers if m.type == "ARMATURE"]
            for am in arm_mods:
                am.show_viewport = False
            dec = c.modifiers.new("LOD_Decimate", "DECIMATE")
            dec.decimate_type = "COLLAPSE"
            dec.ratio = ratio
            dec.use_collapse_triangulate = True
            dec.delimit = {"MATERIAL"}
            bpy.context.view_layer.update()
            deps = bpy.context.evaluated_depsgraph_get()
            ev = c.evaluated_get(deps)
            new_me = bpy.data.meshes.new_from_object(ev)
            old_me = c.data
            c.modifiers.remove(dec)
            c.data = new_me
            bpy.data.meshes.remove(old_me)
            for am in arm_mods:
                am.show_viewport = True
            _fix_flat_uvs_on_obj(c)
            geo.shade_auto(c, 38.0)
        lod_objs.append(c)
    return lod_objs


def _export_skeletal_fbx(arm_obj, objs, fbx_path):
    # WICHTIG: Versteckte LOD-Meshes vor der Auswahl sichtbar schalten, sonst überspringt Blender select_set(True)!
    prev_vis = [(o, o.hide_viewport, o.hide_render) for o in objs]
    for o in objs:
        o.hide_viewport = False
        o.hide_render = False
    arm_obj.hide_viewport = False
    bpy.context.view_layer.update()

    bpy.ops.object.select_all(action="DESELECT")
    arm_obj.select_set(True)
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.export_scene.fbx(
        filepath=str(fbx_path),
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False,
        bake_anim=False,
        mesh_smooth_type="FACE",
        path_mode="STRIP",
    )
    for o, hv, hr in prev_vis:
        o.hide_viewport = hv
        o.hide_render = hr


def export_and_reimport_verify(arm_obj, game_objs, lod1_objs, lod2_objs, actions, export_dir):
    out = Path(export_dir)
    out.mkdir(parents=True, exist_ok=True)
    sk_lods = {
        "LOD0": (out / "SK_Patience.fbx", game_objs),
        "LOD1": (out / "SK_Patience_LOD1.fbx", lod1_objs),
        "LOD2": (out / "SK_Patience_LOD2.fbx", lod2_objs),
    }
    for _, (fp, objs) in sk_lods.items():
        _export_skeletal_fbx(arm_obj, objs, fp)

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

    lod_paths_json = json.dumps({k: str(v[0]) for k, v in sk_lods.items()})
    verify_code = f"""
import json, bpy
lod_paths = json.loads({lod_paths_json!r})
lods_out = {{}}
for lod_key, fpath in lod_paths.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=fpath)
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    meshes = [o for o in bpy.data.objects if o.type == 'MESH']
    bones = sorted(b.name for b in arm.data.bones)
    flat_uv = 0
    missing_mat = 0
    tris = 0
    mat_names = set()
    ammo_tris = 0
    for o in meshes:
        me = o.data
        me.calc_loop_triangles()
        t_cnt = len(me.loop_triangles)
        tris += t_cnt
        if o.name.startswith('Ammo_Patience'):
            ammo_tris = t_cnt
        if len(o.material_slots) == 0 or any(s.material is None for s in o.material_slots):
            missing_mat += 1
        for s in o.material_slots:
            if s.material:
                mat_names.add(s.material.name.split('.')[0])
        uv = me.uv_layers.active.data if me.uv_layers.active else None
        if uv is None:
            flat_uv += t_cnt
        else:
            for t in me.loop_triangles:
                a, b, c = [uv[li].uv for li in t.loops]
                if abs((b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y))*0.5 < 1e-10:
                    flat_uv += 1
    lods_out[lod_key] = {{
        'bones_count': len(bones),
        'bones': bones,
        'mesh_count': len(meshes),
        'triangles_total': tris,
        'ammo_tris': ammo_tris,
        'flat_uv_tris': flat_uv,
        'missing_material_slots': missing_mat,
        'materials': sorted(mat_names),
    }}
clips = {{}}
for cname in ('AS_Patience_Fire', 'AS_Patience_Reload'):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str({str(out)!r} + '/' + cname + '.fbx'))
    act = bpy.data.actions[0]
    fr = act.frame_range
    clips[cname] = int(round(fr[1] - fr[0])) + 1
print('REIMPORT_JSON:' + json.dumps({{'lods': lods_out, 'clips_frames': clips}}))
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
    for lod_key in ("LOD0", "LOD1", "LOD2"):
        lr = reimp.get("lods", {}).get(lod_key, {})
        assert lr.get("bones_count") == 8, f"{lod_key} Knochenfehler: {lr}"
        assert lr.get("mesh_count") == 9, f"{lod_key} Mesh-Anzahl-Fehler: {lr}"
        assert lr.get("ammo_tris") == 4, f"{lod_key} Ammo_Patience != 4 Tris: {lr}"
        assert lr.get("missing_material_slots") == 0, f"{lod_key} fehlende Material-Slots: {lr}"
    assert reimp["lods"]["LOD0"]["flat_uv_tris"] == 0, f"LOD0 Rückimport hat flache UVs: {reimp['lods']['LOD0']}"

    all_fbx = [
        out / "SK_Patience.fbx",
        out / "SK_Patience_LOD1.fbx",
        out / "SK_Patience_LOD2.fbx",
        out / "AS_Patience_Fire.fbx",
        out / "AS_Patience_Reload.fbx",
    ]
    raw_map = {p.name: p.stat().st_size for p in all_fbx}
    deflate_total = sum(len(zlib.compress(p.read_bytes(), level=6)) for p in all_fbx)
    return {
        "fbx_bytes_raw": {**raw_map, "total": sum(raw_map.values())},
        "fbx_bytes_deflate": deflate_total,
        "reimport": reimp,
    }


# ---------------------------------------------------------------------------
# HDRI-Beleuchtung, Material-Swap & Vollauflösungs-Prüfbilder (1920x1080)
# ---------------------------------------------------------------------------


def setup_hdri_world(scene, hdri_path, bg_strength=1.18, cam_bg_rgb=(0.070, 0.076, 0.088)):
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

    lcol = make_collection("StudioFill")
    for lname, loc, target, energy, ang, col in (
        ("RimSunL", (62.0, 105.0, 78.0), (26.0, 0.0, 1.0), 1.95, 13.0, (1.0, 0.96, 0.90)),
        ("RimSunR", (55.0, -105.0, 72.0), (25.0, 0.0, 1.0), 1.55, 15.0, (0.90, 0.95, 1.0)),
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
    scene.view_settings.exposure = 0.28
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


def override_mats(objs, mat_override=None, mat_map=None, saved=None):
    """Überschreibt Material-Slots IN-PLACE (ohne .clear(), damit Polygon-Slot-Indizes erhalten bleiben!)."""
    if saved is None:
        saved = {}
        for o in objs:
            saved[o.name] = list(o.data.materials)
            if o.name == "Ammo_Patience" and mat_map is not None:
                continue
            for idx, m in enumerate(saved[o.name]):
                if mat_map is not None:
                    key = m.name.split(".")[0] if m else ""
                    if key in mat_map:
                        o.data.materials[idx] = mat_map[key]
                elif mat_override is not None:
                    o.data.materials[idx] = mat_override
            if len(o.data.materials) == 0 and mat_override is not None:
                o.data.materials.append(mat_override)
        return saved
    for o in objs:
        for idx, m in enumerate(saved[o.name]):
            o.data.materials[idx] = m
    return None


def png_to_webp(png_path, webp_path, quality=91):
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


def compose_2k_vs_4k_board(png_2k, png_4k, out_png, out_webp, label_l, label_r):
    """Setzt zwei identische 956x1080-Ausschnitte (Mitte) exakt nebeneinander für den 50-cm-Direktvergleich."""
    script = """
import sys
from PIL import Image, ImageDraw, ImageFont

im_l = Image.open(sys.argv[1]).convert("RGB")
im_r = Image.open(sys.argv[2]).convert("RGB")
out_png, out_webp, lbl_l, lbl_r = sys.argv[3:7]

w, h = im_l.size
crop_w = 956
x0 = (w - crop_w) // 2
c_l = im_l.crop((x0, 0, x0 + crop_w, h))
c_r = im_r.crop((x0, 0, x0 + crop_w, h))

board = Image.new("RGB", (1920, h), (18, 20, 24))
board.paste(c_l, (0, 0))
board.paste(c_r, (964, 0))

draw = ImageDraw.Draw(board)
draw.rectangle([956, 0, 964, h], fill=(220, 170, 60))
try:
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 26)
except Exception:
    font = ImageFont.load_default()

for bx, txt in ((20, lbl_l), (984, lbl_r)):
    bb = draw.textbbox((0, 0), txt, font=font)
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    draw.rectangle([bx - 8, 16, bx + tw + 14, 24 + th + 12], fill=(12, 14, 18))
    draw.text((bx + 2, 22), txt, fill=(242, 236, 220), font=font)

board.save(out_png)
board.save(out_webp, format="WEBP", quality=92, method=6)
"""
    subprocess.run(
        ["python3", "-c", script, str(png_2k), str(png_4k), str(out_png), str(out_webp), label_l, label_r],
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
    parser.add_argument("--samples", type=int, default=48)
    parser.add_argument("--stage", choices=("all", "bake", "render"), default="all")
    args = parser.parse_args(argv)

    webp_dir = Path(args.webp_dir)
    local_dir = Path(args.local_dir)
    cc0_dir = local_dir / "cc0"
    ref_spare = local_dir / "ref_spare"
    tex_dir = local_dir / "textures"
    detail_dir = tex_dir / "detail"
    exp_dir = local_dir / "export_test"
    ren_dir = local_dir / "renders"
    for d in (webp_dir, tex_dir, detail_dir, exp_dir, ren_dir):
        d.mkdir(parents=True, exist_ok=True)

    blend_path = local_dir / "patience_phase2.blend"
    report_path = local_dir / "phase2_report.json"

    if args.stage in ("all", "bake"):
        scene = clear_scene()
        game_col = make_collection("Patience_LOD0")
        lod1_col = make_collection("Patience_LOD1")
        lod2_col = make_collection("Patience_LOD2")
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

        # 2. Sauberes UV0-Layout mit GARANTIERT 0 flachen UV-Dreiecken
        uv_stats = unwrap_game_meshes(game_objs)
        print("UV_STATS=", json.dumps(uv_stats))

        # 3. Watchbill-LODs ableiten (LOD1 ~25k, LOD2 ~9k)
        lod1_objs = build_lod_meshes(game_objs, arm_obj, lod1_col, "_LOD1", target_tris=25000)
        lod2_objs = build_lod_meshes(game_objs, arm_obj, lod2_col, "_LOD2", target_tris=9000)
        _, lod1_total = count_tris(lod1_objs)
        _, lod2_total = count_tris(lod2_objs)
        print(f"LOD1_TRIS={lod1_total} LOD2_TRIS={lod2_total}")
        set_vis(lod1_col, False)
        set_vis(lod2_col, False)

        # 4. Echte SK_Spare_A01_Gloves- & Watchbill-Passprobe
        fit_report, _ = run_spare_gloves_fit_check(ref_spare, game_objs, check_col, aux)
        print("FIT_REPORT=", json.dumps(fit_report, indent=2))

        # 5. Gemeinsame 512er Detailkarten + 2K (Budgetziel) & 4K (Direktvergleich) backen
        detail_report = generate_shared_detail_maps(cc0_dir, detail_dir)
        print("DETAIL_REPORT=", json.dumps(detail_report, indent=2))

        set_vis(check_col, False)
        set_vis(high_col, True)
        set_vis(game_col, True)
        bake_2k = bake_pbr_maps(scene, game_objs, high_objs, tex_dir, res=2048)
        bake_4k = bake_pbr_maps(scene, game_objs, high_objs, tex_dir, res=4096)
        print("BAKE_2K=", json.dumps(bake_2k, indent=2))
        print("BAKE_4K=", json.dumps(bake_4k, indent=2))

        # 6. Lokaler FBX-Testexport (LOD0, LOD1, LOD2, Fire, Reload) + sauberer Rückimport
        reimport_report = export_and_reimport_verify(arm_obj, game_objs, lod1_objs, lod2_objs, actions, exp_dir)
        print("REIMPORT_REPORT=", json.dumps(reimport_report, indent=2))

        # Unreal-äquivalente gebackene Materialsets (2K + 512 Detail vs. 4K pur)
        baked_2k_detail_mats = matlib.create_baked_material_set(
            "Baked2KDet",
            bake_2k["paths"]["C"],
            bake_2k["paths"]["N"],
            bake_2k["paths"]["ORM"],
            mats,
            detail_dir=detail_dir,
        )
        baked_4k_mats = matlib.create_baked_material_set(
            "Baked4K",
            bake_4k["paths"]["C"],
            bake_4k["paths"]["N"],
            bake_4k["paths"]["ORM"],
            mats,
            detail_dir=None,
        )

        # Lokale .blend + kompletter Prüfbericht sichern (NICHT ins Repo!)
        bpy.ops.wm.save_as_mainfile(filepath=str(blend_path))

        budget_2k_detail_png = bake_2k["png_total_bytes"] + detail_report["png_total_bytes"]
        budget_2k_detail_deflate = bake_2k["deflate_total_bytes"] + detail_report["deflate_total_bytes"]
        budget_2k_detail_ue_bc = bake_2k["ue_bc_with_mips_est_bytes"] + int(round(3 * (512 * 512) * (1.0 + 0.5) * 1.3333))

        manifest = {
            "item_id": "patience",
            "phase": "2_rev2",
            "lod0_triangles_by_part": game_tris_map,
            "lod0_triangles_total": game_tris_total,
            "lod1_triangles_total": lod1_total,
            "lod2_triangles_total": lod2_total,
            "high_triangles_total": high_tris_total,
            "ue_bounds_cm": ue_bounds,
            "within_ref_bounds": within_ref,
            "uv_check": uv_stats,
            "fit_check": fit_report,
            "detail_maps_512": detail_report,
            "bake_2k": bake_2k,
            "bake_4k": bake_4k,
            "budget_summary_mb": {
                "2k_plus_512_detail_png_mb": round(budget_2k_detail_png / 1048576, 2),
                "2k_plus_512_detail_deflate_mb": round(budget_2k_detail_deflate / 1048576, 2),
                "2k_plus_512_detail_ue_bc_mb": round(budget_2k_detail_ue_bc / 1048576, 2),
                "2k_only_png_mb": round(bake_2k["png_total_bytes"] / 1048576, 2),
                "4k_only_png_mb": round(bake_4k["png_total_bytes"] / 1048576, 2),
                "4k_only_ue_bc_mb": round(bake_4k["ue_bc_with_mips_est_bytes"] / 1048576, 2),
                "fbx_all_lods_clips_deflate_mb": round(reimport_report["fbx_bytes_deflate"] / 1048576, 2),
            },
            "fbx_verify": reimport_report,
            "material_slots": {
                mname: {
                    "color_map": "T_Patience_C_2048.png",
                    "color_space": "sRGB",
                    "normal_map": "T_Patience_N_2048.png",
                    "normal_format": "DirectX",
                    "orm_map": "T_Patience_ORM_2048.png",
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
        report_path.write_text(json.dumps(manifest, indent=2) + "\n")
        if args.stage == "bake":
            print("PHASE2_BAKE_STAGE_COMPLETE")
            return
    else:
        bpy.ops.wm.open_mainfile(filepath=str(blend_path))
        scene = bpy.context.scene
        game_col = bpy.data.collections["Patience_LOD0"]
        high_col = bpy.data.collections["Patience_High"]
        check_col = bpy.data.collections["Pruefkonturen"]
        game_objs = [o for o in game_col.objects if o.type == "MESH"]
        manifest = json.loads(report_path.read_text())
        bake_2k = manifest["bake_2k"]
        bake_4k = manifest["bake_4k"]
        detail_report = manifest["detail_maps_512"]
        budget_2k_detail_png = bake_2k["png_total_bytes"] + detail_report["png_total_bytes"]
        budget_2k_detail_ue_bc = bake_2k["ue_bc_with_mips_est_bytes"] + int(round(3 * (512 * 512) * (1.0 + 0.5) * 1.3333))
        mats = {m.name: m for m in bpy.data.materials if m.name in geo.MATERIAL_SLOTS}
        _, fresh_aux = matlib.create_patience_materials(cc0_dir)
        aux = {
            "pure_clay": fresh_aux["pure_clay"],
            "wire_clay": fresh_aux["wire_clay"],
        }
        baked_2k_detail_mats = matlib.create_baked_material_set(
            "Baked2KDet_R",
            bake_2k["paths"]["C"],
            bake_2k["paths"]["N"],
            bake_2k["paths"]["ORM"],
            mats,
            detail_dir=detail_dir,
        )
        baked_4k_mats = matlib.create_baked_material_set(
            "Baked4K_R",
            bake_4k["paths"]["C"],
            bake_4k["paths"]["N"],
            bake_4k["paths"]["ORM"],
            mats,
            detail_dir=None,
        )

    # 7. Vollauflösungs-HDRI-, Grau-, Draht-, Passprobe- & 2K+Detail-vs-4K-Renders (1920x1080)
    #    Alle Farb-Renders laufen mit dem echten gebackenen 2K+512-Detail-Set (wie in Unreal 5.9)!
    set_vis(high_col, False)
    set_vis(game_col, True)
    hdri_path = cc0_dir / "derelict_airfield_02_2k.hdr"
    cam = setup_render(scene, hdri_path)
    scene.cycles.samples = args.samples

    def shoot(slug, loc, target, lens=50.0, show_checks=False, mat_ov=None, mat_map=None, samples=None, save_webp=True):
        set_vis(check_col, show_checks)
        saved = None
        if mat_ov is not None or mat_map is not None:
            saved = override_mats(game_objs, mat_override=mat_ov, mat_map=mat_map)
        old_s = scene.cycles.samples
        if samples is not None:
            scene.cycles.samples = samples
        aim_cam(cam, loc, target, lens=lens)
        p_png = ren_dir / f"{slug}.png"
        p_webp = webp_dir / f"{slug}.webp"
        scene.render.filepath = str(p_png)
        bpy.ops.render.render(write_still=True)
        scene.cycles.samples = old_s
        if saved is not None:
            override_mats(game_objs, saved=saved)
        if save_webp:
            png_to_webp(p_png, p_webp)
            print(f"RENDERED {slug}: {p_webp} ({p_webp.stat().st_size} bytes)")
        return p_png

    # 1) Gesamt schräg links (gebackenes 2K + 512 Detail!)
    shoot("patience-v2-hero", (76.0, 146.0, 36.0), (27.5, 0.0, 0.5), lens=50.0, mat_map=baked_2k_detail_mats)

    # 2) Gesamt schräg rechts (belebte rechte Gehäuseseite, flacher Kasten, Frästaschen, Schweißnaht!)
    shoot("patience-v2-rechts", (72.0, -146.0, 34.0), (27.0, 0.0, 0.5), lens=50.0, mat_map=baked_2k_detail_mats)

    # 3) 2 m Spielabstand (realistische 3rd-Person-Lesbarkeit im Abstand 200 cm!)
    shoot("patience-v2-2m", (68.0, 192.0, 44.0), (27.5, 0.0, 0.0), lens=45.0, mat_map=baked_2k_detail_mats)

    # 4) 50 cm Detail links (VOLLES Cult-Siegel mit dunkler Patina, Zuführschacht, M9-Gurt, flacher Kasten, rote Platte + Goldriss!)
    shoot("patience-v2-50cm-links", (14.5, 62.0, 5.5), (15.0, 5.2, 2.8), lens=40.0, mat_map=baked_2k_detail_mats)

    # 5) 50 cm Detail vorn (achteckige Mündungsbremse + Pulverruß, Kühlfenster-Ruß, Kintsugi, gefaster Handstopp!)
    shoot("patience-v2-50cm-vorn", (92.0, 46.0, 18.0), (54.0, 1.0, 5.0), lens=50.0, mat_map=baked_2k_detail_mats)

    # 6) Reines Graubild ohne Normalenkarte (echte Geometrietiefe!)
    shoot("patience-v2-grau", (76.0, 146.0, 36.0), (27.5, 0.0, 0.5), lens=50.0, mat_ov=aux["pure_clay"], samples=32)

    # 7) Gitternetz schräg links (saubere Quad-Topologie am Laufmantel!)
    shoot("patience-v2-draht", (76.0, 146.0, 36.0), (27.5, 0.0, 0.5), lens=50.0, mat_ov=aux["wire_clay"], samples=28)

    # 8) Passprobe in voller 2K+Detail-Farbe mit echtem SK_Spare_A01_Gloves (Grip_R, Foregrip_L, Foregrip_L - 8 cm) + Watchbill!
    shoot(
        "patience-v2-passprobe",
        (27.5, 420.0, -2.0),
        (27.5, 0.0, -2.0),
        lens=138.0,
        show_checks=True,
        mat_map=baked_2k_detail_mats,
        samples=36,
    )

    # 9) Direkter 50-cm-Vergleich: 2K (2048) + 512 Detail vs. 4K (4096) am selben Kernmotiv (Kintsugi + rote Platte + Keramik + Gurt!)
    p_cmp_2k = shoot(
        "_cmp_50cm_2k_detail",
        (28.5, 58.0, 6.8),
        (29.0, 5.4, 5.2),
        lens=44.0,
        mat_map=baked_2k_detail_mats,
        samples=48,
        save_webp=False,
    )
    p_cmp_4k = shoot(
        "_cmp_50cm_4k",
        (28.5, 58.0, 6.8),
        (29.0, 5.4, 5.2),
        lens=44.0,
        mat_map=baked_4k_mats,
        samples=48,
        save_webp=False,
    )
    cmp_png = ren_dir / "patience-v2-vergleich-2k-4k.png"
    cmp_webp = webp_dir / "patience-v2-vergleich-2k-4k.webp"
    lbl_l = f"LINKS: 2K + 512 Detail ({round(budget_2k_detail_png / 1048576, 1)} MB PNG / ~{round(budget_2k_detail_ue_bc / 1048576, 1)} MB UE)"
    lbl_r = f"RECHTS: 4K pur ({round(bake_4k['png_total_bytes'] / 1048576, 1)} MB PNG / ~{round(bake_4k['ue_bc_with_mips_est_bytes'] / 1048576, 1)} MB UE)"
    compose_2k_vs_4k_board(p_cmp_2k, p_cmp_4k, cmp_png, cmp_webp, lbl_l, lbl_r)
    print(f"RENDERED patience-v2-vergleich-2k-4k: {cmp_webp} ({cmp_webp.stat().st_size} bytes)")

    print("PHASE2_REV2_COMPLETE")


if __name__ == "__main__":
    main()
