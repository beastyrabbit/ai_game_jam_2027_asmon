"""Punkt 3: Four military mechanic screwdrivers (2 forged slotted + 2 ISO 8764 4-flute Phillips) on shared 1K maps.

Fixes all Werkstatt 03 defects ("Klingen sind aufgesteckte braune Klötze mit sichtbarer Stufe, Kreuzspitzen
einfache Kegel, Querstreifen der Frästextur entfernen"):
  - Each blade/shank is ONE continuous watertight piece of forged/machined Chrome-Vanadium steel:
      * Slotted (SL 8.0 & SL 5.5): round shank smoothly drop-forged into a flared keystone flat blade with
        curved crescent grind transitions and parallel-ground bevel tip (ZERO step!).
      * Phillips (PH 2 & PH 1): round shank machined with 4 deep 90-deg radial flutes and curved cutter
        runouts leaving 4 crisp cruciform wings (+) and a blunted pyramid nose (ZERO smooth cone!).
  - Longitudinal cold-drawn steel grain (ZERO horizontal milling rings!), dark black-oxide hardened tips
    with bright bare-metal wear along the driving edges and corners, matte oil-worn 6-flute military
    phenolic handles with steel ferrules and hex bolsters on the heavy drivers.
  - Compact single shared 1024x1024 texture set (C, DX, ACTR, M) for all 4 drivers + shared prueflicht.py
    lighting + pure unlit Albedo check.

Usage (inside Blender 5.3.1):
  blender --background --python-exit-code 1 --threads 8 --python art-source/world/werkstatt/schraubendreher_probe.py -- <workdir> <mode> [views...]
"""

import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from prueflicht import apply_view_settings, setup_shared_world_lighting


# ---------------------------------------------------------------------------
# 1. Four-Driver Spec (matching workshop rack spacing in bench.py!)
# ---------------------------------------------------------------------------

# Coordinates centered cleanly around X=0, Y=0, rack top at Z=0.340 (drop-in offset to bench.py: +(-0.663, 1.127, 1.486))
DRIVERS = [
    {
        "name": "SL80",
        "kind": "slotted",
        "x": -0.202,
        "tip_z": 0.000,       # longest (325 mm steel exposed, matches bench.py tip 1.486)
        "rack_z": 0.322,
        "shank_r": 0.0046,    # Ø 9.2 mm heavy mechanic shank
        "blade_w": 0.0124,    # 12.4 mm flared forged keystone tip
        "blade_t": 0.00145,   # 1.45 mm flat tip thickness
        "trans_h": 0.038,     # 38 mm forged transition + flat ground tip
        "bolster": True,      # hex wrench bolster under ferrule
        "handle_r": 0.0205,
        "handle_h": 0.132,
        "handle_col": "rust", # weathered military rust-oxide phenolic
        "rot_deg": 18.0,      # slight natural rotation in rack!
    },
    {
        "name": "PH2",
        "kind": "phillips",
        "x": -0.067,
        "tip_z": 0.088,       # matches bench.py tip 1.574
        "rack_z": 0.322,
        "shank_r": 0.0038,    # Ø 7.6 mm PH2 mechanic shank
        "tip_h": 0.024,       # 24 mm ISO 8764 4-flute cruciform zone
        "nose_r": 0.00085,
        "bolster": True,
        "handle_r": 0.0180,
        "handle_h": 0.118,
        "handle_col": "charcoal",
        "rot_deg": -24.0,
    },
    {
        "name": "SL55",
        "kind": "slotted",
        "x": 0.068,
        "tip_z": 0.037,       # matches bench.py tip 1.523
        "rack_z": 0.322,
        "shank_r": 0.0036,    # Ø 7.2 mm medium shank
        "blade_w": 0.0094,    # 9.4 mm flared forged blade
        "blade_t": 0.00110,   # 1.10 mm flat tip thickness
        "trans_h": 0.032,
        "bolster": False,
        "handle_r": 0.0175,
        "handle_h": 0.120,
        "handle_col": "rust",
        "rot_deg": -14.0,
    },
    {
        "name": "PH1",
        "kind": "phillips",
        "x": 0.203,
        "tip_z": 0.140,       # shortest, matches bench.py tip 1.626
        "rack_z": 0.322,
        "shank_r": 0.0029,    # Ø 5.8 mm PH1 fine shank
        "tip_h": 0.019,       # 19 mm 4-flute cruciform tip
        "nose_r": 0.00062,
        "bolster": False,
        "handle_r": 0.0148,
        "handle_h": 0.104,
        "handle_col": "charcoal",
        "rot_deg": 28.0,
    },
]


def smoothstep(a, b, x):
    t = max(0.0, min(1.0, (x - a) / max(b - a, 1e-9)))
    return t * t * (3.0 - 2.0 * t)


# ---------------------------------------------------------------------------
# 2. Continuous One-Piece Forged Slotted & ISO 8764 4-Flute Phillips Geometry
# ---------------------------------------------------------------------------

def slotted_ring_xy(theta, s, shank_r, blade_w, blade_t):
    """Exact cross-section of a drop-forged slotted screwdriver blade at normalized height s in [0, 1].

    s = 0.0: crisp flat ground tip end (width = blade_w, thickness = blade_t)
    s = 0.24: end of parallel/slight-taper tip flats -> begins forged keystone flare
    s = 1.0: pure round shank (radius = shank_r)
    """
    # Width flares smoothly outward from shank_r to blade_w/2, then narrows 5% toward tip corners
    flare = 1.0 - smoothstep(0.32, 0.96, s)
    tip_taper = 1.0 - 0.04 * (1.0 - smoothstep(0.0, 0.28, s))
    rx = (shank_r + (0.5 * blade_w - shank_r) * flare) * tip_taper

    # Thickness pinches smoothly via convex-parabolic forging profile -> natural crescent grind boundary!
    pinch = smoothstep(0.0, 1.0, s) ** 1.38
    ry = 0.5 * blade_t + (shank_r - 0.5 * blade_t) * pinch

    # Superellipse exponent morphs from 2.0 (true circle at shank) to 8.5 (crisp beveled flat blade at tip!)
    # Gives authentic crisp micro-beveled blade corners with ZERO step to the round shank!
    exp_n = 2.0 + 6.5 * ((1.0 - smoothstep(0.08, 0.85, s)) ** 1.25)

    c, sn = math.cos(theta), math.sin(theta)
    p = 2.0 / exp_n
    x = math.copysign(abs(c) ** p, c) * rx
    y = math.copysign(abs(sn) ** p, sn) * ry
    return x, y


