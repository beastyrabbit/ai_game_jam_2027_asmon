"""Spucker (Kaefer A4 / Beetle Spitter) - Phase 1 Rev 4 (Weg B · Upright Silhouette).

Implements Main's Weg-B decision:
- Preserves ALL 51 exact bone names, parent hierarchy, 8 breakaway part names,
  and 11 clip contracts from Beetle_Spitter.json (existing exports under
  art-source/export/beetle_spitter/ remain untouched).
- New upright, compact rest stance targeting Height : Width ~ 0.85 - 0.95
  matching _bmad-output/concept-art-figuren/3d/a4/vorlage.webp.
- Addresses all 6 Rev 4 form points (3D-Leitung + Main):
  1. Long, round, thick-walled mortar funnel (no short wavy lily rim).
  2. Two upright oval leaf feelers clearly separated & visible above the neck.
  3. Seamless front collar transition + deeply embedded dark eyes (no floating lid).
  4. Tightly hugging, overlapping broken stone leg plates over corded muscles/tendons.
  5. Deeply draping pointed bark-scales sweeping down over flanks & curving around rump.
  6. Deeply inset ribbed amber throat sac growing cleanly up under the horn collar.
- Exports updated Weg-B landmarks (lip_cm_rest, weak_spot_cm_rest, capsule,
  8 breakaway pivots, 6 foot positions) to art-source/enemies/spucker/weg_b_massdaten.json.

Usage (always run under the shared machine lock):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/enemies/spucker/blockmodell.py -- \
    --out-local "$HOME/.local/share/down-comes-heaven/spucker-block" \
    --out-repo "_bmad-output/3d-spucker/bilder" \
    --mass-json "art-source/enemies/spucker/weg_b_massdaten.json"
"""

import argparse
import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

MIR = np.array([1.0, -1.0, 1.0], dtype=float)


def V(*a):
    return np.array(a, dtype=float)


# =============================================================================
# WEG B COMPACT UPRIGHT SKELETON (EXACT 51 BONES & HIERARCHY, DIRECT CM COORDS)
# =============================================================================
# Body sits noticeably higher off the ground (belly Z ~ 52 cm, chest Z ~ 104 cm),
# legs planted compactly beneath the torso, long mortar horn rising steeply ~44 deg!
LEGS_WEG_B = {
    "front": dict(
        hip=V(30.0, 34.0, 74.0),
        knee=V(54.0, 56.0, 76.0),
        ankle=V(64.0, 50.0, 20.0),
        toe=V(0.95, 0.28, 0.0),
        girth=1.18,
        foot=1.12,
    ),
    "mid": dict(
        hip=V(-8.0, 36.0, 72.0),
        knee=V(-6.0, 66.0, 74.0),
        ankle=V(-2.0, 68.0, 18.0),
        toe=V(0.32, 0.95, 0.0),
        girth=1.08,
        foot=1.06,
    ),
    "rear": dict(
        hip=V(-48.0, 30.0, 66.0),
        knee=V(-66.0, 56.0, 64.0),
        ankle=V(-76.0, 50.0, 18.0),
        toe=V(-0.82, 0.57, 0.0),
        girth=1.10,
        foot=1.04,
    ),
}
FOOT_LEN = 22.0

# Long, steep, round thick-walled mortar horn axis (~44 deg upward!)
HORN_START = V(28.0, 0.0, 110.0)
HORN_DIR = V(0.719, 0.0, 0.695)  # unit vector (~44 deg upward)
HORN_UP = V(-0.695, 0.0, 0.719)
HORN_LIP_DIST = 104.0
LIP_CM_REST = HORN_START + HORN_DIR * HORN_LIP_DIST  # ~[102.78, 0.0, 182.28], top rim Z ~ 210 cm!

# Deeply inset amber throat sac weak spot right underneath the upward mortar neck
WEAK_SPOT_CM_REST = V(56.0, 0.0, 108.0)
SAC_INFLATE_PIVOT = V(54.0, 0.0, 124.0)

# Two upright feeler roots perched cleanly on the upper dorsal sides of the horn neck
FEELER_ROOT_L = V(52.0, 10.5, 145.5)


def frame_matrix_np(origin, x_dir, up_hint, scale=(1.0, 1.0, 1.0)):
    x = np.asarray(x_dir, float)
    x = x / (np.linalg.norm(x) + 1e-9)
    u = np.asarray(up_hint, float)
    y = np.cross(u, x)
    if np.linalg.norm(y) < 1e-6:
        y = np.cross(V(0, 1, 0), x)
    y = y / np.linalg.norm(y)
    z = np.cross(x, y)
    z = z / np.linalg.norm(z)
    M = np.eye(4)
    M[:3, 0] = x * scale[0]
    M[:3, 1] = y * scale[1]
    M[:3, 2] = z * scale[2]
    M[:3, 3] = np.asarray(origin, float)
    return M


def build_skeleton_spec():
    """Exact 51-bone Spitter skeleton (identical names & parent hierarchy, Weg-B upright coordinates)."""
    b = {
        "root": (V(0, 0, 0), V(22, 0, 0), V(0, 0, 1), None),
        "body": (V(-22, 0, 86), V(14, 0, 94), V(0, 0, 1), "root"),
        "chest": (V(14, 0, 94), V(44, 0, 106), V(0, 0, 1), "body"),
        "tail": (V(-22, 0, 86), V(-72, 0, 66), V(0, 0, 1), "body"),
        "head": (V(40, 0, 108), V(98, 0, 168), V(0, 0, 1), "chest"),
        "jaw": (V(52, 0, 104), V(76, 0, 96), V(0, 0, 1), "head"),
        "organ": (WEAK_SPOT_CM_REST.copy(), WEAK_SPOT_CM_REST + V(18, 0, -14), V(0, 0, 1), "body"),
        "vane_l": (V(28, 18, 108), V(-94, 16, 134), V(0, 1, 0), "body"),
        "tusk_l": (HORN_START + HORN_DIR * 46 + V(0, 11, 0), HORN_START + HORN_DIR * 68 + V(0, 11, 0), V(0, 0, 1), "head"),
        "lid_l": (V(46.0, 21.0, 128.0), V(53.0, 19.0, 126.0), V(0, 0, 1), "head"),
        "fan_l": (FEELER_ROOT_L.copy(), V(16.0, 32.0, 196.0), V(0, 0, 1), "head"),
    }

    for n, L in LEGS_WEG_B.items():
        par = {"front": "chest", "mid": "body", "rear": "tail"}[n]
        t_dir = L["toe"] / np.linalg.norm(L["toe"])
        toe = L["ankle"] + t_dir * FOOT_LEN * L["foot"] * 0.78 - V(0, 0, L["ankle"][2] - 3.0)
        out = L["knee"] - (L["hip"] + L["ankle"]) * 0.5
        b[f"{n}_femur_l"] = (L["hip"], L["knee"], V(0, 0, 1), par)
        b[f"{n}_tibia_l"] = (L["knee"], L["ankle"], out, f"{n}_femur_l")
        b[f"{n}_foot_l"] = (L["ankle"], toe, V(0, 0, 1), f"{n}_tibia_l")
        sole = frame_matrix_np(L["ankle"] - V(0, 0, 1.0), t_dir, V(0, 0, 1.0), [L["foot"]] * 3)
        for i, y in enumerate((5.8, 0.0, -5.8)):
            base = (sole @ np.array([9.5, y, -5.5, 1.0]))[:3]
            tip = base + (sole @ np.array([15.5, y * 1.25, -4.5, 0.0]))[:3]
            b[f"{n}_toe{i}_l"] = (base, tip, V(0, 0, 1), f"{n}_foot_l")

    full = {}
    for k, (h, t, u, p) in b.items():
        full[k] = (h, t, u, p)
        if k.endswith("_l"):
            pr = p[:-2] + "_r" if p and p.endswith("_l") else p
            full[k[:-2] + "_r"] = (h * MIR, t * MIR, u * MIR, pr)
    assert len(full) == 51, f"Expected 51 bones, got {len(full)}"
    return full


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    scene.unit_settings.length_unit = "CENTIMETERS"
    scene.render.fps = 30
    return scene


def create_armature(skel):
    arm_data = bpy.data.armatures.new("Armature")
    arm_obj = bpy.data.objects.new("Armature", arm_data)
    bpy.context.scene.collection.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")
    for k, (h, t, up, par) in skel.items():
        eb = arm_data.edit_bones.new(k)
        eb.head = Vector(h.tolist())
        eb.tail = Vector(t.tolist())
        eb.align_roll(Vector(up.tolist()))
        eb.use_connect = False
        if par:
            eb.parent = arm_data.edit_bones[par]
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in arm_obj.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return arm_obj


def make_clay_material(name, color, roughness, specular=0.30):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = specular
    return m


def create_materials():
    return {
        "limestone": make_clay_material("Clay_Limestone", (0.56, 0.54, 0.50), roughness=0.88, specular=0.14),
        "muscle_dark": make_clay_material("Clay_Muscle_Chitin", (0.16, 0.15, 0.15), roughness=0.50, specular=0.34),
        "tendon_mid": make_clay_material("Clay_Tendon_Mid", (0.25, 0.24, 0.22), roughness=0.46, specular=0.36),
        "socket_dark": make_clay_material("Clay_Socket_Dark", (0.06, 0.06, 0.06), roughness=0.60, specular=0.25),
        "horn": make_clay_material("Clay_Horn", (0.45, 0.42, 0.37), roughness=0.58, specular=0.26),
        "horn_in": make_clay_material("Clay_Horn_Inner", (0.17, 0.16, 0.15), roughness=0.34, specular=0.38),
        "sac": make_clay_material("Clay_Sac_Weakspot", (0.74, 0.58, 0.26), roughness=0.24, specular=0.48),
        "feeler": make_clay_material("Clay_Feeler", (0.47, 0.44, 0.38), roughness=0.52, specular=0.28),
        "eye": make_clay_material("Clay_Eye", (0.03, 0.03, 0.03), roughness=0.08, specular=0.78),
        "claw_dark": make_clay_material("Clay_Claw_Dark", (0.20, 0.19, 0.17), roughness=0.34, specular=0.44),
    }


