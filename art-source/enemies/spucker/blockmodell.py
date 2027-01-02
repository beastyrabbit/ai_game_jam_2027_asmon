"""Spucker (Kaefer A4 / Beetle Spitter) - Phase 1 Silhouette & Anatomy Blockout (Rev 3).

Strict silhouette alignment with _bmad-output/concept-art-figuren/3d/a4/vorlage.webp
while preserving 100% compatibility with Beetle_Spitter.json (51 bones, 8 breakaway
pivots, lip_cm_rest, weak_spot_cm_rest, Spit/Run clearances).

Rev 3 addresses all four silhouette findings from Main & 3D-Leitung:
1. Back silhouette: 5 large, sharp-pointed, bark-like overlapping scales per side
   plus backward-swept pointed dorsal crests flaring far out sideways and curving
   steeply down behind the hind legs (replaces smooth rounded dome).
2. Legs: Craggy broken stone slabs with sharp upward knee peaks and jagged lower
   edges over visibly corded muscular/tendon limbs (replaces robot tubes).
3. Posture & neck flow: Front-high rising body wedge with the horn flowing in one
   continuous sweeping line out of the high armored shoulders and neck.
4. Feet & toes: Massive, chunky, deeply ridged armored paws seamlessly fused into
   thick conical-curved claws (zero pasted light patches).

Usage (always run under the shared machine lock):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/enemies/spucker/blockmodell.py -- \
    --out-local "$HOME/.local/share/down-comes-heaven/spucker-block" \
    --out-repo "_bmad-output/3d-spucker/bilder" --shots rev3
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

SCALE = 1.08
MIR = np.array([1.0, -1.0, 1.0], dtype=float)


def V(*a):
    return np.array(a, dtype=float)


# Exact base leg joints from runner.py (scaled by SCALE = 1.08 for Spitter)
LEGS_BASE = {
    "front": dict(
        hip=V(35, 44, 44),
        knee=V(59, 83, 55),
        ankle=V(92, 82, 16),
        toe=V(1.0, 0.12, 0.0),
        girth=1.28,
        foot=1.22,
    ),
    "mid": dict(
        hip=V(-10, 32, 46),
        knee=V(-12, 72, 60),
        ankle=V(-7, 96, 13),
        toe=V(0.45, 1.0, 0.0),
        girth=1.00,
        foot=1.00,
    ),
    "rear": dict(
        hip=V(-55, 27, 49),
        knee=V(-78, 64, 62),
        ankle=V(-103, 72, 13),
        toe=V(-0.9, 0.55, 0.0),
        girth=1.10,
        foot=1.00,
    ),
}
FOOT_LEN = 26.0
HEAD_PIVOT = V(50.0, 0.0, 52.0)
HEAD_SCALE = 1.24
HEAD_LIFT = V(3.0, 0.0, 6.0)

# Exact horn axis matching lip_cm_rest [114.91, 0.0, 131.54]
HORN_START = V(47.52, 0.0, 81.00)
HORN_DIR = V(0.80, 0.0, 0.60)
HORN_UP = V(-0.60, 0.0, 0.80)
# Compact forward feeler root right behind flared horn neck (matching vorlage.webp!)
FEELER_ROOT_L = V(73.0, 11.0, 118.5)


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


def head_matrix_np():
    M = np.eye(4)
    M[:3, :3] *= HEAD_SCALE
    M[:3, 3] = HEAD_PIVOT * (1.0 - HEAD_SCALE) + HEAD_LIFT
    return M


def build_skeleton_spec():
    """Exact 51-bone Spitter skeleton matching Beetle_Spitter.json."""
    b = {
        "root": (V(0, 0, 0), V(20, 0, 0), V(0, 0, 1), None),
        "body": (V(-25, 0, 56), V(12, 0, 56), V(0, 0, 1), "root"),
        "chest": (V(12, 0, 56), V(46, 0, 53), V(0, 0, 1), "body"),
        "tail": (V(-25, 0, 56), V(-76, 0, 54), V(0, 0, 1), "body"),
        "head": (V(50, 0, 52), V(100, 0, 32), V(0, 0, 1), "chest"),
        "jaw": (V(62, 0, 39), V(86, 0, 27), V(0, 0, 1), "head"),
        "organ": (V(14, 0, 72), V(-32, 0, 100), V(0, 0, 1), "body"),
        "vane_l": (V(34, 20, 58), V(-98, 16, 150), V(0, 1, 0), "body"),
        "tusk_l": (V(78, 14, 36), V(103, 15, 11), V(0, 0, 1), "head"),
        "lid_l": (V(80, 14.6, 43), V(87.2, 12.2, 41), V(0, 0, 1), "head"),
        "fan_l": (V(66, 13, 58), V(60, 48, 75), V(0, 0, 1), "head"),
    }
    H = head_matrix_np()
    for k in ("head", "jaw", "tusk_l", "fan_l", "lid_l"):
        h, t, u, p = b[k]
        b[k] = (H[:3, :3] @ h + H[:3, 3], H[:3, :3] @ t + H[:3, 3], u, p)

    for n, L in LEGS_BASE.items():
        par = {"front": "chest", "mid": "body", "rear": "tail"}[n]
        t_dir = L["toe"] / np.linalg.norm(L["toe"])
        toe = L["ankle"] + t_dir * FOOT_LEN * L["foot"] * 0.8 - V(0, 0, L["ankle"][2] - 3.0)
        out = L["knee"] - (L["hip"] + L["ankle"]) * 0.5
        b[f"{n}_femur_l"] = (L["hip"], L["knee"], V(0, 0, 1), par)
        b[f"{n}_tibia_l"] = (L["knee"], L["ankle"], out, f"{n}_femur_l")
        b[f"{n}_foot_l"] = (L["ankle"], toe, V(0, 0, 1), f"{n}_tibia_l")
        sole = frame_matrix_np(L["ankle"] - V(0, 0, 1.0), t_dir, V(0, 0, 1.0), [L["foot"]] * 3)
        for i, y in enumerate((6.0, 0.0, -6.0)):
            base = (sole @ np.array([10.5, y, -5.0, 1.0]))[:3]
            tip = base + (sole @ np.array([19.0, y * 1.3, -4.0, 0.0]))[:3]
            b[f"{n}_toe{i}_l"] = (base, tip, V(0, 0, 1), f"{n}_foot_l")

    full = {}
    for k, (h, t, u, p) in b.items():
        full[k] = (h * SCALE, t * SCALE, u, p)
        if k.endswith("_l"):
            pr = p[:-2] + "_r" if p and p.endswith("_l") else p
            full[k[:-2] + "_r"] = (h * MIR * SCALE, t * MIR * SCALE, u * MIR, pr)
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


# --- Honest Matte Grey Clay Materials (clear value separation, zero fake normal lines) ---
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
        "horn": make_clay_material("Clay_Horn", (0.44, 0.41, 0.37), roughness=0.58, specular=0.26),
        "horn_in": make_clay_material("Clay_Horn_Inner", (0.18, 0.17, 0.16), roughness=0.34, specular=0.38),
        "sac": make_clay_material("Clay_Sac_Weakspot", (0.72, 0.58, 0.30), roughness=0.26, specular=0.48),
        "feeler": make_clay_material("Clay_Feeler", (0.46, 0.43, 0.38), roughness=0.52, specular=0.28),
        "eye": make_clay_material("Clay_Eye", (0.03, 0.03, 0.03), roughness=0.09, specular=0.75),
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
# ANATOMICAL BUILDERS (REV 3 - STRICT A4/VORLAGE.WEBP SILHOUETTE)
# =============================================================================

def torso_weight_fn(p):
    x = p[0] / SCALE
    chest = np.clip((x - 6.0) / 34.0, 0.0, 1.0)
    tail = np.clip((-18.0 - x) / 36.0, 0.0, 1.0)
    body = np.clip(1.0 - chest - tail, 0.0, 1.0)
    return {"body": float(body), "chest": float(chest), "tail": float(tail)}


def build_sloping_torso_and_sockets(skel, mats, arm, col):
    """Front-high rising muscular beetle torso flowing smoothly into neck/horn + 6 dark breakaway sockets."""
    objs = []

    # 1. Front-high sloping beetle body core (LOW tucked rear Z~46 -> HIGH proud chest/shoulders Z~84!)
    bm = bmesh.new()
    # (x, ry, rz, z_center) - steeply rising dorsal line from rear to front matching vorlage.webp!
    stations = [
        (-92.0, 14.0, 11.5, 44.0),
        (-76.0, 26.5, 19.5, 49.5),
        (-56.0, 34.5, 24.5, 55.0),
        (-32.0, 39.5, 28.0, 61.5),
        (-6.0, 42.5, 31.0, 67.5),
        (18.0, 43.5, 33.0, 73.5),
        (40.0, 40.0, 32.5, 79.0),
        (54.0, 31.5, 26.5, 83.5),
        (65.0, 23.0, 20.5, 88.5),  # Flows directly into the rising horn shaft!
    ]
    n_ring = 32
    rings = []
    for si, (x, ry, rz, zc) in enumerate(stations):
        ring = []
        seg_pulse = 1.0 + 0.05 * math.sin(si * 2.1)
        for j in range(n_ring):
            a = 2.0 * math.pi * j / n_ring
            ca, sa = math.cos(a), math.sin(a)
            z_mod = 0.84 if sa < 0 else 1.08
            # Muscular/segmented chitin rib profile along flanks
            flank = 1.0 + 0.065 * math.cos(4.0 * a) + 0.03 * math.cos(8.0 * a)
            ring.append(V(x, ca * ry * flank * seg_pulse, zc + sa * rz * z_mod * seg_pulse))
        rings.append(ring)
    add_loft(bm, rings, close_u=True, cap_start=True, cap_end=True)

    # Heavy curved ventral/flank chitin sternite plates & armored muscle cords
    for xc, zc, rx, ry, rz, tilt in [
        (36.0, 56.0, 10.0, 42.0, 22.0, 0.34),
        (18.0, 54.0, 10.0, 45.0, 23.0, 0.24),
        (-2.0, 52.0, 10.0, 43.5, 22.5, 0.14),
        (-24.0, 50.0, 9.5, 40.5, 21.0, 0.04),
        (-48.0, 48.0, 9.0, 35.5, 19.0, -0.08),
    ]:
        R = np.array(Euler((0.0, tilt, 0.0), "XYZ").to_matrix())
        add_ellipsoid(bm, V(xc, 0.0, zc), V(rx, ry, rz), n_lat=10, n_lon=20, rot_mat=R)

    # Iconic curved dark chitin flank-guard thorn/rib between front & mid legs (clearly visible in vorlage.webp!)
    for sgn in (1.0, -1.0):
        rib_pts = [
            V(24.0, sgn * 36.0, 86.0),
            V(17.5, sgn * 44.5, 73.0),
            V(12.5, sgn * 46.5, 59.0),
            V(15.0, sgn * 42.5, 46.0),
        ]
        add_tube_path(bm, rib_pts, [(5.5, 7.5), (4.8, 6.8), (3.8, 5.4), (1.4, 2.2)], n_seg=12)

    objs.append(finish_mesh_object("Spucker_Torso_Core", bm, mats["muscle_dark"], torso_weight_fn, arm, col))

    # 2. Six deeply recessed dark breakaway hip sockets (exact Beetle_Spitter.json pivots!)
    bm_sock = bmesh.new()
    for leg_name in ("front", "mid", "rear"):
        g = LEGS_BASE[leg_name]["girth"]
        for side, sgn in (("l", 1.0), ("r", -1.0)):
            hip = skel[f"{leg_name}_femur_{side}"][0]
            knee = skel[f"{leg_name}_femur_{side}"][1]
            axis = (knee - hip) / np.linalg.norm(knee - hip)
            pts = [hip - axis * 8.0, hip - axis * 3.0, hip + axis * 1.8, hip + axis * 4.0]
            rads = [(13.0 * g, 12.2 * g), (14.6 * g, 13.8 * g), (13.6 * g, 12.8 * g), (10.8 * g, 10.4 * g)]
            add_tube_path(bm_sock, pts, rads, n_seg=16)
            add_ellipsoid(bm_sock, hip - axis * 1.5, V(9.2 * g, 10.0 * g, 10.0 * g), n_lat=8, n_lon=14)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        add_ellipsoid(bm_sock, V(16.0, 21.0 * sgn, 86.0), V(20.0, 7.5, 9.0), n_lat=8, n_lon=14)
    objs.append(finish_mesh_object("Spucker_Breakaway_Sockets", bm_sock, mats["socket_dark"], torso_weight_fn, arm, col))

    # 3. Muscular Chitin Throat Cradle & Chest Fold supporting lower/rear amber sac
    bm_cradle = bmesh.new()
    for xc, zc, rx, ry, rz, pitch in [
        (54.0, 62.0, 17.5, 31.0, 19.0, 0.28),
        (64.0, 56.5, 13.5, 25.5, 14.5, 0.42),
        (73.0, 54.0, 9.5, 19.5, 10.0, 0.56),
    ]:
        R = np.array(Euler((0.0, pitch, 0.0), "XYZ").to_matrix())
        add_ellipsoid(bm_cradle, V(xc, 0.0, zc), V(rx, ry, rz), n_lat=10, n_lon=18, rot_mat=R)
    objs.append(finish_mesh_object("Spucker_Throat_Cradle", bm_cradle, mats["muscle_dark"], "chest", arm, col))

    return objs


def build_bark_scale_wings(skel, mats, arm, col):
    """MAIN POINT #1: High-arched, steeply sloping bark-scale carapace matching a4/vorlage.webp:
    sharp backward-swept dorsal bark spines, wide flaring scalloped leaf-bark scales jutting far out
    sideways, and stacked down-curving pointed tail-shingles wrapping behind the hind thighs!"""
    objs = []

    # 5 arched overlapping bark-shingle tiers sweeping from high front shoulder (Z~124) steeply down
    # around the rear rump (Z~34) like a pangolin/pinecone bark carapace!
    # (x_front, x_rear, width_flare, z_front, z_rear, drop_side, flare_out, dorsal_fin_h, thick_root, seed)
    bark_tiers = [
        (54.0, -8.0, 58.0, 121.0, 123.5, 36.0, 15.0, 13.5, 8.8, 11),   # Tier 0: High shoulder mantle + 1st dorsal fin
        (22.0, -40.0, 66.0, 123.5, 116.0, 40.0, 18.5, 14.0, 8.6, 23),  # Tier 1: Peak arched back + widest flared eaves
        (-10.0, -72.0, 65.0, 116.5, 98.0, 42.0, 18.0, 12.5, 8.2, 37),  # Tier 2: Steep mid-rear bark shingle + jagged rim
        (-40.0, -104.0, 56.0, 99.5, 68.0, 40.0, 16.5, 10.5, 7.6, 51),  # Tier 3: Steeply curving rear-downward bark plate
        (-66.0, -126.0, 42.0, 74.0, 32.0, 32.0, 15.0, 7.0, 6.8, 67),   # Tier 4: Low sickle-curved pointed tail-tip!
    ]

    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm = bmesh.new()
        bone = f"vane_{side}"

        for ti, (xf, xr, wmax, zf, zr, drop, tip_out, fin_h, th_root, seed) in enumerate(bark_tiers):
            nu, nv = 20, 18
            tg, bg = [], []
            for iu in range(nu):
                u = iu / (nu - 1)  # 0 = anchored front root, 1 = sharp flaring trailing bark tip!
                rt, rb = [], []
                ph = 0.85 if sgn > 0 else -1.25
                seam_y = max(
                    0.45,
                    2.0 + 1.6 * math.sin(u * 9.5 + ti * 2.1 + ph) + 0.9 * math.cos(u * 17.0 - ph),
                )
                front_cut = 5.5 * math.exp(-((u / 0.22) ** 2)) if ti == 0 else 0.0

                for iv in range(nv):
                    v = iv / (nv - 1)  # 0 = dorsal crest ridge, 1 = wide flared pointed outer bark tip!

                    # Dramatic curved leaf/bark pointed silhouette: 2 big pointed lateral tips + sharp rear tip!
                    spike_trail = (u ** 1.55) * (
                        15.0 * (max(0.0, math.cos((v - 0.10) * math.pi * 2.2)) ** 2.0)  # Dorsal swept spine tip
                        + 13.5 * (max(0.0, math.cos((v - 0.56) * math.pi * 2.0)) ** 1.8) # Mid-flank scalloped point
                        + 12.0 * (max(0.0, math.cos((v - 0.96) * math.pi * 2.6)) ** 1.7) # Far outer wing-tip horn
                        - 7.5 * (max(0.0, math.sin(v * math.pi * 2.1 + 0.4)) ** 2.0)
                    )
                    # Strong outward bark-shingle flare (tips splay visibly away from underlying tier!)
                    flare_out = tip_out * (u ** 1.45) * (0.25 + 0.75 * (v ** 0.8))
                    # Slight outward curl at trailing rim
                    flare_curl = (6.5 if ti < 3 else -4.5) * (u ** 1.8) * (0.4 + 0.6 * v)

                    # Rounded-to-pointed leaf taper (NO flat rectangular box edges!)
                    w_env = (0.55 + 0.52 * math.sin(min(1.0, u * 0.82 + 0.12) * math.pi * 0.86)) * (0.85 + 0.22 * u)
                    y_mag = seam_y + wmax * w_env * math.sin(v * 1.26) + flare_out * (0.50 + 0.50 * v)

                    x = (
                        xf
                        - front_cut * (1.0 - v)
                        + u * (xr - xf)
                        - spike_trail * 1.20
                        + u * (9.0 * v)
                    )

                    # Continuously curving dorsal arch (NOT flat stairs!)
                    z_arc = zf + (zr - zf) * (u ** 1.35) + (6.5 if ti < 3 else 4.0) * math.sin(u * math.pi)
                    # Prominent backward-swept shark-fin dorsal bark crest breaking the top silhouette!
                    dorsal_fin = fin_h * (u ** 1.65) * math.exp(-(((v - 0.08) / 0.15) ** 2))
                    # Downward arched flank wing + controlled rear droop (NEVER penetrates floor Z=0!)
                    rear_droop = (-9.0 * (u ** 1.5) * (v ** 0.7)) if ti >= 3 else 0.0
                    arch_v = -drop * (1.0 - math.cos(v * 1.32)) + flare_curl + rear_droop
                    rib = 2.8 * (0.35 + 0.65 * math.sin(v * math.pi)) * (0.5 + 0.5 * math.cos((v * 4.5 - u * 1.1) * math.pi * 2.0))

                    z_top = max(20.0, z_arc + dorsal_fin + arch_v + rib)

                    taper_edge = max(0.18, (1.0 - 0.72 * (u ** 1.7)) * (1.0 - 0.55 * (v ** 1.7)))
                    thick = th_root * taper_edge + 1.4
                    n_out = V(0.24 * u, 0.42 * math.sin(v * 1.2), 0.87 * math.cos(v * 1.1))
                    n_out /= np.linalg.norm(n_out)

                    pt_t = V(x, sgn * y_mag, z_top)
                    pt_b = V(
                        x - n_out[0] * thick,
                        sgn * max(0.35, y_mag - n_out[1] * thick),
                        max(16.0, z_top - n_out[2] * thick),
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


def build_flowing_head_horn_sac_feelers(skel, mats, arm, col):
    """MAIN POINT #3: Horn flows seamlessly out of high shoulder/neck line; pointed leaf cheek petals,
    free open dark eyes, compact veined leaf feelers, deeply cradled ribbed amber throat sac."""
    objs = []

    start = HORN_START
    direction = HORN_DIR
    up = HORN_UP
    side_ax = V(0.0, 1.0, 0.0)

    # --- 1. Flowing Neck-to-Horn Muzzle (sleek sculpted waist flaring proudly to lip_cm_rest!) ---
    profile = [
        (-24.0, 35.0, 0.025, 1.10),  # Blends seamlessly into high front shoulders!
        (-8.0, 28.0, 0.032, 1.06),
        (6.0, 21.5, 0.042, 1.03),
        (22.0, 15.8, 0.055, 1.00),   # Sleek sculpted neck waist (like vorlage.webp!)
        (38.0, 14.8, 0.062, 1.00),
        (54.0, 18.2, 0.066, 1.00),
        (68.0, 25.4, 0.064, 1.00),
        (78.0, 33.8, 0.058, 1.01),
        (84.24, 39.2, 0.042, 1.02),  # exact lip_cm_rest [114.91, 0, 131.54]!
        (88.5, 41.2, 0.036, 1.02),   # Proud tall flared rim crest (~172 cm!)
        (89.5, 38.2, 0.032, 1.02),
        (86.0, 33.4, 0.048, 1.01),
        (76.0, 25.8, 0.082, 1.00),
        (61.0, 17.6, 0.092, 1.00),
        (44.0, 12.0, 0.078, 1.00),
        (28.0, 8.2, 0.048, 1.00),
        (14.0, 3.8, 0.020, 1.00),
    ]
    n_ang = 64
    outer_rings, inner_rings = [], []
    for idx, (dist, rad, f_amp, y_sq) in enumerate(profile):
        ring = []
        for j in range(n_ang):
            a = 2.0 * math.pi * j / n_ang
            flute = 1.0 + f_amp * (
                0.56 * math.cos(a * 14.0 + 0.3)
                + 0.28 * math.cos(a * 7.0 - 0.8)
                + 0.16 * math.sin(a * 5.0 + 0.5)
            )
            lip_wave = 1.6 * math.cos(a * 5.0 + 0.4) + 0.85 * math.sin(a * 9.0) if idx in (8, 9, 10, 11) else 0.0
            r_eff = rad * flute
            # Slight downward droop on lower shoulder transition (idx 0..2) to meld into chest
            neck_blend = -4.5 * max(0.0, (2 - idx) / 2.0) * (1.0 - 0.4 * math.sin(a))
            ring.append(
                start
                + direction * (dist + lip_wave)
                + side_ax * (math.cos(a) * r_eff * y_sq)
                + up * (math.sin(a) * r_eff + neck_blend)
            )
        if idx <= 10:
            outer_rings.append(ring)
        if idx >= 10:
            inner_rings.append(ring)

    bm_horn = bmesh.new()
    add_loft(bm_horn, outer_rings, close_u=True, cap_start=True, cap_end=False)
    objs.append(finish_mesh_object("Spucker_Horn_Outer", bm_horn, mats["horn"], "head", arm, col))

    bm_horn_in = bmesh.new()
    add_loft(bm_horn_in, inner_rings, close_u=True, cap_start=False, cap_end=True)
    objs.append(finish_mesh_object("Spucker_Horn_Inner", bm_horn_in, mats["horn_in"], "head", arm, col))

    # --- 2. Wall-Hugging Internal Muscular Throat Valves (tusk_l/r, zero floating dot in Spit!) ---
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_val = bmesh.new()
        nu, nv = 10, 8
        tg, bg = [], []
        for iu in range(nu):
            u = iu / (nu - 1)
            dist = 27.0 + 20.0 * u
            r_wall = 8.2 + 4.4 * u
            rt, rb = [], []
            for iv in range(nv):
                v = iv / (nv - 1)
                ang = (0.0 if sgn > 0 else math.pi) + sgn * (-0.92 + 1.84 * v)
                bulge = 3.0 * math.sin(u * math.pi) * math.sin(v * math.pi)
                rt.append(start + direction * dist + side_ax * (math.cos(ang) * (r_wall - bulge)) + up * (math.sin(ang) * (r_wall - bulge)))
                rb.append(start + direction * dist + side_ax * (math.cos(ang) * (r_wall + 1.2)) + up * (math.sin(ang) * (r_wall + 1.2)))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_val, tg, bg)
        objs.append(finish_mesh_object(f"Spucker_Throat_Valve_{side}", bm_val, mats["horn_in"], f"tusk_{side}", arm, col))

    # --- 3. Sculpted Pointed Frontal Brow Spur + Swept Leaf-Like Cheek Petals (framing amber sac & open eyes!) ---
    bm_head_sh = bmesh.new()
    # Curved frontal pointed brow spur overhanging the front-top of the amber sac (vorlage.webp!)
    nu_h, nv_h = 16, 8
    ht, hb = [], []
    for iu in range(nu_h):
        s = (iu / (nu_h - 1)) * 2.0 - 1.0
        ang = s * 1.38
        rt, rb = [], []
        for iv in range(nv_h):
            v = iv / (nv_h - 1)  # 0 = horn collar, 1 = sharp overhanging frontal spur
            r_arch = 22.8 + 4.0 * v
            # Sharp downward-forward beak/petal tip at center (s ~ 0) AND pointed side ears (|s| ~ 0.85)
            beak = 9.5 * math.exp(-((s / 0.24) ** 2)) * (v ** 1.4)
            x_h = 65.0 + 30.5 * math.cos(ang) * (0.45 + 0.55 * v) + beak * 0.75
            y_h = math.sin(ang) * (19.5 + 8.5 * (1.0 - v * 0.22))
            z_h = 74.0 + math.cos(ang) * r_arch * 1.05 + 8.0 * (1.0 - v) - 4.0 * (s * s) - beak * 0.65
            th = 4.6 * (1.0 - 0.52 * v) + 1.0
            rt.append(V(x_h, y_h, z_h + th * 0.6))
            rb.append(V(x_h - 2.2 * v, y_h * 0.92, z_h - th * 0.5))
        ht.append(rt)
        hb.append(rb)
    add_solid_grid_slab(bm_head_sh, ht, hb)

    # Left & right broad pointed leaf-cheek petals sweeping off the horn shaft behind the sac (vorlage.webp!)
    # Includes integrated smooth brow arch curving OVER the open eye orbit (no separate tube!)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        nu, nv = 16, 12
        tg, bg = [], []
        for iu in range(nu):
            u = iu / (nu - 1)  # 0 = upper horn root, 1 = sharp pointed lower-rear cheek tip!
            rt, rb = [], []
            for iv in range(nv):
                v = iv / (nv - 1)  # 0 = front sac-framing margin, 1 = upper-rear brow/shoulder edge
                # Seamless brow arch swells above eye at u in [0.08..0.38], v > 0.6; orbital dip below eye!
                brow_swell = 6.2 * math.exp(-(((u - 0.20) / 0.18) ** 2)) * (max(0.0, (v - 0.55) / 0.45) ** 1.4)
                orbit_cut = -6.0 * math.exp(-(((u - 0.22) / 0.13) ** 2)) * math.exp(-(((v - 0.46) / 0.20) ** 2))
                # Taper to a bold pointed leaf-tip at u -> 1
                w_tap = math.sin(min(1.0, u * 0.88 + 0.12) * math.pi * 0.96)
                x = 77.5 - 38.0 * u - 18.0 * v * (0.45 + 0.55 * w_tap) + 5.0 * math.sin(u * math.pi)
                y_mag = 21.5 + 22.0 * math.sin(u * 1.25) + 9.5 * v * w_tap + brow_swell * 0.4 + orbit_cut * 0.35
                z = 98.0 - 42.0 * u - 4.0 * v + 4.5 * math.sin(v * math.pi) + brow_swell * 1.1 + orbit_cut * 0.6
                rib = 1.8 * math.cos(v * math.pi * 3.0) * math.sin(u * math.pi)
                th = 4.6 * (1.0 - 0.55 * u) + 1.0
                rt.append(V(x + rib * 0.3, sgn * (y_mag + rib), z + 1.2))
                rb.append(V(x - 1.5, sgn * max(15.5, y_mag - th), z - 2.2))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_head_sh, tg, bg)
    objs.append(finish_mesh_object("Spucker_Cheek_Petals", bm_head_sh, mats["limestone"], "head", arm, col))

    # --- 4. Clearly Readable Dark Compound Eyes & Protective Eyelids (head, lid_l/r) ---
    eye_base = V(65.5, 25.0, 96.5)
    bm_eyes = bmesh.new()
    bm_orbit = bmesh.new()
    for sgn in (1.0, -1.0):
        c_eye = V(eye_base[0], sgn * eye_base[1], eye_base[2])
        add_ellipsoid(bm_orbit, c_eye + V(-1.2, -sgn * 1.4, -0.4), V(7.2, 5.0, 6.0), n_lat=10, n_lon=14)
        add_ellipsoid(bm_eyes, c_eye, V(5.4, 4.4, 4.6), n_lat=12, n_lon=16)
    objs.append(finish_mesh_object("Spucker_Eye_Orbits", bm_orbit, mats["socket_dark"], "head", arm, col))
    objs.append(finish_mesh_object("Spucker_Eyes", bm_eyes, mats["eye"], "head", arm, col))

    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_lid = bmesh.new()
        c_eye = V(eye_base[0], sgn * eye_base[1], eye_base[2])
        add_ellipsoid(bm_lid, c_eye + V(0.5, sgn * 0.6, 2.5), V(6.2, 4.8, 2.8), n_lat=8, n_lon=12)
        objs.append(finish_mesh_object(f"Spucker_Eyelid_{side}", bm_lid, mats["horn"], f"lid_{side}", arm, col))

    # --- 5. Deeply Embedded Single Ribbed Amber Throat Sac (organ, weak_spot_cm_rest = [76.68, 0.0, 71.28]) ---
    bm_sac = bmesh.new()
    sac_center = V(76.68, 0.0, 71.28)

    def sac_deform(local, phi, th):
        z_norm = local[2] / 21.8
        taper = 1.0 - 0.24 * max(0.0, z_norm) + 0.12 * max(0.0, -z_norm)
        pleat_env = (math.cos(phi) ** 1.08) * (0.50 + 0.60 * max(0.0, z_norm + 0.30))
        pleats = 1.0 + 0.068 * pleat_env * (
            0.58 * math.cos(th * 9.0 + 0.3)
            + 0.28 * math.cos(th * 5.0 - 0.7)
            + 0.14 * math.sin(th * 13.0)
        )
        fwd = 1.0 + (0.10 if local[0] > 0 else -0.10) * math.cos(phi)
        return V(local[0] * taper * pleats * fwd, local[1] * taper * pleats, local[2])

    add_ellipsoid(bm_sac, sac_center, V(20.0, 20.6, 21.8), n_lat=28, n_lon=42, deform_fn=sac_deform)
    objs.append(finish_mesh_object("Spucker_Throat_Sac", bm_sac, mats["sac"], "organ", arm, col))

    # --- 6. Graceful, Medium-Sized Oval Veined Leaf Feelers (exact vorlage.webp proportions, no giant ears!) ---
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_fan = bmesh.new()
        r0 = V(FEELER_ROOT_L[0], sgn * FEELER_ROOT_L[1], FEELER_ROOT_L[2])
        # Slender curved stalk rising right behind trumpet neck into a medium-sized oval veined leaf!
        spine_ctrl = [
            r0 - V(1.5, sgn * 1.5, 2.2),
            r0,
            V(69.5, sgn * 17.5, 130.5),
            V(61.5, sgn * 25.0, 140.5),
            V(49.5, sgn * 31.5, 145.5),
            V(35.5, sgn * 36.5, 146.5),
            V(23.5, sgn * 39.5, 144.5),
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

        # Slender stalk with organic flared root collar running smoothly as the central midrib INSIDE the leaf!
        stem_rads = []
        for iu in range(n_u):
            u = iu / (n_u - 1)
            flare = 2.4 * math.exp(-((u / 0.10) ** 2))
            r_stem = (2.6 * (1.0 - 0.35 * u) if u < 0.42 else max(0.75, 2.0 * (1.0 - (u - 0.42) / 0.62))) + flare
            stem_rads.append((r_stem, r_stem * 0.90))
        add_tube_path(bm_fan, spine_pts, stem_rads, n_seg=12)

        # Medium-sized oval veined leaf blade centered squarely on spine_pts[10:] (ZERO separation from stem!)
        leaf_pts = spine_pts[10:]
        nu_l, nv_l = len(leaf_pts), 15
        tg, bg = [], []
        leaf_half_w = 10.6
        for iu in range(nu_l):
            u = iu / (nu_l - 1)
            p = leaf_pts[iu]
            tang = leaf_pts[min(nu_l - 1, iu + 1)] - leaf_pts[max(0, iu - 1)]
            tang /= np.linalg.norm(tang) + 1e-9
            # Tilted ~38 deg outward so both oval leaves read clearly without towering like rabbit ears
            up_l = V(0.30, sgn * 0.56, 0.77)
            up_l = up_l - tang * np.dot(up_l, tang)
            up_l /= np.linalg.norm(up_l)
            lat_l = np.cross(up_l, tang)
            lat_l /= np.linalg.norm(lat_l)

            w_env = (math.sin(u * math.pi) ** 0.72) * (0.72 + 0.36 * u)
            rt, rb = [], []
            for iv in range(nv_l):
                s = (iv / (nv_l - 1)) * 2.0 - 1.0
                w_off = s * leaf_half_w * w_env
                cup = 0.9 * (s * s) * w_env
                vein_phase = (u * 7.5 - abs(s) * 2.4) * math.pi * 2.0
                veins = 0.95 * w_env * (0.5 + 0.5 * math.cos(vein_phase)) * (1.0 - 0.16 * abs(s))
                rim_bead = 0.85 * math.exp(-(((abs(s) - 0.95) / 0.09) ** 2)) * w_env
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


def build_muscular_broken_stone_legs(skel, mats, arm, col):
    """MAIN POINTS #2 & #4: Corded muscles & tendons, craggy broken stone shin plates with sharp pointed
    upward knee peaks (NO robot tubes!), and massive unified ridged paws/claws (ZERO pasted patches!)."""
    objs = []

    for leg_name, cfg in LEGS_BASE.items():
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

            # --- A. FEMUR: Visibly corded muscular/tendon thigh (NO robot cylinder!) ---
            bm_fem_m = bmesh.new()
            # Main muscular belly swelling at mid-thigh, tapering tautly into knee tendons
            f_pts = [hip + (knee - hip) * t for t in (0.0, 0.20, 0.48, 0.78, 0.98)]
            f_rads = [
                (9.2 * g, 9.8 * g),
                (12.8 * g, 14.2 * g),
                (13.2 * g, 14.6 * g),
                (10.6 * g, 11.4 * g),
                (8.6 * g, 9.2 * g),
            ]
            # 6 bold longitudinal muscle & sinew bundles visibly sculpted around thigh!
            add_tube_path(
                bm_fem_m,
                f_pts,
                f_rads,
                n_seg=24,
                shape_fn=lambda t, a, dy, dz: (
                    dy * (1.0 + 0.11 * math.cos(5 * a + t * 1.4) + 0.05 * math.cos(10 * a)),
                    dz * (1.0 + 0.10 * math.cos(4 * a - t * 1.1)),
                ),
            )
            # Two taut external flexor tendon cords spanning across the inner/lower knee bend!
            f_out = V(0.0, sgn * 0.42, 0.91)
            f_out = f_out - f_dir * np.dot(f_out, f_dir)
            f_out /= np.linalg.norm(f_out)
            f_side = np.cross(f_dir, f_out)
            for s_t in (-0.65, 0.65):
                cord_pts = [
                    hip + f_dir * (0.22 * f_len) + f_side * (s_t * 9.5 * g) - f_out * (4.5 * g),
                    hip + f_dir * (0.58 * f_len) + f_side * (s_t * 10.5 * g) - f_out * (5.5 * g),
                    knee + f_side * (s_t * 7.8 * g) - f_out * (4.0 * g),
                ]
                add_tube_path(bm_fem_m, cord_pts, [3.2 * g, 3.8 * g, 2.8 * g], n_seg=10)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Femur_Muscle_{side}", bm_fem_m, mats["muscle_dark"], b_fem, arm, col))

            # Angular broken stone dorsal thigh-guard slab (small, craggy, leaves muscles & knee tendons visible!)
            bm_fem_st = bmesh.new()
            nu, nv = 10, 11
            tg, bg = [], []
            for iu in range(nu):
                frac = iu / (nu - 1)
                u = 0.16 + 0.66 * frac
                c_pt = hip + f_dir * (u * f_len)
                r_env = (12.8 * g) * (0.88 + 0.18 * math.sin(frac * math.pi))
                rt, rb = [], []
                for iv in range(nv):
                    ang = -1.05 + 2.10 * (iv / (nv - 1))
                    radial = f_out * math.cos(ang) + f_side * math.sin(ang)
                    # Angular chiseled stone ridge + sharp pointed rear/front ends (NO smooth rounded pad!)
                    ridge = 3.8 * g * (max(0.0, math.cos(ang * 1.15)) ** 1.8)
                    facet = 1.6 * g * math.tanh(3.0 * math.cos(ang * 3.0 + sd_l))
                    tip_pull = 5.5 * (max(0.0, math.cos(ang)) ** 2.0) * (frac - 0.5)
                    th = 3.4 * g * (0.45 + 0.55 * max(0.0, math.cos(ang)))
                    pt_c = c_pt + f_dir * tip_pull
                    rt.append(pt_c + radial * (r_env + th + ridge + facet))
                    rb.append(pt_c + radial * (r_env - 1.5))
                tg.append(rt)
                bg.append(rb)
            add_solid_grid_slab(bm_fem_st, tg, bg)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Femur_Stone_{side}", bm_fem_st, mats["limestone"], b_fem, arm, col))

            # --- B. TIBIA: Muscular corded calf + CRAGGY BROKEN STONE SHIN SLAB WITH SHARP POINTED KNEE PEAK! ---
            bm_tib_m = bmesh.new()
            # Recessed muscular knee tendon-hinge + corded lower calf muscle leading into the broad paw!
            t_pts = [knee + (ankle - knee) * t for t in (0.0, 0.22, 0.56, 0.86, 1.0)]
            t_rads = [
                (8.8 * g, 9.2 * g),
                (11.4 * g, 12.0 * g),
                (11.2 * g, 11.8 * g),
                (10.0 * g, 10.6 * g),
                (9.6 * g, 9.8 * g),
            ]
            add_tube_path(
                bm_tib_m,
                t_pts,
                t_rads,
                n_seg=22,
                shape_fn=lambda t, a, dy, dz: (
                    dy * (1.0 + 0.10 * math.cos(5 * a - t * 1.5)),
                    dz * (1.0 + 0.09 * math.sin(6 * a + t)),
                ),
            )
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Tibia_Muscle_{side}", bm_tib_m, mats["muscle_dark"], b_tib, arm, col))

            # MAIN POINT #2: Angular, craggy BROKEN STONE SHIN SLAB with SHARP POINTED UPWARD KNEE PEAK!
            # Covers front & outer aspect with chiseled fractured stone faces, leaving muscular calf/tendons visible behind!
            bm_tib_st = bmesh.new()
            t_out = V(0.55 if leg_name == "front" else (-0.45 if leg_name == "rear" else 0.15), sgn * 0.85, 0.25)
            t_out = t_out - t_dir * np.dot(t_out, t_dir)
            t_out /= np.linalg.norm(t_out)
            t_side = np.cross(t_dir, t_out)

            nu, nv = 16, 15
            tg, bg = [], []
            for iu in range(nu):
                frac = iu / (nu - 1)
                u = 0.04 + 0.82 * frac
                rt, rb = [], []
                for iv in range(nv):
                    s = (iv / (nv - 1)) * 2.0 - 1.0  # -1..+1 across front/outer stone slab
                    ang = s * 1.58  # ~180 deg front-outer shield (leaves muscular rear calf exposed!)
                    radial = t_out * math.cos(ang) + t_side * math.sin(ang)

                    # SHARP POINTED UPWARD STONE KNEE PEAK jutting boldly above the knee (vorlage.webp!)
                    knee_peak = -14.5 * g * (max(0.0, 1.0 - abs(s + 0.12) * 1.45) ** 1.5) * ((1.0 - frac) ** 1.7)
                    # Angular jagged broken lower stone edge (longer outer crag, higher notched inner cut!)
                    lower_jagged = (
                        7.5 * g * max(0.0, math.cos((s - 0.35) * math.pi))
                        - 5.5 * g * max(0.0, math.cos((s + 0.55) * math.pi * 1.4))
                    ) * (frac ** 1.6)
                    # Bold triangular central stone ridge + flat fractured side planes (NOT a round tube!)
                    stone_keel = 6.2 * g * max(0.0, 1.0 - abs(s) * 1.25) * (0.72 + 0.38 * frac)
                    # Deep vertical fracture cleft cutting down the front of the stone slab
                    v_cleft = -3.4 * g * math.exp(-(((s - 0.18 + 0.12 * math.sin(frac * 5.0 + sd_l)) / 0.11) ** 2)) * (0.3 + 0.7 * frac)
                    # Chiseled stepped break across mid-slab
                    step_break = 2.6 * g * math.tanh(5.0 * (0.42 - frac + 0.08 * s))

                    # Slight flare at lower angular stone corners (matching heavy armored gauntlet in vorlage.webp!)
                    r_core = (11.2 + 2.6 * (frac ** 1.3)) * g
                    c_pt = knee + t_dir * (u * t_len + knee_peak + lower_jagged)
                    th = 4.6 * g * max(0.32, 1.0 - 0.58 * abs(s))

                    rt.append(c_pt + radial * (r_core + th + stone_keel + step_break + v_cleft))
                    rb.append(c_pt + radial * (r_core - 2.2))
                tg.append(rt)
                bg.append(rb)
            add_solid_grid_slab(bm_tib_st, tg, bg)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Shin_Stone_{side}", bm_tib_st, mats["limestone"], b_tib, arm, col))

            # --- C. MAIN POINT #4: MASSIVE UNIFIED POWERFUL FOOT & RIDGED TOES + HEAVY CLAWS (ZERO PASTED PATCHES!) ---
            toe_dir = cfg["toe"] * V(1.0, sgn, 1.0)
            toe_dir /= np.linalg.norm(toe_dir)
            sole_c = ankle + toe_dir * (9.5 * f_sc)
            sole_c[2] = max(8.8, ankle[2] * 0.65)
            R_foot = frame_matrix_np(sole_c, toe_dir, V(0, 0, 1))[:3, :3]

            # Heavy conical-pyramidal armored paw dorsum flaring thickly down from the muscular ankle!
            bm_foot = bmesh.new()
            paw_pts = [
                ankle + V(0.0, 0.0, 5.5 * f_sc),
                ankle * 0.55 + sole_c * 0.45 + V(0.0, 0.0, 3.5 * f_sc),
                sole_c,
                sole_c + toe_dir * (6.0 * f_sc) - V(0.0, 0.0, 3.2 * f_sc),
            ]
            paw_rads = [
                (10.5 * f_sc, 10.5 * f_sc),
                (14.5 * f_sc, 13.5 * f_sc),
                (17.5 * f_sc, 11.5 * f_sc),
                (16.5 * f_sc, 7.2 * f_sc),
            ]
            add_tube_path(
                bm_foot,
                paw_pts,
                paw_rads,
                n_seg=20,
                shape_fn=lambda t, a, dy, dz: (
                    dy * (1.0 + 0.09 * math.cos(3 * a)),
                    dz * (0.65 if math.sin(a) < 0 else (1.15 + 0.10 * math.cos(4 * a))),
                ),
            )
            for v in bm_foot.verts:
                if v.co.z < 0.08:
                    v.co.z = 0.08
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Foot_{side}", bm_foot, mats["tendon_mid"], b_foo, arm, col))

            # Three MASSIVE, chunky, deeply ridged toes seamlessly growing out of the paw into heavy conical claws!
            # ZERO light pasted patches!
            for ti in range(3):
                b_toe = f"{leg_name}_toe{ti}_{side}"
                t_head, t_tip = skel[b_toe][0], skel[b_toe][1]
                t_axis = t_tip - t_head
                t_axis[2] = 0.0
                t_axis /= np.linalg.norm(t_axis) + 1e-6

                # Start deep inside the ankle/paw dorsum so toe ridge flows uninterrupted out of the foot!
                # Compact powerful claw reach (4.2 cm past bone tip -> grounded sturdy paw, no sprawling sprawl!)
                h_root = ankle * 0.42 + V(t_head[0], t_head[1], max(11.0, ankle[2] * 0.78)) * 0.58
                m1_pt = h_root * 0.62 + V(t_tip[0], t_tip[1], 7.6 * f_sc) * 0.38
                m2_pt = h_root * 0.24 + V(t_tip[0], t_tip[1], 5.4 * f_sc) * 0.76
                c_base = V(t_tip[0], t_tip[1], 4.0 * f_sc)
                c_mid = t_tip + t_axis * (2.2 * f_sc)
                c_mid[2] = 2.4 * f_sc
                tip_pt = t_tip + t_axis * (4.4 * f_sc)
                tip_pt[2] = 0.65

                w_mul = 1.22 if ti == 1 else 1.04

                # Unified thick ridged chitin toe body + sculpted overlapping dorsal crease into massive claw
                bm_toe = bmesh.new()
                pts_t = [h_root, m1_pt, m2_pt, c_base, c_mid, tip_pt]
                rads_t = [
                    (7.2 * f_sc * w_mul, 7.6 * f_sc),
                    (7.4 * f_sc * w_mul, 7.2 * f_sc),
                    (6.6 * f_sc * w_mul, 6.2 * f_sc),
                    (5.4 * f_sc * w_mul, 4.8 * f_sc),
                    (3.6 * f_sc * w_mul, 3.2 * f_sc),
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
# POSE EXTREMES & CLEARANCE VERIFICATION
# =============================================================================

def reset_pose(arm):
    for pb in arm.pose.bones:
        pb.location = (0.0, 0.0, 0.0)
        pb.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
        pb.scale = (1.0, 1.0, 1.0)
    bpy.context.view_layer.update()


def apply_world_bone_deltas(arm, deltas):
    reset_pose(arm)
    ordered = []
    visited = set()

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
    D["body"][:3, 3] = V(-6.5, 0.0, 3.2)
    D["chest"] = D["body"] @ about_4(skel["chest"][0], rot_axis_4(V(0, 1, 0), -4.0))
    D["tail"] = D["body"].copy()
    D["head"] = D["chest"] @ about_4(skel["head"][0], rot_axis_4(V(0, 1, 0), -11.0))
    D["jaw"] = D["head"].copy()

    s = 1.43
    D["organ"] = D["head"] @ about_4(V(71.0, 0.0, 79.0) * SCALE, np.diag([s, s, s, 1.0]))

    for side, m in (("l", 1.0), ("r", -1.0)):
        wall_pivot = HORN_START + HORN_DIR * 38.0 + V(0.0, m * 12.2, 0.0)
        D[f"tusk_{side}"] = D["head"] @ about_4(wall_pivot, np.diag([1.0, 0.25, 0.85, 1.0]))
        f_root = V(FEELER_ROOT_L[0], m * FEELER_ROOT_L[1], FEELER_ROOT_L[2])
        D[f"fan_{side}"] = D["head"] @ about_4(f_root, rot_axis_4(V(1, 0, 0), m * 16.0))
        D[f"vane_{side}"] = D["body"] @ about_4(skel[f"vane_{side}"][0], rot_axis_4(V(0, 1, 0), -3.5))
        D[f"lid_{side}"] = D["head"].copy()
    apply_world_bone_deltas(arm, D)


def pose_run_stride_extreme(arm, skel):
    D = {k: np.eye(4) for k in skel}
    D["body"] = about_4(V(-8.0, 0.0, 60.0), rot_axis_4(V(1, 0, 0), 4.0) @ rot_axis_4(V(0, 1, 0), 3.0))
    D["chest"] = D["body"] @ about_4(skel["chest"][0], rot_axis_4(V(0, 1, 0), -3.0))
    D["tail"] = D["body"] @ about_4(skel["tail"][0], rot_axis_4(V(0, 1, 0), 4.0))
    D["head"] = D["chest"] @ about_4(skel["head"][0], rot_axis_4(V(0, 1, 0), -10.0))
    D["organ"] = D["head"].copy()

    swings = {
        ("front", "l"): (16.0, 14.0),
        ("mid", "l"): (-15.0, 0.0),
        ("rear", "l"): (14.0, 12.0),
        ("front", "r"): (-15.0, 0.0),
        ("mid", "r"): (16.0, 13.0),
        ("rear", "r"): (-14.0, 0.0),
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


def verify_geometry_and_clearances(arm, skel, objs):
    by_name = {o.name: o for o in objs}
    exact_tris = 0
    for o in objs:
        o.data.calc_loop_triangles()
        exact_tris += len(o.data.loop_triangles)

    report = {"bones": len(arm.data.bones), "objects": len(objs), "triangles": exact_tris, "poses": {}}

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

    report["poses"]["rest"] = {
        "bounds_min_cm": [round(float(x), 2) for x in bmin],
        "bounds_max_cm": [round(float(x), 2) for x in bmax],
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
    return report


# =============================================================================
# ULTRA-FAST STUDIO & SILHOUETTE RENDERING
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

    # Light rig favoring BOTH left-facing hero 3/4 (+X, +Y, +Z) and side/top views
    lights = [
        ("Key_Light", (240, 260, 340), (10, 0, 75), 360.0, 4400000.0, (1.0, 0.97, 0.93)),
        ("Fill_Light", (180, -320, 220), (10, 0, 70), 420.0, 1800000.0, (0.88, 0.93, 1.0)),
        ("Rim_Light", (-310, -140, 260), (15, 0, 82), 300.0, 2400000.0, (0.95, 0.97, 1.0)),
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


def render_proof(scene, path_png, res_x=1200, res_y=1150, transparent=False):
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
    parser.add_argument("--shots", choices=["rev3", "all"], default="rev3")
    args = parser.parse_args(argv)

    os.makedirs(args.out_local, exist_ok=True)
    os.makedirs(args.out_repo, exist_ok=True)

    scene = reset_scene()
    skel = build_skeleton_spec()
    arm = create_armature(skel)
    mats = create_materials()
    col = scene.collection

    objs = []
    objs += build_sloping_torso_and_sockets(skel, mats, arm, col)
    objs += build_bark_scale_wings(skel, mats, arm, col)
    objs += build_flowing_head_horn_sac_feelers(skel, mats, arm, col)
    objs += build_muscular_broken_stone_legs(skel, mats, arm, col)

    report = verify_geometry_and_clearances(arm, skel, objs)
    print("BLOCKMODELL_REPORT", json.dumps(report, indent=2))
    with open(os.path.join(args.out_local, "blockmodell_report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)

    cam, floor = setup_studio(scene, samples=16)

    blend_path = os.path.join(args.out_local, "spucker_blockmodell.blend")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(blend_path))

    # Exact vorlage.webp front-3/4 eye-level camera angle (~36 deg off front, facing LEFT!)
    vorlage_cam = ((425, 315, 86), (4, 0, 76), dict(lens=52.0))

    reset_pose(arm)
    # 1. Hero 3/4 matching vorlage.webp exact framing (facing left!)
    aim_camera(cam, *vorlage_cam[:2], **vorlage_cam[2])
    render_proof(scene, os.path.join(args.out_local, "05-dreiviertel-grau.png"), 1100, 1150, transparent=False)

    # 2. Pure Black Silhouette at the EXACT SAME vorlage.webp camera angle (transparent alpha, 4 samples -> instant!)
    floor.hide_render = True
    black_mat = make_black_silhouette_material()
    saved_mats = []
    for o in objs:
        saved_mats.append((o, list(o.data.materials)))
        o.data.materials.clear()
        o.data.materials.append(black_mat)
    scene.cycles.samples = 4
    render_proof(scene, os.path.join(args.out_local, "sil-blockmodell.png"), 1100, 1150, transparent=True)
    # Restore studio floor & clay materials
    scene.cycles.samples = 16
    floor.hide_render = False
    for o, ml in saved_mats:
        o.data.materials.clear()
        for m in ml:
            o.data.materials.append(m)

    # 3. Side profile (facing LEFT matching vorlage/prompt.txt!)
    aim_camera(cam, (4, 510, 86), (4, 0, 76), ortho=True, ortho_scale=365.0)
    render_proof(scene, os.path.join(args.out_local, "02-seite-grau.png"), 1600, 1100, transparent=False)

    # 4. Top-down ortho
    aim_camera(cam, (2, 0, 560), (2, 0, 40), ortho=True, ortho_scale=395.0)
    render_proof(scene, os.path.join(args.out_local, "04-oben-grau.png"), 1600, 1200, transparent=False)

    # 5. Close-up head / horn / throat sac / eyes / feelers (facing left, matching vorlage)
    aim_camera(cam, (215, 195, 145), (56, 2, 102), lens=56.0)
    render_proof(scene, os.path.join(args.out_local, "06-nah-kopf-kehlsack.png"), 1500, 1150, transparent=False)

    print("RENDER_DONE")


if __name__ == "__main__":
    main()