def phillips_ring_xy(theta, s, shank_r, nose_r):
    """Exact ISO 8764 4-flute cruciform Phillips screwdriver tip at normalized height s in [0, 1].

    s = 0.00: blunted nose apex (radius = nose_r)
    s = 0.00..0.64: conical wing taper + 4 deep radial flutes at 45, 135, 225, 315 deg
    s = 0.64..1.00: smooth curved milling-cutter flute runout back into the full round shank!
    """
    # Outer wing envelope: tapers ~26 deg from nose_r up to full shank_r by s = 0.66
    t_cone = min(1.0, s / 0.66)
    r_wing = nose_r + (shank_r - nose_r) * (t_cone ** 0.94)

    # Flute cut depth: deepest in the driving zone (s = 0.14..0.58 -> cuts down to 36% of r_wing!),
    # smoothly shallowing at the very nose (s < 0.10) and sweeping out cleanly along a curved cutter arc (s > 0.58)
    nose_in = smoothstep(0.0, 0.12, s)
    runout = 1.0 - smoothstep(0.56, 0.98, s)
    cut_strength = nose_in * (runout ** 0.82)
    r_flute = r_wing * (1.0 - 0.64 * cut_strength)

    # Four wings at 0, 90, 180, 270 deg; four deep U/V flutes centered at 45, 135, 225, 315 deg!
    # Distance to nearest wing axis in radians [0, pi/4]
    a_mod = ((theta + math.pi * 0.25) % (math.pi * 0.5)) - math.pi * 0.25
    ang_from_wing = abs(a_mod)

    # Wing angular half-width: crisp flat-crested driving wing (~11 deg near middle, slightly wider at nose)
    wing_half = math.radians(10.5 + 4.5 * (1.0 - t_cone))
    flute_half = math.radians(24.0)

    # Smooth crisp wing flank transitioning into deep curved flute valley
    w_t = smoothstep(wing_half, flute_half, ang_from_wing)
    # Slightly sharpen flank wall so the 4 cruciform wings catch crisp raking highlights!
    flute_prof = w_t ** 0.78
    r = r_wing * (1.0 - flute_prof) + r_flute * flute_prof
    return r * math.cos(theta), r * math.sin(theta)