def make_black_silhouette_material():
    m = bpy.data.materials.new("Pure_Black_Silhouette")
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (0.0, 0.0, 0.0, 1.0)
    em.inputs["Strength"].default_value = 0.0
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m


# --- Procedural BMesh Primitives ---
def add_loft(bm, rings, close_u=True, cap_start=True, cap_end=True, flip=False):
    m_rings = len(rings)
    n_pts = len(rings[0])
    v_grid = [[bm.verts.new(Vector(p)) for p in ring] for ring in rings]
    bm.verts.ensure_lookup_table()
    for i in range(m_rings - 1):
        r0, r1 = v_grid[i], v_grid[i + 1]
        limit = n_pts if close_u else n_pts - 1
        for j in range(limit):
            jn = (j + 1) % n_pts
            quad = (r0[j], r0[jn], r1[jn], r1[j]) if not flip else (r0[j], r1[j], r1[jn], r0[jn])
            try:
                bm.faces.new(quad)
            except ValueError:
                pass
    if cap_start and close_u and n_pts >= 3:
        vc = bm.verts.new(Vector(np.mean(np.asarray(rings[0]), axis=0)))
        r0 = v_grid[0]
        for j in range(n_pts):
            jn = (j + 1) % n_pts
            try:
                bm.faces.new((vc, r0[jn], r0[j]) if not flip else (vc, r0[j], r0[jn]))
            except ValueError:
                pass
    if cap_end and close_u and n_pts >= 3:
        vc = bm.verts.new(Vector(np.mean(np.asarray(rings[-1]), axis=0)))
        r1 = v_grid[-1]
        for j in range(n_pts):
            jn = (j + 1) % n_pts
            try:
                bm.faces.new((vc, r1[j], r1[jn]) if not flip else (vc, r1[jn], r1[j]))
            except ValueError:
                pass


def add_solid_grid_slab(bm, top_grid, bot_grid):
    nu = len(top_grid)
    nv = len(top_grid[0])
    vt = [[bm.verts.new(Vector(p)) for p in row] for row in top_grid]
    vb = [[bm.verts.new(Vector(p)) for p in row] for row in bot_grid]

    for i in range(nu - 1):
        for j in range(nv - 1):
            bm.faces.new((vt[i][j], vt[i + 1][j], vt[i + 1][j + 1], vt[i][j + 1]))
            bm.faces.new((vb[i][j], vb[i][j + 1], vb[i + 1][j + 1], vb[i + 1][j]))
    for i in range(nu - 1):
        bm.faces.new((vt[i][0], vb[i][0], vb[i + 1][0], vt[i + 1][0]))
        bm.faces.new((vt[i][nv - 1], vt[i + 1][nv - 1], vb[i + 1][nv - 1], vb[i][nv - 1]))
    for j in range(nv - 1):
        bm.faces.new((vt[0][j], vt[0][j + 1], vb[0][j + 1], vb[0][j]))
        bm.faces.new((vt[nu - 1][j], vb[nu - 1][j], vb[nu - 1][j + 1], vt[nu - 1][j + 1]))


def add_ellipsoid(bm, center, radii, n_lat=14, n_lon=20, deform_fn=None, rot_mat=None):
    c = np.asarray(center, float)
    r = np.asarray(radii, float)
    R = np.eye(3) if rot_mat is None else np.asarray(rot_mat, float)
    rings = []
    for il in range(1, n_lat):
        phi = math.pi * il / n_lat - math.pi * 0.5
        cp, sp = math.cos(phi), math.sin(phi)
        ring = []
        for io in range(n_lon):
            th = 2.0 * math.pi * io / n_lon
            local = np.array([cp * math.cos(th) * r[0], cp * math.sin(th) * r[1], sp * r[2]])
            if deform_fn is not None:
                local = deform_fn(local, phi, th)
            ring.append(c + R @ local)
        rings.append(ring)
    add_loft(bm, rings, close_u=True, cap_start=True, cap_end=True)


def add_tube_path(bm, pts, radii_yz, n_seg=16, up_hint=V(0, 0, 1), shape_fn=None, cap_start=True, cap_end=True):
    pts = [np.asarray(p, float) for p in pts]
    rings = []
    prev_n = None
    for idx, p in enumerate(pts):
        if idx == 0:
            tang = pts[1] - pts[0]
        elif idx == len(pts) - 1:
            tang = pts[-1] - pts[-2]
        else:
            tang = pts[idx + 1] - pts[idx - 1]
        tang = tang / (np.linalg.norm(tang) + 1e-9)
        if prev_n is None:
            ref = np.asarray(up_hint, float)
            if abs(np.dot(tang, ref)) > 0.95:
                ref = V(0, 1, 0)
            b_vec = np.cross(ref, tang)
            b_vec /= np.linalg.norm(b_vec)
            n_vec = np.cross(tang, b_vec)
        else:
            n_vec = prev_n - tang * np.dot(prev_n, tang)
            if np.linalg.norm(n_vec) < 1e-6:
                n_vec = V(0, 0, 1)
            n_vec /= np.linalg.norm(n_vec)
            b_vec = np.cross(n_vec, tang)
        prev_n = n_vec

        ry, rz = radii_yz[idx] if isinstance(radii_yz[idx], (tuple, list)) else (radii_yz[idx], radii_yz[idx])
        t_param = idx / max(1, len(pts) - 1)
        ring = []
        for j in range(n_seg):
            ang = 2.0 * math.pi * j / n_seg
            dy, dz = math.cos(ang) * ry, math.sin(ang) * rz
            if shape_fn is not None:
                dy, dz = shape_fn(t_param, ang, dy, dz)
            ring.append(p + b_vec * dy + n_vec * dz)
        rings.append(ring)
    add_loft(bm, rings, close_u=True, cap_start=cap_start, cap_end=cap_end)


def reverse_grid_winding(grid):
    return [row[::-1] for row in grid]


def finish_mesh_object(name, bm, mat, bone_weights, arm_obj, parent_collection, smooth=True):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    if smooth:
        me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
    ob = bpy.data.objects.new(name, me)
    parent_collection.objects.link(ob)
    ob.data.materials.append(mat)

    if isinstance(bone_weights, str):
        vg = ob.vertex_groups.new(name=bone_weights)
        vg.add(list(range(len(me.vertices))), 1.0, "REPLACE")
    else:
        groups = {}
        for v in me.vertices:
            wdict = bone_weights(np.array(v.co, float))
            s = sum(wdict.values())
            if s <= 1e-6:
                continue
            for bname, w in wdict.items():
                if w <= 1e-4:
                    continue
                if bname not in groups:
                    groups[bname] = ob.vertex_groups.new(name=bname)
                groups[bname].add([v.index], float(w / s), "REPLACE")

    ob.parent = arm_obj
    mod = ob.modifiers.new("Armature", "ARMATURE")
    mod.object = arm_obj
    return ob


# =============================================================================
# ANATOMICAL BUILDERS (REV 4 · WEG B · UPRIGHT COMPACT A4 SILHOUETTE)
# =============================================================================

def torso_weight_fn(p):
    x = p[0]
    chest = np.clip((x - 4.0) / 34.0, 0.0, 1.0)
    tail = np.clip((-16.0 - x) / 36.0, 0.0, 1.0)
    body = np.clip(1.0 - chest - tail, 0.0, 1.0)
    return {"body": float(body), "chest": float(chest), "tail": float(tail)}


