"""Spucker (Kaefer A4 / Beetle Spitter) - Phase 1 Anatomy & Proportion Blockout (Rev 2).

Builds the lightweight procedural blockout in Blender 5.x matching:
- Visual concept: _bmad-output/concept-art-figuren/3d/a4/vorlage.webp
- Exact 51-bone skeleton, 8 breakaway part pivots, lip & weak-spot coordinates,
  and Spit/Walk/Run extreme clearance rules from Beetle_Spitter.json.

Rev 2 addresses all four 3D-Leitung form findings from 79b8715e:
1. Muscular armored legs with segmented chitin hinge joints, closely hugging
   layered shin greaves, and chunky articulated 3-toed clawed feet.
2. Organically wavy/interlocking dorsal spine seam and thicker, body-hugging
   layered limestone wing plates with no hollow torso gap.
3. Clean eye sockets framed by cheek shields, wall-hugging recessed throat
   valves (no floating dot in Spit), clean stepped neck/collar transitions, and
   higher forward feeler roots flowing seamlessly into the leaf midrib.
4. Deeply cradled amber throat sac nested inside an arched chitin-limestone
   throat hood and pleated ventral collar sling.

Usage (always run under the shared machine lock):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/enemies/spucker/blockmodell.py -- \
    --out-local "$HOME/.local/share/down-comes-heaven/spucker-block" \
    --out-repo "_bmad-output/3d-spucker/bilder" --shots fast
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

# Horn muzzle geometry constants (shared with valve & Spit pose)
HORN_START = V(47.52, 0.0, 81.00)
HORN_DIR = V(0.80, 0.0, 0.60)
HORN_UP = V(-0.60, 0.0, 0.80)
FEELER_ROOT_L = V(67.5, 12.2, 114.2)


def frame_matrix_np(origin, x_dir, up_hint, scale=(1.0, 1.0, 1.0)):
    x = np.asarray(x_dir, float)
    x = x / np.linalg.norm(x)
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


# --- Clay / Grey Blockout Materials (honest roughness & value separation, NO normal maps) ---
def make_clay_material(name, color, roughness, specular=0.35):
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
        "limestone": make_clay_material("Clay_Limestone", (0.56, 0.55, 0.52), roughness=0.88, specular=0.14),
        "chitin_dark": make_clay_material("Clay_Chitin_Dark", (0.14, 0.14, 0.14), roughness=0.44, specular=0.38),
        "chitin_mid": make_clay_material("Clay_Chitin_Mid", (0.24, 0.23, 0.22), roughness=0.52, specular=0.32),
        "socket_dark": make_clay_material("Clay_Socket_Dark", (0.06, 0.06, 0.06), roughness=0.60, specular=0.25),
        "horn": make_clay_material("Clay_Horn", (0.43, 0.41, 0.38), roughness=0.60, specular=0.26),
        "horn_in": make_clay_material("Clay_Horn_Inner", (0.20, 0.19, 0.18), roughness=0.36, specular=0.38),
        "sac": make_clay_material("Clay_Sac_Weakspot", (0.68, 0.58, 0.34), roughness=0.28, specular=0.45),
        "feeler": make_clay_material("Clay_Feeler", (0.45, 0.43, 0.39), roughness=0.54, specular=0.28),
        "eye": make_clay_material("Clay_Eye", (0.03, 0.03, 0.03), roughness=0.09, specular=0.75),
        "moss": make_clay_material("Clay_Moss_Crevice", (0.26, 0.30, 0.24), roughness=0.95, specular=0.06),
    }


def make_wire_material():
    m = bpy.data.materials.new("Clay_Wireframe")
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = 0.72
    wf = nt.nodes.new("ShaderNodeWireframe")
    wf.use_pixel_size = True
    wf.inputs["Size"].default_value = 1.15
    mix = nt.nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.inputs["A"].default_value = (0.58, 0.58, 0.58, 1.0)
    mix.inputs["B"].default_value = (0.06, 0.06, 0.07, 1.0)
    nt.links.new(wf.outputs["Fac"], mix.inputs["Factor"])
    nt.links.new(mix.outputs["Result"], bsdf.inputs["Base Color"])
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


def add_segmented_joint(bm, center, axis_in, axis_out, radius, n_rings=3):
    """Build articulated beetle chitin bellows/condyle hinge (never a smooth toy ball)."""
    c = np.asarray(center, float)
    a1 = np.asarray(axis_in, float)
    a1 /= np.linalg.norm(a1) + 1e-9
    a2 = np.asarray(axis_out, float)
    a2 /= np.linalg.norm(a2) + 1e-9
    bis = a1 + a2
    if np.linalg.norm(bis) < 1e-4:
        bis = V(0, 0, 1)
    bis /= np.linalg.norm(bis)

    # Outer tough condyle fold rings stepped along the bend
    for k in range(n_rings):
        t = (k / max(1, n_rings - 1)) * 2.0 - 1.0  # -1..+1
        seg_dir = (1.0 - abs(t)) * bis + (a2 if t > 0 else -a1) * abs(t)
        seg_dir /= np.linalg.norm(seg_dir) + 1e-9
        pos = c + seg_dir * (t * radius * 0.42)
        R = frame_matrix_np(pos, seg_dir, V(0, 0, 1))[:3, :3]
        rad_k = radius * (1.04 - 0.14 * abs(t))
        add_ellipsoid(
            bm,
            pos,
            V(radius * 0.44, rad_k, rad_k * 0.96),
            n_lat=8,
            n_lon=16,
            deform_fn=lambda p, phi, th: p * V(1.0, 1.0 + 0.06 * math.cos(th * 4.0), 1.0 + 0.05 * math.cos(th * 3.0)),
            rot_mat=R,
        )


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
# ANATOMICAL BUILDERS (REV 2)
# =============================================================================

def torso_weight_fn(p):
    x = p[0] / SCALE
    chest = np.clip((x - 6.0) / 34.0, 0.0, 1.0)
    tail = np.clip((-18.0 - x) / 36.0, 0.0, 1.0)
    body = np.clip(1.0 - chest - tail, 0.0, 1.0)
    return {"body": float(body), "chest": float(chest), "tail": float(tail)}


def build_torso_and_sockets(skel, mats, arm, col):
    objs = []

    # 1. Segmented, heavily armored dark-chitin beetle torso (NO smooth grey egg!)
    bm = bmesh.new()
    stations = [
        (-86.0, 15.0, 13.5, 55.0),
        (-74.0, 27.5, 22.0, 58.0),
        (-56.0, 36.0, 26.5, 60.5),
        (-34.0, 41.5, 29.0, 62.0),
        (-10.0, 43.5, 30.0, 63.0),
        (14.0, 44.5, 30.5, 63.5),
        (36.0, 41.0, 29.0, 64.0),
        (52.0, 31.0, 23.0, 66.0),
        (64.0, 22.0, 17.5, 69.5),
    ]
    n_ring = 32
    rings = []
    for si, (x, ry, rz, zc) in enumerate(stations):
        ring = []
        # Pronounced segmental pinch between thoracic/abdominal rings
        seg_pulse = 1.0 + 0.055 * math.sin(si * 2.15)
        for j in range(n_ring):
            a = 2.0 * math.pi * j / n_ring
            ca, sa = math.cos(a), math.sin(a)
            # Flattened armored belly, keeled dorsal spine, ridged chitinous flanks
            z_mod = 0.80 if sa < 0 else 1.04
            flank_ridge = 1.0 + 0.06 * math.cos(4.0 * a) + 0.03 * math.cos(8.0 * a)
            y = ca * ry * flank_ridge * seg_pulse
            z = zc + sa * rz * z_mod * seg_pulse
            ring.append(V(x, y, z))
        rings.append(ring)
    add_loft(bm, rings, close_u=True, cap_start=True, cap_end=True)

    # Heavy overlapping curved chitin flank sternites & armored belly plates (like vorlage.webp!)
    for xc, zc, rx, ry, rz, tilt in [
        (34.0, 50.0, 10.5, 43.5, 22.0, 0.28),
        (16.0, 50.5, 10.5, 46.5, 23.5, 0.18),
        (-4.0, 51.0, 10.5, 45.5, 23.5, 0.10),
        (-26.0, 51.5, 10.5, 43.0, 22.5, 0.02),
        (-48.0, 52.0, 10.0, 38.5, 21.0, -0.08),
    ]:
        R = np.array(Euler((0.0, tilt, 0.0), "XYZ").to_matrix())
        add_ellipsoid(
            bm,
            V(xc, 0.0, zc),
            V(rx, ry, rz),
            n_lat=10,
            n_lon=22,
            deform_fn=lambda p, phi, th: p * V(1.0, 1.0 + 0.04 * math.cos(th * 6.0), 1.0),
            rot_mat=R,
        )

    # Armored flank brow arches curving tightly over each hip socket (integrates legs organically!)
    for leg_name in ("front", "mid", "rear"):
        g = LEGS_BASE[leg_name]["girth"]
        for side, sgn in (("l", 1.0), ("r", -1.0)):
            hip = skel[f"{leg_name}_femur_{side}"][0]
            knee = skel[f"{leg_name}_femur_{side}"][1]
            ax = knee - hip
            ax /= np.linalg.norm(ax)
            # Thick curved dorsal chitin lip hooding the upper rim of the hip socket
            hood_c = hip + V(0.0, -sgn * 3.5, 10.5 * g)
            R_h = frame_matrix_np(hood_c, V(1.0, 0.0, 0.0), V(0.0, sgn * 0.45, 0.89))[:3, :3]
            add_ellipsoid(bm, hood_c, V(15.5 * g, 12.5 * g, 6.2 * g), n_lat=8, n_lon=14, rot_mat=R_h)

    objs.append(finish_mesh_object("Spucker_Torso_Core", bm, mats["chitin_dark"], torso_weight_fn, arm, col))

    # 2. Six deeply recessed dark breakaway hip sockets + 2 recessed dorsal wing hinge sockets
    bm_sock = bmesh.new()
    for leg_name in ("front", "mid", "rear"):
        g = LEGS_BASE[leg_name]["girth"]
        for side, sgn in (("l", 1.0), ("r", -1.0)):
            hip = skel[f"{leg_name}_femur_{side}"][0]
            knee = skel[f"{leg_name}_femur_{side}"][1]
            axis = knee - hip
            axis /= np.linalg.norm(axis)
            # Organic stepped coxal socket rim (slightly oblong, deeply seated in body wall)
            pts = [hip - axis * 8.0, hip - axis * 3.0, hip + axis * 1.8, hip + axis * 4.2]
            rads = [(13.5 * g, 12.5 * g), (15.0 * g, 14.2 * g), (14.2 * g, 13.4 * g), (11.2 * g, 10.8 * g)]
            add_tube_path(
                bm_sock,
                pts,
                rads,
                n_seg=18,
                shape_fn=lambda t, a, dy, dz: (dy * (1.0 + 0.06 * math.cos(3 * a)), dz * (1.0 + 0.05 * math.sin(4 * a))),
            )
            add_ellipsoid(bm_sock, hip - axis * 1.5, V(9.5 * g, 10.5 * g, 10.5 * g), n_lat=8, n_lon=14)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        add_ellipsoid(bm_sock, V(16.0, 21.0 * sgn, 84.0), V(20.0, 7.5, 9.0), n_lat=8, n_lon=14)
    objs.append(finish_mesh_object("Spucker_Breakaway_Sockets", bm_sock, mats["socket_dark"], torso_weight_fn, arm, col))

    # 3. Ribbed Ventral Chest & Throat Cradle Sling (deeply seats the lower/rear throat sac!)
    bm_cradle = bmesh.new()
    # Heavy curved dark-chitin collar ribs wrapping underneath and behind the throat sac
    for idx, (xc, zc, rx, ry, rz, pitch) in enumerate(
        [
            (54.0, 56.0, 17.0, 31.0, 19.5, 0.22),
            (63.5, 53.5, 13.5, 27.0, 15.5, 0.36),
            (72.0, 53.0, 10.5, 21.5, 11.5, 0.50),
        ]
    ):
        R = np.array(Euler((0.0, pitch, 0.0), "XYZ").to_matrix())
        add_ellipsoid(
            bm_cradle,
            V(xc, 0.0, zc),
            V(rx, ry, rz),
            n_lat=10,
            n_lon=20,
            deform_fn=lambda p, phi, th: p * V(1.0, 1.0 + 0.06 * math.cos(th * 6.0), 1.0),
            rot_mat=R,
        )
    # Lateral curved chitin collar "fangs/cradle arms" hugging the lower sides of the amber sac (vorlage.webp!)
    for sgn in (1.0, -1.0):
        arm_pts = [
            V(52.0, sgn * 28.0, 74.0),
            V(64.0, sgn * 24.5, 63.0),
            V(75.5, sgn * 20.5, 57.5),
            V(84.0, sgn * 14.5, 57.5),
        ]
        add_tube_path(bm_cradle, arm_pts, [(8.0, 6.2), (6.8, 5.2), (5.2, 4.0), (2.4, 2.0)], n_seg=12)
    objs.append(finish_mesh_object("Spucker_Throat_Cradle", bm_cradle, mats["chitin_mid"], "chest", arm, col))

    return objs


def build_layered_wings(skel, mats, arm, col):
    """Thick, body-hugging layered limestone wing plates with organically wavy interlocking dorsal seam."""
    objs = []

    # 3 thick overlapping tiers per side, lowered ~6 cm to hug the torso tightly (no hollow gap!)
    # (x_front, x_rear, half_width, z_ridge, z_drop, thick_root, thick_edge, rib_count, seed)
    tiers = [
        (55.0, -22.0, 56.5, 112.5, 45.0, 9.6, 4.8, 5, 11),
        (24.0, -68.0, 58.0, 107.0, 47.0, 9.2, 4.5, 5, 23),
        (-12.0, -108.0, 52.5, 97.5, 48.0, 8.6, 4.2, 4, 37),
    ]

    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_shell = bmesh.new()
        bm_moss = bmesh.new()
        bone = f"vane_{side}"

        for ti, (xf, xr, wmax, z0, drop, th_root, th_edge, nribs, seed) in enumerate(tiers):
            nu, nv = 22, 16
            top_grid = []
            bot_grid = []
            for iu in range(nu):
                u = iu / (nu - 1)
                row_t = []
                row_b = []
                # Organic wavy, slightly interlocking dorsal seam (NO ruler-straight slot!)
                # Subtle phase shift between left & right creates natural stone interleaving without crossing Y=0
                seam_wave = (
                    1.65
                    + 1.05 * math.sin(u * 10.5 + ti * 1.9 + (0.65 if sgn > 0 else -0.65))
                    + 0.55 * math.cos(u * 19.0 + ti * 3.1)
                )
                seam_y = max(0.55, seam_wave)

                for iv in range(nv):
                    v = iv / (nv - 1)
                    width_env = math.sin(min(1.0, u * 0.86 + 0.14) * math.pi * 0.92)
                    width = wmax * (0.76 + 0.28 * width_env)

                    notch_v = 0.0
                    if v > 0.68:
                        notch_v = (v - 0.68) / 0.32 * (
                            5.2 * math.sin(u * 13.0 + seed) + 3.1 * math.cos(u * 23.0 + seed * 1.7)
                        )
                    notch_u = 0.0
                    if u > 0.72:
                        notch_u = (u - 0.72) / 0.28 * (
                            6.8 * math.sin(v * 11.0 + seed * 0.8) + 3.5 * math.cos(v * 19.0 + seed)
                        )

                    # Wrap outer edge more steeply down around the torso flank (hug closely!)
                    y_mag = seam_y + width * math.sin(v * 1.32) + notch_v * 0.65
                    x = xf + u * (xr - xf) + u * (14.5 * v) + notch_u * 0.9

                    arch_u = 5.4 * math.sin(u * math.pi) - (u ** 1.85) * (25.0 if ti == 2 else 14.0)
                    arch_v = -drop * (1.0 - math.cos(v * 1.54))
                    rib_phase = (v * nribs - u * 1.15) * math.pi * 2.0
                    rib_h = (2.6 * (0.4 + 0.6 * math.sin(v * math.pi))) * (0.5 + 0.5 * math.cos(rib_phase))
                    strata = 1.8 * math.tanh(3.5 * math.sin((u * 2.5 + v * 0.95 + ti * 0.4) * math.pi))
                    # Raised gnarled limestone ridge beside the wavy dorsal furrow (vorlage.webp!)
                    ridge_crest = 3.2 * math.exp(-(((v - 0.14) / 0.10) ** 2)) * (0.75 + 0.25 * math.sin(u * 14.0 + ti))
                    spine_dip = -2.0 * math.exp(-((v / 0.09) ** 2))

                    z_top = z0 + arch_u + arch_v + rib_h + strata + ridge_crest + spine_dip

                    # Substantial slab thickness so edges read as heavy fractured limestone, never thin sheet metal
                    thick = th_root * (1.0 - 0.36 * v) * (1.0 - 0.24 * u) + th_edge * 0.42
                    edge_fade = min(1.0, min(u, 1.0 - u, v, 1.0 - v) * 8.0 + 0.52)
                    thick *= edge_fade
                    n_out = V(0.16 * u, 0.58 * math.sin(v * 1.35), 0.80 * math.cos(v * 1.18))
                    n_out /= np.linalg.norm(n_out)

                    pt_t = V(x, sgn * y_mag, z_top)
                    pt_b = V(
                        x - n_out[0] * thick,
                        sgn * max(0.35, y_mag - n_out[1] * thick),
                        z_top - n_out[2] * thick,
                    )
                    row_t.append(pt_t)
                    row_b.append(pt_b)
                top_grid.append(row_t)
                bot_grid.append(row_b)

            if sgn < 0:
                top_grid = reverse_grid_winding(top_grid)
                bot_grid = reverse_grid_winding(bot_grid)
            add_solid_grid_slab(bm_shell, top_grid, bot_grid)

            # Secondary stepped sub-strata limestone ledge fused onto upper half of each tier
            nu2, nv2 = 12, 9
            fg_t, fg_b = [], []
            for iu in range(nu2):
                u = 0.06 + 0.54 * (iu / (nu2 - 1))
                rt, rb = [], []
                for iv in range(nv2):
                    v = 0.05 + 0.58 * (iv / (nv2 - 1))
                    y_mag = 2.4 + wmax * 0.90 * math.sin(v * 1.32)
                    x = xf + u * (xr - xf) + u * (12.5 * v) - 2.0
                    z_base = (
                        z0
                        + 5.4 * math.sin(u * math.pi)
                        - (u ** 1.85) * (25.0 if ti == 2 else 14.0)
                        - drop * (1.0 - math.cos(v * 1.54))
                    )
                    lift = 3.8 * math.sin((iu / (nu2 - 1)) * math.pi) * math.sin((iv / (nv2 - 1)) * math.pi)
                    rt.append(V(x, sgn * y_mag, z_base + lift + 2.8))
                    rb.append(V(x, sgn * y_mag, z_base - 1.5))
                fg_t.append(rt)
                fg_b.append(rb)
            if sgn < 0:
                fg_t = reverse_grid_winding(fg_t)
                fg_b = reverse_grid_winding(fg_b)
            add_solid_grid_slab(bm_shell, fg_t, fg_b)

            # Subtle irregular moss cushion nested inside the wavy dorsal seam
            if ti in (0, 1):
                nu_m, nv_m = 10, 6
                mt, mb = [], []
                for iu in range(nu_m):
                    u_f = iu / (nu_m - 1)
                    u_m = 0.14 + 0.68 * u_f
                    x_m = xf + u_m * (xr - xf) + 1.0
                    rt_m, rb_m = [], []
                    for iv in range(nv_m):
                        v_f = iv / (nv_m - 1)
                        w_m = (5.0 + 3.2 * math.sin(u_f * 9.5 + ti * 2.1)) * (math.sin(u_f * math.pi) ** 0.6)
                        y_m = 1.2 + v_f * max(1.2, w_m) + ti * 1.4
                        z_s = z0 + 5.4 * math.sin(u_m * math.pi) - (u_m ** 1.85) * 14.0 - 1.5
                        bump = 2.0 * math.sin(v_f * math.pi) * math.sin(u_f * math.pi)
                        rt_m.append(V(x_m, sgn * y_m, z_s + bump + 0.8))
                        rb_m.append(V(x_m, sgn * y_m, z_s - 1.6))
                    mt.append(rt_m)
                    mb.append(rb_m)
                if sgn < 0:
                    mt = reverse_grid_winding(mt)
                    mb = reverse_grid_winding(mb)
                add_solid_grid_slab(bm_moss, mt, mb)

        objs.append(finish_mesh_object(f"Spucker_Wing_Plates_{side}", bm_shell, mats["limestone"], bone, arm, col))
        objs.append(finish_mesh_object(f"Spucker_Wing_Moss_{side}", bm_moss, mats["moss"], bone, arm, col))

    return objs


def build_head_muzzle_sac_feelers(skel, mats, arm, col):
    """Horn muzzle, wall-hugging valves, clean orbital cheek shields, eyes, deeply cradled sac, high seamless feelers."""
    objs = []

    start = HORN_START
    direction = HORN_DIR
    up = HORN_UP
    side_ax = V(0.0, 1.0, 0.0)

    # --- 1. Organic Fluted Upward Horn Muzzle (exact lip_cm_rest = [114.91, 0, 131.54]) ---
    profile = [
        (-16.0, 26.5, 0.03, 1.06),
        (-2.0, 24.5, 0.04, 1.04),
        (14.0, 18.8, 0.055, 1.02),
        (30.0, 16.2, 0.060, 1.00),
        (48.0, 17.6, 0.065, 1.00),
        (62.0, 22.8, 0.070, 1.00),
        (74.0, 30.2, 0.075, 1.01),
        (81.5, 34.8, 0.060, 1.02),
        (84.24, 35.6, 0.048, 1.02),  # exact lip_cm_rest!
        (85.8, 33.4, 0.042, 1.02),
        (83.5, 30.2, 0.055, 1.01),
        (75.5, 25.0, 0.085, 1.00),
        (62.0, 17.8, 0.095, 1.00),
        (46.0, 12.2, 0.080, 1.00),
        (30.0, 8.6, 0.050, 1.00),
        (18.0, 4.5, 0.020, 1.00),
    ]
    n_ang = 56
    outer_rings, inner_rings = [], []
    for idx, (dist, rad, f_amp, y_sq) in enumerate(profile):
        ring = []
        for j in range(n_ang):
            a = 2.0 * math.pi * j / n_ang
            flute = 1.0 + f_amp * (
                0.62 * math.cos(a * 14.0 + 0.3)
                + 0.28 * math.cos(a * 7.0 - 0.8)
                + 0.18 * math.sin(a * 5.0 + 0.5)
            )
            lip_wave = 1.8 * math.cos(a * 5.0 + 0.4) + 1.1 * math.sin(a * 9.0) if idx in (7, 8, 9, 10) else 0.0
            r_eff = rad * flute
            ring.append(
                start
                + direction * (dist + lip_wave)
                + side_ax * (math.cos(a) * r_eff * y_sq)
                + up * (math.sin(a) * r_eff)
            )
        if idx <= 9:
            outer_rings.append(ring)
        if idx >= 9:
            inner_rings.append(ring)

    bm_horn = bmesh.new()
    add_loft(bm_horn, outer_rings, close_u=True, cap_start=True, cap_end=False)
    objs.append(finish_mesh_object("Spucker_Horn_Outer", bm_horn, mats["horn"], "head", arm, col))

    bm_horn_in = bmesh.new()
    add_loft(bm_horn_in, inner_rings, close_u=True, cap_start=False, cap_end=True)
    objs.append(finish_mesh_object("Spucker_Horn_Inner", bm_horn_in, mats["horn_in"], "head", arm, col))

    # --- 2. Wall-Hugging Muscular Inner Throat Valves (tusk_l/r, local wall pivot -> ZERO floating dot!) ---
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_val = bmesh.new()
        # Curved crescent fold anchored tightly along the inner lateral wall of the deep throat
        nu, nv = 10, 8
        tg, bg = [], []
        for iu in range(nu):
            u = iu / (nu - 1)
            dist = 28.0 + 20.0 * u
            # Inner funnel radius tapers from ~8.6 at dist=30 to ~12.5 at dist=48
            r_wall = 8.4 + 4.4 * u
            rt, rb = [], []
            for iv in range(nv):
                v = iv / (nv - 1)
                ang = (0.0 if sgn > 0 else math.pi) + sgn * (-0.95 + 1.90 * v)
                # Protrudes smoothly inward in rest pose, retracts flush into wall on Spit
                bulge = 3.2 * math.sin(u * math.pi) * math.sin(v * math.pi)
                pt_in = start + direction * dist + side_ax * (math.cos(ang) * (r_wall - bulge)) + up * (math.sin(ang) * (r_wall - bulge))
                pt_out = start + direction * dist + side_ax * (math.cos(ang) * (r_wall + 1.2)) + up * (math.sin(ang) * (r_wall + 1.2))
                rt.append(pt_in)
                rb.append(pt_out)
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_val, tg, bg)
        objs.append(finish_mesh_object(f"Spucker_Throat_Valve_{side}", bm_val, mats["horn_in"], f"tusk_{side}", arm, col))

    # --- 3. Sculpted Chitin Neck Collar + Overhanging Throat Hood + Clean Orbital Cheek Shields ---
    # Dark ribbed neck collar seamlessly bridging horn base & chest (eliminates jagged intersections!)
    bm_neck = bmesh.new()
    neck_pts = [V(42.0, 0.0, 74.0), V(54.0, 0.0, 81.5), V(66.0, 0.0, 88.0), V(75.5, 0.0, 86.5)]
    neck_rads = [(29.5, 22.0), (26.0, 21.0), (21.5, 17.5), (17.5, 12.5)]
    add_tube_path(
        bm_neck,
        neck_pts,
        neck_rads,
        n_seg=24,
        shape_fn=lambda t, a, dy, dz: (dy * (1.0 + 0.04 * math.cos(6 * a)), dz * (1.0 + 0.03 * math.sin(4 * a))),
    )
    objs.append(finish_mesh_object("Spucker_Neck_Collar", bm_neck, mats["chitin_dark"], "head", arm, col))

    # Arched limestone-chitin frontal throat hood curving cleanly over the TOP & UPPER SIDES of the amber sac!
    bm_hood = bmesh.new()
    nu_h, nv_h = 16, 8
    ht, hb = [], []
    for iu in range(nu_h):
        # Sweeps symmetrically from left cheek (-1) over frontal peak (0) to right cheek (+1)
        s = (iu / (nu_h - 1)) * 2.0 - 1.0  # -1..+1
        ang = s * 1.42  # ~ +/- 81 deg horseshoe arch cradling the upper sac
        rt, rb = [], []
        for iv in range(nv_h):
            v = iv / (nv_h - 1)  # 0 = rear anchored on horn collar, 1 = front overhanging brow lip
            # Horseshoe arch around sac center (76.7, 0, 71.3)
            r_arch = 22.5 + 3.2 * v
            x_h = 64.0 + 31.5 * math.cos(ang) * (0.45 + 0.55 * v) + 4.0 * (1.0 - abs(s)) * v
            y_h = math.sin(ang) * (19.5 + 9.0 * (1.0 - v * 0.25))
            z_h = 72.5 + math.cos(ang) * r_arch * 1.05 + 6.5 * (1.0 - v) - 3.5 * (abs(s) ** 2)
            # Crisp central beak dip + subtle vertical ridges
            beak = -4.2 * math.exp(-((s / 0.22) ** 2)) * (v ** 1.4)
            th = 5.2 * (1.0 - 0.35 * v)
            rt.append(V(x_h, y_h, z_h + beak + th * 0.6))
            rb.append(V(x_h - 2.5 * v, y_h * 0.92, z_h + beak - th * 0.5))
        ht.append(rt)
        hb.append(rb)
    add_solid_grid_slab(bm_hood, ht, hb)

    # Swept-back layered cheek/collar plates cleanly BELOW & BEHIND the open eye socket (ZERO eye clipping!)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        nu, nv = 14, 10
        tg, bg = [], []
        for iu in range(nu):
            u = iu / (nu - 1)  # 0 = below eye/horn collar, 1 = swept rear-lower lapel tip
            rt, rb = [], []
            for iv in range(nv):
                v = iv / (nv - 1)  # 0 = lower-front rim framing sac, 1 = upper-rear edge toward wing
                # Curved orbital cutout near u in [0.05..0.38], v > 0.65 so dark eye sits completely clear!
                orbit_cut = 5.5 * math.exp(-(((u - 0.18) / 0.16) ** 2)) * (v ** 1.8)
                x = 76.5 - 38.0 * u - 14.0 * v + 4.5 * math.sin(u * math.pi)
                y_mag = 22.5 + 21.0 * math.sin(u * 1.25) + 6.5 * v
                z = 90.0 - 34.0 * u - 6.0 * v + 4.0 * math.sin(v * math.pi) - orbit_cut
                rib = 1.6 * math.cos(v * math.pi * 3.0) * math.sin(u * math.pi)
                th = 4.6 * (1.0 - 0.38 * u)
                rt.append(V(x + rib * 0.3, sgn * (y_mag + rib), z + 1.2))
                rb.append(V(x - 1.5, sgn * max(16.5, y_mag - th), z - 2.2))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_hood, tg, bg)

        # Protective brow arch ridge curving cleanly ABOVE the eye socket
        brow_pts = [
            V(74.0, sgn * 17.0, 102.5),
            V(66.5, sgn * 24.5, 103.5),
            V(56.5, sgn * 27.5, 100.5),
            V(48.0, sgn * 27.0, 94.0),
        ]
        add_tube_path(bm_hood, brow_pts, [(4.2, 3.0), (4.6, 3.2), (4.0, 2.8), (2.6, 2.0)], n_seg=10)

    objs.append(finish_mesh_object("Spucker_Cheek_Shields", bm_hood, mats["limestone"], "head", arm, col))

    # --- 4. Clearly Readable Dark Compound Eyes & Armored Horn Eyelids (head, lid_l/r) ---
    eye_base = V(65.8, 24.8, 95.8)
    bm_eyes = bmesh.new()
    bm_orbit = bmesh.new()
    for sgn in (1.0, -1.0):
        c_eye = V(eye_base[0], sgn * eye_base[1], eye_base[2])
        # Dark recessed orbital rim cup around the eye
        add_ellipsoid(bm_orbit, c_eye + V(-1.2, -sgn * 1.4, -0.4), V(7.4, 5.2, 6.2), n_lat=10, n_lon=14)
        # Glossy dark compound eye dome standing completely free and clear of cheek plate
        add_ellipsoid(bm_eyes, c_eye, V(5.4, 4.4, 4.6), n_lat=12, n_lon=16)
    objs.append(finish_mesh_object("Spucker_Eye_Orbits", bm_orbit, mats["socket_dark"], "head", arm, col))
    objs.append(finish_mesh_object("Spucker_Eyes", bm_eyes, mats["eye"], "head", arm, col))

    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_lid = bmesh.new()
        c_eye = V(eye_base[0], sgn * eye_base[1], eye_base[2])
        add_ellipsoid(
            bm_lid,
            c_eye + V(0.5, sgn * 0.6, 2.6),
            V(6.4, 5.0, 3.0),
            n_lat=8,
            n_lon=12,
        )
        objs.append(finish_mesh_object(f"Spucker_Eyelid_{side}", bm_lid, mats["horn"], f"lid_{side}", arm, col))

    # --- 5. Deeply Embedded Single Amber Throat Sac (organ, weak_spot_cm_rest = [76.68, 0.0, 71.28]) ---
    bm_sac = bmesh.new()
    sac_center = V(76.68, 0.0, 71.28)

    def sac_deform(local, phi, th):
        z_norm = local[2] / 21.5
        # Tucks tightly upward into the arched throat hood, hangs heavier/fuller below like real Hyla/Fregata pouch
        taper = 1.0 - 0.22 * max(0.0, z_norm) + 0.11 * max(0.0, -z_norm)
        # Subtle organic radial pleats stronger near upper attachment, smoother taut dome on lower belly
        pleat_env = (math.cos(phi) ** 1.1) * (0.45 + 0.65 * max(0.0, z_norm + 0.25))
        pleats = 1.0 + 0.055 * pleat_env * (
            0.55 * math.cos(th * 9.0 + 0.3)
            + 0.30 * math.cos(th * 5.0 - 0.7)
            + 0.15 * math.sin(th * 13.0)
        )
        # Fine asymmetric biological vein ridges across front face
        vein = 0.018 * math.cos(phi) * math.exp(-((math.sin(th * 3.0 + z_norm * 2.4) / 0.18) ** 2))
        fwd = 1.0 + (0.09 if local[0] > 0 else -0.10) * math.cos(phi)
        return V(local[0] * taper * (pleats + vein) * fwd, local[1] * taper * (pleats + vein), local[2])

    add_ellipsoid(bm_sac, sac_center, V(19.6, 20.2, 21.5), n_lat=28, n_lon=42, deform_fn=sac_deform)
    objs.append(finish_mesh_object("Spucker_Throat_Sac", bm_sac, mats["sac"], "organ", arm, col))

    # --- 6. High, Forward-Rooted Organic Leaf Feelers (seamless stem -> midrib -> webbed leaf!) ---
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_fan = bmesh.new()
        r0 = V(FEELER_ROOT_L[0], sgn * FEELER_ROOT_L[1], FEELER_ROOT_L[2])
        # Socket collar anchored cleanly into upper horn neck
        add_ellipsoid(bm_fan, r0, V(4.8, 4.4, 4.4), n_lat=8, n_lon=12)

        # Continuous arched spine curve from horn root all the way to the leaf tip!
        # First 45% = bare arched stem; 45%..100% = continuous tapering central midrib with flared leaf wings!
        spine_ctrl = [
            r0,
            V(63.5, sgn * 22.0, 127.5),
            V(55.5, sgn * 33.5, 138.0),
            V(45.5, sgn * 44.5, 144.0),
            V(32.5, sgn * 54.5, 147.5),
            V(17.5, sgn * 62.5, 147.0),
        ]
        # Dense smooth Catmull-Rom / quadratic-blended sampling along spine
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
            # Catmull-Rom spline
            pt = 0.5 * (
                (2.0 * p1)
                + (-p0 + p2) * f
                + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * (f * f)
                + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * (f * f * f)
            )
            spine_pts.append(pt)

        # Continuous stem + tapering central midrib running smoothly through the leaf blade (ZERO abrupt step!)
        stem_rads = []
        for iu in range(n_u):
            u = iu / (n_u - 1)
            r_stem = 3.5 * (1.0 - 0.52 * u) if u < 0.42 else max(0.85, 2.75 * (1.0 - (u - 0.42) / 0.62))
            stem_rads.append((r_stem, r_stem * 0.92))
        add_tube_path(bm_fan, spine_pts, stem_rads, n_seg=12)

        # Organic veined leaf blade growing seamlessly out of spine_pts[10:] (u_leaf = 0..1)
        leaf_pts = spine_pts[10:]
        nu_l, nv_l = len(leaf_pts), 15
        tg, bg = [], []
        leaf_half_w = 15.8
        for iu in range(nu_l):
            u = iu / (nu_l - 1)
            p = leaf_pts[iu]
            tang = leaf_pts[min(nu_l - 1, iu + 1)] - leaf_pts[max(0, iu - 1)]
            tang /= np.linalg.norm(tang) + 1e-9
            up_l = V(0.28, -sgn * 0.16, 0.94)
            up_l = up_l - tang * np.dot(up_l, tang)
            up_l /= np.linalg.norm(up_l)
            lat_l = np.cross(up_l, tang)
            lat_l /= np.linalg.norm(lat_l)

            # Smooth organic teardrop/spatulate taper emerging seamlessly from stem width (2.4 cm -> 15.8 cm -> rounded tip)
            w_env = 0.14 * (1.0 - u) + (math.sin(u * math.pi) ** 0.78) * (0.62 + 0.44 * u)
            rt, rb = [], []
            for iv in range(nv_l):
                s = (iv / (nv_l - 1)) * 2.0 - 1.0
                w_off = s * leaf_half_w * w_env
                cup = 1.8 * (s * s) * w_env
                vein_phase = (u * 6.5 - abs(s) * 2.2) * math.pi * 2.0
                veins = 1.15 * w_env * (0.5 + 0.5 * math.cos(vein_phase)) * (1.0 - 0.18 * abs(s))
                rim_bead = 0.85 * math.exp(-(((abs(s) - 0.95) / 0.10) ** 2)) * w_env
                thick = (2.1 * (1.0 - 0.45 * abs(s)) + 0.85) * (0.45 + 0.55 * math.sin(u * math.pi))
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


def build_six_armored_legs(skel, mats, arm, col):
    """Muscular armored legs with articulated chitin joints, tightly hugging layered shin greaves, chunky clawed feet."""
    objs = []

    for leg_name, cfg in LEGS_BASE.items():
        g = cfg["girth"]
        f_sc = cfg["foot"]
        for side, sgn in (("l", 1.0), ("r", -1.0)):
            b_fem = f"{leg_name}_femur_{side}"
            b_tib = f"{leg_name}_tibia_{side}"
            b_foo = f"{leg_name}_foot_{side}"

            hip, knee = skel[b_fem][0], skel[b_fem][1]
            ankle = skel[b_tib][1]
            f_dir = knee - hip
            f_len = np.linalg.norm(f_dir)
            f_dir /= f_len
            t_dir = ankle - knee
            t_len = np.linalg.norm(t_dir)
            t_dir /= t_len

            # --- A. Femur: articulated hip condyle + muscular ribbed chitin thigh + hugging layered armor ---
            bm_fem_ch = bmesh.new()
            # Segmented dark hip condyle inside breakaway socket
            add_segmented_joint(bm_fem_ch, hip, V(0, -sgn, 0), f_dir, 10.2 * g, n_rings=3)
            # Muscular, ribbed, non-cylindrical chitin thigh shaft
            f_pts = [hip + (knee - hip) * t for t in (0.08, 0.28, 0.56, 0.80, 0.96)]
            f_rads = [
                (9.6 * g, 10.2 * g),
                (12.2 * g, 13.4 * g),
                (12.6 * g, 13.8 * g),
                (11.0 * g, 11.6 * g),
                (9.2 * g, 9.6 * g),
            ]
            add_tube_path(
                bm_fem_ch,
                f_pts,
                f_rads,
                n_seg=18,
                shape_fn=lambda t, a, dy, dz: (
                    dy * (1.0 + 0.06 * math.cos(3 * a) + 0.04 * math.sin(5 * a)),
                    dz * (1.0 + 0.08 * math.cos(2 * a)),
                ),
            )
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Femur_Chitin_{side}", bm_fem_ch, mats["chitin_dark"], b_fem, arm, col))

            # Closely hugging, layered limestone-chitin dorsal femur armor overlapping down toward the knee hood
            bm_fem_pl = bmesh.new()
            f_out = V(0.0, sgn * 0.42, 0.91)
            f_out = f_out - f_dir * np.dot(f_out, f_dir)
            f_out /= np.linalg.norm(f_out)
            f_side = np.cross(f_dir, f_out)
            nu, nv = 12, 11
            tg, bg = [], []
            for iu in range(nu):
                frac = iu / (nu - 1)
                u = 0.14 + 0.78 * frac
                c_pt = hip + f_dir * (u * f_len)
                # Hugs the muscular femur contour closely + slightly overhangs the upper knee joint
                r_env = (12.4 * g) * (0.86 + 0.22 * math.sin(frac * math.pi)) + (1.2 * g if frac > 0.78 else 0.0)
                rt, rb = [], []
                for iv in range(nv):
                    ang = -1.35 + 2.70 * (iv / (nv - 1))
                    radial = f_out * math.cos(ang) + f_side * math.sin(ang)
                    keel = 2.8 * g * (max(0.0, math.cos(ang)) ** 2.4)
                    strata = 1.2 * math.tanh(3.0 * math.sin((frac * 2.2 + ang * 0.6) * math.pi))
                    th = 3.6 * g * (0.55 + 0.45 * max(0.0, math.cos(ang)))
                    rt.append(c_pt + radial * (r_env + th + keel + strata))
                    rb.append(c_pt + radial * (r_env - 1.2))
                tg.append(rt)
                bg.append(rb)
            add_solid_grid_slab(bm_fem_pl, tg, bg)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Femur_Armor_{side}", bm_fem_pl, mats["limestone"], b_fem, arm, col))

            # --- B. Tibia: articulated chitin knee bellows + muscular lower leg + TIGHT HUGGING layered shin greave ---
            bm_tib_ch = bmesh.new()
            # Articulated multi-ring knee joint (NO smooth toy sphere!)
            add_segmented_joint(bm_tib_ch, knee, f_dir, t_dir, 9.8 * g, n_rings=3)
            t_pts = [knee + (ankle - knee) * t for t in (0.06, 0.30, 0.64, 0.94)]
            t_rads = [
                (9.2 * g, 9.2 * g),
                (10.8 * g, 11.4 * g),
                (10.4 * g, 10.8 * g),
                (8.8 * g, 9.0 * g),
            ]
            add_tube_path(
                bm_tib_ch,
                t_pts,
                t_rads,
                n_seg=18,
                shape_fn=lambda t, a, dy, dz: (dy * (1.0 + 0.05 * math.cos(4 * a)), dz * (1.0 + 0.06 * math.cos(3 * a))),
            )
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Tibia_Chitin_{side}", bm_tib_ch, mats["chitin_dark"], b_tib, arm, col))

            # Two closely hugging layered limestone shin greave slabs (NO standing-off lampshade!)
            bm_tib_pl = bmesh.new()
            t_out = V(0.55 if leg_name == "front" else (-0.45 if leg_name == "rear" else 0.15), sgn * 0.85, 0.25)
            t_out = t_out - t_dir * np.dot(t_out, t_dir)
            t_out /= np.linalg.norm(t_out)
            t_side = np.cross(t_dir, t_out)

            # Layer 1 (upper knee-guard plate overlapping top of main shin slab)
            # Layer 2 (main thick furrowed shin greave tightly contoured to the tibia, tapering cleanly above ankle)
            for layer_idx, (u0, u1, r_pad, th_mul, crest_mul) in enumerate(
                [
                    (0.06, 0.44, 1.4, 1.05, 1.15),  # Upper stepped knee-cap armor plate
                    (0.28, 0.88, 0.4, 1.15, 1.25),  # Main closely-hugging furrowed shin greave
                ]
            ):
                nu, nv = 12, 15
                tg, bg = [], []
                for iu in range(nu):
                    frac = iu / (nu - 1)
                    u = u0 + (u1 - u0) * frac
                    c_pt = knee + t_dir * (u * t_len)
                    # Closely follows real muscular tibia profile (slight muscular calf swell, NO wide bell flare!)
                    r_tibia = (10.4 + 1.0 * math.sin(u * math.pi) - 0.9 * (u ** 1.6)) * g + r_pad * g
                    rt, rb = [], []
                    for iv in range(nv):
                        ang = -1.72 + 3.44 * (iv / (nv - 1))
                        radial = t_out * math.cos(ang) + t_side * math.sin(ang)
                        # Sculpted limestone vertical flutes + chiseled central ridge crest
                        crest = 3.4 * g * crest_mul * (max(0.0, math.cos(ang)) ** 2.4) * (0.7 + 0.35 * math.sin(frac * math.pi))
                        flutes = 1.4 * g * math.tanh(2.4 * math.cos(ang * 3.5 + layer_idx * 0.8))
                        # Pointed armored knee-lip at top, broken asymmetric stepped notch at bottom hem
                        lip_top = -5.2 * (max(0.0, math.cos(ang)) ** 2.0) * ((1.0 - frac) ** 2.0)
                        lip_bot = (3.8 * math.cos(ang * 2.2) - 2.2 * math.sin(ang * 3.4 + layer_idx)) * (frac ** 2.0)
                        th = 3.8 * g * th_mul * (0.55 + 0.45 * max(0.0, math.cos(ang)))
                        pt_c = c_pt + t_dir * (lip_top + lip_bot)
                        rt.append(pt_c + radial * (r_tibia + th + crest + flutes))
                        rb.append(pt_c + radial * (r_tibia - 1.2))
                    tg.append(rt)
                    bg.append(rb)
                add_solid_grid_slab(bm_tib_pl, tg, bg)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Shin_Cuff_{side}", bm_tib_pl, mats["limestone"], b_tib, arm, col))

            # --- C. Articulated Ankle, Massive Armored Foot Tarsus & Chunky Scaled 3-Toed Claws (Z_min = 0.05) ---
            toe_dir = cfg["toe"] * V(1.0, sgn, 1.0)
            toe_dir /= np.linalg.norm(toe_dir)

            bm_foot = bmesh.new()
            # Articulated dark chitin ankle joint bellows
            add_segmented_joint(bm_foot, ankle, t_dir, toe_dir, 8.2 * g, n_rings=2)
            # Heavy broad sculpted tarsus/foot dome with chitinous dorsal armor arch
            sole_c = ankle + toe_dir * (10.0 * f_sc)
            sole_c[2] = max(7.4, ankle[2] * 0.56)
            R_foot = frame_matrix_np(sole_c, toe_dir, V(0, 0, 1))[:3, :3]
            add_ellipsoid(
                bm_foot,
                sole_c,
                V(14.5 * f_sc, 15.2 * f_sc, 7.6 * f_sc),
                n_lat=10,
                n_lon=18,
                deform_fn=lambda p, phi, th: p * V(1.0, 1.0 + 0.07 * math.cos(th * 3.0), 0.85 if p[2] < 0 else 1.08),
                rot_mat=R_foot,
            )
            for v in bm_foot.verts:
                if v.co.z < 0.08:
                    v.co.z = 0.08
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Foot_{side}", bm_foot, mats["chitin_dark"], b_foo, arm, col))

            # Armored tarsus bridge shield capping the top of the foot pad
            bm_tars = bmesh.new()
            tars_c = sole_c + V(0.0, 0.0, 5.2 * f_sc)
            add_ellipsoid(
                bm_tars,
                tars_c,
                V(11.5 * f_sc, 13.5 * f_sc, 3.8 * f_sc),
                n_lat=8,
                n_lon=14,
                deform_fn=lambda p, phi, th: p * V(1.0, 1.0 + 0.08 * math.cos(th * 4.0), 1.0),
                rot_mat=R_foot,
            )
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Tarsus_Plate_{side}", bm_tars, mats["limestone"], b_foo, arm, col))

            # Three chunky, multi-segmented armored beetle toes with overlapping dorsal chitin plates + heavy curved claws!
            for ti in range(3):
                b_toe = f"{leg_name}_toe{ti}_{side}"
                t_head, t_tip = skel[b_toe][0], skel[b_toe][1]
                t_axis = t_tip - t_head
                t_axis[2] = 0.0
                t_axis /= np.linalg.norm(t_axis) + 1e-6

                h_pt = V(t_head[0], t_head[1], max(7.2, t_head[2]))
                m1_pt = h_pt * 0.65 + t_tip * 0.35
                m1_pt[2] = 6.4 * f_sc
                m2_pt = h_pt * 0.25 + t_tip * 0.75
                m2_pt[2] = 4.8 * f_sc
                c_pt = V(t_tip[0], t_tip[1], 3.2 * f_sc)
                tip_pt = t_tip + t_axis * (7.2 * f_sc)
                tip_pt[2] = 0.75

                w_mul = 1.18 if ti == 1 else 0.98

                # Dark chitin toe core + sharp heavy curved claw tip
                bm_toe = bmesh.new()
                pts_t = [h_pt, m1_pt, m2_pt, c_pt, tip_pt]
                rads_t = [
                    (5.6 * f_sc * w_mul, 5.4 * f_sc),
                    (5.8 * f_sc * w_mul, 5.2 * f_sc),
                    (5.0 * f_sc * w_mul, 4.4 * f_sc),
                    (3.8 * f_sc * w_mul, 3.0 * f_sc),
                    (1.3 * f_sc * w_mul, 0.75),
                ]
                add_tube_path(
                    bm_toe,
                    pts_t,
                    rads_t,
                    n_seg=12,
                    shape_fn=lambda t, a, dy, dz: (dy, dz * (0.72 if math.sin(a) < 0 else 1.15)),
                )
                for v in bm_toe.verts:
                    if v.co.z < 0.05:
                        v.co.z = 0.05
                objs.append(finish_mesh_object(f"Spucker_{leg_name}_Toe{ti}_{side}", bm_toe, mats["chitin_dark"], b_toe, arm, col))

                # 3 overlapping armored dorsal phalanx scales stepping down each toe into the claw collar (vorlage.webp!)
                bm_sc = bmesh.new()
                R_toe = frame_matrix_np(h_pt, t_axis, V(0, 0, 1))[:3, :3]
                for si, (pt_s, rx_s, ry_s, rz_s, z_off, pitch_s) in enumerate(
                    [
                        (h_pt * 0.72 + m1_pt * 0.28, 6.2 * f_sc, 5.6 * f_sc * w_mul, 3.4 * f_sc, 2.8 * f_sc, 0.14),
                        (m1_pt * 0.50 + m2_pt * 0.50, 5.8 * f_sc, 5.2 * f_sc * w_mul, 3.0 * f_sc, 2.4 * f_sc, 0.22),
                        (m2_pt * 0.45 + c_pt * 0.55, 5.0 * f_sc, 4.3 * f_sc * w_mul, 2.4 * f_sc, 1.8 * f_sc, 0.30),
                    ]
                ):
                    R_s = R_toe @ np.array(Euler((0.0, pitch_s, 0.0), "XYZ").to_matrix())
                    add_ellipsoid(
                        bm_sc,
                        pt_s + V(0.0, 0.0, z_off),
                        V(rx_s, ry_s, rz_s),
                        n_lat=7,
                        n_lon=12,
                        rot_mat=R_s,
                    )
                objs.append(finish_mesh_object(f"Spucker_{leg_name}_ToeScales{ti}_{side}", bm_sc, mats["horn"], b_toe, arm, col))

    return objs


# =============================================================================
# POSE EXTREMES (SPIT FRAME 24 + RUN STRIDE) & CLEARANCE VERIFICATION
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
    """Exact Spit Frame 24 peak pose: sac +43% inflated, wall-hugging valves retracted cleanly into throat wall."""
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
        # Local inner-wall pivot: valve folds flatten cleanly back into the recessed lateral gullet wall!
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
        co_w = co @ mat[:3, :3].T + mat[:3, 3]
        pts.append(co_w)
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
    _, _, wing_l_pts = eval_mesh_bbox([by_name["Spucker_Wing_Plates_l"]])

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
    _, _, wing_l_spit = eval_mesh_bbox([by_name["Spucker_Wing_Plates_l"]])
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
# STUDIO LIGHTING & PROOF RENDERING
# =============================================================================

def setup_studio(scene, samples=28):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.cycles.use_adaptive_sampling = True
    try:
        scene.cycles.use_denoising = True
    except Exception:
        pass
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass

    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.22, 0.23, 0.25, 1.0)
    bg.inputs["Strength"].default_value = 0.75

    bpy.ops.mesh.primitive_plane_add(size=1400.0, location=(0.0, 0.0, 0.0))
    floor = bpy.context.active_object
    floor.name = "Studio_Floor"
    fm = make_clay_material("Studio_Floor_Mat", (0.34, 0.35, 0.37), roughness=0.92, specular=0.08)
    floor.data.materials.append(fm)

    lights = [
        ("Key_Light", (280, -240, 340), (0, 0, 70), 380.0, 4200000.0, (1.0, 0.97, 0.93)),
        ("Fill_Light", (160, 320, 210), (0, 0, 65), 440.0, 1400000.0, (0.86, 0.92, 1.0)),
        ("Rim_Light", (-310, 140, 260), (20, 0, 80), 300.0, 2400000.0, (0.95, 0.97, 1.0)),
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


def aim_camera(cam, loc, target, lens=55.0, ortho=False, ortho_scale=320.0):
    cam.location = Vector(loc)
    cam.rotation_euler = (Vector(target) - cam.location).to_track_quat("-Z", "Y").to_euler()
    if ortho:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = "PERSP"
        cam.data.lens = lens


def render_proof(scene, path_png, res_x=1600, res_y=1150):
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
    parser.add_argument("--shots", choices=["all", "fast"], default="all")
    args = parser.parse_args(argv)

    os.makedirs(args.out_local, exist_ok=True)
    os.makedirs(args.out_repo, exist_ok=True)

    scene = reset_scene()
    skel = build_skeleton_spec()
    arm = create_armature(skel)
    mats = create_materials()
    col = scene.collection

    objs = []
    objs += build_torso_and_sockets(skel, mats, arm, col)
    objs += build_layered_wings(skel, mats, arm, col)
    objs += build_head_muzzle_sac_feelers(skel, mats, arm, col)
    objs += build_six_armored_legs(skel, mats, arm, col)

    report = verify_geometry_and_clearances(arm, skel, objs)
    print("BLOCKMODELL_REPORT", json.dumps(report, indent=2))
    with open(os.path.join(args.out_local, "blockmodell_report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)

    cam, _ = setup_studio(scene, samples=24 if args.shots == "fast" else 36)

    blend_path = os.path.join(args.out_local, "spucker_blockmodell.blend")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(blend_path))

    all_rest_shots = [
        ("01-vorn-grau", (460, 0, 88), (15, 0, 74), dict(ortho=True, ortho_scale=325.0), (1600, 1200)),
        ("02-seite-grau", (8, -500, 86), (4, 0, 76), dict(ortho=True, ortho_scale=355.0), (1600, 1100)),
        ("03-hinten-grau", (-460, 0, 92), (0, 0, 74), dict(ortho=True, ortho_scale=325.0), (1600, 1200)),
        ("04-oben-grau", (4, 0, 560), (4, 0, 40), dict(ortho=True, ortho_scale=385.0), (1600, 1200)),
        ("05-dreiviertel-grau", (345, -305, 195), (14, 0, 72), dict(lens=50.0), (1600, 1150)),
        ("06-nah-kopf-kehlsack", (235, -155, 148), (62, 2, 102), dict(lens=58.0), (1600, 1150)),
    ]
    fast_keep = {"02-seite-grau", "04-oben-grau", "05-dreiviertel-grau", "06-nah-kopf-kehlsack"}

    reset_pose(arm)
    for stem, loc, tgt, cam_kw, (rx, ry) in all_rest_shots:
        if args.shots == "fast" and stem not in fast_keep:
            continue
        aim_camera(cam, loc, tgt, **cam_kw)
        render_proof(scene, os.path.join(args.out_local, f"{stem}.png"), rx, ry)

    # Spit Frame 24 peak (always rendered in both fast and all modes)
    pose_spit_peak(arm, skel)
    aim_camera(cam, (265, -200, 142), (56, 0, 94), lens=54.0)
    render_proof(scene, os.path.join(args.out_local, "07-kehlsack-spit-extrem.png"), 1600, 1150)

    if args.shots == "all":
        pose_run_stride_extreme(arm, skel)
        aim_camera(cam, (6, -515, 115), (4, 0, 70), lens=48.0)
        render_proof(scene, os.path.join(args.out_local, "08-lauf-extrem-abstand.png"), 1600, 1100)

        reset_pose(arm)
        wire_mat = make_wire_material()
        saved_mats = []
        for o in objs:
            saved_mats.append((o, list(o.data.materials)))
            o.data.materials.clear()
            o.data.materials.append(wire_mat)
        aim_camera(cam, (345, -305, 195), (14, 0, 72), lens=50.0)
        render_proof(scene, os.path.join(args.out_local, "09-gitternetz.png"), 1600, 1150)
        for o, ml in saved_mats:
            o.data.materials.clear()
            for m in ml:
                o.data.materials.append(m)

    print("RENDER_DONE")


if __name__ == "__main__":
    main()