def build_single_driver(bm, uv_layer, mask_layer, drv, drv_idx, high):
    """Build ONE complete watertight screwdriver (continuous steel blade+shank+bolster+ferrule + 6-flute handle).

    SurfMask vertex color encoding (in BYTE_COLOR -> keep well-separated sRGB values!):
      R: Material zone ID (0.00 = forged steel shank, 0.45 = hardened black-oxide tip, 0.82 = handle polymer, 1.00 = bright steel bolster/ferrule)
      G: Edge wear / scratch intensity (0.0 = intact, 1.0 = worn bare steel edge or scuffed handle ridge)
      B: Cavity / oil grime (0.0 = clean, 1.0 = deep handle flute grime / ferrule oil crease)
      A: Driver variant / handle color selector (0.0 = rust-oxide handle, 1.0 = charcoal-slate handle)
    """
    cx = drv["x"]
    tip_z = drv["tip_z"]
    rack_z = drv["rack_z"]
    shank_r = drv["shank_r"]
    rot_rad = math.radians(drv["rot_deg"])
    ca, sa = math.cos(rot_rad), math.sin(rot_rad)
    h_col_id = 0.0 if drv["handle_col"] == "rust" else 1.0

    # Dedicated clean UV strip per screwdriver: 4 equal vertical columns in [0.02, 0.98]!
    u_col0 = 0.02 + drv_idx * 0.242
    u_col1 = u_col0 + 0.224

    def world_pt(lx, ly, lz):
        return Vector((cx + lx * ca - ly * sa, lx * sa + ly * ca, lz))

    def add_loft(rings_pts, rings_uv_v, rings_mask, u0, u1, cap_bottom=True, cap_top=True):
        n_seg = len(rings_pts[0])
        bm_rings = [[bm.verts.new(p) for p in r] for r in rings_pts]
        for r_i in range(len(bm_rings) - 1):
            v0, v1 = rings_uv_v[r_i], rings_uv_v[r_i + 1]
            m0, m1 = rings_mask[r_i], rings_mask[r_i + 1]
            for k in range(n_seg):
                kn = (k + 1) % n_seg
                ua = u0 + (k / n_seg) * (u1 - u0)
                ub = u0 + ((k + 1) / n_seg) * (u1 - u0)
                verts = (bm_rings[r_i][k], bm_rings[r_i][kn], bm_rings[r_i + 1][kn], bm_rings[r_i + 1][k])
                uvs = ((ua, v0), (ub, v0), (ub, v1), (ua, v1))
                ms = (m0[k], m0[kn], m1[kn], m1[k])
                try:
                    f = bm.faces.new(verts)
                except ValueError:
                    continue
                f.smooth = True
                for lp, uv_p, mm in zip(f.loops, uvs, ms):
                    lp[uv_layer].uv = uv_p
                    lp[mask_layer] = mm

        if cap_bottom:
            center_b = sum(rings_pts[0], Vector((0, 0, 0))) / n_seg
            vc = bm.verts.new(center_b)
            vb = rings_uv_v[0]
            uc = 0.5 * (u0 + u1)
            for k in range(n_seg):
                kn = (k + 1) % n_seg
                f = bm.faces.new((bm_rings[0][kn], bm_rings[0][k], vc))
                f.smooth = False
                for lp, uv_p, mm in zip(
                    f.loops,
                    ((u0 + (kn / n_seg) * (u1 - u0), vb), (u0 + (k / n_seg) * (u1 - u0), vb), (uc, max(0.005, vb - 0.004))),
                    (rings_mask[0][kn], rings_mask[0][k], rings_mask[0][k]),
                ):
                    lp[uv_layer].uv = uv_p
                    lp[mask_layer] = mm

        if cap_top:
            center_t = sum(rings_pts[-1], Vector((0, 0, 0))) / n_seg
            vc = bm.verts.new(center_t)
            vt = rings_uv_v[-1]
            uc = 0.5 * (u0 + u1)
            for k in range(n_seg):
                kn = (k + 1) % n_seg
                f = bm.faces.new((bm_rings[-1][k], bm_rings[-1][kn], vc))
                f.smooth = False
                for lp, uv_p, mm in zip(
                    f.loops,
                    ((u0 + (k / n_seg) * (u1 - u0), vt), (u0 + (kn / n_seg) * (u1 - u0), vt), (uc, min(0.995, vt + 0.004))),
                    (rings_mask[-1][k], rings_mask[-1][kn], rings_mask[-1][k]),
                ):
                    lp[uv_layer].uv = uv_p
                    lp[mask_layer] = mm

    # --- A. CONTINUOUS ONE-PIECE STEEL BLADE + SHANK (from tip_z all the way into ferrule at rack_z + 0.032!) ---
    n_seg = 48 if high else 24
    thetas = [k * math.tau / n_seg for k in range(n_seg)]
    shank_top_z = rack_z + 0.034

    if drv["kind"] == "slotted":
        trans_h = drv["trans_h"]
        # Dense rings across tip & forged transition, clean rings up round shank!
        s_vals = (
            [0.0, 0.015, 0.04, 0.10, 0.18, 0.26, 0.34, 0.44, 0.54, 0.65, 0.76, 0.88, 0.96, 1.0]
            if high
            else [0.0, 0.03, 0.12, 0.26, 0.44, 0.66, 0.86, 1.0]
        )
        rings_p, rings_v, rings_m = [], [], []
        for s in s_vals:
            z = tip_z + s * trans_h
            pts_r, m_r = [], []
            # Hardened black-oxide zone covers lower 78% of forged tip, fading smoothly into chrome-vanadium shank!
            oxide_fac = 1.0 - smoothstep(0.62, 0.86, s)
            for th in thetas:
                lx, ly = slotted_ring_xy(th, s, shank_r, drv["blade_w"], drv["blade_t"])
                pts_r.append(world_pt(lx, ly, z))
                # Edge wear: highest along very tip edge (s < 0.15) & outer blade corners (|cos(th)| > 0.7)
                corner_wear = (1.0 - smoothstep(0.0, 0.22, s)) * (0.45 + 0.55 * abs(math.cos(th)))
                mat_id = 0.50 * oxide_fac  # 0.50 -> linear ~0.214 (oxide tip), 0.0 -> chrome shank
                m_r.append((mat_id, min(1.0, corner_wear), 0.0, h_col_id))
            rings_p.append(pts_r)
            rings_v.append(0.02 + 0.24 * s)  # High texel density on the forged tip!
            rings_m.append(m_r)
    else:
        tip_h = drv["tip_h"]
        s_vals = (
            [0.0, 0.03, 0.08, 0.15, 0.24, 0.34, 0.44, 0.54, 0.64, 0.73, 0.82, 0.91, 1.0]
            if high
            else [0.0, 0.07, 0.18, 0.34, 0.52, 0.68, 0.84, 1.0]
        )
        rings_p, rings_v, rings_m = [], [], []
        for s in s_vals:
            z = tip_z + s * tip_h
            pts_r, m_r = [], []
            oxide_fac = 1.0 - smoothstep(0.76, 0.96, s)
            for th in thetas:
                lx, ly = phillips_ring_xy(th, s, shank_r, drv["nose_r"])
                pts_r.append(world_pt(lx, ly, z))
                # Bright steel wear along the 4 protruding cruciform wing ridges & nose!
                a_mod = abs(((th + math.pi * 0.25) % (math.pi * 0.5)) - math.pi * 0.25)
                on_wing = 1.0 - smoothstep(math.radians(8.0), math.radians(17.0), a_mod)
                in_flute = smoothstep(math.radians(18.0), math.radians(32.0), a_mod) * (1.0 - smoothstep(0.65, 0.95, s))
                wing_wear = on_wing * (1.0 - smoothstep(0.05, 0.72, s)) * 0.92 + (1.0 - smoothstep(0.0, 0.14, s)) * 0.55
                mat_id = 0.50 * oxide_fac
                m_r.append((mat_id, min(1.0, wing_wear), min(1.0, in_flute * 0.7), h_col_id))
            rings_p.append(pts_r)
            rings_v.append(0.02 + 0.24 * s)
            rings_m.append(m_r)
        trans_h = tip_h

    # Continue seamlessly up the round chrome-vanadium steel shank to the handle ferrule!
    for f_z in (0.18, 0.45, 0.72, 0.92, 1.0):
        z = (tip_z + trans_h) + f_z * (shank_top_z - (tip_z + trans_h))
        pts_r, m_r = [], []
        oil_near_ferrule = smoothstep(0.84, 1.0, f_z) * 0.55
        for th in thetas:
            pts_r.append(world_pt(shank_r * math.cos(th), shank_r * math.sin(th), z))
            m_r.append((0.0, 0.08, oil_near_ferrule, h_col_id))
        rings_p.append(pts_r)
        rings_v.append(0.26 + 0.30 * f_z)
        rings_m.append(m_r)

    add_loft(rings_p, rings_v, rings_m, u_col0, u_col1, cap_bottom=True, cap_top=True)

    # --- B. HEX WRENCH BOLSTER (on heavy SL80 and PH2 mechanic drivers) + STEEL FERRULE COLLAR ---
    ferrule_z0 = rack_z + 0.024
    if drv["bolster"]:
        # Hexagonal bolster nut seated right beneath the handle collar (authentic mechanic driver!)
        hex_r = shank_r * 1.58
        b_z0, b_z1 = rack_z + 0.017, ferrule_z0 + 0.008
        n_h = 24 if high else 12
        h_rings, h_v, h_m = [], [], []
        for z_b, sc, vv, w_e in (
            (b_z0, 0.88, 0.570, 0.75),
            (b_z0 + 0.0014, 1.0, 0.576, 0.65),
            (b_z1 - 0.0014, 1.0, 0.594, 0.65),
            (b_z1, 0.90, 0.600, 0.55),
        ):
            pts_r, m_r = [], []
            for k in range(n_h):
                th = k * math.tau / n_h
                a6 = ((th + math.pi / 6.0) % (math.pi / 3.0)) - math.pi / 6.0
                r_hex = (hex_r / math.cos(a6)) * sc
                # Slight corner wear on the 6 hex corners
                cor = smoothstep(math.radians(20.0), math.radians(30.0), abs(a6))
                pts_r.append(world_pt(r_hex * math.cos(th), r_hex * math.sin(th), z_b))
                m_r.append((1.0, min(1.0, w_e * (0.4 + 0.6 * cor)), 0.15, h_col_id))
            h_rings.append(pts_r)
            h_v.append(vv)
            h_m.append(m_r)
        add_loft(h_rings, h_v, h_m, u_col0, u_col1, cap_bottom=True, cap_top=True)

    # --- C. ERGONOMIC 6-FLUTE MILITARY WORKSHOP HANDLE + STEEL FERRULE + END CAP ---
    hr = drv["handle_r"]
    hh = drv["handle_h"]
    hz0 = ferrule_z0 + 0.005
    n_hd = 48 if high else 24

    # Profile stations: (frac_h, base_radius_mult, flute_depth_mult, mat_id)
    # Bottom steel ferrule -> ergonomic thumb waist -> 6-fluted grip barrel -> rounded palm dome!
    profile = [
        (0.00, 0.52, 0.00, 1.00),  # steel ferrule base
        (0.04, 0.62, 0.00, 1.00),  # steel ferrule shoulder
        (0.07, 0.68, 0.00, 0.85),  # polymer collar lip
        (0.11, 0.84, 0.05, 0.85),  # front bolster flange
        (0.17, 0.82, 0.08, 0.85),
        (0.24, 0.64, 0.12, 0.85),  # ergonomic thumb-spin waist
        (0.32, 0.72, 0.45, 0.85),  # start of 6 deep sculpted grip flutes
        (0.45, 0.94, 0.92, 0.85),
        (0.62, 1.00, 1.00, 0.85),  # widest palm grip barrel
        (0.78, 0.96, 0.92, 0.85),
        (0.88, 0.84, 0.35, 0.85),  # taper into palm dome
        (0.94, 0.64, 0.00, 0.85),
        (0.98, 0.36, 0.00, 0.85),
        (1.00, 0.10, 0.00, 0.85),  # dome apex
    ]
    hd_rings, hd_v, hd_m = [], [], []
    for fh, rm, fd, mid in profile:
        z = hz0 + fh * hh
        pts_r, m_r = [], []
        for k in range(n_hd):
            th = k * math.tau / n_hd
            # 6 wide concave palm flutes carved smoothly into the barrel!
            flute_wave = 0.5 - 0.5 * math.cos(6.0 * th)  # 0 on ridge, 1 in deep concave groove
            r_loc = hr * (rm - 0.14 * fd * (flute_wave ** 1.3))
            pts_r.append(world_pt(r_loc * math.cos(th), r_loc * math.sin(th), z))
            grime = fd * (flute_wave ** 1.5) * 0.90 + (0.45 if abs(fh - 0.07) < 0.03 else 0.0)
            scuff = (1.0 - flute_wave) * (0.35 + 0.45 * smoothstep(0.35, 0.85, fh))
            m_r.append((mid, min(1.0, scuff), min(1.0, grime), h_col_id))
        hd_rings.append(pts_r)
        hd_v.append(0.61 + 0.37 * fh)
        hd_m.append(m_r)

    add_loft(hd_rings, hd_v, hd_m, u_col0, u_col1, cap_bottom=True, cap_top=True)