def build_upright_torso_and_sockets(skel, mats, arm, col):
    """Proud, compact, front-high beetle torso well off the floor + 6 dark breakaway sockets."""
    objs = []

    # 1. Upright rising muscular beetle torso (belly Z ~ 52 cm, chest rising proudly into horn neck!)
    bm = bmesh.new()
    stations = [
        (-74.0, 14.0, 12.5, 62.0),
        (-62.0, 26.5, 22.0, 68.0),
        (-44.0, 34.5, 28.0, 76.0),
        (-22.0, 39.0, 33.0, 84.0),
        (2.0, 41.0, 36.5, 93.0),
        (22.0, 39.5, 37.5, 102.0),
        (38.0, 34.5, 33.5, 110.0),
        (49.0, 26.5, 26.5, 118.0),  # Flows directly into the steep mortar horn collar!
    ]
    n_ring = 32
    rings = []
    for si, (x, ry, rz, zc) in enumerate(stations):
        ring = []
        seg_pulse = 1.0 + 0.045 * math.sin(si * 2.1)
        for j in range(n_ring):
            a = 2.0 * math.pi * j / n_ring
            ca, sa = math.cos(a), math.sin(a)
            z_mod = 0.86 if sa < 0 else 1.08
            flank = 1.0 + 0.06 * math.cos(4.0 * a) + 0.03 * math.cos(8.0 * a)
            ring.append(V(x, ca * ry * flank * seg_pulse, zc + sa * rz * z_mod * seg_pulse))
        rings.append(ring)
    add_loft(bm, rings, close_u=True, cap_start=True, cap_end=True)

    # Heavy curved armored chest/sternite ribs wrapping the deep chest below the throat sac!
    for xc, zc, rx, ry, rz, tilt in [
        (34.0, 86.0, 10.5, 37.5, 25.0, 0.36),
        (18.0, 78.0, 10.5, 41.5, 26.5, 0.28),
        (0.0, 72.0, 10.5, 41.5, 26.0, 0.18),
        (-20.0, 68.0, 10.0, 38.5, 24.5, 0.08),
        (-42.0, 64.0, 9.5, 33.5, 22.0, -0.05),
    ]:
        R = np.array(Euler((0.0, tilt, 0.0), "XYZ").to_matrix())
        add_ellipsoid(bm, V(xc, 0.0, zc), V(rx, ry, rz), n_lat=10, n_lon=20, rot_mat=R)

    # Iconic curved dark chitin flank-guard thorn sweeping between front & mid legs (vorlage.webp!)
    for sgn in (1.0, -1.0):
        rib_pts = [
            V(22.0, sgn * 33.0, 108.0),
            V(15.5, sgn * 41.5, 93.0),
            V(11.0, sgn * 43.0, 76.0),
            V(14.5, sgn * 38.5, 62.0),
        ]
        add_tube_path(bm, rib_pts, [(5.5, 7.5), (4.8, 6.8), (3.8, 5.4), (1.4, 2.2)], n_seg=12)

    objs.append(finish_mesh_object("Spucker_Torso_Core", bm, mats["muscle_dark"], torso_weight_fn, arm, col))

    # 2. Six deeply recessed dark breakaway hip sockets
    bm_sock = bmesh.new()
    for leg_name in ("front", "mid", "rear"):
        g = LEGS_WEG_B[leg_name]["girth"]
        for side, sgn in (("l", 1.0), ("r", -1.0)):
            hip = skel[f"{leg_name}_femur_{side}"][0]
            knee = skel[f"{leg_name}_femur_{side}"][1]
            axis = (knee - hip) / np.linalg.norm(knee - hip)
            pts = [hip - axis * 7.5, hip - axis * 2.5, hip + axis * 1.8, hip + axis * 3.8]
            rads = [(12.2 * g, 11.6 * g), (13.8 * g, 13.0 * g), (13.0 * g, 12.2 * g), (10.2 * g, 9.8 * g)]
            add_tube_path(bm_sock, pts, rads, n_seg=16)
            add_ellipsoid(bm_sock, hip - axis * 1.5, V(8.8 * g, 9.6 * g, 9.6 * g), n_lat=8, n_lon=14)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        add_ellipsoid(bm_sock, V(12.0, 20.0 * sgn, 114.0), V(18.0, 7.0, 9.0), n_lat=8, n_lon=14)
    objs.append(finish_mesh_object("Spucker_Breakaway_Sockets", bm_sock, mats["socket_dark"], torso_weight_fn, arm, col))

    # 3. Muscular Dark Chest-Throat Pocket seamlessly cradling the lower/rear amber throat sac
    bm_cradle = bmesh.new()
    for xc, zc, rx, ry, rz, pitch in [
        (40.0, 94.0, 17.5, 29.0, 21.0, 0.34),
        (50.0, 88.5, 13.5, 23.5, 16.0, 0.48),
        (57.0, 86.5, 9.0, 17.5, 10.5, 0.62),
    ]:
        R = np.array(Euler((0.0, pitch, 0.0), "XYZ").to_matrix())
        add_ellipsoid(bm_cradle, V(xc, 0.0, zc), V(rx, ry, rz), n_lat=10, n_lon=18, rot_mat=R)
    objs.append(finish_mesh_object("Spucker_Throat_Cradle", bm_cradle, mats["muscle_dark"], "chest", arm, col))

    return objs


def build_deep_draping_bark_wings(skel, mats, arm, col):
    """MAIN POINT #5 + LEITUNG POINT #3:
    Large, sharp-pointed bark-like scales sweeping DEEP down over the flanks & belly
    (hanging past the hip/flank line with sharp pointed tips!) and curving steeply down
    behind the hind thighs, while Tier 0 tapers organically into the front shoulder/neck collar."""
    objs = []

    # 5 deeply arched bark-shingle tiers sweeping from high proud shoulders (Z~148)
    # deeply down over the flanks (drop ~ 66-76 cm!) and down behind the hind legs (Z~34)!
    # (x_front, x_rear, width_max, z_front, z_rear, drop_side, flare_out, fin_h, th_root, seed)
    bark_tiers = [
        (44.0, -4.0, 52.0, 138.0, 149.0, 62.0, 14.0, 13.5, 8.6, 11),   # Tier 0: Tucks organically into neck collar -> rises into 1st crest
        (16.0, -34.0, 60.0, 148.0, 140.0, 72.0, 17.5, 14.5, 8.4, 23),  # Tier 1: Peak back arch + deep draping flank eaves!
        (-14.0, -64.0, 59.0, 140.0, 118.0, 74.0, 17.5, 13.0, 8.0, 37), # Tier 2: Sweeps deeply over mid/rear flanks!
        (-42.0, -90.0, 51.0, 119.0, 84.0, 64.0, 16.0, 11.0, 7.4, 51),  # Tier 3: Steep downward-curving bark shingle!
        (-64.0, -108.0, 38.0, 88.0, 42.0, 44.0, 14.0, 8.0, 6.6, 67),   # Tier 4: Low pointed curved tail-scale behind hind thighs!
    ]

    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm = bmesh.new()
        bone = f"vane_{side}"

        for ti, (xf, xr, wmax, zf, zr, drop, tip_out, fin_h, th_root, seed) in enumerate(bark_tiers):
            nu, nv = 20, 18
            tg, bg = [], []
            for iu in range(nu):
                u = iu / (nu - 1)
                rt, rb = [], []
                ph = 0.85 if sgn > 0 else -1.25
                seam_y = max(
                    0.45,
                    1.9 + 1.5 * math.sin(u * 9.5 + ti * 2.1 + ph) + 0.85 * math.cos(u * 17.0 - ph),
                )
                # Tier 0 leading edge smoothly tapers & tucks INWARD into the neck/shoulder collar (NO boxy lip!)
                collar_tuck = (1.0 - 0.38 * ((1.0 - u) ** 2.2)) if ti == 0 else 1.0
                collar_drop = (-10.0 * ((1.0 - u) ** 2.2)) if ti == 0 else 0.0

                for iv in range(nv):
                    v = iv / (nv - 1)  # 0 = dorsal crest, 1 = deep-draping pointed outer bark eave!

                    # Sharp pointed trailing bark tips along dorsal crest, mid-flank, and deep outer eave!
                    spike_trail = (u ** 1.55) * (
                        14.5 * (max(0.0, math.cos((v - 0.10) * math.pi * 2.2)) ** 2.0)
                        + 13.5 * (max(0.0, math.cos((v - 0.56) * math.pi * 2.0)) ** 1.8)
                        + 13.0 * (max(0.0, math.cos((v - 0.96) * math.pi * 2.6)) ** 1.7)
                        - 7.5 * (max(0.0, math.sin(v * math.pi * 2.1 + 0.4)) ** 2.0)
                    )
                    # Outward bark-shingle flare (tips splay clearly outward past the tier beneath!)
                    flare_out = tip_out * (u ** 1.45) * (0.24 + 0.76 * (v ** 0.82))
                    # Outer pointed lower eave sweeps DEEP down past the flank/belly line (Main Point #5!)
                    deep_point_drop = -14.0 * (u ** 1.5) * (v ** 1.75) * (0.55 + 0.45 * math.cos(v * 5.0 + ti))

                    w_env = (0.56 + 0.48 * math.sin(min(1.0, u * 0.82 + 0.12) * math.pi * 0.86)) * collar_tuck
                    # Curve steeply around the flank (sin(v * 1.52) wraps past max beam down toward lower belly!)
                    y_mag = seam_y + wmax * w_env * math.sin(v * 1.46) + flare_out * (0.45 + 0.55 * v)

                    x = (
                        xf
                        + u * (xr - xf)
                        - spike_trail * 1.15
                        + u * (8.5 * v)
                    )

                    z_arc = zf + (zr - zf) * (u ** 1.32) + (6.0 if ti < 3 else 3.5) * math.sin(u * math.pi) + collar_drop
                    dorsal_fin = fin_h * (u ** 1.65) * math.exp(-(((v - 0.08) / 0.15) ** 2))
                    # Deep flank wrap down over the sides & belly (1 - cos(v * 1.58) drops steeply at outer eaves!)
                    arch_v = -drop * (1.0 - math.cos(v * 1.54)) + deep_point_drop
                    rib = 2.8 * (0.35 + 0.65 * math.sin(v * math.pi)) * (0.5 + 0.5 * math.cos((v * 4.5 - u * 1.1) * math.pi * 2.0))

                    z_top = max(24.0, z_arc + dorsal_fin + arch_v + rib)

                    taper_edge = max(0.18, (1.0 - 0.72 * (u ** 1.7)) * (1.0 - 0.56 * (v ** 1.7)))
                    thick = th_root * taper_edge + 1.4
                    n_out = V(0.22 * u, 0.56 * math.sin(v * 1.35), 0.79 * math.cos(v * 1.25))
                    n_out /= np.linalg.norm(n_out) + 1e-9

                    pt_t = V(x, sgn * y_mag, z_top)
                    pt_b = V(
                        x - n_out[0] * thick,
                        sgn * max(0.35, y_mag - n_out[1] * thick),
                        max(20.0, z_top - n_out[2] * thick),
                    )
                    rt.append(pt_t)
                    rb.append(pt_b)
                tg.append(rt)
                bg.append(rb)

            if sgn < 0:
                tg = reverse_grid_winding(tg)
                bg = reverse_grid_winding(bg)
            add_solid_grid_slab(bm, tg, bg)

        objs.append(finish_mesh_object(f"Spucker_Bark_Wings_{side}", bm, mats["limestone"], bone, arm, col))

    return objs


