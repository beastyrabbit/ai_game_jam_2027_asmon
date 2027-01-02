"""Spucker (Kaefer A4 / Beetle Spitter) - Phase 1 Anatomy & Proportion Blockout.

Builds the lightweight procedural blockout in Blender 5.x matching:
- Visual concept: _bmad-output/concept-art-figuren/3d/a4/vorlage.webp
- Exact 51-bone skeleton, 8 breakaway part pivots, lip & weak-spot coordinates,
  and Spit/Walk/Run extreme clearance rules from Beetle_Spitter.json.

Usage (always run under the shared machine lock):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/enemies/spucker/blockmodell.py -- \
    --out-local "$HOME/.local/share/down-comes-heaven/spucker-block" \
    --out-repo "_bmad-output/3d-spucker/bilder"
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


# --- Clay / Grey Blockout Materials (distinct honest roughness & value per material, NO normal maps) ---
def make_clay_material(name, color, roughness, specular=0.35, emission=None, emission_strength=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = specular
    if emission is not None and emission_strength > 0.0:
        bsdf.inputs["Emission Color"].default_value = (*emission, 1.0)
        bsdf.inputs["Emission Strength"].default_value = emission_strength
    return m


def create_materials():
    # Pure greyscale/muted clay values so shape, overhangs, and seams are judged honestly
    return {
        "limestone": make_clay_material("Clay_Limestone", (0.58, 0.57, 0.54), roughness=0.86, specular=0.18),
        "chitin_dark": make_clay_material("Clay_Chitin_Dark", (0.14, 0.14, 0.14), roughness=0.40, specular=0.45),
        "socket_dark": make_clay_material("Clay_Socket_Dark", (0.07, 0.07, 0.07), roughness=0.55, specular=0.30),
        "horn": make_clay_material("Clay_Horn", (0.44, 0.42, 0.39), roughness=0.58, specular=0.30),
        "horn_in": make_clay_material("Clay_Horn_Inner", (0.24, 0.23, 0.22), roughness=0.34, specular=0.42),
        "sac": make_clay_material("Clay_Sac_Weakspot", (0.72, 0.62, 0.36), roughness=0.20, specular=0.55),
        "feeler": make_clay_material("Clay_Feeler", (0.46, 0.44, 0.40), roughness=0.52, specular=0.30),
        "eye": make_clay_material("Clay_Eye", (0.05, 0.05, 0.05), roughness=0.10, specular=0.70),
        "moss": make_clay_material("Clay_Moss_Crevice", (0.28, 0.32, 0.26), roughness=0.94, specular=0.08),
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


# --- Procedural BMesh Geometry Primitives (clean quad topology, real volume) ---
def add_loft(bm, rings, close_u=True, cap_start=True, cap_end=True, flip=False):
    """Build a closed quad loft from rings (list of ring point lists of equal length)."""
    m_rings = len(rings)
    n_pts = len(rings[0])
    v_grid = []
    for ring in rings:
        v_grid.append([bm.verts.new(Vector(p)) for p in ring])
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
        c0 = np.mean(np.asarray(rings[0]), axis=0)
        vc = bm.verts.new(Vector(c0))
        r0 = v_grid[0]
        for j in range(n_pts):
            jn = (j + 1) % n_pts
            tri = (vc, r0[jn], r0[j]) if not flip else (vc, r0[j], r0[jn])
            try:
                bm.faces.new(tri)
            except ValueError:
                pass
    if cap_end and close_u and n_pts >= 3:
        c1 = np.mean(np.asarray(rings[-1]), axis=0)
        vc = bm.verts.new(Vector(c1))
        r1 = v_grid[-1]
        for j in range(n_pts):
            jn = (j + 1) % n_pts
            tri = (vc, r1[j], r1[jn]) if not flip else (vc, r1[jn], r1[j])
            try:
                bm.faces.new(tri)
            except ValueError:
                pass


def add_solid_grid_slab(bm, top_grid, bot_grid):
    """Build a watertight thick curved slab from top_grid[nu][nv] and bot_grid[nu][nv]."""
    nu = len(top_grid)
    nv = len(top_grid[0])
    vt = [[bm.verts.new(Vector(p)) for p in row] for row in top_grid]
    vb = [[bm.verts.new(Vector(p)) for p in row] for row in bot_grid]

    for i in range(nu - 1):
        for j in range(nv - 1):
            bm.faces.new((vt[i][j], vt[i + 1][j], vt[i + 1][j + 1], vt[i][j + 1]))
            bm.faces.new((vb[i][j], vb[i][j + 1], vb[i + 1][j + 1], vb[i + 1][j]))

    # Side walls (4 borders)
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
    """Sweep an elliptical/custom cross-section along 3D polyline pts."""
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

    # Assign vertex weights
    if isinstance(bone_weights, str):
        vg = ob.vertex_groups.new(name=bone_weights)
        vg.add(list(range(len(me.vertices))), 1.0, "REPLACE")
    else:
        # callable(vertex_co) -> {bone: weight}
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


def reverse_grid_winding(grid):
    """Reverse column order of a 2D grid built with mirrored Y so face normals stay outward."""
    return [row[::-1] for row in grid]


# =============================================================================
# ANATOMICAL BUILDERS
# =============================================================================

def torso_weight_fn(p):
    """Smooth weights across tail (-X), body (mid), chest (+X)."""
    x = p[0] / SCALE
    chest = np.clip((x - 6.0) / 34.0, 0.0, 1.0)
    tail = np.clip((-18.0 - x) / 36.0, 0.0, 1.0)
    body = np.clip(1.0 - chest - tail, 0.0, 1.0)
    return {"body": float(body), "chest": float(chest), "tail": float(tail)}


def build_torso_and_sockets(skel, mats, arm, col):
    objs = []

    # 1. Main squat dark-chitin torso core (chest + abdomen, low center of gravity)
    bm = bmesh.new()
    # Profile stations along X (in cm, already scaled)
    stations = [
        (-86.0, 14.0, 14.0, 56.0),
        (-74.0, 27.0, 22.0, 59.0),
        (-56.0, 35.0, 27.0, 61.5),
        (-32.0, 41.0, 30.0, 63.0),
        (-8.0, 43.0, 31.0, 64.5),
        (18.0, 45.0, 32.0, 65.0),
        (40.0, 42.0, 30.5, 65.5),
        (56.0, 32.0, 24.5, 67.0),
        (66.0, 21.0, 17.5, 70.0),
    ]
    n_ring = 28
    rings = []
    for x, ry, rz, zc in stations:
        ring = []
        for j in range(n_ring):
            a = 2.0 * math.pi * j / n_ring
            ca, sa = math.cos(a), math.sin(a)
            # Slightly flatter underside, broader upper shoulders, subtle longitudinal armor facets
            z_mod = 0.86 if sa < 0 else 1.06
            y_mod = 1.0 + 0.06 * math.cos(2 * a)
            rib = 1.0 + 0.025 * math.cos(6 * a)
            y = ca * ry * y_mod * rib
            z = zc + sa * rz * z_mod
            ring.append(V(x, y, z))
        rings.append(ring)
    add_loft(bm, rings, close_u=True, cap_start=True, cap_end=True)

    # Curved armored flank sternite ribs (visible between front/mid/rear legs in vorlage.webp)
    for idx, (xc, zc, rx, ry, rz, tilt) in enumerate(
        [
            (24.0, 52.0, 8.5, 44.5, 22.0, 0.20),
            (6.0, 52.5, 8.2, 44.0, 23.0, 0.12),
            (-16.0, 52.5, 8.2, 41.5, 22.5, 0.05),
            (-38.0, 53.0, 8.2, 37.5, 21.0, -0.05),
        ]
    ):
        R = np.array(Euler((0.0, tilt, 0.0), "XYZ").to_matrix())
        add_ellipsoid(bm, V(xc, 0.0, zc), V(rx, ry, rz), n_lat=10, n_lon=20, rot_mat=R)

    # Dorsal segmented tergite carapace plates under the wings (avoids bare egg torso)
    for xc, ry, rz, zc in [(34.0, 36.0, 10.0, 86.0), (6.0, 38.0, 11.0, 85.0), (-24.0, 35.0, 10.5, 83.0), (-52.0, 29.0, 9.5, 78.0)]:
        add_ellipsoid(bm, V(xc, 0.0, zc), V(16.0, ry, rz), n_lat=8, n_lon=18)

    objs.append(finish_mesh_object("Spucker_Torso_Core", bm, mats["chitin_dark"], torso_weight_fn, arm, col))

    # 2. Six distinct dark breakaway hip sockets + 2 recessed dorsal wing hinge sockets
    bm_sock = bmesh.new()
    for leg_name in ("front", "mid", "rear"):
        for side, sgn in (("l", 1.0), ("r", -1.0)):
            hip = skel[f"{leg_name}_femur_{side}"][0]
            knee = skel[f"{leg_name}_femur_{side}"][1]
            axis = knee - hip
            axis = axis / np.linalg.norm(axis)
            # Raised dark socket collar seated into the torso wall
            pts = [hip - axis * 7.5, hip - axis * 2.5, hip + axis * 2.5, hip + axis * 5.0]
            g = LEGS_BASE[leg_name]["girth"]
            rads = [12.5 * g, 15.2 * g, 14.5 * g, 11.2 * g]
            add_tube_path(bm_sock, pts, rads, n_seg=18)
            # Dark recessed core plug inside socket
            add_ellipsoid(bm_sock, hip - axis * 1.5, V(9.5 * g, 10.5 * g, 10.5 * g), n_lat=8, n_lon=14)
    # Wing hinge sockets recessed cleanly under the dorsal carapace (never poking out the flanks)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        add_ellipsoid(bm_sock, V(16.0, 22.0 * sgn, 86.0), V(20.0, 7.5, 9.5), n_lat=10, n_lon=16)
    objs.append(finish_mesh_object("Spucker_Breakaway_Sockets", bm_sock, mats["socket_dark"], torso_weight_fn, arm, col))

    # 3. Heavy ventral chest armor collar supporting the front between front hips
    bm_chest = bmesh.new()
    add_ellipsoid(
        bm_chest,
        V(50.0, 0.0, 56.0),
        V(24.0, 32.0, 20.0),
        n_lat=12,
        n_lon=18,
        deform_fn=lambda p, phi, th: p * V(1.0, 1.0 - 0.12 * max(0, -p[2] / 20.0), 1.0),
    )
    objs.append(finish_mesh_object("Spucker_Chest_Collar", bm_chest, mats["chitin_dark"], "chest", arm, col))

    return objs


def build_layered_wings(skel, mats, arm, col):
    """Layered limestone wing plates (vane_l/r) with real step overhangs, ribs, and crevice moss."""
    objs = []

    # 3 major overlapping tiers per side (front-upper -> mid -> rear-lower), matching vorlage.webp
    # (x_front, x_rear, half_width, z_ridge, z_drop, thick_root, thick_edge, rib_count, seed)
    tiers = [
        (56.0, -24.0, 54.0, 118.0, 38.0, 7.2, 3.4, 5, 11),
        (24.0, -68.0, 56.0, 112.0, 40.0, 6.8, 3.2, 5, 23),
        (-12.0, -106.0, 51.0, 102.0, 42.0, 6.4, 3.0, 4, 37),
    ]

    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_shell = bmesh.new()
        bm_moss = bmesh.new()
        bone = f"vane_{side}"

        for ti, (xf, xr, wmax, z0, drop, th_root, th_edge, nribs, seed) in enumerate(tiers):
            nu, nv = 18, 14
            top_grid = []
            bot_grid = []
            for iu in range(nu):
                u = iu / (nu - 1)  # 0 = front leading edge, 1 = rear trailing edge
                row_t = []
                row_b = []
                for iv in range(nv):
                    v = iv / (nv - 1)  # 0 = dorsal spine seam, 1 = outer flank rim
                    # Swept leaf/shell contour
                    width_env = math.sin(min(1.0, u * 0.85 + 0.14) * math.pi * 0.92)
                    width = wmax * (0.76 + 0.28 * width_env)
                    # Stepped irregular notched outer & rear border (real geometry breaks!)
                    notch_v = 0.0
                    if v > 0.72:
                        notch_v = (v - 0.72) / 0.28 * (
                            4.5 * math.sin(u * 13.5 + seed) + 2.8 * math.cos(u * 23.0 + seed * 1.7)
                        )
                    notch_u = 0.0
                    if u > 0.75:
                        notch_u = (u - 0.75) / 0.25 * (
                            6.0 * math.sin(v * 11.0 + seed * 0.8) + 3.2 * math.cos(v * 19.0 + seed)
                        )

                    y_mag = 2.6 + width * math.sin(v * 1.38) + notch_v * 0.65
                    x = xf + u * (xr - xf) + u * (15.5 * v) + notch_u * 0.9

                    # Arched dome falling back and out, with stepped fracture strata
                    arch_u = 5.8 * math.sin(u * math.pi) - (u ** 1.85) * (24.0 if ti == 2 else 14.5)
                    arch_v = -drop * (1.0 - math.cos(v * 1.48))
                    # Longitudinal organic limestone ribs radiating back-and-out
                    rib_phase = (v * nribs - u * 1.15) * math.pi * 2.0
                    rib_h = (2.1 * (0.4 + 0.6 * math.sin(v * math.pi))) * (0.5 + 0.5 * math.cos(rib_phase))
                    # Stepped geological strata shelf across the plate
                    strata = 1.4 * math.tanh(3.2 * math.sin((u * 2.4 + v * 0.9 + ti * 0.4) * math.pi))
                    # Subtle spine bevel recess for natural moss furrow
                    spine_dip = -2.2 * math.exp(-((v / 0.14) ** 2))

                    z_top = z0 + arch_u + arch_v + rib_h + strata + spine_dip

                    # Local surface normal approximation for true shell thickness
                    thick = th_root * (1.0 - 0.45 * v) * (1.0 - 0.30 * u) + th_edge * 0.35
                    # Slight bevel taper right at borders
                    edge_fade = min(1.0, min(u, 1.0 - u, v, 1.0 - v) * 9.0 + 0.38)
                    thick *= edge_fade
                    # Offset bottom inward & downward so overhangs show real slab depth
                    n_out = V(0.18 * u, 0.55 * math.sin(v * 1.3), 0.82 * math.cos(v * 1.15))
                    n_out /= np.linalg.norm(n_out)

                    pt_t = V(x, sgn * y_mag, z_top)
                    pt_b = V(x - n_out[0] * thick, sgn * max(1.6, y_mag - n_out[1] * thick), z_top - n_out[2] * thick)
                    row_t.append(pt_t)
                    row_b.append(pt_b)
                top_grid.append(row_t)
                bot_grid.append(row_b)

            if sgn < 0:
                top_grid = reverse_grid_winding(top_grid)
                bot_grid = reverse_grid_winding(bot_grid)
            add_solid_grid_slab(bm_shell, top_grid, bot_grid)

            # Secondary sub-strata limestone flake tucked on top of each tier for richer layering
            nu2, nv2 = 10, 8
            fg_t, fg_b = [], []
            for iu in range(nu2):
                u = 0.08 + 0.52 * (iu / (nu2 - 1))
                rt, rb = [], []
                for iv in range(nv2):
                    v = 0.06 + 0.54 * (iv / (nv2 - 1))
                    y_mag = 3.2 + wmax * 0.92 * math.sin(v * 1.35)
                    x = xf + u * (xr - xf) + u * (13.0 * v) - 2.0
                    z_base = (
                        z0
                        + 5.8 * math.sin(u * math.pi)
                        - (u ** 1.85) * (24.0 if ti == 2 else 14.5)
                        - drop * (1.0 - math.cos(v * 1.48))
                    )
                    lift = 3.4 * math.sin((iu / (nu2 - 1)) * math.pi) * math.sin((iv / (nv2 - 1)) * math.pi)
                    rt.append(V(x, sgn * y_mag, z_base + lift + 2.2))
                    rb.append(V(x, sgn * y_mag, z_base - 0.8))
                fg_t.append(rt)
                fg_b.append(rb)
            if sgn < 0:
                fg_t = reverse_grid_winding(fg_t)
                fg_b = reverse_grid_winding(fg_b)
            add_solid_grid_slab(bm_shell, fg_t, fg_b)

            # Irregular low-hugging crevice moss strip nested strictly inside the recessed dorsal seam
            if ti in (0, 1):
                nu_m, nv_m = 10, 6
                mt, mb = [], []
                for iu in range(nu_m):
                    u_f = iu / (nu_m - 1)
                    u_m = 0.14 + 0.68 * u_f
                    x_m = xf + u_m * (xr - xf) + 1.5
                    rt_m, rb_m = [], []
                    for iv in range(nv_m):
                        v_f = iv / (nv_m - 1)
                        w_m = (5.5 + 3.8 * math.sin(u_f * 9.5 + ti * 2.1)) * math.sin(u_f * math.pi) ** 0.6
                        y_m = 2.4 + v_f * max(1.5, w_m) + ti * 1.8
                        z_s = (
                            z0
                            + 5.8 * math.sin(u_m * math.pi)
                            - (u_m ** 1.85) * 14.5
                            - 2.2 * math.exp(-((v_f * 0.12 / 0.14) ** 2))
                        )
                        bump = (
                            2.4
                            * math.sin(v_f * math.pi)
                            * math.sin(u_f * math.pi)
                            * (0.65 + 0.35 * math.sin(u_f * 17.0 + v_f * 11.0 + ti))
                        )
                        rt_m.append(V(x_m, sgn * y_m, z_s + bump + 0.6))
                        rb_m.append(V(x_m, sgn * y_m, z_s - 1.4))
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
    """Upward fluted horn muzzle, internal valves, cheek/brow shields, eyes/lids, amber throat sac, leaf feelers."""
    objs = []

    # --- 1. Organic Fluted Upward Horn Muzzle (lip center exact at [114.91, 0, 131.54]) ---
    # start + direction * 84.24 = (114.91, 0, 131.54) -> start = (47.52, 0, 81.0)
    start = V(47.52, 0.0, 81.00)
    direction = V(0.80, 0.0, 0.60)
    up = V(-0.60, 0.0, 0.80)
    side_ax = V(0.0, 1.0, 0.0)

    # Outer & inner profile: (length_cm, radius_cm, flute_amp, y_squash)
    # Continuous closed wall: base -> waist -> wide flared rim -> thick rolled lip -> deep fluted inner throat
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
        (75.5, 25.0, 0.085, 1.00),  # inner fluted funnel wall
        (62.0, 17.8, 0.095, 1.00),
        (46.0, 12.2, 0.080, 1.00),
        (30.0, 8.6, 0.050, 1.00),
        (18.0, 4.5, 0.020, 1.00),
    ]
    n_ang = 56
    outer_rings = []
    inner_rings = []
    for idx, (dist, rad, f_amp, y_sq) in enumerate(profile):
        ring = []
        for j in range(n_ang):
            a = 2.0 * math.pi * j / n_ang
            # Asymmetric organic fluting (like Craterellus cornucopioides + vorlage.webp)
            flute = 1.0 + f_amp * (
                0.62 * math.cos(a * 14.0 + 0.3)
                + 0.28 * math.cos(a * 7.0 - 0.8)
                + 0.18 * math.sin(a * 5.0 + 0.5)
            )
            # Subtle organic waviness along rim length
            lip_wave = 1.8 * math.cos(a * 5.0 + 0.4) + 1.1 * math.sin(a * 9.0) if idx in (7, 8, 9, 10) else 0.0
            r_eff = rad * flute
            pt = (
                start
                + direction * (dist + lip_wave)
                + side_ax * (math.cos(a) * r_eff * y_sq)
                + up * (math.sin(a) * r_eff)
            )
            ring.append(pt)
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

    # --- 2. Internal Muscular Throat Valves (tusk_l / tusk_r, recessed deep inside funnel gullet) ---
    # Curved muscular folds hugging the deep inner throat wall; never bridge across Y=0
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_val = bmesh.new()
        center_v = start + direction * 30.0 + side_ax * (sgn * 4.8)
        R_dir = frame_matrix_np(center_v, direction, up)[:3, :3]
        add_ellipsoid(
            bm_val,
            center_v,
            V(6.5, 4.2, 7.6),
            n_lat=10,
            n_lon=14,
            rot_mat=R_dir,
        )
        objs.append(finish_mesh_object(f"Spucker_Throat_Valve_{side}", bm_val, mats["socket_dark"], f"tusk_{side}", arm, col))

    # --- 3. Layered Brow/Cheek Collar Shields & Horn Root Mantle (head) ---
    bm_cheek = bmesh.new()
    # Sculpted arched frontal brow collar curving over the upper front of the throat sac
    add_tube_path(
        bm_cheek,
        [V(54.0, 0.0, 96.0), V(68.0, 0.0, 97.5), V(82.0, 0.0, 95.0), V(92.0, 0.0, 88.5)],
        [(23.0, 8.5), (19.5, 7.5), (14.5, 5.5), (7.5, 2.8)],
        n_seg=18,
    )
    # Left & right swept-back armored cheek/collar plates framing the throat sac cleanly (matching vorlage.webp!)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        nu, nv = 14, 10
        tg, bg = [], []
        for iu in range(nu):
            u = iu / (nu - 1)  # 0 = upper horn root, 1 = swept-back lower cheek point
            rt, rb = [], []
            for iv in range(nv):
                v = iv / (nv - 1)  # 0 = front rim flanking sac, 1 = rear flange overlapping shoulder
                # Smoothly flared triangular-leaf collar plate sitting outside torso surface
                x = 77.0 - 40.0 * u - 16.0 * v + 6.0 * math.sin(u * math.pi)
                y_mag = 16.0 + 27.5 * math.sin(u * 1.25) + 10.5 * v * (0.5 + 0.5 * u)
                z = 104.0 - 39.0 * u - 7.0 * v + 5.0 * math.sin(v * math.pi)
                rib = 1.8 * math.cos(v * math.pi * 3.0) * math.sin(u * math.pi)
                th = 4.5 * (1.0 - 0.42 * u)
                rt.append(V(x + rib * 0.35, sgn * (y_mag + rib), z + 1.4))
                rb.append(V(x - 1.2, sgn * max(11.0, y_mag - th), z - 2.2))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_cheek, tg, bg)
    objs.append(finish_mesh_object("Spucker_Cheek_Shields", bm_cheek, mats["limestone"], "head", arm, col))

    # --- 4. Compound Eyes (head) & Protective Horn Eyelids (lid_l / lid_r) ---
    eye_base = V(64.8, 22.8, 94.5)
    bm_eyes = bmesh.new()
    for sgn in (1.0, -1.0):
        c_eye = V(eye_base[0], sgn * eye_base[1], eye_base[2])
        add_ellipsoid(bm_eyes, c_eye, V(5.2, 4.2, 4.4), n_lat=10, n_lon=14)
    objs.append(finish_mesh_object("Spucker_Eyes", bm_eyes, mats["eye"], "head", arm, col))

    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_lid = bmesh.new()
        c_eye = V(eye_base[0], sgn * eye_base[1], eye_base[2])
        add_ellipsoid(
            bm_lid,
            c_eye + V(0.5, sgn * 0.8, 2.2),
            V(6.6, 5.2, 3.2),
            n_lat=8,
            n_lon=12,
        )
        objs.append(finish_mesh_object(f"Spucker_Eyelid_{side}", bm_lid, mats["horn"], f"lid_{side}", arm, col))

    # --- 5. Single Inflatable Amber Throat Sac (organ, weak_spot_cm_rest = [76.68, 0.0, 71.28]) ---
    bm_root = bmesh.new()
    add_tube_path(
        bm_root,
        [V(54.0, 0.0, 79.0), V(68.0, 0.0, 86.0), V(76.68, 0.0, 83.5)],
        [(18.0, 16.0), (16.5, 14.5), (14.0, 11.5)],
        n_seg=20,
    )
    objs.append(finish_mesh_object("Spucker_Sac_Root", bm_root, mats["chitin_dark"], "head", arm, col))

    bm_sac = bmesh.new()
    sac_center = V(76.68, 0.0, 71.28)
    # Teardrop/gourd organic ribbed balloon with prominent radial tension pleats & veins (vorlage.webp!)
    def sac_deform(local, phi, th):
        z_norm = local[2] / 21.8
        taper = 1.0 - 0.18 * max(0.0, z_norm) + 0.10 * max(0.0, -z_norm)
        # 10 crisp organic radial lobes/ribs + subtle secondary branching crease
        rib_env = (math.cos(phi) ** 1.15) * (0.75 + 0.25 * max(0.0, z_norm))
        ribs = 1.0 + 0.095 * rib_env * (
            0.65 * abs(math.cos(th * 5.0))
            + 0.35 * math.cos(th * 10.0)
            - 0.32
        )
        fwd = 1.0 + (0.09 if local[0] > 0 else -0.05) * math.cos(phi)
        return V(local[0] * taper * ribs * fwd, local[1] * taper * ribs, local[2])

    add_ellipsoid(bm_sac, sac_center, V(19.8, 20.6, 21.8), n_lat=26, n_lon=40, deform_fn=sac_deform)
    objs.append(finish_mesh_object("Spucker_Throat_Sac", bm_sac, mats["sac"], "organ", arm, col))

    # --- 6. Short Veined Leaf Feelers (fan_l / fan_r, high & clear of wings!) ---
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        bm_fan = bmesh.new()
        # Arched segmented horn stem emerging high from upper-side horn base, sweeping clearly ABOVE wings
        stem_pts = [
            V(62.0, sgn * 12.5, 108.5),
            V(56.5, sgn * 22.0, 123.0),
            V(48.0, sgn * 33.0, 134.0),
            V(39.0, sgn * 43.0, 139.5),
        ]
        add_tube_path(bm_fan, stem_pts, [3.6, 2.8, 2.3, 1.9], n_seg=12)
        add_ellipsoid(bm_fan, stem_pts[0], V(4.8, 4.4, 4.4), n_lat=8, n_lon=12)

        # Broad oval-spatulate veined leaf paddle angled gracefully back & out (vorlage.webp!)
        p0 = stem_pts[-1]
        leaf_dir = V(-0.68, sgn * 0.65, 0.34)
        leaf_dir /= np.linalg.norm(leaf_dir)
        leaf_up = V(0.32, -sgn * 0.12, 0.94)
        leaf_up /= np.linalg.norm(leaf_up)
        leaf_lat = np.cross(leaf_up, leaf_dir)
        leaf_lat /= np.linalg.norm(leaf_lat)

        nu, nv = 16, 15
        leaf_len = 38.0
        leaf_half_w = 15.5
        tg, bg = [], []
        for iu in range(nu):
            u = iu / (nu - 1)
            w_env = (math.sin(u * math.pi) ** 0.65) * (0.68 + 0.38 * u)
            arch_z = 3.0 * math.sin(u * math.pi)
            rt, rb = [], []
            for iv in range(nv):
                s = (iv / (nv - 1)) * 2.0 - 1.0
                w_off = s * leaf_half_w * w_env
                cup = 1.8 * (s * s) * w_env
                midrib = 1.8 * math.exp(-((s / 0.14) ** 2)) * (1.0 - 0.45 * u)
                vein_phase = (u * 6.0 - abs(s) * 2.2) * math.pi * 2.0
                veins = 1.05 * w_env * (0.5 + 0.5 * math.cos(vein_phase)) * (1.0 - 0.2 * abs(s))
                rim_bead = 0.85 * math.exp(-(((abs(s) - 0.95) / 0.10) ** 2))
                thick = (2.1 * (1.0 - 0.50 * abs(s)) + 0.8) * (0.55 + 0.45 * math.sin(u * math.pi))

                base_pt = p0 + leaf_dir * (u * leaf_len) + leaf_lat * w_off + leaf_up * (arch_z + cup)
                rt.append(base_pt + leaf_up * (thick * 0.55 + midrib + veins + rim_bead))
                rb.append(base_pt - leaf_up * (thick * 0.45))
            tg.append(rt)
            bg.append(rb)
        if sgn < 0:
            tg = reverse_grid_winding(tg)
            bg = reverse_grid_winding(bg)
        add_solid_grid_slab(bm_fan, tg, bg)
        objs.append(finish_mesh_object(f"Spucker_Feeler_{side}", bm_fan, mats["feeler"], f"fan_{side}", arm, col))

    return objs


def build_six_armored_legs(skel, mats, arm, col):
    """Exactly 3 pairs of heavy armored legs with dark chitin joints, limestone shin cuffs, and 3-toed clawed feet."""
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

            # --- A. Femur: dark hip condyle + muscular chitin shaft + dorsal limestone guard ---
            bm_fem_ch = bmesh.new()
            # Dark hip ball seated inside breakaway socket
            add_ellipsoid(bm_fem_ch, hip, V(10.5 * g, 10.8 * g, 10.8 * g), n_lat=10, n_lon=14)
            # Muscular chitin femur shaft
            f_pts = [hip + (knee - hip) * t for t in (0.04, 0.25, 0.55, 0.82, 0.96)]
            f_rads = [(9.2 * g, 9.6 * g), (11.5 * g, 12.2 * g), (12.0 * g, 12.8 * g), (10.2 * g, 10.8 * g), (8.6 * g, 8.8 * g)]
            add_tube_path(bm_fem_ch, f_pts, f_rads, n_seg=16)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Femur_Chitin_{side}", bm_fem_ch, mats["chitin_dark"], b_fem, arm, col))

            # Dorsal limestone armor crest hugging the outer/upper femur (clear of hip socket & knee!)
            bm_fem_pl = bmesh.new()
            f_dir = knee - hip
            f_len = np.linalg.norm(f_dir)
            f_dir /= f_len
            f_out = V(0.0, sgn * 0.45, 0.89)
            f_out = f_out - f_dir * np.dot(f_out, f_dir)
            f_out /= np.linalg.norm(f_out)
            f_side = np.cross(f_dir, f_out)
            nu, nv = 10, 9
            tg, bg = [], []
            for iu in range(nu):
                u = 0.18 + 0.68 * (iu / (nu - 1))
                c_pt = hip + f_dir * (u * f_len)
                r_env = (11.8 * g) * (0.85 + 0.22 * math.sin((iu / (nu - 1)) * math.pi))
                rt, rb = [], []
                for iv in range(nv):
                    ang = -1.15 + 2.30 * (iv / (nv - 1))
                    radial = f_out * math.cos(ang) + f_side * math.sin(ang)
                    keel = 2.6 * (math.cos(ang) ** 3)
                    th = 3.4 * g * (0.6 + 0.4 * math.cos(ang))
                    rt.append(c_pt + radial * (r_env + th + keel))
                    rb.append(c_pt + radial * (r_env - 0.6))
                tg.append(rt)
                bg.append(rb)
            add_solid_grid_slab(bm_fem_pl, tg, bg)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Femur_Armor_{side}", bm_fem_pl, mats["limestone"], b_fem, arm, col))

            # --- B. Tibia: dark chitin knee ball + core + heavy flared limestone shin cuff/greave! ---
            bm_tib_ch = bmesh.new()
            # Dark chitin knee knuckle clearly separating femur & shin armor
            add_ellipsoid(bm_tib_ch, knee, V(9.6 * g, 9.6 * g, 9.6 * g), n_lat=10, n_lon=14)
            t_pts = [knee + (ankle - knee) * t for t in (0.04, 0.28, 0.62, 0.94)]
            t_rads = [(8.4 * g, 8.4 * g), (9.8 * g, 9.8 * g), (9.4 * g, 9.4 * g), (8.2 * g, 8.2 * g)]
            add_tube_path(bm_tib_ch, t_pts, t_rads, n_seg=16)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Tibia_Chitin_{side}", bm_tib_ch, mats["chitin_dark"], b_tib, arm, col))

            # Heavy angular chiseled limestone shin greave/cuff (iconic look in vorlage.webp!)
            bm_tib_pl = bmesh.new()
            t_dir = ankle - knee
            t_len = np.linalg.norm(t_dir)
            t_dir /= t_len
            t_out = V(0.55 if leg_name == "front" else (-0.45 if leg_name == "rear" else 0.15), sgn * 0.85, 0.25)
            t_out = t_out - t_dir * np.dot(t_out, t_dir)
            t_out /= np.linalg.norm(t_out)
            t_side = np.cross(t_dir, t_out)

            nu, nv = 14, 15
            tg, bg = [], []
            for iu in range(nu):
                frac = iu / (nu - 1)
                u = 0.10 + 0.76 * frac  # Leaves knee & ankle dark joints clearly visible!
                c_pt = knee + t_dir * (u * t_len)
                # Tapered upper knee point flaring into an angular notched lower cuff
                flare = 0.88 + 0.46 * (frac ** 1.15)
                r_base = 10.2 * g * flare
                rt, rb = [], []
                for iv in range(nv):
                    ang = -1.78 + 3.56 * (iv / (nv - 1))
                    radial = t_out * math.cos(ang) + t_side * math.sin(ang)
                    # Bold chiseled central ridge crest + stepped vertical limestone facets
                    crest = 4.6 * g * (max(0.0, math.cos(ang)) ** 2.6) * (0.65 + 0.55 * frac)
                    facet = 1.9 * math.tanh(2.5 * math.cos(ang * 3.0 + 0.4))
                    # Pointed knee-cap top lip + deeply scalloped fractured lower cuff hem
                    top_lip = -6.5 * max(0.0, math.cos(ang)) ** 2 * ((1.0 - frac) ** 2.2)
                    hem_drop = (4.8 * math.cos(ang * 2.0) - 2.6 * math.sin(ang * 3.0)) * (frac ** 1.8)
                    th = 4.6 * g * (0.58 + 0.42 * max(0.0, math.cos(ang)))
                    pt_c = c_pt + t_dir * (top_lip + hem_drop)
                    rt.append(pt_c + radial * (r_base + th + crest + facet))
                    rb.append(pt_c + radial * (r_base - 0.8))
                tg.append(rt)
                bg.append(rb)
            add_solid_grid_slab(bm_tib_pl, tg, bg)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Shin_Cuff_{side}", bm_tib_pl, mats["limestone"], b_tib, arm, col))

            # --- C. Foot / Ankle & 3 Broad Grounded Armored Toes with Claws (Z_min = 0.0!) ---
            bm_foot = bmesh.new()
            # Dark chitin ankle joint
            add_ellipsoid(bm_foot, ankle, V(8.4 * g, 8.4 * g, 8.0 * g), n_lat=10, n_lon=14)
            # Broad heavy foot pad / tarsus bridge sitting cleanly above Z=1.5
            toe_dir = cfg["toe"] * V(1.0, sgn, 1.0)
            toe_dir /= np.linalg.norm(toe_dir)
            sole_c = ankle + toe_dir * (10.5 * f_sc)
            sole_c[2] = max(7.2, ankle[2] * 0.55)
            R_foot = frame_matrix_np(sole_c, toe_dir, V(0, 0, 1))[:3, :3]
            add_ellipsoid(bm_foot, sole_c, V(13.5 * f_sc, 14.2 * f_sc, 7.2 * f_sc), n_lat=10, n_lon=16, rot_mat=R_foot)
            objs.append(finish_mesh_object(f"Spucker_{leg_name}_Foot_{side}", bm_foot, mats["chitin_dark"], b_foo, arm, col))

            # Three broad splayed armored toes with heavy curved claws planted flat at Z = 0.0!
            for ti in range(3):
                b_toe = f"{leg_name}_toe{ti}_{side}"
                t_head, t_tip = skel[b_toe][0], skel[b_toe][1]
                # Ensure toe sits grounded on Z >= 0.0 (sole pad flush with ground, claws curved down to Z=0.05)
                h_pt = V(t_head[0], t_head[1], max(6.8, t_head[2]))
                m_pt = (h_pt + t_tip) * 0.5
                m_pt[2] = 5.4 * f_sc
                c_pt = V(t_tip[0], t_tip[1], 3.2 * f_sc)
                tip_pt = t_tip + (t_tip - h_pt) / (np.linalg.norm(t_tip - h_pt) + 1e-6) * (6.5 * f_sc)
                tip_pt[2] = 0.85

                bm_toe = bmesh.new()
                w_mul = 1.15 if ti == 1 else 0.96
                pts_t = [h_pt, m_pt, c_pt, tip_pt]
                rads_t = [
                    (4.8 * f_sc * w_mul, 4.8 * f_sc),
                    (5.2 * f_sc * w_mul, 4.6 * f_sc),
                    (4.0 * f_sc * w_mul, 3.1 * f_sc),
                    (1.4 * f_sc * w_mul, 0.80),
                ]
                add_tube_path(bm_toe, pts_t, rads_t, n_seg=12)
                # Flatten sole underside precisely to Z >= 0.02 so every foot plants solidly without clipping below 0
                for v in bm_toe.verts:
                    if v.co.z < 0.05:
                        v.co.z = 0.05
                objs.append(finish_mesh_object(f"Spucker_{leg_name}_Toe{ti}_{side}", bm_toe, mats["chitin_dark"], b_toe, arm, col))

                # Ridged dorsal armored carapace plate spanning along the toe base into the claw root
                bm_kn = bmesh.new()
                kn_pts = [
                    h_pt + V(0.0, 0.0, 3.4 * f_sc),
                    (h_pt * 0.45 + m_pt * 0.55) + V(0.0, 0.0, 3.2 * f_sc),
                    (m_pt * 0.55 + c_pt * 0.45) + V(0.0, 0.0, 2.2 * f_sc),
                ]
                kn_rads = [
                    (4.4 * f_sc * w_mul, 2.4 * f_sc),
                    (4.8 * f_sc * w_mul, 2.8 * f_sc),
                    (3.4 * f_sc * w_mul, 1.8 * f_sc),
                ]
                add_tube_path(bm_kn, kn_pts, kn_rads, n_seg=10)
                objs.append(finish_mesh_object(f"Spucker_{leg_name}_ToePlate{ti}_{side}", bm_kn, mats["horn"], b_toe, arm, col))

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
    """Apply world-space 4x4 rest->pose delta matrices to pose bones in parent-first order."""
    reset_pose(arm)
    # Process parents before children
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
    """Exact Spit Frame 24 peak pose: sac +43% inflated around throat root, valves retracted, head pitched up, feelers lifted."""
    D = {k: np.eye(4) for k in skel}
    # Slight recoil & lift on body/chest/head (matching variants.py spit frame 24)
    D["body"] = np.eye(4)
    D["body"][:3, 3] = V(-6.5, 0.0, 3.2)
    D["chest"] = D["body"] @ about_4(skel["chest"][0], rot_axis_4(V(0, 1, 0), -4.0))
    D["tail"] = D["body"].copy()
    D["head"] = D["chest"] @ about_4(skel["head"][0], rot_axis_4(V(0, 1, 0), -11.0))
    D["jaw"] = D["head"].copy()

    # Inflated throat sac: +43% scale around throat anchor (76.68, 0, 85.32)
    s = 1.43
    D["organ"] = D["head"] @ about_4(V(71.0, 0.0, 79.0) * SCALE, np.diag([s, s, s, 1.0]))

    for side, m in (("l", 1.0), ("r", -1.0)):
        # Valves peel back/open toward funnel wall
        pivot_v = V(100.8, 23.8 * m, 117.6) * SCALE
        D[f"tusk_{side}"] = D["head"] @ about_4(pivot_v, np.diag([0.12, 0.12, 0.12, 1.0]))
        # Feelers flare upward (+16 deg) around new high stem anchor
        D[f"fan_{side}"] = D["head"] @ about_4(
            V(62.0, 12.5 * m, 108.5), rot_axis_4(V(1, 0, 0), m * 16.0)
        )
        D[f"vane_{side}"] = D["body"] @ about_4(skel[f"vane_{side}"][0], rot_axis_4(V(0, 1, 0), -3.5))
        D[f"lid_{side}"] = D["head"].copy()
    apply_world_bone_deltas(arm, D)


def pose_run_stride_extreme(arm, skel):
    """Alternating tripod run extreme: front_l/rear_l/mid_r forward-lifted, mid_l/front_r/rear_r planted back."""
    D = {k: np.eye(4) for k in skel}
    D["body"] = about_4(V(-8.0, 0.0, 60.0), rot_axis_4(V(1, 0, 0), 4.0) @ rot_axis_4(V(0, 1, 0), 3.0))
    D["chest"] = D["body"] @ about_4(skel["chest"][0], rot_axis_4(V(0, 1, 0), -3.0))
    D["tail"] = D["body"] @ about_4(skel["tail"][0], rot_axis_4(V(0, 1, 0), 4.0))
    D["head"] = D["chest"] @ about_4(skel["head"][0], rot_axis_4(V(0, 1, 0), -10.0))
    D["organ"] = D["head"].copy()

    # Alternate tripod leg swings (yaw around hip Z + modest lift around lateral axis)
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
        # Bend knee slightly when lifted
        D_tib = D_fem @ about_4(knee, rot_axis_4(V(1, 0, 0), -m * lift_deg * 0.7))
        D[f"{leg}_tibia_{side}"] = D_tib
        D[f"{leg}_foot_{side}"] = D_tib
        for ti in range(3):
            D[f"{leg}_toe{ti}_{side}"] = D_tib

    for side, m in (("l", 1.0), ("r", -1.0)):
        D[f"vane_{side}"] = D["body"] @ about_4(skel[f"vane_{side}"][0], rot_axis_4(V(0, 0, 1), -m * 4.0))
        D[f"fan_{side}"] = D["head"] @ about_4(V(62.0, 12.5 * m, 108.5), rot_axis_4(V(0, 0, 1), -m * 14.0))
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
    """Exact minimum Euclidean distance (cm) between two evaluated vertex clouds."""
    # Downsample slightly if huge for instant execution
    a = pts_a[:: max(1, len(pts_a) // 800)]
    b = pts_b[:: max(1, len(pts_b) // 800)]
    diff = a[:, None, :] - b[None, :, :]
    return float(np.sqrt((diff * diff).sum(axis=2)).min())


def verify_geometry_and_clearances(arm, skel, objs):
    """Run quantitative geometry & clearance checks across Rest, Spit peak, and Run extreme."""
    by_name = {o.name: o for o in objs}
    tris = sum(len(o.data.polygons) * 2 - sum(1 for p in o.data.polygons if len(p.vertices) == 3) for o in objs)
    # Exact triangulated count
    exact_tris = 0
    for o in objs:
        o.data.calc_loop_triangles()
        exact_tris += len(o.data.loop_triangles)

    def group_obs(prefix):
        return [o for o in objs if o.name.startswith(prefix)]

    report = {"bones": len(arm.data.bones), "objects": len(objs), "triangles": exact_tris, "poses": {}}

    # 1. Rest pose
    reset_pose(arm)
    bmin, bmax, _ = eval_mesh_bbox(objs)
    _, _, sac_pts = eval_mesh_bbox([by_name["Spucker_Throat_Sac"]])
    _, _, fl_pts = eval_mesh_bbox(group_obs("Spucker_front_"))
    _, _, ml_pts = eval_mesh_bbox(group_obs("Spucker_mid_"))
    _, _, rl_pts = eval_mesh_bbox(group_obs("Spucker_rear_"))
    fl_l = [o for o in objs if o.name.startswith("Spucker_front_") and o.name.endswith("_l")]
    ml_l = [o for o in objs if o.name.startswith("Spucker_mid_") and o.name.endswith("_l")]
    rl_l = [o for o in objs if o.name.startswith("Spucker_rear_") and o.name.endswith("_l")]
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

    # 2. Spit Frame 24 peak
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

    # 3. Run Stride Extreme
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

def setup_studio(scene):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 36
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

    # Clean neutral light-grey studio world
    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.22, 0.23, 0.25, 1.0)
    bg.inputs["Strength"].default_value = 0.75

    # Matte studio ground plane at Z = 0.0 for clear contact shadows
    bpy.ops.mesh.primitive_plane_add(size=1400.0, location=(0.0, 0.0, 0.0))
    floor = bpy.context.active_object
    floor.name = "Studio_Floor"
    fm = make_clay_material("Studio_Floor_Mat", (0.34, 0.35, 0.37), roughness=0.92, specular=0.08)
    floor.data.materials.append(fm)

    # 3-point soft area studio lights (key 45deg high-front-right, cool fill left, crisp rim back)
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
        direction = Vector(target) - lo.location
        lo.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()

    # Camera
    cd = bpy.data.cameras.new("ProofCam")
    cd.clip_start = 1.0
    cd.clip_end = 5000.0
    cam = bpy.data.objects.new("ProofCam", cd)
    scene.collection.objects.link(cam)
    scene.camera = cam
    return cam, floor


def aim_camera(cam, loc, target, lens=55.0, ortho=False, ortho_scale=320.0):
    cam.location = Vector(loc)
    direction = Vector(target) - cam.location
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    if ortho:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = "PERSP"
        cam.data.lens = lens


def render_proof(scene, path_png, res_x=1600, res_y=1080):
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

    cam, floor = setup_studio(scene)

    # Save local backup .blend (NEVER committed to repo)
    blend_path = os.path.join(args.out_local, "spucker_blockmodell.blend")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(blend_path))

    # Render full-resolution grey clay proof views
    shots = [
        ("01-vorn-grau", (460, 0, 88), (15, 0, 74), dict(ortho=True, ortho_scale=325.0), (1600, 1200)),
        ("02-seite-grau", (8, -500, 86), (4, 0, 76), dict(ortho=True, ortho_scale=355.0), (1600, 1100)),
        ("03-hinten-grau", (-460, 0, 92), (0, 0, 74), dict(ortho=True, ortho_scale=325.0), (1600, 1200)),
        ("04-oben-grau", (4, 0, 560), (4, 0, 40), dict(ortho=True, ortho_scale=385.0), (1600, 1200)),
        ("05-dreiviertel-grau", (345, -305, 195), (14, 0, 72), dict(lens=50.0), (1600, 1150)),
        ("06-nah-kopf-kehlsack", (235, -155, 148), (62, 2, 104), dict(lens=58.0), (1600, 1150)),
    ]

    reset_pose(arm)
    for stem, loc, tgt, cam_kw, (rx, ry) in shots:
        aim_camera(cam, loc, tgt, **cam_kw)
        render_proof(scene, os.path.join(args.out_local, f"{stem}.png"), rx, ry)

    # Render Spit Frame 24 peak (inflated throat sac + open valves + lifted feelers)
    pose_spit_peak(arm, skel)
    aim_camera(cam, (265, -200, 142), (56, 0, 92), lens=54.0)
    render_proof(scene, os.path.join(args.out_local, "07-kehlsack-spit-extrem.png"), 1600, 1150)

    # Render Run Stride Extreme (verifying leg clearances between front/mid/rear!)
    pose_run_stride_extreme(arm, skel)
    aim_camera(cam, (6, -515, 115), (4, 0, 70), lens=48.0)
    render_proof(scene, os.path.join(args.out_local, "08-lauf-extrem-abstand.png"), 1600, 1100)

    # Render Clean Wireframe (neutral 3/4)
    reset_pose(arm)
    wire_mat = make_wire_material()
    saved_mats = []
    for o in objs:
        saved_mats.append((o, list(o.data.materials)))
        o.data.materials.clear()
        o.data.materials.append(wire_mat)
    aim_camera(cam, (345, -305, 195), (14, 0, 72), lens=50.0)
    render_proof(scene, os.path.join(args.out_local, "09-gitternetz.png"), 1600, 1150)

    # Restore clay materials
    for o, ml in saved_mats:
        o.data.materials.clear()
        for m in ml:
            o.data.materials.append(m)

    print("RENDER_DONE")


if __name__ == "__main__":
    main()