def build_driver_set(high):
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    mask_layer = bm.loops.layers.color.new("SurfMask")
    for idx, drv in enumerate(DRIVERS):
        build_single_driver(bm, uv_layer, mask_layer, drv, idx, high)
    bm.normal_update()
    mesh = bpy.data.meshes.new("Schraubendreher" + ("_High" if high else "_Low"))
    bm.to_mesh(mesh)

    cage_mesh = None
    if not high:
        cage_bm = bm.copy()
        cage_bm.normal_update()
        # Adaptive cage extrusion: tight 0.42 mm on thin forged tips/flutes (z < 0.34), generous 2.8 mm on
        # thick 6-fluted handles (z > 0.34) so curved High-Poly handle ridges NEVER poke outside the cage!
        for v in cage_bm.verts:
            ext = 0.0028 if v.co.z > 0.345 else (0.0012 if v.co.z > 0.320 else 0.00042)
            v.co += v.normal * ext
        cage_mesh = bpy.data.meshes.new("Schraubendreher_Cage")
        cage_bm.to_mesh(cage_mesh)
        cage_bm.free()

    bm.free()
    return mesh, cage_mesh


def build_context_rack():
    """Minimal brushed-steel mounting bar + dark painted backing plate (context only, NOT part of exported driver FBX!)."""
    bm = bmesh.new()
    # Steel rack rail with 4 mounting positions (matches bench.py size 0.649 x 0.120 x 0.026 m)
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(0.64, 0.09, 0.024), verts=bm.verts)
    bmesh.ops.translate(bm, vec=(0.0, 0.0, 0.322), verts=bm.verts)
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=0.0025, segments=2, affect="EDGES")
    mesh = bpy.data.meshes.new("ContextRackRail")
    bm.to_mesh(mesh)
    bm.free()

    # Dark workshop steel toolboard behind the rack (at Y = +0.055 m) so contrast matches bench.py!
    bm2 = bmesh.new()
    bmesh.ops.create_cube(bm2, size=1.0)
    bmesh.ops.scale(bm2, vec=(0.95, 0.015, 0.78), verts=bm2.verts)
    bmesh.ops.translate(bm2, vec=(0.0, 0.058, 0.25), verts=bm2.verts)
    mesh2 = bpy.data.meshes.new("ContextBackboard")
    bm2.to_mesh(mesh2)
    bm2.free()
    return mesh, mesh2


# ---------------------------------------------------------------------------
# 3. High-Poly Physically Grounded Steel & Worn Phenolic Handle Shader
# ---------------------------------------------------------------------------