def build_mortar_head_sac_feelers(skel, mats, arm, col):
    """LEITUNG POINTS #1, #2, #3 + MAIN POINT #6:
    1. Long, sleek, ROUND thick-walled mortar funnel (no wavy lily rim!) flowing smoothly from neck/shoulders.
    2. Two upright oval leaf feelers BOTH clearly separated & visible above the neck in silhouette.
    3. Clean integrated collar & deeply embedded dark eyes (no floating lid cap!).
    4. Ribbed amber throat sac growing cleanly UP UNDER the overhanging horn/neck collar!"""
    objs = []

    start = HORN_START
    direction = HORN_DIR
    up = HORN_UP
    side_ax = V(0.0, 1.0, 0.0)

    # --- 1. LONG, ROUND, THICK-WALLED MORTAR FUNNEL (NO WAVY LILY!) ---
    # Continuous smooth transition from shoulder/neck (-24 cm) -> long sleek mortar barrel (r~16 cm)
    # -> bold round circular flared mortar rim centered on LIP_CM_REST (dist = 104 cm, top Z ~ 210 cm!)
    profile = [
        (-24.0, 34.0, 0.015, 1.08),   # Seamlessly fused into high front shoulders!
        (-8.0, 27.5, 0.020, 1.05),
        (10.0, 21.0, 0.025, 1.02),
        (28.0, 16.5, 0.028, 1.00),    # Long sleek mortar neck!
        (48.0, 15.8, 0.028, 1.00),
        (66.0, 18.8, 0.024, 1.00),
        (82.0, 25.0, 0.018, 1.00),
        (94.0, 31.5, 0.012, 1.00),
        (101.5, 35.4, 0.008, 1.00),   # Smooth, round, thick outer mortar lip (NO wavy lily!)
        (104.0, 36.2, 0.006, 1.00),   # Exact LIP_CM_REST!
        (106.2, 34.2, 0.006, 1.00),   # Thick rounded mortar rim face (~5.5 cm wall thickness!)
        (104.8, 30.8, 0.012, 1.00),   # Inner lip bevel
        (97.0, 26.2, 0.048, 1.00),    # Deep crisp radial internal flutes start INSIDE the smooth rim!
        (82.0, 19.2, 0.075, 1.00),
        (62.0, 13.0, 0.072, 1.00),
        (40.0, 8.6, 0.048, 1.00),
        (22.0, 4.0, 0.018, 1.00),
    ]
    n_ang = 72
    outer_rings, inner_rings = [], []
    for idx, (dist, rad, f_amp, y_sq) in enumerate(profile):
        ring = []
        for j in range(n_ang):
            a = 2.0 * math.pi * j / n_ang
            # Clean round exterior with subtle longitudinal horn striation; strong radial flutes strictly INSIDE!
            flute = 1.0 + f_amp * (0.65 * math.cos(a * 16.0) + 0.35 * math.cos(a * 8.0 + 0.4))
            r_eff = rad * flute
            # Slight downward chest blend on shoulder root (idx 0..1)
            neck_blend = -4.0 * max(0.0, (1 - idx)) * (1.0 - 0.4 * math.sin(a))
            ring.append(
                start
                + direction * dist
                + side_ax * (math.cos(a) * r_eff * y_sq)
                + up * (math.sin(a) * r_eff + neck_blend)
            )
        if idx <= 11:
            outer_rings.append(ring)
        if idx >= 11:
            inner_rings.append(ring)

    bm_horn = bmesh.new()
    add_loft(bm_horn, outer_rings, close_u=True, cap_start=True, cap_end=False)
    objs.append(finish_mesh_object("Spucker_Horn_Outer", bm_horn, mats["horn"], "head", arm, col))

    bm_horn_in = bmesh.new()
    add_loft(bm_horn_in, inner_rings, close_u=True, cap_start=False, cap_end=True)
    objs.append(finish_mesh_object("Spucker_Horn_Inner", bm_horn_in, mats["horn_in"], "head", arm, col))

    # --- 2. Wall-Hugging Internal Throat Valves (tusk_l/r) ---
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_val = bmesh.new()
        nu, nv = 10, 8
        tg, bg = [], []
        for iu in range(nu):
            u = iu / (nu - 1)
            dist = 36.0 + 22.0 * u
            r_wall = 8.4 + 4.4 * u
            rt, rb = [], []
            for iv in range(nv):
                v = iv / (nv - 1)
                ang = (0.0 if sgn > 0 else math.pi) + sgn * (-0.90 + 1.80 * v)
                bulge = 2.8 * math.sin(u * math.pi) * math.sin(v * math.pi)
                rt.append(start + direction * dist + side_ax * (math.cos(ang) * (r_wall - bulge)) + up * (math.sin(ang) * (r_wall - bulge)))
                rb.append(start + direction * dist + side_ax * (math.cos(ang) * (r_wall + 1.2)) + up * (math.sin(ang) * (r_wall + 1.2)))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_val, tg, bg)
        objs.append(finish_mesh_object(f"Spucker_Throat_Valve_{side}", bm_val, mats["horn_in"], f"tusk_{side}", arm, col))

    # --- 3. SEAMLESS HORN COLLAR, POINTED FRONT SPUR, CHEEK PETALS & EMBEDDED EYE BROW ---
    # Deep overhanging collar cowl enveloping the UPPER 30% of the amber throat sac (Main Point #6!)
    bm_head_sh = bmesh.new()
    nu_h, nv_h = 18, 9
    ht, hb = [], []
    for iu in range(nu_h):
        s = (iu / (nu_h - 1)) * 2.0 - 1.0
        ang = s * 1.44
        rt, rb = [], []
        for iv in range(nv_h):
            v = iv / (nv_h - 1)  # 0 = fused into horn underside, 1 = curved overhanging brow collar & front spur!
            # Deep horseshoe hood arching OVER the top of WEAK_SPOT_CM_REST (56, 0, 108)
            spur = 14.0 * math.exp(-((s / 0.22) ** 2)) * (v ** 1.45)  # Iconic curved front chin-spur in vorlage.webp!
            x_h = 48.0 + 27.5 * math.cos(ang) * (0.42 + 0.58 * v) + spur * 0.72
            y_h = math.sin(ang) * (18.5 + 8.5 * (1.0 - v * 0.22))
            z_h = 114.0 + math.cos(ang) * (20.5 + 2.5 * v) + 9.0 * (1.0 - v) - 6.0 * (s * s) - spur * 0.95
            th = 4.6 * (1.0 - 0.48 * v) + 1.0
            rt.append(V(x_h, y_h, z_h + th * 0.55))
            rb.append(V(x_h - 2.4 * v, y_h * 0.90, z_h - th * 0.55))
        ht.append(rt)
        hb.append(rb)
    add_solid_grid_slab(bm_head_sh, ht, hb)

    # Left & right pointed leaf cheek-petals sweeping organically from horn neck down past the sac,
    # WITH an integrated sculpted brow overhang framing the recessed dark eye (NO floating lid cap!)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        nu, nv = 16, 12
        tg, bg = [], []
        for iu in range(nu):
            u = iu / (nu - 1)  # 0 = fused into upper horn neck, 1 = sharp pointed cheek lapel tip
            rt, rb = [], []
            for iv in range(nv):
                v = iv / (nv - 1)  # 0 = front rim hugging amber sac, 1 = rear rim blending into collar/wing
                # Smoothly sculpted eye-brow hood over eye at (46, +-21, 128) + open recess below it!
                brow_hood = 5.5 * math.exp(-(((u - 0.22) / 0.16) ** 2)) * (max(0.0, (v - 0.52) / 0.48) ** 1.3)
                orbit_recess = -6.2 * math.exp(-(((u - 0.24) / 0.13) ** 2)) * math.exp(-(((v - 0.45) / 0.20) ** 2))
                w_tap = math.sin(min(1.0, u * 0.88 + 0.12) * math.pi * 0.96)
                x = 64.0 - 34.0 * u - 16.0 * v * (0.45 + 0.55 * w_tap) + 4.5 * math.sin(u * math.pi)
                y_mag = 18.0 + 19.5 * math.sin(u * 1.25) + 8.5 * v * w_tap + brow_hood * 0.35 + orbit_recess * 0.35
                z = 136.0 - 44.0 * u - 5.0 * v + 4.0 * math.sin(v * math.pi) + brow_hood * 0.95 + orbit_recess * 0.55
                rib = 1.6 * math.cos(v * math.pi * 3.0) * math.sin(u * math.pi)
                th = 4.4 * (1.0 - 0.55 * u) + 1.0
                rt.append(V(x + rib * 0.3, sgn * (y_mag + rib), z + 1.2))
                rb.append(V(x - 1.5, sgn * max(13.5, y_mag - th), z - 2.0))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_head_sh, tg, bg)
    objs.append(finish_mesh_object("Spucker_Head_Collar", bm_head_sh, mats["limestone"], "head", arm, col))

    # --- 4. DEEPLY EMBEDDED DARK COMPOUND EYES & RECESSED EYELIDS (NO FLOATING CAP!) ---
    eye_base = V(46.5, 22.8, 127.5)
    bm_eyes = bmesh.new()
    bm_orbit = bmesh.new()
    for sgn in (1.0, -1.0):
        c_eye = V(eye_base[0], sgn * eye_base[1], eye_base[2])
        # Deep dark chitin orbital socket cup integrating eye smoothly into head wall
        add_ellipsoid(bm_orbit, c_eye + V(-1.4, -sgn * 2.0, 0.2), V(7.0, 5.2, 5.8), n_lat=10, n_lon=14)
        add_ellipsoid(bm_eyes, c_eye, V(4.8, 3.8, 4.2), n_lat=12, n_lon=16)
    objs.append(finish_mesh_object("Spucker_Eye_Orbits", bm_orbit, mats["socket_dark"], "head", arm, col))
    objs.append(finish_mesh_object("Spucker_Eyes", bm_eyes, mats["eye"], "head", arm, col))

    # Curved dark-chitin eyelid shell hugging the eye closely inside the orbit (zero floating white cap!)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_lid = bmesh.new()
        c_eye = V(eye_base[0], sgn * eye_base[1], eye_base[2])
        nu, nv = 10, 8
        tg, bg = [], []
        for iu in range(nu):
            th = -0.9 + 1.8 * (iu / (nu - 1))
            rt, rb = [], []
            for iv in range(nv):
                phi = 0.22 + 0.95 * (iv / (nv - 1))  # upper curved lid hugging eye dome closely
                cp, sp = math.cos(phi), math.sin(phi)
                dx, dy, dz = cp * math.sin(th), sgn * cp * math.cos(th), sp
                rt.append(c_eye + V(dx * 5.6, dy * 4.5, dz * 4.9))
                rb.append(c_eye + V(dx * 4.7, dy * 3.7, dz * 4.1))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_lid, tg, bg)
        objs.append(finish_mesh_object(f"Spucker_Eyelid_{side}", bm_lid, mats["muscle_dark"], f"lid_{side}", arm, col))

    # --- 5. DEEPLY INSET RIBBED AMBER THROAT SAC (MAIN POINT #6: grows UP UNDER collar, NOT stuck on front!) ---
    bm_sac = bmesh.new()
    sac_center = WEAK_SPOT_CM_REST.copy()

    def sac_deform(local, phi, th):
        z_norm = local[2] / 23.0
        # Narrower tapered neck growing deeply UP INSIDE the overhanging horn collar (+Z),
        # full taut gourd belly hanging organically below (-Z)!
        taper = 1.0 - 0.34 * max(0.0, z_norm) + 0.14 * max(0.0, -z_norm)
        pleat_env = (math.cos(phi) ** 1.05) * (0.52 + 0.58 * max(0.0, z_norm + 0.35))
        pleats = 1.0 + 0.072 * pleat_env * (
            0.60 * math.cos(th * 9.0 + 0.3)
            + 0.26 * math.cos(th * 5.0 - 0.7)
            + 0.14 * math.sin(th * 13.0)
        )
        # Tucked slightly back on top, plump rounded pouch below
        fwd = 1.0 + (0.06 if local[0] > 0 else -0.14) * math.cos(phi)
        return V(local[0] * taper * pleats * fwd, local[1] * taper * pleats, local[2])

    # Slightly elongated pear/gourd (19.5 x 19.5 x 23.5) tucked deep under the brow hood!
    add_ellipsoid(bm_sac, sac_center + V(-2.5, 0.0, 2.0), V(19.5, 19.8, 23.5), n_lat=28, n_lon=42, deform_fn=sac_deform)
    objs.append(finish_mesh_object("Spucker_Throat_Sac", bm_sac, mats["sac"], "organ", arm, col))

    # --- 6. TWO UPRIGHT OVAL LEAF FEELERS CLEARLY VISIBLE ABOVE THE NECK (LEITUNG POINT #2!) ---
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_fan = bmesh.new()
        r0 = V(FEELER_ROOT_L[0], sgn * FEELER_ROOT_L[1], FEELER_ROOT_L[2])
        # Proud upright-arching stalks rising clearly into open sky ABOVE horn neck & back crest!
        # Both _l and _r read as TWO distinct oval leaf paddles in 3/4 AND pure black silhouette (like vorlage.webp!)
        spine_ctrl = [
            r0 - V(1.5, sgn * 1.5, 2.5),
            r0,
            V(46.0, sgn * 16.5, 163.0),
            V(34.5, sgn * 23.5, 178.0),
            V(18.5, sgn * 29.0, 188.0),
            V(0.5, sgn * 33.5, 191.5),
            V(-14.0, sgn * 36.5, 189.0),
        ]
        n_u = 28
        ts = np.linspace(0.0, len(spine_ctrl) - 1, n_u)
        spine_pts = []
        for tv in ts:
            i0 = min(len(spine_ctrl) - 2, int(tv))
            f = tv - i0
            p0 = spine_ctrl[max(0, i0 - 1)]
            p1 = spine_ctrl[i0]
            p2 = spine_ctrl[i0 + 1]
            p3 = spine_ctrl[min(len(spine_ctrl) - 1, i0 + 2)]
            pt = 0.5 * (
                (2.0 * p1)
                + (-p0 + p2) * f
                + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * (f * f)
                + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * (f * f * f)
            )
            spine_pts.append(pt)

        # Slender stalk with organic flared collar base, seamlessly tapering as midrib inside the oval leaf
        stem_rads = []
        for iu in range(n_u):
            u = iu / (n_u - 1)
            flare = 2.4 * math.exp(-((u / 0.10) ** 2))
            r_stem = (2.6 * (1.0 - 0.35 * u) if u < 0.42 else max(0.75, 2.0 * (1.0 - (u - 0.42) / 0.62))) + flare
            stem_rads.append((r_stem, r_stem * 0.90))
        add_tube_path(bm_fan, spine_pts, stem_rads, n_seg=12)

        # Crisp oval webbed leaf paddles angled cleanly so BOTH read boldly above the neck in 3/4 silhouette!
        leaf_pts = spine_pts[10:]
        nu_l, nv_l = len(leaf_pts), 15
        tg, bg = [], []
        leaf_half_w = 11.8
        for iu in range(nu_l):
            u = iu / (nu_l - 1)
            p = leaf_pts[iu]
            tang = leaf_pts[min(nu_l - 1, iu + 1)] - leaf_pts[max(0, iu - 1)]
            tang /= np.linalg.norm(tang) + 1e-9
            up_l = V(0.32, sgn * 0.62, 0.72)
            up_l = up_l - tang * np.dot(up_l, tang)
            up_l /= np.linalg.norm(up_l)
            lat_l = np.cross(up_l, tang)
            lat_l /= np.linalg.norm(lat_l)

            w_env = (math.sin(u * math.pi) ** 0.70) * (0.74 + 0.34 * u)
            rt, rb = [], []
            for iv in range(nv_l):
                s = (iv / (nv_l - 1)) * 2.0 - 1.0
                w_off = s * leaf_half_w * w_env
                cup = 0.8 * (s * s) * w_env
                vein_phase = (u * 7.5 - abs(s) * 2.4) * math.pi * 2.0
                veins = 1.0 * w_env * (0.5 + 0.5 * math.cos(vein_phase)) * (1.0 - 0.16 * abs(s))
                rim_bead = 0.90 * math.exp(-(((abs(s) - 0.95) / 0.09) ** 2)) * w_env
                thick = (1.6 * (1.0 - 0.45 * abs(s)) + 0.65) * (0.45 + 0.55 * math.sin(u * math.pi))
                base_pt = p + lat_l * w_off + up_l * cup
                rt.append(base_pt + up_l * (thick * 0.52 + veins + rim_bead))
                rb.append(base_pt - up_l * (thick * 0.48))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_fan, tg, bg)
        objs.append(finish_mesh_object(f"Spucker_Feeler_{side}", bm_fan, mats["feeler"], f"fan_{side}", arm, col))

    return objs


def build_hugging_stone_legs(skel, mats, arm, col):
    """MAIN POINT #4: Tightly hugging, organically grown broken stone plates overlapping tightly at the knee
    (ZERO standing-off open tubes with gaps!), corded muscular thighs/calves, and massive unified clawed paws!"""
    objs = []

    for leg_name, cfg in LEGS_WEG_B.items():
        g = cfg["girth"]
        f_sc = cfg["foot"]
        sd_l = {"front": 0.2, "mid": 1.4, "rear": 2.7}[leg_name]
        for side, sgn in (("l", 1.0), ("r", -1.0)):
            b_fem = f"{leg_name}_femur_{side}"
            b_tib = f"{leg_name}_tibia_{side}"
            b_foo = f"{leg_name}_foot_{side}"

            hip, knee = skel[b_fem][0], skel[b_fem][1]
            ankle = skel[b_tib][1]
            f_dir = (knee - hip) / np.linalg.norm(knee - hip)
            f_len = float(np.linalg.norm(knee - hip))
            t_dir = (ankle - knee) / np.linalg.norm(ankle - knee)
            t_len = float(np.linalg.norm(ankle - knee))

            # --- A. FEMUR: Corded muscular thigh + tightly grown upper knee-overlap stone plate ---
            bm_fem_m = bmesh.new()
            f_pts = [hip + (knee - hip) * t for t in (0.0, 0.22, 0.52, 0.80, 1.0)]
            f_rads = [
                (9.2 * g, 9.8 * g),
                (12.2 * g, 13.6 * g),
                (12.6 * g, 14.0 * g),
                (10.6 * g, 11.4 * g),
                (9.4 * g, 9.8 * g),
            ]
            add_tube_path(
                bm_fem_m,
                f_pts,
                f_rads,
                n_seg=22,
                shape_fn=lambda t, a, dy, dz: (
                    dy * (1.0 + 0.10 * math.cos(5 * a + t * 1.4)),
                    dz * (1.0 + 0.09 * math.cos(4 * a - t * 1.1)),
                ),
            )
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Femur_Muscle_{side}", bm_fem_m, mats["muscle_dark"], b_fem, arm, col))

            # Tightly hugging broken stone femur/knee-overlap cap (inner wall embedded INTO muscle -> ZERO gap!)
            bm_fem_st = bmesh.new()
            f_out = V(0.0, sgn * 0.42, 0.91)
            f_out = f_out - f_dir * np.dot(f_out, f_dir)
            f_out /= np.linalg.norm(f_out)
            f_side = np.cross(f_dir, f_out)
            nu, nv = 12, 11
            tg, bg = [], []
            for iu in range(nu):
                frac = iu / (nu - 1)
                u = 0.14 + 0.84 * frac  # Overlaps tightly right onto the knee cap!
                c_pt = hip + f_dir * (u * f_len)
                r_musc = (11.4 * g) * (0.90 + 0.14 * math.sin(frac * math.pi))
                rt, rb = [], []
                for iv in range(nv):
                    s = (iv / (nv - 1)) * 2.0 - 1.0
                    ang = s * 1.18
                    radial = f_out * math.cos(ang) + f_side * math.sin(ang)
                    # Feathers tightly down into muscle at side edges (|s|->1) so there is ZERO open gap!
                    edge_hug = max(0.0, 1.0 - (s * s))
                    ridge = 3.6 * g * (edge_hug ** 1.3)
                    facet = 1.2 * g * math.tanh(2.5 * math.cos(ang * 3.0 + sd_l)) * edge_hug
                    tip_pull = 4.2 * edge_hug * (frac - 0.35)
                    pt_c = c_pt + f_dir * tip_pull
                    rt.append(pt_c + radial * (r_musc + 1.8 * g * edge_hug + ridge + facet))
                    rb.append(pt_c + radial * (r_musc - 3.5 * g))  # Embedded deeply inside muscle core!
                tg.append(rt)
                bg.append(rb)
            add_solid_grid_slab(bm_fem_st, tg, bg)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Femur_Stone_{side}", bm_fem_st, mats["limestone"], b_fem, arm, col))

            # --- B. TIBIA: Muscular calf + TIGHTLY HUGGING, OVERLAPPING BROKEN STONE SHIN PLATES (NO OPEN TUBES!) ---
            bm_tib_m = bmesh.new()
            t_pts = [knee + (ankle - knee) * t for t in (0.0, 0.24, 0.56, 0.84, 1.0)]
            t_rads = [
                (9.2 * g, 9.6 * g),
                (11.6 * g, 12.2 * g),
                (11.8 * g, 12.4 * g),
                (11.2 * g, 11.6 * g),
                (10.8 * g, 11.0 * g),
            ]
            add_tube_path(
                bm_tib_m,
                t_pts,
                t_rads,
                n_seg=22,
                shape_fn=lambda t, a, dy, dz: (
                    dy * (1.0 + 0.09 * math.cos(5 * a - t * 1.4)),
                    dz * (1.0 + 0.08 * math.sin(6 * a + t)),
                ),
            )
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Tibia_Muscle_{side}", bm_tib_m, mats["muscle_dark"], b_tib, arm, col))

            # Two tightly hugging, organically embedded overlapping broken stone shin plates (ZERO open air gap!)
            bm_tib_st = bmesh.new()
            t_out = V(0.58 if leg_name == "front" else (-0.42 if leg_name == "rear" else 0.16), sgn * 0.82, 0.22)
            t_out = t_out - t_dir * np.dot(t_out, t_dir)
            t_out /= np.linalg.norm(t_out)
            t_side = np.cross(t_dir, t_out)

            for layer_i, (u0, u1, r_off, peak_h) in enumerate([(0.0, 0.48, 1.4, 10.5), (0.28, 0.88, 0.4, 4.0)]):
                nu, nv = 14, 15
                tg, bg = [], []
                for iu in range(nu):
                    frac = iu / (nu - 1)
                    u = u0 + (u1 - u0) * frac
                    rt, rb = [], []
                    for iv in range(nv):
                        s = (iv / (nv - 1)) * 2.0 - 1.0  # -1..+1
                        ang = s * 1.55
                        radial = t_out * math.cos(ang) + t_side * math.sin(ang)
                        # Tight hug: edges at |s|->1 taper cleanly INTO the muscular calf -> ZERO floating shell gap!
                        edge_hug = max(0.05, 1.0 - 0.85 * (s * s))

                        knee_peak = -peak_h * g * (max(0.0, 1.0 - abs(s + 0.08) * 1.4) ** 1.5) * ((1.0 - frac) ** 1.6)
                        lower_jag = (5.2 * g * math.cos((s - 0.25) * math.pi) - 3.0 * g * math.cos((s + 0.5) * math.pi * 1.5)) * (frac ** 1.6)
                        stone_keel = 4.6 * g * (max(0.0, 1.0 - abs(s) * 1.2) ** 1.2) * (0.72 + 0.35 * frac)
                        v_cleft = -2.6 * g * math.exp(-(((s - 0.16 + 0.10 * math.sin(frac * 5.0 + sd_l)) / 0.11) ** 2)) * (0.3 + 0.7 * frac) * edge_hug

                        r_musc = (10.6 + 1.2 * math.sin(u * math.pi)) * g
                        c_pt = knee + t_dir * (u * t_len + knee_peak + lower_jag)
                        th_out = (3.4 + r_off) * g * edge_hug

                        rt.append(c_pt + radial * (r_musc + th_out + stone_keel + v_cleft))
                        rb.append(c_pt + radial * (r_musc - 3.6 * g))  # Deeply rooted into the muscular leg!
                    tg.append(rt)
                    bg.append(rb)
                add_solid_grid_slab(bm_tib_st, tg, bg)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Shin_Stone_{side}", bm_tib_st, mats["limestone"], b_tib, arm, col))

            # --- C. MASSIVE UNIFIED POWERFUL PAWS & HEAVY RIDGED CLAWS (ZERO PASTED PATCHES!) ---
            toe_dir = cfg["toe"] * V(1.0, sgn, 1.0)
            toe_dir /= np.linalg.norm(toe_dir)
            sole_c = ankle + toe_dir * (8.5 * f_sc)
            sole_c[2] = max(9.5, ankle[2] * 0.65)

            bm_foot = bmesh.new()
            paw_pts = [
                ankle + V(0.0, 0.0, 7.0 * f_sc),
                ankle * 0.55 + sole_c * 0.45 + V(0.0, 0.0, 4.0 * f_sc),
                sole_c,
                sole_c + toe_dir * (5.5 * f_sc) - V(0.0, 0.0, 3.6 * f_sc),
            ]
            paw_rads = [
                (11.0 * f_sc, 11.0 * f_sc),
                (14.5 * f_sc, 13.5 * f_sc),
                (17.0 * f_sc, 11.8 * f_sc),
                (15.8 * f_sc, 7.4 * f_sc),
            ]
            add_tube_path(
                bm_foot,
                paw_pts,
                paw_rads,
                n_seg=20,
                shape_fn=lambda t, a, dy, dz: (
                    dy * (1.0 + 0.09 * math.cos(3 * a)),
                    dz * (0.65 if math.sin(a) < 0 else (1.16 + 0.10 * math.cos(4 * a))),
                ),
            )
            for v in bm_foot.verts:
                if v.co.z < 0.08:
                    v.co.z = 0.08
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Foot_{side}", bm_foot, mats["tendon_mid"], b_foo, arm, col))

            for ti in range(3):
                b_toe = f"{leg_name}_toe{ti}_{side}"
                t_head, t_tip = skel[b_toe][0], skel[b_toe][1]
                t_axis = t_tip - t_head
                t_axis[2] = 0.0
                t_axis /= np.linalg.norm(t_axis) + 1e-6

                h_root = ankle * 0.42 + V(t_head[0], t_head[1], max(11.5, ankle[2] * 0.78)) * 0.58
                m1_pt = h_root * 0.62 + V(t_tip[0], t_tip[1], 7.8 * f_sc) * 0.38
                m2_pt = h_root * 0.24 + V(t_tip[0], t_tip[1], 5.6 * f_sc) * 0.76
                c_base = V(t_tip[0], t_tip[1], 4.2 * f_sc)
                c_mid = t_tip + t_axis * (2.2 * f_sc)
                c_mid[2] = 2.4 * f_sc
                tip_pt = t_tip + t_axis * (4.4 * f_sc)
                tip_pt[2] = 0.65

                w_mul = 1.22 if ti == 1 else 1.04

                bm_toe = bmesh.new()
                pts_t = [h_root, m1_pt, m2_pt, c_base, c_mid, tip_pt]
                rads_t = [
                    (7.0 * f_sc * w_mul, 7.6 * f_sc),
                    (7.2 * f_sc * w_mul, 7.2 * f_sc),
                    (6.4 * f_sc * w_mul, 6.2 * f_sc),
                    (5.2 * f_sc * w_mul, 4.8 * f_sc),
                    (3.5 * f_sc * w_mul, 3.2 * f_sc),
                    (1.1 * f_sc * w_mul, 0.75),
                ]
                add_tube_path(
                    bm_toe,
                    pts_t,
                    rads_t,
                    n_seg=16,
                    shape_fn=lambda t, a, dy, dz: (
                        dy * (1.0 + 0.08 * math.cos(4 * a)),
                        dz * (0.68 if math.sin(a) < 0 else (1.18 + 0.12 * math.cos(3 * a) + 0.14 * math.sin(t * 14.0) * (1.0 - t))),
                    ),
                )
                for v in bm_toe.verts:
                    if v.co.z < 0.05:
                        v.co.z = 0.05
                objs.append(finish_mesh_object(f"Spucker_{leg_name}_Toe{ti}_{side}", bm_toe, mats["claw_dark"], b_toe, arm, col))

    return objs