def make_high_driver_material(scans_dir):
    """Distinct materials on ONE shared 1K map:
       - Longitudinal drawn Chrome-Vanadium steel (ZERO horizontal rings!)
       - Dark hardened black-oxide tips worn bright bare steel along driving edges/corners
       - Scuffed semi-matte military phenolic polymer handles with dark grease packed in the 6 flutes
    """
    mat = bpy.data.materials.new("HighDriversMat")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    link = nt.links.new

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    link(bsdf.outputs["BSDF"], out.inputs["Surface"])

    tcoord = nt.nodes.new("ShaderNodeTexCoord")
    vmsk = nt.nodes.new("ShaderNodeVertexColor")
    vmsk.layer_name = "SurfMask"
    sep_m = nt.nodes.new("ShaderNodeSeparateColor")
    link(vmsk.outputs["Color"], sep_m.inputs["Color"])

    # Strictly LONGITUDINAL cold-drawn steel grain (stretched along Z -> ZERO horizontal stripes!!)
    map_long = nt.nodes.new("ShaderNodeMapping")
    map_long.inputs["Scale"].default_value = (240.0, 240.0, 12.0)
    link(tcoord.outputs["Object"], map_long.inputs["Vector"])

    noise_long = nt.nodes.new("ShaderNodeTexNoise")
    noise_long.inputs["Scale"].default_value = 1.0
    noise_long.inputs["Detail"].default_value = 10.0
    noise_long.inputs["Roughness"].default_value = 0.65
    link(map_long.outputs["Vector"], noise_long.inputs["Vector"])

    # Fine isotropic handling micro-scratches & oil patina
    noise_sc = nt.nodes.new("ShaderNodeTexNoise")
    noise_sc.inputs["Scale"].default_value = 65.0
    noise_sc.inputs["Detail"].default_value = 8.0
    noise_sc.inputs["Roughness"].default_value = 0.72
    link(tcoord.outputs["Object"], noise_sc.inputs["Vector"])

    # 1. Chrome-Vanadium brushed tool steel (warm-neutral metallic silver-grey ~0.58-0.70 linear, never blue!)
    steel_col = nt.nodes.new("ShaderNodeValToRGB")
    steel_col.color_ramp.elements[0].position = 0.25
    steel_col.color_ramp.elements[0].color = (0.50, 0.49, 0.46, 1.0)
    steel_col.color_ramp.elements[1].position = 0.78
    steel_col.color_ramp.elements[1].color = (0.72, 0.70, 0.66, 1.0)
    link(noise_long.outputs["Fac"], steel_col.inputs["Fac"])

    # 2. Hardened black-oxide / manganese-phosphate tip coating (~0.07-0.13 linear dark charcoal steel)
    oxide_col = nt.nodes.new("ShaderNodeValToRGB")
    oxide_col.color_ramp.elements[0].position = 0.25
    oxide_col.color_ramp.elements[0].color = (0.065, 0.063, 0.059, 1.0)
    oxide_col.color_ramp.elements[1].position = 0.78
    oxide_col.color_ramp.elements[1].color = (0.135, 0.130, 0.120, 1.0)
    link(noise_sc.outputs["Fac"], oxide_col.inputs["Fac"])

    # Bare bright worn steel breaking through black-oxide on tip corners & Phillips wing ridges!
    wear_noise = nt.nodes.new("ShaderNodeMath")
    wear_noise.operation = "MULTIPLY"
    link(sep_m.outputs["Green"], wear_noise.inputs[0])
    sc_boost = nt.nodes.new("ShaderNodeMapRange")
    sc_boost.inputs["From Min"].default_value = 0.25
    sc_boost.inputs["From Max"].default_value = 0.75
    sc_boost.inputs["To Min"].default_value = 0.45
    sc_boost.inputs["To Max"].default_value = 1.25
    link(noise_sc.outputs["Fac"], sc_boost.inputs["Value"])
    link(sc_boost.outputs["Result"], wear_noise.inputs[1])

    wear_clamp = nt.nodes.new("ShaderNodeClamp")
    link(wear_noise.outputs["Value"], wear_clamp.inputs["Value"])

    # Note: BYTE_COLOR sRGB->Linear: 0.00 -> 0.00 (shank), 0.50 -> 0.214 (oxide tip), 0.85 -> 0.69 (handle), 1.00 -> 1.00 (ferrule/bolster)
    # Oxide factor = smooth band around 0.214 (between 0.05 and 0.45)
    is_oxide_lo = nt.nodes.new("ShaderNodeMapRange")
    is_oxide_lo.inputs["From Min"].default_value = 0.04
    is_oxide_lo.inputs["From Max"].default_value = 0.18
    link(sep_m.outputs["Red"], is_oxide_lo.inputs["Value"])

    is_above_oxide = nt.nodes.new("ShaderNodeMapRange")
    is_above_oxide.inputs["From Min"].default_value = 0.45
    is_above_oxide.inputs["From Max"].default_value = 0.60
    is_above_oxide.inputs["To Min"].default_value = 1.0
    is_above_oxide.inputs["To Max"].default_value = 0.0
    link(sep_m.outputs["Red"], is_above_oxide.inputs["Value"])

    oxide_mask = nt.nodes.new("ShaderNodeMath")
    oxide_mask.operation = "MULTIPLY"
    link(is_oxide_lo.outputs["Result"], oxide_mask.inputs[0])
    link(is_above_oxide.outputs["Result"], oxide_mask.inputs[1])

    # Oxide scraped off by bright steel wear!
    oxide_intact = nt.nodes.new("ShaderNodeMath")
    oxide_intact.operation = "MULTIPLY"
    link(oxide_mask.outputs["Value"], oxide_intact.inputs[0])
    inv_wear = nt.nodes.new("ShaderNodeMath")
    inv_wear.operation = "SUBTRACT"
    inv_wear.inputs[0].default_value = 1.0
    link(wear_clamp.outputs["Result"], inv_wear.inputs[1])
    link(inv_wear.outputs["Value"], oxide_intact.inputs[1])

    metal_col = nt.nodes.new("ShaderNodeMix")
    metal_col.data_type = "RGBA"
    link(oxide_intact.outputs["Value"], metal_col.inputs["Factor"])
    link(steel_col.outputs["Color"], metal_col.inputs["A"])
    link(oxide_col.outputs["Color"], metal_col.inputs["B"])

    # Darken metal crevices/flutes/ferrule oil seam slightly (SurfMask.B)
    metal_oil = nt.nodes.new("ShaderNodeMix")
    metal_oil.data_type = "RGBA"
    metal_oil.blend_type = "MULTIPLY"
    link(sep_m.outputs["Blue"], metal_oil.inputs["Factor"])
    link(metal_col.outputs["Result"], metal_oil.inputs["A"])
    metal_oil.inputs["B"].default_value = (0.36, 0.34, 0.30, 1.0)

    # 3. Military phenolic handles: muted weathered rust-red oxide (SL) vs dark olive-charcoal (PH)
    h_rust = nt.nodes.new("ShaderNodeValToRGB")
    h_rust.color_ramp.elements[0].position = 0.25
    h_rust.color_ramp.elements[0].color = (0.14, 0.042, 0.025, 1.0)  # deep worn military red-brown bakelite
    h_rust.color_ramp.elements[1].position = 0.78
    h_rust.color_ramp.elements[1].color = (0.24, 0.075, 0.042, 1.0)
    link(noise_sc.outputs["Fac"], h_rust.inputs["Fac"])

    h_char = nt.nodes.new("ShaderNodeValToRGB")
    h_char.color_ramp.elements[0].position = 0.25
    h_char.color_ramp.elements[0].color = (0.048, 0.048, 0.045, 1.0)  # worn oil-dark charcoal-olive polymer
    h_char.color_ramp.elements[1].position = 0.78
    h_char.color_ramp.elements[1].color = (0.095, 0.094, 0.086, 1.0)
    link(noise_sc.outputs["Fac"], h_char.inputs["Fac"])

    h_pick = nt.nodes.new("ShaderNodeMix")
    h_pick.data_type = "RGBA"
    link(vmsk.outputs["Alpha"], h_pick.inputs["Factor"])
    link(h_rust.outputs["Color"], h_pick.inputs["A"])
    link(h_char.outputs["Color"], h_pick.inputs["B"])

    # Scuffed pale edges on palm ridges + dark grease packed inside the 6 handle flutes!
    h_scuff = nt.nodes.new("ShaderNodeMix")
    h_scuff.data_type = "RGBA"
    h_scuff.blend_type = "SCREEN"
    sc_h_f = nt.nodes.new("ShaderNodeMath")
    sc_h_f.operation = "MULTIPLY"
    sc_h_f.inputs[1].default_value = 0.16
    link(wear_clamp.outputs["Result"], sc_h_f.inputs[0])
    link(sc_h_f.outputs["Value"], h_scuff.inputs["Factor"])
    link(h_pick.outputs["Result"], h_scuff.inputs["A"])
    h_scuff.inputs["B"].default_value = (0.22, 0.19, 0.15, 1.0)

    h_grime = nt.nodes.new("ShaderNodeMix")
    h_grime.data_type = "RGBA"
    h_grime.blend_type = "MULTIPLY"
    link(sep_m.outputs["Blue"], h_grime.inputs["Factor"])
    link(h_scuff.outputs["Result"], h_grime.inputs["A"])
    h_grime.inputs["B"].default_value = (0.28, 0.26, 0.22, 1.0)

    # Select handle polymer: Red in [0.55, 0.88] -> linear [0.26..0.75] (since 0.85 -> 0.69, 1.00 -> 1.00)
    is_h_lo = nt.nodes.new("ShaderNodeMath")
    is_h_lo.operation = "GREATER_THAN"
    is_h_lo.inputs[1].default_value = 0.50
    link(sep_m.outputs["Red"], is_h_lo.inputs[0])
    is_h_hi = nt.nodes.new("ShaderNodeMath")
    is_h_hi.operation = "LESS_THAN"
    is_h_hi.inputs[1].default_value = 0.86
    link(sep_m.outputs["Red"], is_h_hi.inputs[0])
    is_handle = nt.nodes.new("ShaderNodeMath")
    is_handle.operation = "MULTIPLY"
    link(is_h_lo.outputs["Value"], is_handle.inputs[0])
    link(is_h_hi.outputs["Value"], is_handle.inputs[1])

    final_col = nt.nodes.new("ShaderNodeMix")
    final_col.data_type = "RGBA"
    link(is_handle.outputs["Value"], final_col.inputs["Factor"])
    link(metal_oil.outputs["Result"], final_col.inputs["A"])
    link(h_grime.outputs["Result"], final_col.inputs["B"])
    link(final_col.outputs["Result"], bsdf.inputs["Base Color"])

    # Metallic: 0.94 on steel/bolster/ferrule, 0.80 on black-oxide, 0.00 on phenolic polymer handle!
    m_metal = nt.nodes.new("ShaderNodeMix")
    m_metal.data_type = "FLOAT"
    link(oxide_intact.outputs["Value"], m_metal.inputs["Factor"])
    m_metal.inputs["A"].default_value = 0.95
    m_metal.inputs["B"].default_value = 0.78

    m_final = nt.nodes.new("ShaderNodeMix")
    m_final.data_type = "FLOAT"
    link(is_handle.outputs["Value"], m_final.inputs["Factor"])
    link(m_metal.outputs["Result"], m_final.inputs["A"])
    m_final.inputs["B"].default_value = 0.0
    link(m_final.outputs["Result"], bsdf.inputs["Metallic"])

    # Roughness: 0.25-0.36 brushed steel, 0.48 matte black-oxide, 0.42-0.68 worn phenolic handle!
    r_steel = nt.nodes.new("ShaderNodeMapRange")
    r_steel.inputs["To Min"].default_value = 0.24
    r_steel.inputs["To Max"].default_value = 0.37
    link(noise_long.outputs["Fac"], r_steel.inputs["Value"])

    r_m = nt.nodes.new("ShaderNodeMix")
    r_m.data_type = "FLOAT"
    link(oxide_intact.outputs["Value"], r_m.inputs["Factor"])
    link(r_steel.outputs["Result"], r_m.inputs["A"])
    r_m.inputs["B"].default_value = 0.50

    r_h = nt.nodes.new("ShaderNodeMapRange")
    r_h.inputs["To Min"].default_value = 0.44
    r_h.inputs["To Max"].default_value = 0.68
    link(sep_m.outputs["Blue"], r_h.inputs["Value"])

    r_final = nt.nodes.new("ShaderNodeMix")
    r_final.data_type = "FLOAT"
    link(is_handle.outputs["Value"], r_final.inputs["Factor"])
    link(r_m.outputs["Result"], r_final.inputs["A"])
    link(r_h.outputs["Result"], r_final.inputs["B"])
    link(r_final.outputs["Result"], bsdf.inputs["Roughness"])

    # Subtle longitudinal brushed steel bump + handle micro-texture
    b_mix = nt.nodes.new("ShaderNodeMix")
    b_mix.data_type = "FLOAT"
    link(is_handle.outputs["Value"], b_mix.inputs["Factor"])
    link(noise_long.outputs["Fac"], b_mix.inputs["A"])
    link(noise_sc.outputs["Fac"], b_mix.inputs["B"])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.22
    bump.inputs["Distance"].default_value = 0.00018
    link(b_mix.outputs["Result"], bump.inputs["Height"])
    link(bump.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


# ---------------------------------------------------------------------------
# 4. Shared 1K Baking (C, DX, ACTR, M) & Rendering under prueflicht.py
# ---------------------------------------------------------------------------

def bake_driver_maps(low_obj, high_obj, cage_obj, out_dir, tex_size=1024):
    import cv2 as cv

    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False

    img_nrm = bpy.data.images.new("Bake_Normal", tex_size, tex_size, alpha=False, float_buffer=True)
    img_nrm.colorspace_settings.name = "Non-Color"
    img_col = bpy.data.images.new("Bake_Diffuse", tex_size, tex_size, alpha=False, float_buffer=True)
    img_col.colorspace_settings.name = "Linear Rec.709"
    img_rgh = bpy.data.images.new("Bake_Roughness", tex_size, tex_size, alpha=False, float_buffer=True)
    img_rgh.colorspace_settings.name = "Non-Color"
    img_ao = bpy.data.images.new("Bake_AO", tex_size, tex_size, alpha=False, float_buffer=True)
    img_ao.colorspace_settings.name = "Non-Color"
    img_met = bpy.data.images.new("Bake_Metallic", tex_size, tex_size, alpha=False, float_buffer=True)
    img_met.colorspace_settings.name = "Non-Color"

    bake_mat = bpy.data.materials.new("LowBakeTarget")
    bake_mat.use_nodes = True
    nt = bake_mat.node_tree
    tex_node = nt.nodes.new("ShaderNodeTexImage")
    nt.nodes.active = tex_node

    low_obj.data.materials.clear()
    low_obj.data.materials.append(bake_mat)

    def bake_pass(btype, img, samples, pass_filter=None):
        scene.cycles.samples = samples
        tex_node.image = img
        scene.render.bake.margin = 0
        scene.render.bake.use_clear = True
        scene.render.bake.use_selected_to_active = True
        scene.render.bake.use_cage = True
        scene.render.bake.cage_object = cage_obj
        scene.render.bake.max_ray_distance = 0.010
        if btype == "NORMAL":
            scene.render.bake.normal_space = "TANGENT"
            scene.render.bake.normal_r = "POS_X"
            scene.render.bake.normal_g = "POS_Y"
            scene.render.bake.normal_b = "POS_Z"

        bpy.ops.object.select_all(action="DESELECT")
        high_obj.hide_render = False
        low_obj.hide_render = False
        cage_obj.hide_render = True
        high_obj.select_set(True)
        low_obj.select_set(True)
        bpy.context.view_layer.objects.active = low_obj
        kwargs = {"type": btype}
        if pass_filter is not None:
            kwargs["pass_filter"] = pass_filter
        bpy.ops.object.bake(**kwargs)

    print("Baking Drivers NORMAL...", flush=True)
    bake_pass("NORMAL", img_nrm, 4)
    print("Baking Drivers DIFFUSE (Base Color)...", flush=True)
    # Note: In Cycles, DIFFUSE bake returns black for Metallic=1.0! So temporarily route Base Color -> Emission!
    h_mat = high_obj.data.materials[0]
    h_nt = h_mat.node_tree
    h_out = next(n for n in h_nt.nodes if n.type == "OUTPUT_MATERIAL")
    h_bsdf = next(n for n in h_nt.nodes if n.type == "BSDF_PRINCIPLED")
    emit_tmp = h_nt.nodes.new("ShaderNodeEmission")
    col_src = h_bsdf.inputs["Base Color"].links[0].from_socket
    h_nt.links.new(col_src, emit_tmp.inputs["Color"])
    h_nt.links.new(emit_tmp.outputs["Emission"], h_out.inputs["Surface"])
    bake_pass("EMIT", img_col, 4)

    print("Baking Drivers METALLIC...", flush=True)
    met_src = h_bsdf.inputs["Metallic"].links[0].from_socket
    h_nt.links.new(met_src, emit_tmp.inputs["Color"])
    bake_pass("EMIT", img_met, 4)

    # Restore BSDF for Roughness & AO
    h_nt.links.new(h_bsdf.outputs["BSDF"], h_out.inputs["Surface"])
    h_nt.nodes.remove(emit_tmp)

    print("Baking Drivers ROUGHNESS...", flush=True)
    bake_pass("ROUGHNESS", img_rgh, 4)
    print("Baking Drivers AO...", flush=True)
    bake_pass("AO", img_ao, 24)

    def to_arr(img):
        w, h = img.size
        buf = np.empty(w * h * 4, dtype=np.float32)
        img.pixels.foreach_get(buf)
        return buf.reshape((h, w, 4))[::-1, :, :3].copy()

    nrm = to_arr(img_nrm)
    col = to_arr(img_col)
    rgh = to_arr(img_rgh)[:, :, 0]
    ao = to_arr(img_ao)[:, :, 0]
    met = to_arr(img_met)[:, :, 0]

    valid = (np.linalg.norm(nrm, axis=2) > 0.15).astype(np.uint8)

    def dilate(arr, mask, iters=10):
        out = arr.copy()
        m = mask.copy()
        k3 = np.ones((3, 3), np.uint8)
        for _ in range(iters):
            grown = cv.dilate(m, k3)
            ring = (grown > 0) & (m == 0)
            if not ring.any():
                break
            if out.ndim == 3:
                for c in range(out.shape[2]):
                    sm = cv.blur(out[:, :, c] * m, (3, 3))
                    wt = np.maximum(cv.blur(m.astype(np.float32), (3, 3)), 1e-6)
                    out[:, :, c][ring] = (sm / wt)[ring]
            else:
                sm = cv.blur(out * m, (3, 3))
                wt = np.maximum(cv.blur(m.astype(np.float32), (3, 3)), 1e-6)
                out[ring] = (sm / wt)[ring]
            m = grown
        return out

    nrm = dilate(nrm, valid, 10)
    col = dilate(col, valid, 10)
    rgh = dilate(rgh, valid, 10)
    ao = dilate(ao, valid, 10)
    met = dilate(met, valid, 10)

    empty_n = (np.linalg.norm(nrm, axis=2) < 0.15) | (nrm[:, :, 2] < 0.25)
    nrm[empty_n] = np.array([0.5, 0.5, 1.0], dtype=np.float32)
    nrm_dx = nrm.copy()
    nrm_dx[:, :, 1] = 1.0 - nrm_dx[:, :, 1]

    def lin_to_srgb(x):
        x = np.clip(x, 0.0, 1.0)
        return np.where(x <= 0.0031308, x * 12.92, 1.055 * (x ** (1.0 / 2.4)) - 0.055)

    cv.imwrite(str(out_dir / "Schraubendreher_C.png"), (lin_to_srgb(col)[:, :, ::-1] * 255).astype(np.uint8))
    cv.imwrite(str(out_dir / "Schraubendreher_DX.png"), np.clip(nrm_dx[:, :, ::-1] * 255, 0, 255).astype(np.uint8))
    # Pack ORM/ACTR: R=AO, G=Metallic, B=0.5, A=Roughness (clean single 1K packed control map!)
    actr = np.dstack((np.clip(ao, 0.2, 1.0), np.clip(met, 0.0, 1.0), np.full_like(ao, 0.5), np.clip(rgh, 0.18, 0.92)))
    cv.imwrite(str(out_dir / "Schraubendreher_ACTR.png"), np.clip(actr[:, :, [2, 1, 0, 3]] * 255, 0, 255).astype(np.uint8))
    print("Saved shared 1024x1024 driver maps (C, DX, ACTR).", flush=True)


def make_game_driver_material(out_dir, mode="Farbe"):
    mat = bpy.data.materials.new("Drivers_Game_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")

    if mode == "Draht":
        wire = nt.nodes.new("ShaderNodeWireframe")
        wire.use_pixel_size = True
        wire.inputs[0].default_value = 0.78
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.inputs[1].default_value = (0.44, 0.52, 0.58, 1.0)
        mix.inputs[2].default_value = (0.008, 0.014, 0.018, 1.0)
        nt.links.new(wire.outputs[0], mix.inputs[0])
        nt.links.new(mix.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.85
        return mat

    if mode == "Albedo":
        nt.nodes.clear()
        out_n = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        emit.inputs["Strength"].default_value = 1.0
        tex_c = nt.nodes.new("ShaderNodeTexImage")
        tex_c.image = bpy.data.images.load(str(out_dir / "Schraubendreher_C.png"), check_existing=True)
        tex_c.image.colorspace_settings.name = "sRGB"
        nt.links.new(tex_c.outputs["Color"], emit.inputs["Color"])
        nt.links.new(emit.outputs["Emission"], out_n.inputs["Surface"])
        return mat

    tex_dx = nt.nodes.new("ShaderNodeTexImage")
    tex_dx.image = bpy.data.images.load(str(out_dir / "Schraubendreher_DX.png"), check_existing=True)
    tex_dx.image.colorspace_settings.name = "Non-Color"
    flip_g = nt.nodes.new("ShaderNodeMixRGB")
    flip_g.blend_type = "DIFFERENCE"
    flip_g.inputs[0].default_value = 1.0
    flip_g.inputs[2].default_value = (0.0, 1.0, 0.0, 1.0)
    nt.links.new(tex_dx.outputs["Color"], flip_g.inputs[1])
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(flip_g.outputs[0], nmap.inputs["Color"])

    if mode == "Grau":
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.72
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
        return mat

    if mode == "GrauRoh":
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.72
        return mat

    tex_c = nt.nodes.new("ShaderNodeTexImage")
    tex_c.image = bpy.data.images.load(str(out_dir / "Schraubendreher_C.png"), check_existing=True)
    tex_c.image.colorspace_settings.name = "sRGB"

    tex_actr = nt.nodes.new("ShaderNodeTexImage")
    tex_actr.image = bpy.data.images.load(str(out_dir / "Schraubendreher_ACTR.png"), check_existing=True)
    tex_actr.image.colorspace_settings.name = "Non-Color"
    tex_actr.image.alpha_mode = "CHANNEL_PACKED"

    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tex_actr.outputs["Color"], sep.inputs["Color"])

    ao_mix = nt.nodes.new("ShaderNodeMixRGB")
    ao_mix.blend_type = "MULTIPLY"
    ao_mix.inputs[0].default_value = 0.25
    nt.links.new(tex_c.outputs["Color"], ao_mix.inputs[1])
    nt.links.new(sep.outputs["Red"], ao_mix.inputs[2])

    nt.links.new(ao_mix.outputs[0], bsdf.inputs["Base Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Metallic"])
    nt.links.new(tex_actr.outputs["Alpha"], bsdf.inputs["Roughness"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def make_context_material(name, col, metallic, rough, mode="Farbe"):
    mat = bpy.data.materials.new(name + "_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    if mode == "Albedo":
        nt.nodes.clear()
        out_n = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        emit.inputs["Color"].default_value = (*col, 1.0)
        nt.links.new(emit.outputs["Emission"], out_n.inputs["Surface"])
        return mat
    if mode in ("Grau", "GrauRoh", "Draht"):
        bsdf.inputs["Base Color"].default_value = (0.28, 0.28, 0.28, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.85
        return mat
    bsdf.inputs["Base Color"].default_value = (*col, 1.0)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = rough
    return mat


def verify_and_export(low_obj, high_obj, out_dir):
    bpy.ops.object.select_all(action="DESELECT")
    clone = low_obj.copy()
    clone.data = low_obj.data.copy()
    clone.name = "SM_Schraubendreher_Satz_LOD0"
    bpy.context.scene.collection.objects.link(clone)
    clone.data.materials.clear()
    clone.data.materials.append(bpy.data.materials.new("M_Schraubendreher"))
    clone.select_set(True)
    bpy.context.view_layer.objects.active = clone

    fbx_path = out_dir / "SM_Schraubendreher_Satz_LOD0.fbx"
    bpy.ops.export_scene.fbx(
        filepath=str(fbx_path),
        use_selection=True,
        apply_scale_options="FBX_SCALE_ALL",
        axis_forward="-Y",
        axis_up="Z",
        mesh_smooth_type="FACE",
        use_mesh_modifiers=True,
        add_leaf_bones=False,
        path_mode="STRIP",
    )

    def count_tris(objs):
        return sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in objs)

    low_tris = count_tris([clone])
    high_tris = count_tris([high_obj])

    mesh = clone.data
    mesh.calc_loop_triangles()
    uvs = mesh.uv_layers["UVMap"].data
    uv_min, uv_max = [1e9, 1e9], [-1e9, -1e9]
    zero_uv_tris = 0
    for lt in mesh.loop_triangles:
        p0, p1, p2 = uvs[lt.loops[0]].uv, uvs[lt.loops[1]].uv, uvs[lt.loops[2]].uv
        for p in (p0, p1, p2):
            uv_min[0], uv_min[1] = min(uv_min[0], p.x), min(uv_min[1], p.y)
            uv_max[0], uv_max[1] = max(uv_max[0], p.x), max(uv_max[1], p.y)
        if abs((p1.x - p0.x) * (p2.y - p0.y) - (p2.x - p0.x) * (p1.y - p0.y)) * 0.5 < 1e-12:
            zero_uv_tris += 1

    bpy.data.objects.remove(clone, do_unlink=True)

    prev = set(bpy.data.objects.keys())
    bpy.ops.import_scene.fbx(filepath=str(fbx_path))
    reimp = [bpy.data.objects[n] for n in bpy.data.objects.keys() if n not in prev]
    re_tris = count_tris(reimp)
    for o in reimp:
        bpy.data.objects.remove(o, do_unlink=True)

    stats = {
        "drivers": [d["name"] for d in DRIVERS],
        "high_triangles": int(high_tris),
        "low_triangles": int(low_tris),
        "reimported_triangles": int(re_tris),
        "zero_uv_triangles": int(zero_uv_tris),
        "uv_bounds": [[round(uv_min[0], 4), round(uv_min[1], 4)], [round(uv_max[0], 4), round(uv_max[1], 4)]],
        "fbx_bytes": fbx_path.stat().st_size,
        "textures": {p.name: p.stat().st_size for p in sorted(out_dir.glob("*.png"))},
    }
    (out_dir / "schraubendreher_probe.json").write_text(json.dumps(stats, indent=2))
    print("VERIFY:", json.dumps(stats, indent=2), flush=True)
    assert re_tris == low_tris, f"Roundtrip mismatch: {re_tris} vs {low_tris}"
    assert zero_uv_tris == 0, f"Zero UV triangles found: {zero_uv_tris}"
    return stats


def render_views(root, modes, quick=False):
    out_dir, high_dir, bilder_dir = root / "spiel", root / "hoch", root / "bilder"
    bilder_dir.mkdir(exist_ok=True)

    bpy.ops.wm.open_mainfile(filepath=str(high_dir / "Schraubendreher_Hoch.blend"))
    scene = bpy.context.scene
    setup_shared_world_lighting(scene, root / "scans")

    low_obj = bpy.data.objects["Schraubendreher_Low"]
    high_obj = bpy.data.objects["Schraubendreher_High"]
    rail_obj = bpy.data.objects["ContextRackRail"]
    board_obj = bpy.data.objects["ContextBackboard"]

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.max_bounces = 6
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = 900 if quick else 1800
    scene.render.resolution_y = scene.render.resolution_x * 9 // 16
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"

    cam_data = bpy.data.cameras.new("ProbeCam")
    cam_obj = bpy.data.objects.new("ProbeCam", cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj

    # Makro-Schlitz: tight 11cm macro on SL80 forged keystone blade & curved transition (ZERO step!)
    # Makro-Kreuz: tight 10cm macro on PH2 ISO 8764 4-flute cruciform tip & cutter runouts!
    # Spitzen: 50cm oblique close-up across all 4 tips & shanks (directly replacing Werkstatt 03 Spitzen!)
    # Satz: full uncropped 4-driver set with handles, ferrules, hex bolsters, shanks & tips in rack!
    cameras = {
        "Makro-Schlitz": ((-0.165, -0.095, 0.012), (-0.202, 0.0, 0.022), 55.0),
        "Makro-Kreuz": ((-0.032, -0.088, 0.090), (-0.067, 0.0, 0.102), 55.0),
        "Spitzen": ((-0.22, -0.52, 0.055), (0.00, 0.0, 0.082), 40.0),
        "Satz": ((-0.18, -1.04, 0.235), (0.00, 0.0, 0.240), 38.0),
    }

    for mode in modes:
        is_high = mode == "Hoch"
        low_obj.hide_render = is_high
        high_obj.hide_render = not is_high

        mat = make_game_driver_material(out_dir, "GrauRoh" if is_high else mode)
        target = high_obj if is_high else low_obj
        target.data.materials.clear()
        target.data.materials.append(mat)

        rail_obj.data.materials.clear()
        rail_obj.data.materials.append(make_context_material("Rail", (0.20, 0.195, 0.185), 0.78, 0.52, mode))
        board_obj.data.materials.clear()
        board_obj.data.materials.append(make_context_material("Board", (0.085, 0.092, 0.088), 0.12, 0.78, mode))

        scene.cycles.samples = 4 if mode == "Albedo" else (12 if quick else (18 if mode in ("Draht", "Grau", "Hoch") else 32))
        apply_view_settings(scene, mode)

        vlist = ["Makro-Schlitz", "Makro-Kreuz"] if is_high else ["Makro-Schlitz", "Makro-Kreuz", "Spitzen", "Satz"]
        for vname in vlist:
            pos, aim, lens = cameras[vname]
            cam_obj.location = pos
            cam_obj.rotation_euler = (Vector(aim) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
            cam_data.lens = lens
            cam_data.clip_start = 0.005
            out_path = bilder_dir / f"{mode}-{vname}.png"
            scene.render.filepath = str(out_path)
            print(f"Rendering {out_path.name}...", flush=True)
            bpy.ops.render.render(write_still=True)


def build_all(root):
    out_dir, high_dir, scans_dir = root / "spiel", root / "hoch", root / "scans"
    out_dir.mkdir(parents=True, exist_ok=True)
    high_dir.mkdir(parents=True, exist_ok=True)

    bpy.ops.wm.read_factory_settings(use_empty=True)

    m_lo, m_cg = build_driver_set(False)
    m_hi, _ = build_driver_set(True)
    m_hi.materials.append(make_high_driver_material(scans_dir))

    o_lo = bpy.data.objects.new("Schraubendreher_Low", m_lo)
    o_hi = bpy.data.objects.new("Schraubendreher_High", m_hi)
    o_cg = bpy.data.objects.new("Schraubendreher_Cage", m_cg)
    for o in (o_lo, o_hi, o_cg):
        bpy.context.scene.collection.objects.link(o)

    bake_driver_maps(o_lo, o_hi, o_cg, out_dir, tex_size=1024)
    bpy.data.objects.remove(o_cg, do_unlink=True)
    verify_and_export(o_lo, o_hi, out_dir)

    m_rail, m_board = build_context_rack()
    for nm, m in (("ContextRackRail", m_rail), ("ContextBackboard", m_board)):
        bpy.context.scene.collection.objects.link(bpy.data.objects.new(nm, m))

    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(high_dir / "Schraubendreher_Hoch.blend"), compress=True)
    print("Saved Schraubendreher_Hoch.blend", flush=True)


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1 :]
    workdir = Path(argv[0])
    mode = argv[1]
    extra = argv[2:]

    if mode in ("build", "all"):
        build_all(workdir)
    if mode == "render":
        quick = "test" in extra
        modes = [m for m in extra if m != "test"] or ["Grau", "Farbe", "Albedo", "Draht", "Hoch"]
        render_views(workdir, modes, quick=quick)
    elif mode == "all":
        render_views(workdir, ["Grau", "Farbe", "Albedo", "Draht", "Hoch"], quick="test" in extra)