# =============================================================================
# POSE EXTREMES & WEG-B CLEARANCE / MASSDATEN EXPORT
# =============================================================================

def reset_pose(arm):
    for pb in arm.pose.bones:
        pb.location = (0.0, 0.0, 0.0)
        pb.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
        pb.scale = (1.0, 1.0, 1.0)
    bpy.context.view_layer.update()


def apply_world_bone_deltas(arm, deltas):
    reset_pose(arm)
    ordered, visited = [], set()

    def visit(b):
        if b.name in visited:
            return
        if b.parent:
            visit(b.parent)
        visited.add(b.name)
        ordered.append(b)

    for b in arm.data.bones:
        visit(b)

    world_pose = {}
    for b in ordered:
        rest = np.array(b.matrix_local, dtype=float)
        D = deltas.get(b.name, np.eye(4))
        G = D @ rest
        world_pose[b.name] = G
        if b.parent:
            rel = np.linalg.inv(np.array(b.parent.matrix_local, dtype=float)) @ rest
            L = np.linalg.inv(world_pose[b.parent.name] @ rel) @ G
        else:
            L = np.linalg.inv(rest) @ G
        loc, q, s = Matrix(L.tolist()).decompose()
        pb = arm.pose.bones[b.name]
        pb.location = loc
        pb.rotation_quaternion = q
        pb.scale = s
    bpy.context.view_layer.update()


def rot_axis_4(axis, deg):
    a = np.asarray(axis, float)
    a = a / np.linalg.norm(a)
    th = math.radians(deg)
    c, s = math.cos(th), math.sin(th)
    x, y, z = a
    M = np.eye(4)
    M[:3, :3] = [
        [c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
        [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
        [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)],
    ]
    return M


def about_4(pt, M):
    T1, T2 = np.eye(4), np.eye(4)
    T1[:3, 3] = pt
    T2[:3, 3] = -np.asarray(pt, float)
    return T1 @ M @ T2


def pose_spit_peak(arm, skel):
    D = {k: np.eye(4) for k in skel}
    D["body"] = np.eye(4)
    D["body"][:3, 3] = V(-5.5, 0.0, 3.0)
    D["chest"] = D["body"] @ about_4(skel["chest"][0], rot_axis_4(V(0, 1, 0), -4.0))
    D["tail"] = D["body"].copy()
    D["head"] = D["chest"] @ about_4(skel["head"][0], rot_axis_4(V(0, 1, 0), -11.0))
    D["jaw"] = D["head"].copy()

    s = 1.43
    D["organ"] = D["head"] @ about_4(SAC_INFLATE_PIVOT, np.diag([s, s, s, 1.0]))

    for side, m in (("l", 1.0), ("r", -1.0)):
        wall_pivot = HORN_START + HORN_DIR * 46.0 + V(0.0, m * 12.2, 0.0)
        D[f"tusk_{side}"] = D["head"] @ about_4(wall_pivot, np.diag([1.0, 0.25, 0.85, 1.0]))
        f_root = V(FEELER_ROOT_L[0], m * FEELER_ROOT_L[1], FEELER_ROOT_L[2])
        D[f"fan_{side}"] = D["head"] @ about_4(f_root, rot_axis_4(V(1, 0, 0), m * 16.0))
        D[f"vane_{side}"] = D["body"] @ about_4(skel[f"vane_{side}"][0], rot_axis_4(V(0, 1, 0), -3.5))
        D[f"lid_{side}"] = D["head"].copy()
    apply_world_bone_deltas(arm, D)


def pose_run_stride_extreme(arm, skel):
    D = {k: np.eye(4) for k in skel}
    D["body"] = about_4(V(-6.0, 0.0, 88.0), rot_axis_4(V(1, 0, 0), 4.0) @ rot_axis_4(V(0, 1, 0), 3.0))
    D["chest"] = D["body"] @ about_4(skel["chest"][0], rot_axis_4(V(0, 1, 0), -3.0))
    D["tail"] = D["body"] @ about_4(skel["tail"][0], rot_axis_4(V(0, 1, 0), 4.0))
    D["head"] = D["chest"] @ about_4(skel["head"][0], rot_axis_4(V(0, 1, 0), -10.0))
    D["organ"] = D["head"].copy()

    swings = {
        ("front", "l"): (15.0, 14.0),
        ("mid", "l"): (-14.0, 0.0),
        ("rear", "l"): (13.0, 12.0),
        ("front", "r"): (-14.0, 0.0),
        ("mid", "r"): (15.0, 13.0),
        ("rear", "r"): (-13.0, 0.0),
    }
    for (leg, side), (yaw_deg, lift_deg) in swings.items():
        m = 1.0 if side == "l" else -1.0
        par = {"front": "chest", "mid": "body", "rear": "tail"}[leg]
        hip = skel[f"{leg}_femur_{side}"][0]
        knee = skel[f"{leg}_tibia_{side}"][0]
        R_hip = rot_axis_4(V(0, 0, 1), m * yaw_deg) @ rot_axis_4(V(1, 0, 0), m * lift_deg)
        D_fem = D[par] @ about_4(hip, R_hip)
        D[f"{leg}_femur_{side}"] = D_fem
        D_tib = D_fem @ about_4(knee, rot_axis_4(V(1, 0, 0), -m * lift_deg * 0.7))
        D[f"{leg}_tibia_{side}"] = D_tib
        D[f"{leg}_foot_{side}"] = D_tib
        for ti in range(3):
            D[f"{leg}_toe{ti}_{side}"] = D_tib

    for side, m in (("l", 1.0), ("r", -1.0)):
        D[f"vane_{side}"] = D["body"] @ about_4(skel[f"vane_{side}"][0], rot_axis_4(V(0, 0, 1), -m * 4.0))
        f_root = V(FEELER_ROOT_L[0], m * FEELER_ROOT_L[1], FEELER_ROOT_L[2])
        D[f"fan_{side}"] = D["head"] @ about_4(f_root, rot_axis_4(V(0, 0, 1), -m * 14.0))
        D[f"tusk_{side}"] = D["head"].copy()
        D[f"lid_{side}"] = D["head"].copy()
    apply_world_bone_deltas(arm, D)


def eval_mesh_bbox(obs):
    dg = bpy.context.evaluated_depsgraph_get()
    pts = []
    for ob in obs:
        eo = ob.evaluated_get(dg)
        me = eo.to_mesh()
        mat = np.array(eo.matrix_world, dtype=float)
        co = np.empty(len(me.vertices) * 3, dtype=float)
        me.vertices.foreach_get("co", co)
        co = co.reshape(-1, 3)
        pts.append(co @ mat[:3, :3].T + mat[:3, 3])
        eo.to_mesh_clear()
    all_pts = np.concatenate(pts, axis=0)
    return all_pts.min(axis=0), all_pts.max(axis=0), all_pts


def min_point_dist(pts_a, pts_b):
    a = pts_a[:: max(1, len(pts_a) // 800)]
    b = pts_b[:: max(1, len(pts_b) // 800)]
    diff = a[:, None, :] - b[None, :, :]
    return float(np.sqrt((diff * diff).sum(axis=2)).min())


def verify_and_export_massdaten(arm, skel, objs, mass_json_path):
    by_name = {o.name: o for o in objs}
    exact_tris = 0
    for o in objs:
        o.data.calc_loop_triangles()
        exact_tris += len(o.data.loop_triangles)

    fl_l = [o for o in objs if o.name.startswith("Spucker_front_") and o.name.endswith("_l")]
    ml_l = [o for o in objs if o.name.startswith("Spucker_mid_") and o.name.endswith("_l")]
    rl_l = [o for o in objs if o.name.startswith("Spucker_rear_") and o.name.endswith("_l")]

    reset_pose(arm)
    bmin, bmax, _ = eval_mesh_bbox(objs)
    _, _, sac_pts = eval_mesh_bbox([by_name["Spucker_Throat_Sac"]])
    _, _, fl_l_pts = eval_mesh_bbox(fl_l)
    _, _, ml_l_pts = eval_mesh_bbox(ml_l)
    _, _, rl_l_pts = eval_mesh_bbox(rl_l)
    _, _, fan_l_pts = eval_mesh_bbox([by_name["Spucker_Feeler_l"]])
    _, _, wing_l_pts = eval_mesh_bbox([by_name["Spucker_Bark_Wings_l"]])
    _, _, torso_pts = eval_mesh_bbox([by_name["Spucker_Torso_Core"]])

    report = {"bones": len(arm.data.bones), "objects": len(objs), "triangles": exact_tris, "poses": {}}
    report["poses"]["rest"] = {
        "bounds_min_cm": [round(float(x), 2) for x in bmin],
        "bounds_max_cm": [round(float(x), 2) for x in bmax],
        "belly_z_min_cm": round(float(torso_pts[:, 2].min()), 2),
        "sac_z_min_cm": round(float(sac_pts[:, 2].min()), 2),
        "dist_front_mid_leg_l_cm": round(min_point_dist(fl_l_pts, ml_l_pts), 2),
        "dist_mid_rear_leg_l_cm": round(min_point_dist(ml_l_pts, rl_l_pts), 2),
        "dist_sac_front_leg_l_cm": round(min_point_dist(sac_pts, fl_l_pts), 2),
        "dist_feeler_wing_l_cm": round(min_point_dist(fan_l_pts, wing_l_pts), 2),
    }

    pose_spit_peak(arm, skel)
    _, _, sac_spit = eval_mesh_bbox([by_name["Spucker_Throat_Sac"]])
    _, _, fl_l_spit = eval_mesh_bbox(fl_l)
    _, _, fan_l_spit = eval_mesh_bbox([by_name["Spucker_Feeler_l"]])
    _, _, wing_l_spit = eval_mesh_bbox([by_name["Spucker_Bark_Wings_l"]])
    report["poses"]["spit_f24"] = {
        "sac_z_min_cm": round(float(sac_spit[:, 2].min()), 2),
        "sac_x_max_cm": round(float(sac_spit[:, 0].max()), 2),
        "dist_sac_front_leg_l_cm": round(min_point_dist(sac_spit, fl_l_spit), 2),
        "dist_feeler_wing_l_cm": round(min_point_dist(fan_l_spit, wing_l_spit), 2),
    }

    pose_run_stride_extreme(arm, skel)
    _, _, fl_l_run = eval_mesh_bbox(fl_l)
    _, _, ml_l_run = eval_mesh_bbox(ml_l)
    _, _, rl_l_run = eval_mesh_bbox(rl_l)
    report["poses"]["run_extreme"] = {
        "dist_front_mid_leg_l_cm": round(min_point_dist(fl_l_run, ml_l_run), 2),
        "dist_mid_rear_leg_l_cm": round(min_point_dist(ml_l_run, rl_l_run), 2),
    }
    reset_pose(arm)

    # Weg-B JSON contract for Code-Thread / 3D-Leitung (same 51 bones & 11 clip contracts!)
    foot_measures = {}
    for leg in ("front", "mid", "rear"):
        for side in ("l", "r"):
            ankle_pt = skel[f"{leg}_foot_{side}"][0]
            toe_mid = skel[f"{leg}_toe1_{side}"][1]
            foot_measures[f"{leg}_foot_{side}"] = {
                "ankle_cm_rest": [round(float(x), 2) for x in ankle_pt],
                "toe_tip_cm_rest": [round(float(x), 2) for x in toe_mid],
            }

    parts_pivots = {}
    for leg in ("front", "mid", "rear"):
        for side in ("l", "r"):
            parts_pivots[f"{leg}_leg_{side}"] = [round(float(x), 2) for x in skel[f"{leg}_femur_{side}"][0]]
    for side in ("l", "r"):
        parts_pivots[f"vane_{side}"] = [round(float(x), 2) for x in skel[f"vane_{side}"][0]]

    height_cm = float(bmax[2] - bmin[2])
    length_cm = float(bmax[0] - bmin[0])
    width_cm = float(bmax[1] - bmin[1])
    massdaten = {
        "version": "Weg-B-Rev4",
        "units": "cm",
        "bones": len(skel),
        "bone_names_and_hierarchy": "Unchanged 51 bones matching Beetle_Spitter.json",
        "clips_contract": "Unchanged 11 clip names/frame counts (Spit release frame 26); stride speed_cm_s re-measured on Phase 2 export",
        "lip_cm_rest": [round(float(x), 2) for x in LIP_CM_REST],
        "weak_spot_cm_rest": [round(float(x), 2) for x in WEAK_SPOT_CM_REST],
        "sac_inflate_pivot_cm": [round(float(x), 2) for x in SAC_INFLATE_PIVOT],
        "capsule": {
            "radius_cm": round(width_cm * 0.42, 1),
            "half_height_cm": round(height_cm * 0.46, 1),
            "center_z_cm": round(height_cm * 0.46, 1),
        },
        "bounds_rest_cm": {
            "min": [round(float(x), 2) for x in bmin],
            "max": [round(float(x), 2) for x in bmax],
            "length_x_cm": round(length_cm, 2),
            "width_y_cm": round(width_cm, 2),
            "height_z_cm": round(height_cm, 2),
            "belly_clearance_z_cm": round(float(torso_pts[:, 2].min()), 2),
        },
        "breakaway_part_pivots_cm": parts_pivots,
        "feet": foot_measures,
    }
    if mass_json_path:
        os.makedirs(os.path.dirname(os.path.abspath(mass_json_path)), exist_ok=True)
        with open(mass_json_path, "w", encoding="utf-8") as f:
            json.dump(massdaten, f, indent=2)
    return report, massdaten


# =============================================================================
# STUDIO & SILHOUETTE RENDERING
# =============================================================================

def setup_studio(scene, samples=16):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.max_bounces = 3
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 1
    scene.cycles.use_adaptive_sampling = True
    try:
        scene.cycles.use_denoising = True
    except Exception:
        pass
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass

    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.24, 0.25, 0.27, 1.0)
    bg.inputs["Strength"].default_value = 0.78

    bpy.ops.mesh.primitive_plane_add(size=1400.0, location=(0.0, 0.0, 0.0))
    floor = bpy.context.active_object
    floor.name = "Studio_Floor"
    fm = make_clay_material("Studio_Floor_Mat", (0.36, 0.37, 0.39), roughness=0.92, specular=0.06)
    floor.data.materials.append(fm)

    lights = [
        ("Key_Light", (240, 280, 380), (10, 0, 100), 360.0, 5200000.0, (1.0, 0.97, 0.93)),
        ("Fill_Light", (180, -320, 250), (10, 0, 95), 420.0, 2000000.0, (0.88, 0.93, 1.0)),
        ("Rim_Light", (-310, -140, 300), (15, 0, 110), 300.0, 2800000.0, (0.95, 0.97, 1.0)),
    ]
    for name, loc, target, size, energy, col in lights:
        ld = bpy.data.lights.new(name, type="AREA")
        ld.size = size
        ld.energy = energy
        ld.color = col
        lo = bpy.data.objects.new(name, ld)
        scene.collection.objects.link(lo)
        lo.location = Vector(loc)
        lo.rotation_euler = (Vector(target) - lo.location).to_track_quat("-Z", "Y").to_euler()

    cd = bpy.data.cameras.new("ProofCam")
    cd.clip_start = 1.0
    cd.clip_end = 5000.0
    cam = bpy.data.objects.new("ProofCam", cd)
    scene.collection.objects.link(cam)
    scene.camera = cam
    return cam, floor


def aim_camera(cam, loc, target, lens=52.0, ortho=False, ortho_scale=340.0):
    cam.location = Vector(loc)
    cam.rotation_euler = (Vector(target) - cam.location).to_track_quat("-Z", "Y").to_euler()
    if ortho:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = "PERSP"
        cam.data.lens = lens


def render_proof(scene, path_png, res_x=1100, res_y=1150, transparent=False):
    scene.render.film_transparent = transparent
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.filepath = os.path.abspath(path_png)
    bpy.ops.render.render(write_still=True)


def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--out-local", required=True)
    parser.add_argument("--out-repo", required=True)
    parser.add_argument("--mass-json", default="art-source/enemies/spucker/weg_b_massdaten.json")
    args = parser.parse_args(argv)

    os.makedirs(args.out_local, exist_ok=True)
    os.makedirs(args.out_repo, exist_ok=True)

    scene = reset_scene()
    skel = build_skeleton_spec()
    arm = create_armature(skel)
    mats = create_materials()
    col = scene.collection

    objs = []
    objs += build_upright_torso_and_sockets(skel, mats, arm, col)
    objs += build_deep_draping_bark_wings(skel, mats, arm, col)
    objs += build_mortar_head_sac_feelers(skel, mats, arm, col)
    objs += build_hugging_stone_legs(skel, mats, arm, col)

    report, _ = verify_and_export_massdaten(arm, skel, objs, args.mass_json)
    print("BLOCKMODELL_REPORT", json.dumps(report, indent=2))
    with open(os.path.join(args.out_local, "blockmodell_report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)

    cam, floor = setup_studio(scene, samples=16)

    blend_path = os.path.join(args.out_local, "spucker_blockmodell.blend")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(blend_path))

    # Exact vorlage.webp hero 3/4 eye-level camera angle (~38 deg off front, facing LEFT!)
    vorlage_cam = ((415, 345, 118), (6, 0, 102), dict(lens=52.0))

    reset_pose(arm)
    # 1. Hero 3/4 matching vorlage.webp
    aim_camera(cam, *vorlage_cam[:2], **vorlage_cam[2])
    render_proof(scene, os.path.join(args.out_local, "05-dreiviertel-grau.png"), 1100, 1150, transparent=False)

    # 2. Pure Black Silhouette at EXACT same camera (transparent alpha, 4 samples)
    floor.hide_render = True
    black_mat = make_black_silhouette_material()
    saved_mats = []
    for o in objs:
        saved_mats.append((o, list(o.data.materials)))
        o.data.materials.clear()
        o.data.materials.append(black_mat)
    scene.cycles.samples = 4
    render_proof(scene, os.path.join(args.out_local, "sil-blockmodell.png"), 1100, 1150, transparent=True)
    scene.cycles.samples = 16
    floor.hide_render = False
    for o, ml in saved_mats:
        o.data.materials.clear()
        for m in ml:
            o.data.materials.append(m)

    # 3. Side ortho (facing LEFT)
    aim_camera(cam, (6, 520, 108), (6, 0, 104), ortho=True, ortho_scale=310.0)
    render_proof(scene, os.path.join(args.out_local, "02-seite-grau.png"), 1500, 1200, transparent=False)

    # 4. Top-down ortho
    aim_camera(cam, (6, 0, 560), (6, 0, 60), ortho=True, ortho_scale=310.0)
    render_proof(scene, os.path.join(args.out_local, "04-oben-grau.png"), 1500, 1200, transparent=False)

    # 5. Close-up head / mortar horn / deeply inset sac / embedded eye / upright feelers
    aim_camera(cam, (220, 195, 168), (48, 2, 132), lens=54.0)
    render_proof(scene, os.path.join(args.out_local, "06-nah-kopf-kehlsack.png"), 1500, 1150, transparent=False)

    print("RENDER_DONE")


if __name__ == "__main__":
    main()
