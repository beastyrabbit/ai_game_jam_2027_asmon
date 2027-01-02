"""High-poly & optimized game-mesh parametric builder for D12 Watchbill (Phase 2 Polish).

Strictly scoped to D12 Watchbill ONLY. Preserves exact Watchbill.json dimensions,
28-bone skeleton hinges, origin at ground (0,0,0), +X forward, +Z up, and exact
Patience weapon mount clearance (payload (1,0,44), plate 16x10x4.1 at (1,0,47.69),
11.86 cm ground clearance, hover-only reload).

Phase 2 Polish fixes all 5 items from 3D-Leitung review of 4ca47323:
  1. Continuous angle-safe UVs (no bevel seams -> zero 50 cm sawtooth artifacts),
     zero shin-armor/oleo cylinder intersection (concentric stand-off collar),
     luminous multi-coated AR optical glass + visible inner brass iris ring.
  2. Rich aft bulkhead & swept wing-box details (aft louver bay, bolted avionics
     hatch, fuel/power conduits with P-clamps, recovery shackle, spar ribs).
  3. Bold field-retrofit variations on 3 of 8 vector pods (large bolted steel
     repair patch + primer-grey cowl on Drive_-1_1, debris-guard cowling on
     Drive_-1_3, full brass clamp band & probe on Drive_1_0) with zero extra maps.
  4. Streamlined forged VTOL articulated landing skids (replacing boxy feet) +
     tapered aerodynamic wheel-well fairings + tight horizontal flight retraction.
  5. Lean LOD0 <= 60,000 triangles (High-Poly ~180K tris -> clean game LOD0) for
     <= 4.5 MB packed Unreal budget!

All coordinates are in centimetres (Blender scene scale_length = 0.01, 1 BU = 1 cm).
"""

import math
import sys
from pathlib import Path
import bmesh
import bpy
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
import drone_decals as dd

MAT_NAMES = [
    "M_WB_CeramicBeige",   # 0: Matte worn CARC desert beige (base armor)
    "M_WB_DarkSteel",      # 1: Neutral rougher structural gunmetal steel + top dust
    "M_WB_HeatMetal",      # 2: Titanium/Inconel exhaust throat & inner flaps (heat bluing/soot/oil)
    "M_WB_MachinedSteel",  # 3: Chrome oleo rods, hydraulic pushrods, trunnion pins, recoil rails
    "M_WB_Brass",          # 4: Aged military brass bolts, bushings, iris ring, hose ferrules
    "M_WB_Rubber",         # 5: Matte vulcanized rubber skid soles, braided hose jacket, seals
    "M_WB_OpticsGlass",    # 6: Multi-coated convex AR optical lens glass
    "M_WB_AmberLight",     # 7: EXACTLY TWO calm amber navigation lamps on visor cheeks
    "M_WB_Decal",          # 8: Floating conformal Mesh-Decals (shared fleet Trim/Decal atlas, 2.2 mm offset)
]

M_BEIGE = 0
M_STEEL = 1
M_HEAT = 2
M_CHROME = 3
M_BRASS = 4
M_RUBBER = 5
M_GLASS = 6
M_AMBER = 7
M_DECAL = 8

DATUM = 78.0
HINGES_CM = {
    "root": ((0.0, 0.0, 0.0), None),
    "chassis": ((0.0, 0.0, 78.0), "root"),
    "brow": ((59.0, 0.0, 78.0), "chassis"),
    "antenna_-1": ((-48.0, -14.0, 90.0), "chassis"),
    "antenna_1": ((-48.0, 14.0, 90.0), "chassis"),
    "Drive_-1_0": ((-51.0, -62.0, 86.0), "chassis"),
    "flap_-1_0": ((-58.2, -82.0, 67.6), "Drive_-1_0"),
    "Drive_-1_1": ((-20.0, -53.4, 83.9), "chassis"),
    "flap_-1_1": ((-27.2, -73.4, 65.5), "Drive_-1_1"),
    "Drive_-1_2": ((11.0, -44.8, 81.8), "chassis"),
    "flap_-1_2": ((3.8, -64.8, 63.4), "Drive_-1_2"),
    "Drive_-1_3": ((42.0, -36.2, 79.7), "chassis"),
    "flap_-1_3": ((34.8, -56.2, 61.3), "Drive_-1_3"),
    "Drive_1_0": ((-51.0, 62.0, 86.0), "chassis"),
    "flap_1_0": ((-58.2, 82.0, 67.6), "Drive_1_0"),
    "Drive_1_1": ((-20.0, 53.4, 83.9), "chassis"),
    "flap_1_1": ((-27.2, 73.4, 65.5), "Drive_1_1"),
    "Drive_1_2": ((11.0, 44.8, 81.8), "chassis"),
    "flap_1_2": ((3.8, 64.8, 63.4), "Drive_1_2"),
    "Drive_1_3": ((42.0, 36.2, 79.7), "chassis"),
    "flap_1_3": ((34.8, 56.2, 61.3), "Drive_1_3"),
    "swivel": ((0.0, 0.0, 63.0), "chassis"),
    "shoe": ((2.0, 0.0, 50.0), "swivel"),
    "strut_-1_0": ((-32.0, -21.0, 58.0), "chassis"),
    "strut_-1_1": ((40.0, -21.0, 58.0), "chassis"),
    "strut_1_0": ((-32.0, 21.0, 58.0), "chassis"),
    "strut_1_1": ((40.0, 21.0, 58.0), "chassis"),
    "payload": ((1.0, 0.0, 44.0), "shoe"),
}

PARTS_SPEC = {
    "Frame": "keel",
    "Face": "visor",
    "Antenna": "paired_fins",
    "Drive": "vector",
    "Mount": "yoke",
    "Weapon": "patience",
}


def slot_for_bone(key):
    return {
        "antenna": "Antenna",
        "brow": "Face",
        "Drive": "Drive",
        "flap": "Drive",
        "swivel": "Mount",
        "shoe": "Mount",
        "payload": "Weapon",
    }.get(key.split("_")[0], "Frame")


# ---------------------------------------------------------------------------
# Low-level BMesh hard-surface primitives (working directly in cm)
# ---------------------------------------------------------------------------


def _basis_from_dir(direction: Vector):
    z = direction.normalized()
    ref = Vector((0.0, 0.0, 1.0)) if abs(z.z) < 0.92 else Vector((1.0, 0.0, 0.0))
    x = ref.cross(z).normalized()
    y = z.cross(x).normalized()
    return Matrix(((x.x, y.x, z.x, 0.0), (x.y, y.y, z.y, 0.0), (x.z, y.z, z.z, 0.0), (0.0, 0.0, 0.0, 1.0)))


def _tag_faces(faces, mat_idx):
    for f in faces:
        if f.is_valid:
            f.material_index = mat_idx
            f.smooth = True


def _bevel_edges(bm, edges, width, segs, mat_idx):
    if width <= 0.0 or segs <= 0 or not edges:
        return
    valid = [e for e in edges if e.is_valid and not e.is_boundary]
    if not valid:
        return
    res = bmesh.ops.bevel(
        bm,
        geom=valid,
        offset=width,
        offset_type="OFFSET",
        segments=segs,
        profile=0.5,
        affect="EDGES",
        clamp_overlap=True,
    )
    _tag_faces(res.get("faces", []), mat_idx)


def add_box(bm, center, size, mat_idx, rot_deg=(0, 0, 0), bevel=0.25, segs=1):
    mat = (
        Matrix.Translation(Vector(center))
        @ Euler(tuple(math.radians(a) for a in rot_deg), "XYZ").to_matrix().to_4x4()
        @ Matrix.Diagonal((size[0], size[1], size[2], 1.0))
    )
    res = bmesh.ops.create_cube(bm, size=1.0, matrix=mat)
    verts = set(res["verts"])
    faces = [f for f in bm.faces if all(v in verts for v in f.verts)]
    _tag_faces(faces, mat_idx)
    edges = [e for e in bm.edges if e.verts[0] in verts and e.verts[1] in verts]
    _bevel_edges(bm, edges, bevel, segs, mat_idx)


def add_cyl(bm, p0, p1, r0, r1, mat_idx, segs=16, bevel=0.12, bsegs=1):
    a, b = Vector(p0), Vector(p1)
    vec = b - a
    length = vec.length
    if length < 1e-5:
        return
    mat = Matrix.Translation((a + b) * 0.5) @ _basis_from_dir(vec)
    res = bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segs,
        radius1=r0,
        radius2=r1,
        depth=length,
        matrix=mat,
    )
    verts = set(res["verts"])
    faces = [f for f in bm.faces if all(v in verts for v in f.verts)]
    _tag_faces(faces, mat_idx)
    if bevel > 0.0 and bsegs > 0:
        cap_edges = []
        for f in faces:
            if len(f.verts) == segs:
                cap_edges.extend(f.edges)
        _bevel_edges(bm, list(set(cap_edges)), bevel, bsegs, mat_idx)


def add_arc_shell(bm, center, r_in, r_out, z0, z1, a0_deg, a1_deg, mat_idx, segs=12):
    """Build a true concentric curved armored shell segment (e.g., non-intersecting oleo shin guard)."""
    cx, cy, cz = center
    verts_bot_in, verts_bot_out, verts_top_in, verts_top_out = [], [], [], []
    for k in range(segs + 1):
        ang = math.radians(a0_deg + (a1_deg - a0_deg) * (k / segs))
        ca, sa = math.cos(ang), math.sin(ang)
        verts_bot_in.append(bm.verts.new(Vector((cx + ca * r_in, cy + sa * r_in, cz + z0))))
        verts_bot_out.append(bm.verts.new(Vector((cx + ca * r_out, cy + sa * r_out, cz + z0))))
        verts_top_in.append(bm.verts.new(Vector((cx + ca * r_in, cy + sa * r_in, cz + z1))))
        verts_top_out.append(bm.verts.new(Vector((cx + ca * r_out, cy + sa * r_out, cz + z1))))
    created = []
    for k in range(segs):
        created.append(bm.faces.new((verts_bot_out[k], verts_bot_out[k + 1], verts_top_out[k + 1], verts_top_out[k])))
        created.append(bm.faces.new((verts_bot_in[k + 1], verts_bot_in[k], verts_top_in[k], verts_top_in[k + 1])))
        created.append(bm.faces.new((verts_top_out[k], verts_top_out[k + 1], verts_top_in[k + 1], verts_top_in[k])))
        created.append(bm.faces.new((verts_bot_in[k], verts_bot_in[k + 1], verts_bot_out[k + 1], verts_bot_out[k])))
    # End caps
    created.append(bm.faces.new((verts_bot_in[0], verts_bot_out[0], verts_top_out[0], verts_top_in[0])))
    created.append(bm.faces.new((verts_bot_out[-1], verts_bot_in[-1], verts_top_in[-1], verts_top_out[-1])))
    _tag_faces(created, mat_idx)


def add_lathe(bm, origin, axis_dir, profile_zr, mat_idx, segs=36, cap_ends=False):
    rot = _basis_from_dir(Vector(axis_dir))
    orig = Vector(origin)
    rings = []
    for az, rad in profile_zr:
        ring = []
        for i in range(segs):
            ang = 2.0 * math.pi * i / segs
            local = Vector((math.cos(ang) * rad, math.sin(ang) * rad, az))
            ring.append(bm.verts.new(orig + (rot @ local)))
        rings.append(ring)
    created = []
    for s_idx in range(len(rings) - 1):
        r0, r1 = rings[s_idx], rings[s_idx + 1]
        for k in range(segs):
            kn = (k + 1) % segs
            created.append(bm.faces.new((r0[k], r0[kn], r1[kn], r1[k])))
    if cap_ends:
        created.append(bm.faces.new(list(reversed(rings[0]))))
        created.append(bm.faces.new(rings[-1]))
    _tag_faces(created, mat_idx)


def add_loft(bm, sections, mat_idx, bevel=0.24, segs=1, cap_ends=True):
    rings = [[bm.verts.new(Vector(p)) for p in ring] for ring in sections]
    n = len(rings[0])
    created = []
    edges = []
    for s_idx in range(len(rings) - 1):
        r0, r1 = rings[s_idx], rings[s_idx + 1]
        for k in range(n):
            kn = (k + 1) % n
            f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
            created.append(f)
            edges.extend(f.edges)
    if cap_ends:
        created.append(bm.faces.new(list(reversed(rings[0]))))
        created.append(bm.faces.new(rings[-1]))
    _tag_faces(created, mat_idx)
    if bevel > 0.0 and segs > 0:
        _bevel_edges(bm, list(set(edges)), bevel, segs, mat_idx)


def add_oct_hull(bm, profiles, mat_idx, bevel=0.30, segs=1):
    oct_pts = [
        (-1.0, -0.52),
        (-0.56, -1.0),
        (0.56, -1.0),
        (1.0, -0.52),
        (1.0, 0.52),
        (0.56, 1.0),
        (-0.56, 1.0),
        (-1.0, 0.52),
    ]
    sections = [[(x, y + dy * hw, z + dz * hh) for dy, dz in oct_pts] for x, y, z, hw, hh in profiles]
    add_loft(bm, sections, mat_idx, bevel=bevel, segs=segs, cap_ends=True)


def add_plate_poly(bm, pts_xy, z0, z1, mat_idx, bevel=0.24, segs=1):
    area = sum(
        pts_xy[i][0] * pts_xy[(i + 1) % len(pts_xy)][1] - pts_xy[(i + 1) % len(pts_xy)][0] * pts_xy[i][1]
        for i in range(len(pts_xy))
    )
    pts = list(pts_xy) if area > 0 else list(reversed(pts_xy))
    v0 = [bm.verts.new(Vector((x, y, z0))) for x, y in pts]
    v1 = [bm.verts.new(Vector((x, y, z1))) for x, y in pts]
    created, edges = [], []
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        f = bm.faces.new((v0[i], v0[j], v1[j], v1[i]))
        created.append(f)
        edges.extend(f.edges)
    created.append(bm.faces.new(list(reversed(v0))))
    created.append(bm.faces.new(v1))
    _tag_faces(created, mat_idx)
    if bevel > 0.0 and segs > 0:
        _bevel_edges(bm, list(set(edges)), bevel, segs, mat_idx)


def add_fin_xz(bm, pts_xz, y_center, half_thick, mat_idx, bevel=0.2, segs=1):
    area = sum(
        pts_xz[i][0] * pts_xz[(i + 1) % len(pts_xz)][1] - pts_xz[(i + 1) % len(pts_xz)][0] * pts_xz[i][1]
        for i in range(len(pts_xz))
    )
    pts = list(pts_xz) if area > 0 else list(reversed(pts_xz))
    y0, y1 = y_center - half_thick, y_center + half_thick
    v0 = [bm.verts.new(Vector((x, y0, z))) for x, z in pts]
    v1 = [bm.verts.new(Vector((x, y1, z))) for x, z in pts]
    created, edges = [], []
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        f = bm.faces.new((v0[i], v1[i], v1[j], v0[j]))
        created.append(f)
        edges.extend(f.edges)
    created.append(bm.faces.new(v0))
    created.append(bm.faces.new(list(reversed(v1))))
    _tag_faces(created, mat_idx)
    if bevel > 0.0 and segs > 0:
        _bevel_edges(bm, list(set(edges)), bevel, segs, mat_idx)


def add_hex_bolt(bm, base_pt, normal_dir, radius, height, mat_idx=M_BRASS, hi=False):
    n = Vector(normal_dir).normalized()
    p0 = Vector(base_pt)
    if hi:
        add_cyl(bm, p0, p0 + n * (height * 0.28), radius * 1.28, radius * 1.25, M_STEEL, segs=10, bevel=0.02, bsegs=1)
    add_cyl(bm, p0 + n * (height * 0.12 if hi else 0.0), p0 + n * height, radius, radius * 0.94, mat_idx, segs=6, bevel=0.03 if hi else 0.0, bsegs=1 if hi else 0)


def add_bolt_row(bm, p0, p1, count, normal_dir, radius=0.42, height=0.32, mat_idx=M_BRASS, hi=False):
    for i in range(count):
        t = i / max(1, count - 1) if count > 1 else 0.5
        pt = Vector(p0).lerp(Vector(p1), t)
        add_hex_bolt(bm, pt, normal_dir, radius, height, mat_idx, hi=hi)


def add_bezier_corrugated_hose(bm, ctrl_pts, r_core, r_rib, mat_hose, mat_ferrule, segs_along=18, segs_rad=10, n_ribs=12):
    p0, p1, p2, p3 = [Vector(p) for p in ctrl_pts]

    def eval_pt(t):
        u = 1.0 - t
        return (u**3) * p0 + 3 * (u**2) * t * p1 + 3 * u * (t**2) * p2 + (t**3) * p3

    def eval_tan(t):
        u = 1.0 - t
        return (3 * (u**2) * (p1 - p0) + 6 * u * t * (p2 - p1) + 3 * (t**2) * (p3 - p2)).normalized()

    rings = []
    t0 = eval_tan(0.0)
    ref = Vector((0, 1, 0)) if abs(t0.y) < 0.9 else Vector((1, 0, 0))
    n_vec = ref.cross(t0).normalized()
    prev_t = t0

    steps = segs_along * 2
    for i in range(steps + 1):
        t = i / steps
        pt = eval_pt(t)
        tan = eval_tan(t)
        rot_q = prev_t.rotation_difference(tan)
        n_vec = (rot_q @ n_vec).normalized()
        b_vec = tan.cross(n_vec).normalized()
        prev_t = tan

        if 0.08 <= t <= 0.92:
            wave = 0.5 * (1.0 - math.cos(2.0 * math.pi * n_ribs * (t - 0.08) / 0.84))
            rad = r_core + (r_rib - r_core) * wave
        else:
            rad = r_core * 1.04

        ring = []
        for k in range(segs_rad):
            ang = 2.0 * math.pi * k / segs_rad
            off = (n_vec * math.cos(ang) + b_vec * math.sin(ang)) * rad
            ring.append(bm.verts.new(pt + off))
        rings.append(ring)

    created = []
    for i in range(len(rings) - 1):
        r0, r1 = rings[i], rings[i + 1]
        for k in range(segs_rad):
            kn = (k + 1) % segs_rad
            created.append(bm.faces.new((r0[k], r0[kn], r1[kn], r1[k])))
    created.append(bm.faces.new(list(reversed(rings[0]))))
    created.append(bm.faces.new(rings[-1]))
    _tag_faces(created, mat_hose)

    for t_end, sign in ((0.0, 1.0), (1.0, -1.0)):
        ep = eval_pt(t_end)
        et = eval_tan(t_end) * sign
        add_cyl(bm, ep - et * 0.5, ep + et * 2.1, r_rib * 1.36, r_rib * 1.24, mat_ferrule, segs=segs_rad, bevel=0.08, bsegs=1)
        add_cyl(bm, ep + et * 1.9, ep + et * 3.2, r_rib * 1.18, r_rib * 1.04, M_BRASS, segs=6, bevel=0.0, bsegs=0)
    for t_cl in (0.33, 0.67):
        cp = eval_pt(t_cl)
        ct = eval_tan(t_cl)
        add_cyl(bm, cp - ct * 0.85, cp + ct * 0.85, r_rib * 1.26, r_rib * 1.26, M_STEEL, segs=segs_rad, bevel=0.0, bsegs=0)
        add_box(bm, cp + Vector((0, r_rib * 1.3, 0)), (1.3, 1.1, 1.5), M_BRASS, bevel=0.06, segs=1)


def add_recessed_louver_bay(bm, origin, u_axis, v_axis, w_normal, width_u, height_v, depth_w, n_slats=5, hi=False):
    """True recessed louver bay (dark plenum pocket, beveled frame rim, angled slats & fasteners)."""
    u = Vector(u_axis).normalized()
    v = Vector(v_axis).normalized()
    w = Vector(w_normal).normalized()
    orig = Vector(origin)
    basis = Matrix(((u.x, v.x, w.x, 0), (u.y, v.y, w.y, 0), (u.z, v.z, w.z, 0), (0, 0, 0, 1)))
    bs = 1 if hi else 0

    def loc_box(cu, cv, cw, su, sv, sw, mat_idx, pitch_u_deg=0.0, bev=0.06):
        m = (
            Matrix.Translation(orig)
            @ basis
            @ Matrix.Translation(Vector((cu, cv, cw)))
            @ Euler((0.0, math.radians(pitch_u_deg), 0.0), "XYZ").to_matrix().to_4x4()
            @ Matrix.Diagonal((su, sv, sw, 1.0))
        )
        res = bmesh.ops.create_cube(bm, size=1.0, matrix=m)
        verts = set(res["verts"])
        faces = [f for f in bm.faces if all(vt in verts for vt in f.verts)]
        _tag_faces(faces, mat_idx)
        if bev > 0.0 and bs > 0:
            edges = [e for e in bm.edges if e.verts[0] in verts and e.verts[1] in verts]
            _bevel_edges(bm, edges, bev, bs, mat_idx)

    loc_box(0.0, 0.0, -depth_w, width_u + 0.6, height_v + 0.6, 0.5, M_HEAT, bev=0.0)
    rim_t = 0.85
    rim_d = depth_w + 0.55
    loc_box(0.0, (height_v + rim_t) * 0.5, -depth_w * 0.45, width_u + rim_t * 2.0, rim_t, rim_d, M_STEEL, bev=0.08)
    loc_box(0.0, -(height_v + rim_t) * 0.5, -depth_w * 0.45, width_u + rim_t * 2.0, rim_t, rim_d, M_STEEL, bev=0.08)
    loc_box((width_u + rim_t) * 0.5, 0.0, -depth_w * 0.45, rim_t, height_v, rim_d, M_STEEL, bev=0.08)
    loc_box(-(width_u + rim_t) * 0.5, 0.0, -depth_w * 0.45, rim_t, height_v, rim_d, M_STEEL, bev=0.08)
    slat_step = width_u / (n_slats + 0.6)
    for i in range(n_slats):
        cu = -width_u * 0.5 + slat_step * (i + 0.8)
        loc_box(cu, 0.0, -depth_w * 0.35, 0.42, height_v - 0.15, depth_w * 0.85, M_STEEL, pitch_u_deg=-34.0, bev=0.0)
    n_b = 4 if hi else 2
    for sv in (-1, 1):
        for i in range(n_b):
            t = i / max(1, n_b - 1) - 0.5
            bp = orig + u * (t * width_u * 0.82) + v * (sv * (height_v + rim_t) * 0.5) + w * 0.32
            add_hex_bolt(bm, bp, w, 0.24, 0.18, M_BRASS, hi=hi)


# ---------------------------------------------------------------------------
# Modular Sub-Builders for Watchbill (grouped by exact bone!)
# ---------------------------------------------------------------------------


def build_chassis_bm(hi=False):
    """Build `chassis` bone geometry:
    - Inner structural steel keel + detailed AFT BULKHEAD (louver bay, bolted avionics hatch, shackle)
    - Separated CARC-beige armor shells with true shadow seams & dorsal intake bay
    - Detailed SWEPT WING BOXES with bolted access hatches, fuel/power conduits & P-clamps, aft spar ribs
    - AERODYNAMICALLY TAPERED WHEEL-WELL FAIRINGS (replacing boxy troughs!) + forged structural carrier beams
    """
    bm = bmesh.new()
    bs = 3 if hi else 1
    cs = 28 if hi else 16

    # 1) Inner structural steel keel
    add_oct_hull(
        bm,
        [
            (-71.5, 0, DATUM - 1.0, 10.5, 6.2),
            (-56.0, 0, DATUM + 0.0, 18.0, 10.6),
            (-18.0, 0, DATUM + 1.0, 20.2, 12.2),
            (32.0, 0, DATUM + 0.0, 16.4, 10.6),
            (58.0, 0, DATUM - 2.0, 10.0, 7.2),
        ],
        M_STEEL,
        bevel=0.40,
        segs=bs,
    )
    add_oct_hull(
        bm,
        [
            (-48.0, 0, DATUM - 9.5, 11.2, 4.2),
            (-14.0, 0, DATUM - 12.2, 13.0, 4.6),
            (22.0, 0, DATUM - 12.2, 12.6, 4.4),
            (44.0, 0, DATUM - 7.5, 9.2, 3.6),
        ],
        M_STEEL,
        bevel=0.32,
        segs=bs,
    )

    # FIX 2: Detailed AFT TAIL BULKHEAD (replaces empty shiny aft block in wb-hdri-heck-2m.webp!)
    # Recessed aft heat-exchanger exhaust louver bay on tail transom (X = -71.5)
    add_recessed_louver_bay(
        bm,
        origin=(-71.4, 0.0, DATUM - 1.2),
        u_axis=(0, 1, 0),
        v_axis=(0, 0, 1),
        w_normal=(-1, 0, 0),
        width_u=13.5,
        height_v=6.8,
        depth_w=2.0,
        n_slats=5,
        hi=hi,
    )
    # Bolted aft recovery tow shackle + dual armored heat-dump pipes flanking tail louver
    add_box(bm, (-71.2, 0.0, DATUM - 6.2), (2.4, 4.8, 2.2), M_STEEL, bevel=0.14, segs=1)
    add_cyl(bm, (-72.6, -2.6, DATUM - 6.2), (-72.6, 2.6, DATUM - 6.2), 0.65, 0.65, M_CHROME, segs=10, bevel=0.04, bsegs=1)
    for s in (-1, 1):
        add_cyl(bm, (-64.0, s * 11.8, DATUM - 1.5), (-72.2, s * 10.6, DATUM - 2.2), 1.85, 1.65, M_HEAT, segs=14 if hi else 10, bevel=0.08, bsegs=1)
        # Bolted diagonal aft avionics access plate on rear keel cheek
        add_box(bm, (-63.5, s * 14.5, DATUM + 3.0), (11.5, 1.2, 6.2), M_BEIGE, rot_deg=(0, 0, s * 24), bevel=0.14, segs=1)
        add_bolt_row(bm, (-66.5, s * 14.0, DATUM + 5.2), (-59.5, s * 16.5, DATUM + 5.2), 3, (0, s, 0), 0.3, 0.2, M_BRASS, hi=hi)

    # 2) Separated upper CARC-beige armor shells with softer rounded chamfers (0.48 cm) & true shadow seams
    b_soft = 4 if hi else 2
    add_oct_hull(
        bm,
        [
            (-64.5, 0, DATUM + 10.4, 10.5, 2.2),
            (-48.0, 0, DATUM + 13.8, 14.4, 4.2),
            (-26.2, 0, DATUM + 14.8, 14.2, 4.2),
        ],
        M_BEIGE,
        bevel=0.48,
        segs=b_soft,
    )
    # Aft recessed circular diagnostic port + bolted cover plate on rear dorsal deck
    add_cyl(bm, (-55.5, 0.0, DATUM + 14.5), (-55.5, 0.0, DATUM + 16.2), 3.6, 3.3, M_STEEL, segs=cs, bevel=0.12, bsegs=1)
    add_cyl(bm, (-55.5, 0.0, DATUM + 16.0), (-55.5, 0.0, DATUM + 16.6), 2.3, 2.1, M_BRASS, segs=12, bevel=0.06, bsegs=1)

    # Central removable maintenance hatch
    add_oct_hull(
        bm,
        [
            (-25.0, 0, DATUM + 15.0, 13.6, 4.0),
            (12.0, 0, DATUM + 14.5, 12.2, 3.8),
            (24.0, 0, DATUM + 12.2, 8.8, 2.6),
        ],
        M_BEIGE,
        bevel=0.46,
        segs=b_soft,
    )
    add_plate_poly(
        bm,
        [(-34.0, -6.2), (14.0, -6.2), (24.0, 0.0), (14.0, 6.2), (-34.0, 6.2), (-40.0, 0.0)],
        DATUM + 18.0,
        DATUM + 19.6,
        M_STEEL,
        bevel=0.20,
        segs=bs,
    )
    add_recessed_louver_bay(
        bm,
        origin=(-15.0, 0.0, DATUM + 19.55),
        u_axis=(1, 0, 0),
        v_axis=(0, 1, 0),
        w_normal=(0, 0, 1),
        width_u=22.0,
        height_v=8.4,
        depth_w=1.8,
        n_slats=7,
        hi=hi,
    )
    for lx in (-34.5, 15.5):
        add_box(bm, (lx, 0.0, DATUM + 20.1), (2.2, 3.6, 1.4), M_STEEL, bevel=0.12, segs=1)
        add_cyl(bm, (lx, -2.0, DATUM + 20.3), (lx, 2.0, DATUM + 20.3), 0.45, 0.45, M_CHROME, segs=8, bevel=0.0, bsegs=0)

    for s in (-1, 1):
        add_bolt_row(bm, (-32.0, s * 5.2, DATUM + 19.6), (12.0, s * 5.2, DATUM + 19.6), 6 if hi else 4, (0, 0, 1), 0.4, 0.28, M_BRASS, hi=hi)
        add_oct_hull(
            bm,
            [
                (-66.0, s * 16.5, DATUM + 1.5, 5.8, 6.6),
                (-48.0, s * 20.5, DATUM + 3.5, 8.5, 9.2),
                (-22.0, s * 19.5, DATUM + 4.5, 8.0, 9.6),
                (14.0, s * 14.5, DATUM + 5.5, 6.2, 7.2),
            ],
            M_STEEL,
            bevel=0.32,
            segs=bs,
        )
        add_oct_hull(
            bm,
            [
                (-58.0, s * 18.0, DATUM + 9.2, 5.6, 2.2),
                (-44.0, s * 20.0, DATUM + 12.2, 7.0, 2.4),
                (-24.0, s * 19.0, DATUM + 12.6, 6.8, 2.4),
                (-14.0, s * 17.5, DATUM + 12.2, 4.8, 1.8),
            ],
            M_BEIGE,
            bevel=0.40,
            segs=b_soft,
        )
        add_bolt_row(bm, (-52.0, s * 19.5, DATUM + 14.2), (-20.0, s * 18.8, DATUM + 14.5), 4 if hi else 3, (0, 0, 1), 0.36, 0.24, M_BRASS, hi=hi)

        # FIX 2: Detailed SWEPT WING BOXES (bolted hatches, aft structural ribs, fuel/power conduits + clamps!)
        add_plate_poly(
            bm,
            [(-60.0, s * 14.0), (-68.0, s * 56.0), (-48.0, s * 66.0), (34.0, s * 35.0), (49.0, s * 13.0)],
            DATUM - 3.6,
            DATUM + 3.4,
            M_STEEL,
            bevel=0.40,
            segs=bs,
        )
        add_plate_poly(
            bm,
            [(-56.0, s * 19.0), (-61.0, s * 42.0), (-42.0, s * 56.0), (24.0, s * 33.0), (41.0, s * 18.0)],
            DATUM + 3.8,
            DATUM + 6.6,
            M_BEIGE,
            bevel=0.42,
            segs=b_soft,
        )
        add_bolt_row(bm, (-52.0, s * 22.0, DATUM + 6.6), (34.0, s * 20.0, DATUM + 6.6), 6 if hi else 5, (0, 0, 1), 0.4, 0.24, M_BRASS, hi=hi)
        # Rear wing-spar stiffening ribs & armored fuel/data feed pipe along trailing edge (breaks up empty rear wing box!)
        for k_rib in range(4):
            t_r = (k_rib + 0.5) / 4.0
            rx = -60.0 - 7.5 * t_r
            ry = s * (18.0 + 36.0 * t_r)
            add_box(bm, (rx - 1.2, ry, DATUM - 0.1), (3.4, 1.8, 6.2), M_STEEL, rot_deg=(0, 0, s * 12), bevel=0.1, segs=1)
        # External hydraulic/fuel manifold pipe running along rear wing spar with brass P-clamps
        add_cyl(bm, (-61.8, s * 16.0, DATUM + 1.4), (-69.4, s * 54.0, DATUM + 1.4), 1.05, 1.05, M_HEAT, segs=12 if hi else 8, bevel=0.04, bsegs=1)
        add_cyl(bm, (-61.8, s * 16.0, DATUM - 1.6), (-69.4, s * 54.0, DATUM - 1.6), 0.85, 0.85, M_RUBBER, segs=10 if hi else 8, bevel=0.0, bsegs=0)
        for t_c in (0.2, 0.5, 0.8):
            cx = -61.8 - 7.6 * t_c
            cy = s * (16.0 + 38.0 * t_c)
            add_box(bm, (cx, cy, DATUM - 0.1), (2.4, 1.6, 5.2), M_BRASS, bevel=0.08, segs=1)

        # FIX 4: AERODYNAMICALLY TAPERED WHEEL-WELL FAIRINGS (replaces boxy rectangular troughs!)
        # + visible forged structural carrier beam transferring landing load into keel!
        for x_st in (-32.0, 40.0):
            y_st = s * 21.0
            bay_x = x_st - 11.0
            bay_len = 32.0
            bay_w = 12.2
            bay_top = 73.0
            bay_bot = 60.4
            # Forged lateral structural carrier beam bridging keel -> wheel well
            add_box(bm, (x_st + 2.0, s * 17.5, 66.0), (11.2, 16.2, 8.6), M_STEEL, bevel=0.32, segs=bs)
            add_box(bm, (x_st + 2.0, s * 13.8, 61.0), (8.0, 6.2, 5.4), M_STEEL, rot_deg=(s * -32, 0, 0), bevel=0.2, segs=1)
            add_bolt_row(bm, (x_st - 2.0, s * 12.2, 62.0), (x_st + 6.0, s * 12.2, 62.0), 3, (0, -s, 0), 0.4, 0.28, M_BRASS, hi=hi)
            # Deep dark structural bay ceiling
            add_box(bm, (bay_x, y_st, bay_top), (bay_len, bay_w, 1.8), M_HEAT, bevel=0.1, segs=1)
            # Tapered aerodynamic side walls (raked upward at aft end so NO boxy rectangular rear overhang!)
            for dy_w in (-bay_w * 0.5, bay_w * 0.5):
                add_fin_xz(
                    bm,
                    [
                        (bay_x + bay_len * 0.5, bay_bot),
                        (bay_x + bay_len * 0.5 + 3.5, bay_top),
                        (bay_x - bay_len * 0.5 - 4.5, bay_top),
                        (bay_x - bay_len * 0.5 + 2.0, bay_bot + 1.8),
                        (bay_x + 4.0, bay_bot),
                    ],
                    y_st + dy_w,
                    0.95,
                    M_STEEL,
                    bevel=0.16,
                    segs=1,
                )
            # Angled forward & aft sloped bay fairings blending cleanly into wing/belly!
            add_box(bm, (bay_x + bay_len * 0.5 + 1.2, y_st, 66.8), (2.6, bay_w + 1.8, 12.4), M_STEEL, rot_deg=(0, 18, 0), bevel=0.18, segs=1)
            add_box(bm, (bay_x - bay_len * 0.5 - 1.2, y_st, 67.6), (2.6, bay_w + 1.8, 11.4), M_STEEL, rot_deg=(0, -28, 0), bevel=0.18, segs=1)
            # Chamfered ceramic aerodynamic fairing cheek + hinged bay lip door
            add_box(bm, (bay_x + 1.0, y_st + s * (bay_w * 0.5 + 1.0), 63.6), (28.0, 1.6, 5.2), M_BEIGE, rot_deg=(s * 18, 0, 0), bevel=0.16, segs=1)
            add_bolt_row(bm, (bay_x - 10.0, y_st + s * (bay_w * 0.5 + 1.7), 64.5), (bay_x + 12.0, y_st + s * (bay_w * 0.5 + 1.7), 64.5), 4, (0, s, 0), 0.3, 0.2, M_BRASS, hi=hi)
            # Internal transverse bulkhead ribs
            for rx in (-9.0, -1.0, 6.5):
                add_box(bm, (bay_x + rx, y_st, bay_top - 2.2), (1.3, bay_w - 1.6, 3.4), M_STEEL, bevel=0.08, segs=1)
            # Forged twin-ear trunnion carrier clevis holding strut pivot (x_st, y_st, 58)
            for dy_ear in (-3.8, 3.8):
                add_box(bm, (x_st, y_st + dy_ear, 63.4), (7.4, 2.0, 11.6), M_STEEL, bevel=0.2, segs=1)
                add_cyl(bm, (x_st, y_st + dy_ear - 1.2, 58.0), (x_st, y_st + dy_ear + 1.2, 58.0), 3.5, 3.5, M_STEEL, segs=cs, bevel=0.14, bsegs=1)
            add_cyl(bm, (x_st, y_st - 5.5, 58.0), (x_st, y_st + 5.5, 58.0), 2.0, 2.0, M_CHROME, segs=cs, bevel=0.08, bsegs=1)
            for dy_n in (-5.6, 5.6):
                add_hex_bolt(bm, (x_st, y_st + dy_n, 58.0), (0, 1 if dy_n > 0 else -1, 0), 1.4, 0.8, M_BRASS, hi=hi)
            add_box(bm, (x_st - 10.0, y_st, 68.8), (4.2, 4.6, 4.2), M_STEEL, bevel=0.14, segs=1)

    return bm


def build_brow_bm(hi=False):
    """Build `brow` bone geometry (Face/visor at (59, 0, 78)):
    - Clean physical separation between upper ceramic nose hood, glare shield, sensor cheek box & lower chin
      so Cycles cage baking has ZERO T-junction ray-hit smears at 50 cm!
    - Softer molded-composite ceramic bevels (0.46 cm, segs=4/2) + AR convex glass & visible brass/chrome iris!
    """
    bm = bmesh.new()
    bs = 3 if hi else 1
    b_soft = 4 if hi else 2
    ls = 64 if hi else 32

    for s in (-1, 1):
        # Upper ceramic nose carapace shells: clean 0.8 cm center shadow seam & clean step above glare shield (ZERO corner smear!)
        add_oct_hull(
            bm,
            [
                (19.5, s * 9.8, DATUM + 8.6, 7.2, 5.2),
                (48.0, s * 9.0, DATUM + 7.8, 7.3, 4.7),
                (67.8, s * 6.5, DATUM + 4.8, 5.8, 2.5),
                (73.8, s * 4.5, DATUM + 4.0, 3.8, 1.3),
            ],
            M_BEIGE,
            bevel=0.46,
            segs=b_soft,
        )
        add_bolt_row(bm, (28.0, s * 10.2, DATUM + 13.0), (62.0, s * 6.8, DATUM + 7.9), 4 if hi else 3, (0.2, s * 0.25, 0.95), 0.34, 0.22, M_BRASS, hi=hi)
        # Lower steel chin fairing stepped cleanly BELOW vertical sensor cheek box (eliminates lower cheek bake smear!)
        add_oct_hull(
            bm,
            [
                (29.0, s * 13.5, DATUM - 7.6, 3.8, 3.8),
                (55.0, s * 12.2, DATUM - 8.4, 3.5, 2.8),
                (69.2, s * 7.4, DATUM - 8.1, 2.8, 1.4),
            ],
            M_STEEL,
            bevel=0.34,
            segs=bs,
        )
        add_recessed_louver_bay(
            bm,
            origin=(42.0, s * 16.4, DATUM + 1.0),
            u_axis=(1, 0, 0),
            v_axis=(0, 0, 1),
            w_normal=(0, s, 0),
            width_u=14.0,
            height_v=4.6,
            depth_w=1.4,
            n_slats=4,
            hi=hi,
        )

    # Deep shadowed optics chamber (clean vertical steps, zero grazing T-junction overlap!)
    add_box(bm, (61.5, 0.0, DATUM - 2.1), (4.2, 20.0, 8.2), M_HEAT, bevel=0.20, segs=1)
    add_plate_poly(bm, [(59.5, -12.4), (74.8, -9.2), (74.8, 9.2), (59.5, 12.4)], DATUM + 1.6, DATUM + 3.2, M_STEEL, bevel=0.28, segs=b_soft)
    add_plate_poly(bm, [(59.5, -11.4), (72.6, -8.8), (72.6, 8.8), (59.5, 11.4)], DATUM - 7.4, DATUM - 6.0, M_STEEL, bevel=0.24, segs=b_soft)
    for s in (-1, 1):
        add_box(bm, (66.8, s * 10.6, DATUM - 2.1), (11.2, 2.2, 7.4), M_STEEL, rot_deg=(0, 0, s * -13), bevel=0.26, segs=b_soft)

    # FIX 1: Optical turret seated slightly further forward (X = 68.2) so HDRI catches convex glass & brass iris ring!
    add_box(bm, (66.0, -2.5, DATUM - 2.2), (5.6, 8.6, 7.2), M_STEEL, bevel=0.22, segs=bs)
    lens_ctr = (68.2, -2.5, DATUM - 2.2)
    bezel_profile = [
        (-1.4, 3.80),
        (0.0, 3.80),
        (0.20, 3.60),
        (1.00, 3.60),
        (1.20, 3.34),
        (3.25, 3.18),  # hood tip at X = 71.45 (clearly recessed under 74.8 brow, yet catches skylight!)
        (3.45, 2.96),
        (3.45, 2.60),
        (3.22, 2.46),
        (2.35, 2.40),
        (2.25, 2.15),
        (-0.2, 2.15),
    ]
    add_lathe(bm, lens_ctr, (1, 0, 0), bezel_profile, M_STEEL, segs=ls, cap_ends=False)
    # Outer brass calibration ring + VISIBLE inner machined brass/chrome iris aperture ring!
    add_lathe(bm, lens_ctr, (1, 0, 0), [(0.98, 3.62), (1.08, 3.70), (1.46, 3.70), (1.56, 3.58)], M_BRASS, segs=ls)
    add_lathe(bm, lens_ctr, (1, 0, 0), [(1.85, 2.14), (2.15, 2.14), (2.15, 1.72), (1.85, 1.62)], M_BRASS, segs=ls)
    add_lathe(bm, lens_ctr, (1, 0, 0), [(1.35, 1.65), (1.65, 1.28), (1.65, 1.05), (1.35, 1.05)], M_CHROME, segs=ls)
    # Prominent convex AR-coated optical glass meniscus lens seated cleanly forward at Z = 2.05..2.85!
    glass_prof = []
    for k in range(8):
        t = k / 7.0
        r = 2.12 * (1.0 - t) + 0.34 * t
        z = 1.92 + 0.92 * math.sqrt(max(0.0, 1.0 - (r / 2.38) ** 2))
        glass_prof.append((z, r))
    add_lathe(bm, lens_ctr, (1, 0, 0), glass_prof, M_GLASS, segs=ls, cap_ends=True)
    for k in range(8):
        ang = k * math.pi / 4.0 + math.pi / 8.0
        bp = (lens_ctr[0] + 0.25, lens_ctr[1] + math.cos(ang) * 3.85, lens_ctr[2] + math.sin(ang) * 3.85)
        add_hex_bolt(bm, bp, (1, 0, 0), 0.22, 0.22, M_BRASS, hi=hi)

    # Secondary FLIR / laser rangefinder recessed aperture with bright AR germanium glass
    add_box(bm, (67.2, 4.4, DATUM - 2.2), (6.2, 5.2, 5.4), M_STEEL, bevel=0.20, segs=bs)
    add_box(bm, (69.6, 4.4, DATUM - 2.2), (2.2, 4.0, 3.8), M_HEAT, bevel=0.10, segs=1)
    add_box(bm, (70.35, 4.4, DATUM - 2.2), (0.45, 3.4, 3.0), M_GLASS, bevel=0.05, segs=1)
    for gy in (3.2, 5.6):
        add_cyl(bm, (71.1, gy, DATUM - 4.2), (71.1, gy, DATUM - 0.2), 0.22, 0.22, M_STEEL, segs=8, bevel=0.0, bsegs=0)

    # Armored sensor cable routing inside optical cheek recess
    for s in (-1, 1):
        add_bezier_corrugated_hose(
            bm,
            ctrl_pts=[
                (66.2, s * 6.8, DATUM - 4.2),
                (67.6, s * 9.0, DATUM - 5.2),
                (64.0, s * 11.4, DATUM - 5.0),
                (58.5, s * 12.2, DATUM - 3.6),
            ],
            r_core=0.48,
            r_rib=0.62,
            mat_hose=M_RUBBER,
            mat_ferrule=M_BRASS,
            segs_along=14 if hi else 10,
            segs_rad=10 if hi else 8,
            n_ribs=10 if hi else 8,
        )

    # EXACTLY TWO calm amber navigation lights in recessed armored cheek bezels
    for s in (-1, 1):
        add_box(bm, (69.6, s * 10.9, DATUM - 2.5), (3.0, 3.2, 2.4), M_STEEL, rot_deg=(0, 0, s * -16), bevel=0.16, segs=bs)
        add_box(bm, (70.8, s * 11.2, DATUM - 2.5), (0.8, 2.0, 1.25), M_AMBER, rot_deg=(0, 0, s * -16), bevel=0.06, segs=1)
        add_box(bm, (71.25, s * 11.3, DATUM - 2.5), (0.35, 2.4, 0.24), M_STEEL, rot_deg=(0, 0, s * -16), bevel=0.0, segs=0)

    return bm


def build_antenna_bm(s, hi=False):
    bm = bmesh.new()
    bs = 3 if hi else 1
    b_soft = 4 if hi else 2
    y_c = s * 14.0
    add_box(bm, (-48.0, y_c, 91.2), (18.8, 4.8, 2.6), M_STEEL, bevel=0.26, segs=bs)
    add_bolt_row(bm, (-55.5, y_c + s * 1.7, 92.5), (-40.5, y_c + s * 1.7, 92.5), 4, (0, 0, 1), 0.32, 0.22, M_BRASS, hi=hi)
    add_fin_xz(bm, [(-57.0, 91.5), (-43.2, 91.5), (-61.5, 113.4), (-64.8, 113.4)], y_c, 1.35, M_BEIGE, bevel=0.34, segs=b_soft)
    add_cyl(bm, (-44.6, y_c, 92.2), (-61.6, y_c, 112.9), 0.72, 0.48, M_STEEL, segs=12 if hi else 8, bevel=0.04, bsegs=1)
    add_box(bm, (-63.0, y_c, 112.4), (3.8, 2.2, 2.0), M_STEEL, bevel=0.14, segs=1)
    return bm


def build_canonical_strut_bm(hi=False):
    """Build ONE canonical retractable oleo landing leg in LOCAL strut space (origin = hinge (0,0,0),
    foot sole resting at Z = -58.0 -> world Z = 0.00 cm!).

    FIX 1: Concentric stand-off ceramic shin collar (R_in = 3.80 > 3.55 oleo cylinder -> ZERO intersection!).
    FIX 4: Sleek forged military VTOL articulated landing skid shoe with continuous beveled rubber sole
           (replaces boxy LEGO-block feet!).
    """
    bm = bmesh.new()
    bs = 3 if hi else 1
    cs = 28 if hi else 16

    # 1) Heavy forged upper strut head yoke engaging chassis trunnion at (0, 0, 0)
    add_cyl(bm, (0.0, -2.7, 0.0), (0.0, 2.7, 0.0), 3.55, 3.55, M_STEEL, segs=cs, bevel=0.16, bsegs=bs)
    add_box(bm, (0.0, 0.0, -3.4), (7.4, 5.5, 7.0), M_STEEL, bevel=0.24, segs=bs)

    # 2) Thick stepped outer oleo cylinder barrel (R = 3.50 .. 3.35)
    add_cyl(bm, (0.0, 0.0, -4.0), (0.0, 0.0, -28.0), 3.50, 3.35, M_STEEL, segs=cs, bevel=0.16, bsegs=bs)

    # FIX 1: Non-intersecting concentric wraparound ceramic armored shin collar (R_in=3.85 > 3.50 -> 3.5 mm clean clearance!)
    # Wraps cleanly around front & outboard arc (-145° to +35° around Z) with bolted steel stand-off collars!
    add_arc_shell(bm, (0.0, 0.0, 0.0), r_in=3.85, r_out=4.75, z0=-24.2, z1=-7.4, a0_deg=-145.0, a1_deg=35.0, mat_idx=M_BEIGE, segs=16 if hi else 10)
    # Top & bottom machined steel stand-off clamp collars bridging oleo barrel (3.45) cleanly to shin armor (3.85)
    for cz_cl in (-8.4, -23.2):
        add_cyl(bm, (0.0, 0.0, cz_cl - 0.9), (0.0, 0.0, cz_cl + 0.9), 4.05, 4.05, M_STEEL, segs=cs, bevel=0.08, bsegs=1)
    # Brass mounting bolts on outboard face of concentric shin armor
    for cz_b in (-9.6, -15.8, -22.0):
        ang_b = math.radians(-55.0)
        add_hex_bolt(bm, (math.cos(ang_b) * 4.75, math.sin(ang_b) * 4.75, cz_b), (math.cos(ang_b), math.sin(ang_b), 0.0), 0.34, 0.24, M_BRASS, hi=hi)

    # Structural diagonal folding drag-brace strut + retract-actuator lug collar
    add_cyl(bm, (-5.8, 0.0, -2.2), (-2.6, 0.0, -24.0), 1.35, 1.25, M_STEEL, segs=12 if hi else 8, bevel=0.06, bsegs=1)
    add_cyl(bm, (0.0, 0.0, -15.0), (0.0, 0.0, -18.2), 4.05, 4.05, M_STEEL, segs=cs, bevel=0.14, bsegs=1)
    for dy_e in (-1.4, 1.4):
        add_box(bm, (-3.8, dy_e, -16.6), (3.8, 0.95, 3.0), M_STEEL, bevel=0.08, segs=1)
    add_cyl(bm, (-4.6, -2.2, -16.6), (-4.6, 2.2, -16.6), 0.78, 0.78, M_BRASS, segs=8, bevel=0.0, bsegs=0)
    add_cyl(bm, (-9.4, 0.0, 6.4), (-6.8, 0.0, -5.8), 1.72, 1.72, M_STEEL, segs=14 if hi else 10, bevel=0.08, bsegs=1)
    add_cyl(bm, (-6.8, 0.0, -5.8), (-4.6, 0.0, -16.6), 0.96, 0.96, M_CHROME, segs=12 if hi else 8, bevel=0.04, bsegs=1)

    # 3) Stepped brass/steel scraper seal gland + polished chrome oleo piston rod
    add_cyl(bm, (0.0, 0.0, -26.8), (0.0, 0.0, -29.8), 3.85, 3.65, M_STEEL, segs=cs, bevel=0.14, bsegs=bs)
    add_cyl(bm, (0.0, 0.0, -29.6), (0.0, 0.0, -30.6), 3.25, 2.95, M_BRASS, segs=cs, bevel=0.08, bsegs=1)
    add_cyl(bm, (0.0, 0.0, -30.2), (0.0, 0.0, -48.6), 2.15, 2.15, M_CHROME, segs=cs, bevel=0.06, bsegs=1)

    # External hydraulic brake/damping hose clamped down the inner side of oleo barrel
    add_cyl(bm, (1.8, 2.9, -5.0), (1.8, 2.9, -27.5), 0.50, 0.50, M_RUBBER, segs=8, bevel=0.0, bsegs=0)
    for cz in (-8.5, -16.5, -24.5):
        add_box(bm, (1.6, 2.7, cz), (1.5, 1.4, 1.1), M_BRASS, bevel=0.05, segs=1)

    # 4) Heavy forged H-section scissor torque links (Knicklenker)
    upper_lug = Vector((-3.5, 0.0, -28.2))
    knee = Vector((-9.4, 0.0, -38.0))
    lower_lug = Vector((-3.5, 0.0, -47.8))
    add_box(bm, (-2.6, 0.0, -28.2), (4.6, 4.2, 3.2), M_STEEL, bevel=0.16, segs=1)
    add_box(bm, (-2.6, 0.0, -47.8), (4.6, 4.2, 3.2), M_STEEL, bevel=0.16, segs=1)

    def add_forged_link(pa: Vector, pb: Vector):
        mid = (pa + pb) * 0.5
        vec = pb - pa
        length = vec.length
        ang_y = math.degrees(math.atan2(vec.x, vec.z))
        for dy in (-1.35, 1.35):
            add_box(bm, (mid.x, dy, mid.z), (2.2, 0.9, length), M_STEEL, rot_deg=(0, ang_y, 0), bevel=0.12, segs=1)
        add_box(bm, (mid.x, 0.0, mid.z), (1.2, 2.1, length - 1.6), M_HEAT, rot_deg=(0, ang_y, 0), bevel=0.06, segs=1)

    add_forged_link(upper_lug, knee)
    add_forged_link(knee, lower_lug)
    for jp in (upper_lug, knee, lower_lug):
        add_cyl(bm, (jp.x, -2.5, jp.z), (jp.x, 2.5, jp.z), 1.32, 1.32, M_CHROME, segs=14 if hi else 10, bevel=0.06, bsegs=1)
        for s_nut in (-1, 1):
            add_hex_bolt(bm, (jp.x, s_nut * 2.5, jp.z), (0, s_nut, 0), 0.92, 0.52, M_BRASS, hi=hi)

    # 5) FIX 4: SLEEK FORGED MILITARY ARTICULATED LANDING PAD (replaces blocky LEGO feet!)
    # Compact forged ankle knuckle & hydraulic shock boot
    add_cyl(bm, (0.0, 0.0, -47.2), (0.0, 0.0, -52.4), 2.95, 2.65, M_STEEL, segs=cs, bevel=0.16, bsegs=1)
    # Articulated twin-ear ankle clevis & heavy cross-bolt axle at Z = -53.2
    for dy_c in (-3.2, 3.2):
        add_box(bm, (0.4, dy_c, -53.6), (6.2, 1.3, 3.6), M_STEEL, bevel=0.16, segs=1)
    add_cyl(bm, (0.4, -4.4, -53.4), (0.4, 4.4, -53.4), 1.50, 1.50, M_CHROME, segs=14 if hi else 10, bevel=0.08, bsegs=1)
    for s_an in (-1, 1):
        add_hex_bolt(bm, (0.4, s_an * 4.4, -53.4), (0, s_an, 0), 0.95, 0.45, M_BRASS, hi=hi)
    # Tapered forged military VTOL skid plate (smooth lofted ski profile with angled front/rear sled ramps!)
    add_oct_hull(
        bm,
        [
            (-9.2, 0.0, -54.8, 3.4, 0.9),   # aft ramped sled tail
            (-6.6, 0.0, -55.4, 4.4, 1.4),
            (7.4, 0.0, -55.4, 4.4, 1.4),
            (10.8, 0.0, -54.4, 3.5, 0.9),   # front ramped ski nose
        ],
        M_STEEL,
        bevel=0.22,
        segs=bs,
    )
    # Continuous thick beveled vulcanized rubber tread sole resting squarely on Z = -58.0 (world Z = 0.00 cm!)
    add_plate_poly(
        bm,
        [(-7.2, -3.5), (7.8, -3.5), (9.2, -2.5), (9.2, 2.5), (7.8, 3.5), (-7.2, 3.5), (-8.4, 2.4), (-8.4, -2.4)],
        -58.0,
        -56.2,
        M_RUBBER,
        bevel=0.22,
        segs=1,
    )
    # Side steel retaining bolts holding the rubber sole to the forged skid
    for s_rb in (-1, 1):
        add_bolt_row(bm, (-5.2, s_rb * 4.35, -55.6), (5.8, s_rb * 4.35, -55.6), 3, (0, s_rb, 0), 0.30, 0.20, M_BRASS, hi=hi)

    return bm


def build_canonical_pod_bm(hi=False):
    """Build ONE canonical vector-thrust pod (`Drive` housing + `flap` sub-mesh) in LOCAL pod space.
    Shared UV space across all 8 pods gives 8x effective texel density!
    """
    bm_pod = bmesh.new()
    bm_flap = bmesh.new()
    bs = 3 if hi else 1
    b_soft = 4 if hi else 2
    cs = 28 if hi else 14

    def q(u, v, w):
        return (u - 0.36 * v, -v, w - 0.27 * max(v, 0.0))

    def pod_shell(bm_target, sections, mat_idx, bev=0.26, segs_ov=None):
        ring_tpl = [
            (-1.0, -0.52),
            (-0.56, -1.0),
            (0.68, -1.0),
            (1.0, -0.38),
            (1.0, 0.52),
            (0.62, 1.0),
            (-0.60, 1.0),
            (-1.0, 0.52),
        ]
        sec_list = [[q(u_l + dx * hw, v_l, h_l + dz * hh) for dx, dz in ring_tpl] for v_l, u_l, h_l, hw, hh in sections]
        add_loft(bm_target, sec_list, mat_idx, bevel=bev, segs=segs_ov if segs_ov is not None else bs, cap_ends=True)

    # 1) Bolted root collar connecting pod to wing spar
    add_cyl(bm_pod, q(0, -23.0, 0), q(0, -13.5, 0), 7.2, 8.2, M_STEEL, segs=cs, bevel=0.20, bsegs=bs)
    add_cyl(bm_pod, q(0, -16.0, 0), q(0, -13.0, 0), 9.0, 9.0, M_STEEL, segs=cs, bevel=0.14, bsegs=1)

    # 2) Inner dark steel structural combustion/duct housing
    pod_shell(
        bm_pod,
        [
            (-21.0, 0.0, -1.0, 8.8, 5.2),
            (-8.0, 0.0, 0.0, 12.2, 8.6),
            (10.0, 0.0, 0.0, 12.0, 9.2),
            (18.5, 0.0, -2.5, 9.6, 7.6),
        ],
        M_STEEL,
        bev=0.34,
        segs_ov=bs,
    )

    # 3) Separated upper CARC-beige armored thermal hood + top ceramic cap (softer 0.44 cm molded chamfers!)
    pod_shell(
        bm_pod,
        [
            (-17.0, 0.5, 4.4, 9.8, 3.6),
            (-5.0, 1.0, 8.0, 11.8, 5.6),
            (10.0, 1.0, 7.6, 10.6, 5.0),
            (24.5, 0.5, 4.0, 6.8, 2.2),
        ],
        M_BEIGE,
        bev=0.44,
        segs_ov=b_soft,
    )
    pod_shell(
        bm_pod,
        [
            (-11.0, 1.5, 10.9, 8.4, 1.8),
            (-3.0, 1.8, 13.0, 9.2, 2.2),
            (11.0, 1.5, 11.8, 7.6, 2.0),
            (21.0, 1.2, 8.2, 4.8, 1.2),
        ],
        M_BEIGE,
        bev=0.36,
        segs_ov=b_soft,
    )
    add_bolt_row(bm_pod, q(-6.0, -4.0, 14.2), q(-6.0, 10.0, 13.0), 3, (0, 0, 1), 0.34, 0.22, M_BRASS, hi=hi)
    add_bolt_row(bm_pod, q(8.0, -4.0, 14.2), q(8.0, 10.0, 13.0), 3, (0, 0, 1), 0.34, 0.22, M_BRASS, hi=hi)

    # 4) True recessed 5-slat cooling louver bays on both forward & aft pod flanks
    pod_v_dir = (Vector(q(0, 10, 0)) - Vector(q(0, 0, 0))).normalized()
    for side_u in (-1, 1):
        w_n = Vector((side_u, 0.36 * side_u, 0.0)).normalized()
        bay_orig = Vector(q(side_u * 12.45, 2.2, -0.6))
        add_recessed_louver_bay(
            bm_pod,
            origin=bay_orig,
            u_axis=pod_v_dir,
            v_axis=(0, 0, 1),
            w_normal=w_n,
            width_u=13.4,
            height_v=5.8,
            depth_w=2.2,
            n_slats=5,
            hi=hi,
        )

    # 5) Precision stepped hollow exhaust nozzle throat (M_HEAT titanium/soot) + 12 overlapping thermal petals
    nozzle_orig = Vector(q(0.0, 15.2, -2.8))
    nozzle_axis = (Vector(q(0.0, 23.0, -4.8)) - nozzle_orig).normalized()
    nozzle_prof = [
        (0.0, 8.2),
        (1.0, 8.2),
        (1.3, 7.9),
        (6.4, 7.5),
        (7.2, 7.1),
        (7.4, 6.7),
        (7.4, 6.1),
        (6.9, 5.7),
        (2.4, 5.2),
        (0.0, 5.8),
    ]
    add_lathe(bm_pod, nozzle_orig, nozzle_axis, nozzle_prof, M_HEAT, segs=cs)
    rot_n = _basis_from_dir(nozzle_axis)
    for k in range(12):
        ang = 2.0 * math.pi * k / 12.0
        ca, sa = math.cos(ang), math.sin(ang)
        p_mid = nozzle_orig + (rot_n @ Vector((ca * 7.6, sa * 7.6, 4.4)))
        petal_rot = (rot_n @ Euler((0, 0, ang), "XYZ").to_matrix().to_4x4()).to_euler("XYZ")
        add_box(bm_pod, p_mid, (0.9, 3.6, 5.4), M_HEAT, rot_deg=tuple(math.degrees(a) for a in petal_rot), bevel=0.08 if hi else 0.0, segs=1 if hi else 0)
    for rib in (-2.5, 0.0, 2.5):
        add_box(bm_pod, q(0.0, 18.8, -3.7 + rib * 0.72), (9.8, 3.8, 0.65), M_HEAT, rot_deg=(16.0, 0.0, -20.0), bevel=0.0, segs=0)

    # 6) Machined trunnion bearing blocks + actuator clevis housings + hydraulic pushrods
    fx, fy, fz = -7.2, -20.0, -18.4
    for side_u in (-9.4, 9.4):
        add_box(bm_pod, (fx + side_u * 0.92, fy + 2.4, fz + 4.4), (3.4, 6.2, 8.8), M_STEEL, rot_deg=(15, 0, -18), bevel=0.16, segs=1)
        add_cyl(bm_pod, (fx + side_u * 0.85, fy, fz), (fx + side_u * 1.05, fy, fz), 2.2, 2.1, M_STEEL, segs=14 if hi else 10, bevel=0.10, bsegs=1)
        act_root = Vector(q(side_u * 0.96, 2.4, -1.6))
        add_box(bm_pod, act_root + Vector((-0.6 if side_u > 0 else 0.6, 1.0, 0.6)), (3.4, 4.6, 4.0), M_STEEL, rot_deg=(0, 0, -18), bevel=0.14, segs=1)
        add_cyl(bm_pod, act_root + Vector((-1.6, 0, 0)), act_root + Vector((1.6, 0, 0)), 1.05, 1.05, M_BRASS, segs=10 if hi else 8, bevel=0.0, bsegs=0)
        act_mid = Vector(q(side_u * 0.95, 11.4, -6.2))
        add_cyl(bm_pod, act_root, act_mid, 1.48, 1.42, M_STEEL, segs=14 if hi else 10, bevel=0.08, bsegs=1)
        add_cyl(bm_pod, act_mid + (act_root - act_mid).normalized() * 0.8, act_mid, 1.72, 1.65, M_BRASS, segs=12 if hi else 8, bevel=0.0, bsegs=0)
        act_tip = Vector((fx + side_u * 0.86, fy - 4.0, fz - 3.6))
        add_cyl(bm_pod, act_mid, act_tip, 0.78, 0.78, M_CHROME, segs=12 if hi else 8, bevel=0.0, bsegs=0)

    add_cyl(bm_pod, (fx - 9.9, fy, fz), (fx + 9.9, fy, fz), 1.15, 1.15, M_CHROME, segs=14 if hi else 10, bevel=0.06, bsegs=1)
    for side_u in (-10.0, 10.0):
        add_hex_bolt(bm_pod, (fx + side_u, fy, fz), (1 if side_u > 0 else -1, 0, 0), 0.78, 0.45, M_BRASS, hi=hi)

    # 7) Articulated double-walled thrust flap (`flap_-1_j`) with clevis ears & heat-shield ribs
    add_box(bm_flap, (fx - 0.8, fy - 4.6, fz - 3.9), (18.4, 12.2, 2.2), M_HEAT, rot_deg=(24.0, 0.0, -19.5), bevel=0.20, segs=bs)
    add_box(bm_flap, (fx - 0.8, fy - 5.1, fz - 4.9), (15.6, 9.8, 0.9), M_BEIGE, rot_deg=(24.0, 0.0, -19.5), bevel=0.12, segs=1)
    for ru in (-5.4, 0.0, 5.4):
        add_box(bm_flap, (fx + ru - 0.8, fy - 5.3, fz - 5.4), (1.5, 10.4, 1.0), M_STEEL, rot_deg=(24.0, 0.0, -19.5), bevel=0.08, segs=1)
    for side_u in (-9.4, 9.4):
        tip = Vector((fx + side_u * 0.86, fy - 4.0, fz - 3.6))
        add_box(bm_flap, tip + Vector((0, 0.0, -0.3)), (2.4, 2.8, 2.2), M_STEEL, rot_deg=(24.0, 0.0, -19.5), bevel=0.10, segs=1)
        add_cyl(bm_flap, tip + Vector((-1.5, 0, 0)), tip + Vector((1.5, 0, 0)), 0.7, 0.7, M_BRASS, segs=8, bevel=0.0, bsegs=0)
    for ku in (-6.5, 6.5):
        add_cyl(bm_flap, (fx + ku - 1.8, fy, fz), (fx + ku + 1.8, fy, fz), 1.85, 1.85, M_STEEL, segs=14 if hi else 10, bevel=0.08, bsegs=1)

    return bm_pod, bm_flap


def build_mount_bms(hi=False):
    bm_sw = bmesh.new()
    bm_sh = bmesh.new()
    bs = 3 if hi else 1
    cs = 32 if hi else 20

    turret_prof = [
        (67.2, 11.2),
        (63.4, 11.2),
        (63.0, 12.2),
        (60.6, 12.2),
        (60.2, 11.6),
        (60.2, 8.8),
        (62.8, 8.8),
    ]
    add_lathe(bm_sw, (0.0, 0.0, 0.0), (0, 0, 1), turret_prof, M_STEEL, segs=cs)
    add_lathe(bm_sw, (0.0, 0.0, 0.0), (0, 0, 1), [(63.6, 11.5), (63.6, 12.0), (62.8, 12.0), (62.8, 11.5)], M_RUBBER, segs=cs)
    for k in range(12):
        ang = k * (2.0 * math.pi / 12.0)
        add_hex_bolt(bm_sw, (math.cos(ang) * 10.7, math.sin(ang) * 10.7, 60.2), (0, 0, -1), 0.44, 0.36, M_BRASS, hi=hi)

    add_box(bm_sw, (0.8, 0.0, 59.0), (13.2, 18.2, 3.6), M_STEEL, bevel=0.26, segs=bs)
    for rx in (-4.4, 0.8, 5.8):
        add_box(bm_sw, (rx, 0.0, 57.0), (1.4, 16.0, 1.8), M_STEEL, bevel=0.10, segs=1)

    for s in (-1, 1):
        add_box(bm_sw, (1.6, s * 7.8, 54.0), (10.0, 3.0, 11.4), M_STEEL, bevel=0.24, segs=bs)
        for gx in (-2.4, 5.2):
            add_box(bm_sw, (gx, s * 9.5, 55.4), (1.6, 1.4, 7.6), M_STEEL, rot_deg=(s * -12, 0, 0), bevel=0.10, segs=1)
        add_cyl(bm_sw, (2.0, s * 5.6, 50.0), (2.0, s * 10.4, 50.0), 2.8, 2.5, M_STEEL, segs=cs, bevel=0.16, bsegs=bs)
        add_cyl(bm_sw, (2.0, s * 5.2, 50.0), (2.0, s * 10.9, 50.0), 1.65, 1.65, M_CHROME, segs=16 if hi else 12, bevel=0.08, bsegs=1)
        for bx_cap in (-0.2, 4.2):
            add_hex_bolt(bm_sw, (bx_cap, s * 9.4, 52.8), (0, s, 0), 0.36, 0.28, M_BRASS, hi=hi)
        p_top = Vector((-3.8, s * 8.6, 58.0))
        p_mid = Vector((1.2, s * 8.2, 54.6))
        p_bot = Vector((5.8, s * 7.8, 51.4))
        add_box(bm_sw, p_top, (2.2, 1.8, 2.2), M_STEEL, bevel=0.08, segs=1)
        add_cyl(bm_sw, p_top, p_mid, 1.15, 1.15, M_STEEL, segs=12 if hi else 8, bevel=0.06, bsegs=1)
        add_cyl(bm_sw, p_mid, p_bot, 0.62, 0.62, M_CHROME, segs=10 if hi else 8, bevel=0.0, bsegs=0)

    add_bezier_corrugated_hose(
        bm_sw,
        ctrl_pts=[(-7.8, 0.0, 60.8), (-18.5, 0.0, 58.5), (-18.0, 0.0, 50.2), (-6.8, 0.0, 49.3)],
        r_core=1.35,
        r_rib=1.72,
        mat_hose=M_RUBBER,
        mat_ferrule=M_STEEL,
        segs_along=24 if hi else 16,
        segs_rad=16 if hi else 10,
        n_ribs=16 if hi else 12,
    )
    add_box(bm_sw, (-9.0, 0.0, 57.6), (7.6, 2.6, 1.8), M_STEEL, rot_deg=(0, 18, 0), bevel=0.10, segs=1)

    # Exact Patience mount plate: 16 x 10 x 4.1 cm at (1.0, 0.0, 47.69) (Z_bot = 45.64 cm, NO rear bulkhead!)
    add_box(bm_sh, (1.0, 0.0, 47.69), (16.0, 10.0, 4.1), M_STEEL, bevel=0.20, segs=bs)
    add_box(bm_sh, (1.5, 0.0, 50.6), (11.6, 9.6, 2.4), M_BEIGE, bevel=0.18, segs=bs)
    for s in (-1, 1):
        add_box(bm_sh, (1.0, s * 5.25, 47.7), (15.4, 0.9, 1.6), M_CHROME, bevel=0.10, segs=1)
        add_cyl(bm_sh, (-6.2, s * 5.4, 49.2), (8.2, s * 5.4, 49.2), 0.95, 0.95, M_STEEL, segs=12 if hi else 8, bevel=0.06, bsegs=1)
        add_cyl(bm_sh, (8.0, s * 5.4, 49.2), (8.9, s * 5.4, 49.2), 0.72, 0.72, M_BRASS, segs=8, bevel=0.0, bsegs=0)
        for lx in (-4.4, 1.0, 6.2):
            add_hex_bolt(bm_sh, (lx, s * 5.5, 47.6), (0, s, 0), 0.52, 0.42, M_BRASS, hi=hi)
        add_box(bm_sh, (5.8, s * 6.4, 51.0), (2.4, 2.6, 2.0), M_STEEL, bevel=0.08, segs=1)

        # MAIN POINT 2: Forged side-clamping dovetail saddle jaws descending along outer flanks (|Y| in [4.25, 5.75])
        # to visibly clamp Patience's upper rail/receiver shoulder from side & hover angles (0 overlap with sight/reload, NO rear bulkhead!)
        add_box(bm_sh, (1.0, s * 5.0, 44.6), (13.4, 1.5, 3.0), M_STEEL, bevel=0.16, segs=1)
        # Beveled lower clamping rail lip + twin cross-pin locking lugs with brass tension bolts
        add_box(bm_sh, (1.0, s * 4.85, 43.25), (12.0, 1.3, 0.95), M_STEEL, bevel=0.10, segs=1)
        for jx in (-3.6, 5.4):
            add_box(bm_sh, (jx, s * 5.85, 44.5), (2.4, 0.85, 2.4), M_STEEL, bevel=0.10, segs=1)
            add_hex_bolt(bm_sh, (jx, s * 6.30, 44.5), (0, s, 0), 0.58, 0.45, M_BRASS, hi=hi)

    return bm_sw, bm_sh


def build_weapon_lod2_fallback_bm():
    bm = bmesh.new()
    add_box(bm, (14.0, 0.0, 36.2), (48.0, 10.0, 11.2), M_BEIGE, bevel=0.22, segs=1)
    add_box(bm, (-6.5, 0.0, 36.8), (11.0, 7.6, 9.0), M_STEEL, bevel=0.18, segs=1)
    add_box(bm, (49.0, 0.0, 37.2), (24.0, 7.2, 7.6), M_STEEL, bevel=0.18, segs=1)
    add_cyl(bm, (38.0, 0.0, 37.2), (77.24, 0.0, 37.2), 2.4, 2.9, M_HEAT, segs=10, bevel=0.0, bsegs=0)
    add_box(bm, (22.0, 0.0, 21.18), (19.0, 12.4, 18.64), M_STEEL, bevel=0.20, segs=1)
    return bm


# ---------------------------------------------------------------------------
# Assembly, Continuous Bevel-Safe Unwrap & Bold Per-Pod Variations (Zero Extra Maps!)
# ---------------------------------------------------------------------------


def make_materials():
    mats = []
    preview_rgba = {
        "M_WB_CeramicBeige": (0.64, 0.56, 0.43, 1.0),
        "M_WB_DarkSteel": (0.16, 0.18, 0.20, 1.0),
        "M_WB_HeatMetal": (0.24, 0.22, 0.21, 1.0),
        "M_WB_MachinedSteel": (0.62, 0.65, 0.68, 1.0),
        "M_WB_Brass": (0.58, 0.44, 0.20, 1.0),
        "M_WB_Rubber": (0.08, 0.085, 0.09, 1.0),
        "M_WB_OpticsGlass": (0.03, 0.08, 0.10, 1.0),
        "M_WB_AmberLight": (0.95, 0.56, 0.12, 1.0),
        "M_WB_Decal": (0.52, 0.16, 0.14, 1.0),
    }
    for name in MAT_NAMES:
        mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
        mat.diffuse_color = preview_rgba[name]
        mats.append(mat)
    return mats


def bm_to_object(bm, name, collection, mats, bone_name=None, add_wn=True):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for m in mats:
        mesh.materials.append(m)
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    if bone_name is not None:
        vg = obj.vertex_groups.new(name=bone_name)
        vg.add(list(range(len(mesh.vertices))), 1.0, "REPLACE")
    if add_wn:
        mod = obj.modifiers.new("WeightedNormal", "WEIGHTED_NORMAL")
        mod.mode = "FACE_AREA_WITH_ANGLE"
        mod.weight = 50
        mod.keep_sharp = False
    return obj


def smart_unwrap_object(obj, uv_name="Stock", angle_deg=78.0, island_margin=0.015):
    """FIX 1: High angle threshold (78°) keeps chamfered bevel strips continuous with their armor faces,
    eliminating diagonal UV-seam sawtooth staircasing on 50 cm close-ups!
    """
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    uv = obj.data.uv_layers.get(uv_name) or obj.data.uv_layers.new(name=uv_name)
    obj.data.uv_layers.active = uv
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(
        angle_limit=math.radians(angle_deg),
        island_margin=island_margin,
        area_weight=0.0,
        correct_aspect=True,
        scale_to_bounds=True,
    )
    bpy.ops.object.mode_set(mode="OBJECT")


def offset_uv_rect(obj, u0, v0, u1, v1, uv_name="Stock"):
    uv = obj.data.uv_layers[uv_name].data
    du, dv = u1 - u0, v1 - v0
    for loop_uv in uv:
        loop_uv.uv.x = u0 + loop_uv.uv.x * du
        loop_uv.uv.y = v0 + loop_uv.uv.y * dv


def clone_transformed(proto_obj, new_name, collection, matrix, bone_name, mirror_y=False):
    ob = proto_obj.copy()
    ob.data = proto_obj.data.copy()
    ob.name = new_name
    collection.objects.link(ob)
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.transform(bm, matrix=matrix, verts=bm.verts)
    if mirror_y:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    bm.to_mesh(ob.data)
    bm.free()
    ob.vertex_groups.clear()
    vg = ob.vertex_groups.new(name=bone_name)
    vg.add(list(range(len(ob.data.vertices))), 1.0, "REPLACE")
    return ob


def build_watchbill_parts(collection, detail="lod0", unwrap=True):
    hi = detail == "high"
    mats = make_materials()

    ob_chassis = bm_to_object(build_chassis_bm(hi), f"WB_{detail}_chassis", collection, mats, "chassis")
    ob_brow = bm_to_object(build_brow_bm(hi), f"WB_{detail}_brow", collection, mats, "brow")
    ob_ant_l = bm_to_object(build_antenna_bm(-1, hi), f"WB_{detail}_antenna_-1", collection, mats, "antenna_-1")
    ob_ant_r = bm_to_object(build_antenna_bm(1, hi), f"WB_{detail}_antenna_1", collection, mats, "antenna_1")
    bm_sw, bm_sh = build_mount_bms(hi)
    ob_swivel = bm_to_object(bm_sw, f"WB_{detail}_swivel", collection, mats, "swivel")
    ob_shoe = bm_to_object(bm_sh, f"WB_{detail}_shoe", collection, mats, "shoe")

    ob_strut_proto = bm_to_object(build_canonical_strut_bm(hi), f"WB_{detail}_strut_proto", collection, mats, "strut_-1_0")
    bm_pod, bm_flap = build_canonical_pod_bm(hi)
    ob_pod_proto = bm_to_object(bm_pod, f"WB_{detail}_pod_proto", collection, mats, "Drive_-1_0")
    ob_flap_proto = bm_to_object(bm_flap, f"WB_{detail}_flap_proto", collection, mats, "flap_-1_0")

    if unwrap:
        body_rects = [
            (ob_chassis, 0.006, 0.006, 0.644, 0.694, 0.012),
            (ob_strut_proto, 0.656, 0.006, 0.994, 0.494, 0.015),
            (ob_brow, 0.656, 0.506, 0.994, 0.794, 0.016),
            (ob_swivel, 0.006, 0.706, 0.344, 0.994, 0.015),
            (ob_shoe, 0.356, 0.706, 0.644, 0.994, 0.016),
            (ob_ant_l, 0.656, 0.806, 0.818, 0.994, 0.018),
            (ob_ant_r, 0.832, 0.806, 0.994, 0.994, 0.018),
        ]
        for ob, u0, v0, u1, v1, margin in body_rects:
            smart_unwrap_object(ob, "Stock", angle_deg=78.0, island_margin=margin)
            offset_uv_rect(ob, u0, v0, u1, v1, "Stock")

        smart_unwrap_object(ob_pod_proto, "Stock", angle_deg=78.0, island_margin=0.014)
        offset_uv_rect(ob_pod_proto, 0.006, 0.006, 0.994, 0.734, "Stock")
        smart_unwrap_object(ob_flap_proto, "Stock", angle_deg=78.0, island_margin=0.016)
        offset_uv_rect(ob_flap_proto, 0.006, 0.746, 0.798, 0.994, "Stock")

    instances = [ob_chassis, ob_brow, ob_ant_l, ob_ant_r, ob_swivel, ob_shoe]

    for s in (-1, 1):
        for i, x_st in enumerate((-32.0, 40.0)):
            bname = f"strut_{s}_{i}"
            mat_t = Matrix.Translation(Vector((x_st, s * 21.0, 58.0)))
            if s == 1:
                mat_t = mat_t @ Matrix.Diagonal((1.0, -1.0, 1.0, 1.0))
            instances.append(clone_transformed(ob_strut_proto, f"WB_{detail}_{bname}", collection, mat_t, bname, mirror_y=(s == 1)))

        for j in range(4):
            px = -51.0 + 31.0 * j
            py = s * (62.0 - 8.6 * j)
            pz = 86.0 - 2.1 * j
            mat_p = Matrix.Translation(Vector((px, py, pz)))
            if s == 1:
                mat_p = mat_p @ Matrix.Diagonal((1.0, -1.0, 1.0, 1.0))
            dname = f"Drive_{s}_{j}"
            fname = f"flap_{s}_{j}"
            pod_ob = clone_transformed(ob_pod_proto, f"WB_{detail}_{dname}", collection, mat_p, dname, mirror_y=(s == 1))
            flap_ob = clone_transformed(ob_flap_proto, f"WB_{detail}_{fname}", collection, mat_p, fname, mirror_y=(s == 1))

            # FIX 3: Unmistakable 2m variation across the 8 pods with ZERO extra texture maps!
            # Wear channels:
            #   R = soot/oil darkening boost (0..1)
            #   G = primer-grey replacement hood override (>0.5 strips red stripe & shifts beige to matte grey primer!)
            #   B = heavy paint abrasion / sun-fade boost (0..1)
            wear_presets = {
                (-1, 0): (0.42, 0.00, 0.25),
                (-1, 1): (0.55, 0.95, 0.65),  # UNMISTAKABLE: matte grey primer replacement hood (no red stripe) + bolted steel repair patch!
                (-1, 2): (0.30, 0.00, 0.20),
                (-1, 3): (0.94, 0.00, 0.88),  # UNMISTAKABLE: heavy scorched soot/oil wear + abraded faded stripe + forward debris-guard cowling!
                (1, 0): (0.76, 0.00, 0.72),   # UNMISTAKABLE: bold brass clamping strap + thermal probe retrofit + scorched wear!
                (1, 1): (0.36, 0.00, 0.22),
                (1, 2): (0.58, 0.92, 0.50),   # Right flank asymmetry: second field-primer replacement cowl!
                (1, 3): (0.40, 0.00, 0.28),
            }
            w_r, w_g, w_b = wear_presets[(s, j)]
            for ob_target in (pod_ob, flap_ob):
                ca = ob_target.data.color_attributes.get("Wear") or ob_target.data.color_attributes.new(
                    name="Wear", type="FLOAT_COLOR", domain="POINT"
                )
                ca.data.foreach_set("color", [w_r, w_g, w_b, 1.0] * len(ob_target.data.vertices))

            # Bold physical field-retrofit / battle-repair hardware on 3 pods (mapped cleanly to unbaked neutral UV corner!)
            if (s, j) in ((-1, 1), (1, 0), (-1, 3)):
                bm_var = bmesh.new()

                def qv(u, v, w):
                    return (u - 0.36 * v, -v, w - 0.27 * max(v, 0.0))

                if (s, j) == (-1, 1):
                    # Large bolted dark-steel field repair patch seated cleanly proud on upper cowl (ZERO corner poke-through!)
                    add_box(bm_var, qv(2.6, 1.8, 14.5), (10.8, 11.8, 1.1), M_STEEL, rot_deg=(0, 6, -19), bevel=0.14, segs=1)
                    for bu in (-1.4, 2.6, 6.6):
                        for bv in (-2.6, 6.2):
                            add_hex_bolt(bm_var, qv(bu, bv, 15.1), (0.08, 0.0, 0.99), 0.38, 0.28, M_BRASS, hi=hi)
                elif (s, j) == (1, 0):
                    # Wide bolted brass/steel dorsal reinforcement clamp band + external armored telemetry sensor probe!
                    add_box(bm_var, qv(1.2, 2.5, 13.6), (17.5, 4.2, 1.8), M_BRASS, rot_deg=(0, 0, -19), bevel=0.12, segs=1)
                    add_box(bm_var, qv(-9.2, 2.0, 9.8), (4.2, 10.5, 3.6), M_STEEL, rot_deg=(0, 0, -19), bevel=0.14, segs=1)
                    add_cyl(bm_var, qv(-10.2, 6.0, 9.8), qv(-10.2, 16.5, 8.2), 0.78, 0.52, M_BRASS, segs=10, bevel=0.04, bsegs=1)
                elif (s, j) == (-1, 3):
                    # Heavy bolted dark-steel forward debris-deflector cowling & vertical stone-guard bars!
                    add_box(bm_var, qv(2.2, -13.5, 7.2), (18.6, 5.2, 2.0), M_STEEL, rot_deg=(28, 0, -19), bevel=0.16, segs=1)
                    for gu in (-6.0, -2.0, 2.0, 6.0):
                        add_cyl(bm_var, qv(gu, -15.2, 2.6), qv(gu, -14.2, 8.8), 0.48, 0.48, M_CHROME, segs=8, bevel=0.0, bsegs=0)

                ob_var = bm_to_object(bm_var, f"WB_{detail}_{dname}_var", collection, mats, dname)
                if unwrap:
                    smart_unwrap_object(ob_var, "Stock", angle_deg=78.0, island_margin=0.02)
                    offset_uv_rect(ob_var, 0.815, 0.746, 0.994, 0.994, "Stock")
                bm_tmp = bmesh.new()
                bm_tmp.from_mesh(ob_var.data)
                bmesh.ops.transform(bm_tmp, matrix=mat_p, verts=bm_tmp.verts)
                if s == 1:
                    bmesh.ops.reverse_faces(bm_tmp, faces=bm_tmp.faces)
                bm_tmp.to_mesh(ob_var.data)
                bm_tmp.free()
                ca_v = ob_var.data.color_attributes.new(name="Wear", type="FLOAT_COLOR", domain="POINT")
                ca_v.data.foreach_set("color", [w_r, w_g, w_b, 1.0] * len(ob_var.data.vertices))
                bpy.ops.object.select_all(action="DESELECT")
                pod_ob.select_set(True)
                ob_var.select_set(True)
                bpy.context.view_layer.objects.active = pod_ob
                bpy.ops.object.join()

            instances.append(pod_ob)
            instances.append(flap_ob)

    ob_wep = bm_to_object(build_weapon_lod2_fallback_bm(), f"WB_{detail}_weapon_fallback", collection, mats, "payload")
    if unwrap:
        smart_unwrap_object(ob_wep, "Stock", angle_deg=78.0, island_margin=0.02)
    instances.append(ob_wep)

    for ob in instances:
        if not ob.data.color_attributes.get("Wear"):
            ca = ob.data.color_attributes.new(name="Wear", type="FLOAT_COLOR", domain="POINT")
            ca.data.foreach_set("color", [0.45, 0.0, 0.35, 1.0] * len(ob.data.vertices))

    prototypes = {
        "chassis": ob_chassis,
        "brow": ob_brow,
        "antenna_-1": ob_ant_l,
        "antenna_1": ob_ant_r,
        "swivel": ob_swivel,
        "shoe": ob_shoe,
        "strut_proto": ob_strut_proto,
        "pod_proto": ob_pod_proto,
        "flap_proto": ob_flap_proto,
    }
    return {"prototypes": prototypes, "instances": instances, "materials": mats}


# ---------------------------------------------------------------------------
# Conformal BVH-Projected Floating Mesh-Decals (Shared Fleet Trim/Decal Atlas)
# ---------------------------------------------------------------------------


def _bvh_from_obj(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bvh = BVHTree.FromBMesh(bm)
    bm.free()
    return bvh


def _add_decal_patch(
    bm,
    uv_layer,
    bvh,
    origin,
    u_axis,
    v_axis,
    width_u,
    height_v,
    uv_name,
    nx=4,
    ny=2,
    offset=0.22,
    u_repeat=1.0,
    wrap_deg=0.0,
    wrap_center_drop=10.0,
    min_dot=0.22,
):
    """Project a subdivided floating Mesh-Decal cleanly onto `bvh` at exact `offset` cm above surface.
    Supports both planar projection (`wrap_deg=0`) and cylindrical wrap (`wrap_deg>0`) over curved beveled hoods.
    """
    u = Vector(u_axis).normalized()
    v = Vector(v_axis).normalized()
    w = u.cross(v).normalized()
    # Re-orthogonalize v so (u, v, w) is strictly right-handed
    v = w.cross(u).normalized()
    orig = Vector(origin)
    u0, v0, u1, v1 = dd.DECAL_UVS[uv_name]
    du_uv = (u1 - u0) * u_repeat
    dv_uv = v1 - v0

    grid = [[None] * (nx + 1) for _ in range(ny + 1)]
    half_rad = math.radians(wrap_deg * 0.5)

    for iy in range(ny + 1):
        tv = iy / ny
        sv = (tv - 0.5) * height_v
        for ix in range(nx + 1):
            tu = ix / nx
            if wrap_deg > 1.0:
                ang = (tu - 0.5) * 2.0 * half_rad
                c_pt = orig + v * sv - w * wrap_center_drop
                ray_dir = -(u * math.sin(ang) + w * math.cos(ang)).normalized()
                ray_start = c_pt - ray_dir * (wrap_center_drop + 16.0)
            else:
                su = (tu - 0.5) * width_u
                ray_start = orig + u * su + v * sv + w * 12.0
                ray_dir = -w
            loc, hit_n, _, dist = bvh.ray_cast(ray_start, ray_dir, 36.0)
            if loc is not None and hit_n.dot(-ray_dir) >= min_dot:
                pos = loc + hit_n.normalized() * offset
                grid[iy][ix] = (bm.verts.new(pos), u0 + tu * du_uv, v0 + tv * dv_uv, hit_n.normalized())

    for iy in range(ny):
        for ix in range(nx):
            c00 = grid[iy][ix]
            c10 = grid[iy][ix + 1]
            c11 = grid[iy + 1][ix + 1]
            c01 = grid[iy + 1][ix]
            if not (c00 and c10 and c11 and c01):
                continue
            # Reject stretched bridge quads jumping across deep shell gaps/steps
            pts = (c00[0].co, c10[0].co, c11[0].co, c01[0].co)
            step_lim = max(width_u / max(1, nx), height_v / max(1, ny)) * 1.85 + 0.95
            if (
                (pts[1] - pts[0]).length > step_lim
                or (pts[2] - pts[1]).length > step_lim
                or (pts[3] - pts[2]).length > step_lim
                or (pts[0] - pts[3]).length > step_lim
            ):
                continue
            # Also reject quads spanning a >55° sudden normal cliff (prevents decals bending 90° over steps!)
            n0 = c00[3]
            if min(n0.dot(c10[3]), n0.dot(c11[3]), n0.dot(c01[3])) < 0.55:
                continue
            try:
                f = bm.faces.new((c00[0], c10[0], c11[0], c01[0]))
            except ValueError:
                continue
            f.material_index = M_DECAL
            f.smooth = True
            uvs = ((c00[1], c00[2]), (c10[1], c10[2]), (c11[1], c11[2]), (c01[1], c01[2]))
            for loop, uv_co in zip(f.loops, uvs):
                loop[uv_layer].uv = uv_co


def _finalize_decal_obj(bm, name, collection, mats, bone_name):
    if len(bm.faces) == 0:
        bm.free()
        return None
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for m in mats:
        mesh.materials.append(m)
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    vg = obj.vertex_groups.new(name=bone_name)
    vg.add(list(range(len(mesh.vertices))), 1.0, "REPLACE")
    ca = obj.data.color_attributes.new(name="Wear", type="FLOAT_COLOR", domain="POINT")
    ca.data.foreach_set("color", [0.45, 0.0, 0.35, 1.0] * len(mesh.vertices))
    return obj


def build_watchbill_decals(lo_instances, collection, mats):
    """Build conformal BVH-projected Mesh-Decals (2.2 mm offset) across all empty hero panels & striped pods.
    Called AFTER High->Low baking so decals never affect base baking and stay razor-sharp at 50 cm!
    """
    by_bone = {}
    for ob in lo_instances:
        if ob.vertex_groups:
            by_bone[ob.vertex_groups[0].name] = ob

    decal_objs = []

    # --- 1) CHASSIS DECALS (dorsal crimson stripes, service hatches, vent hatches, rivet seams, NO STEP, ports) ---
    ob_ch = by_bone.get("chassis")
    if ob_ch:
        bvh = _bvh_from_obj(ob_ch)
        bm = bmesh.new()
        uv = bm.loops.layers.uv.new("Stock")

        # Clean dorsal crimson tactical stripes (ZERO overlap with raised central steel intake hatch/latch!)
        # 1) Aft carapace crimson band cleanly behind the -40.0 central steel hatch tip
        _add_decal_patch(bm, uv, bvh, (-43.2, 0.0, DATUM + 17.5), (0, 1, 0), (-1, 0, 0), 25.0, 8.4, "red_stripe", nx=18, ny=2, offset=0.22, wrap_deg=86.0, wrap_center_drop=11.0)
        # 2) Forward twin symmetrical crimson flank bands seated cleanly beside the central steel intake plate
        for s in (-1, 1):
            _add_decal_patch(bm, uv, bvh, (10.5, s * 9.8, DATUM + 18.2), (0, 1, 0), (-1, 0, 0), 6.2, 8.6, "red_stripe", nx=5, ny=2, offset=0.22, u_repeat=0.35)
        # Longitudinal sheet-metal seam + rivet rows on dorsal roof flanks (cleanly clear of hatches & red stripes)
        _add_decal_patch(bm, uv, bvh, (-11.0, -9.8, DATUM + 18.4), (1, 0, 0), (0, 1, 0), 28.0, 3.0, "seam_rivets", nx=8, ny=2, offset=0.21, u_repeat=0.9)
        _add_decal_patch(bm, uv, bvh, (-11.0, 9.8, DATUM + 18.4), (-1, 0, 0), (0, -1, 0), 28.0, 3.0, "seam_rivets", nx=8, ny=2, offset=0.21, u_repeat=0.9)
        # Swept ceramic wing tops: bolted service hatches, NO STEP stencils, rivet seams & Dzus ports (all 100% on flat decks!)
        for s in (-1, 1):
            # Service hatch cleanly centered on wide flat mid-swept ceramic wing panel
            _add_decal_patch(bm, uv, bvh, (-22.0, s * 36.0, DATUM + 7.2), (1, 0, 0), (0, 1, 0), 13.8, 7.8, "hatch_service", nx=3, ny=2, offset=0.22)
            # NO STEP / LIFT PT stencil on flat forward wing deck
            _add_decal_patch(bm, uv, bvh, (8.0, s * 28.5, DATUM + 7.2), (1, 0, 0), (0, 1, 0), 8.6, 9.4, "stencil_nostep", nx=2, ny=2, offset=0.22)
            # Louvered vent hatch on flat upper shoulder ceramic cheek
            _add_decal_patch(bm, uv, bvh, (-34.5, s * 19.6, DATUM + 15.0), (1, 0, 0), (0, 1, 0), 13.8, 7.4, "hatch_vent", nx=4, ny=2, offset=0.22)
            # Circular diagnostic Dzus port cleanly on flat aft swept wing deck (well clear of keel step!)
            _add_decal_patch(bm, uv, bvh, (-44.5, s * 39.5, DATUM + 7.2), (1, 0, 0), (0, 1, 0), 7.6, 8.4, "stencil_access", nx=2, ny=2, offset=0.22)
            # Crisp charcoal hazard ticks on rear side cheek
            _add_decal_patch(bm, uv, bvh, (-42.0, s * 26.5, DATUM + 3.5), (1 if s == -1 else -1, 0, 0), (0, 0, 1), 16.0, 4.0, "hazard_band", nx=6, ny=2, offset=0.22)

        d_ch = _finalize_decal_obj(bm, "WB_lod0_chassis_decals", collection, mats, "chassis")
        if d_ch:
            decal_objs.append(d_ch)

    # --- 2) BROW / NOSE HOOD DECALS (ZERO overlap between seam_rivets and hatch_service!) ---
    ob_br = by_bone.get("brow")
    if ob_br:
        bvh = _bvh_from_obj(ob_br)
        bm = bmesh.new()
        uv = bm.loops.layers.uv.new("Stock")
        for s in (-1, 1):
            # Longitudinal sheet-metal seam + countersunk bolts along inner-forward ceramic nose ridge (X = 43..65)
            _add_decal_patch(bm, uv, bvh, (54.0, s * 6.4, DATUM + 11.2), (1, 0, 0), (0, 1, 0), 21.0, 2.8, "seam_rivets", nx=8, ny=2, offset=0.22, u_repeat=0.8)
            # Bolted service inspection hatch cleanly on aft-outboard nose panel (X = 27..39, ZERO overlap with seam!)
            _add_decal_patch(bm, uv, bvh, (33.0, s * 10.6, DATUM + 13.0), (1, 0, 0), (0, 1, 0), 11.4, 6.4, "hatch_service", nx=4, ny=2, offset=0.22)
            # Optical calibration crosshair on lower outer visor cheek (crisp behind amber light)
            _add_decal_patch(bm, uv, bvh, (64.2, s * 12.0, DATUM - 2.1), (1 if s == -1 else -1, 0, 0), (0, 0, 1), 4.2, 4.6, "stencil_calib", nx=2, ny=2, offset=0.20)
        d_br = _finalize_decal_obj(bm, "WB_lod0_brow_decals", collection, mats, "brow")
        if d_br:
            decal_objs.append(d_br)

    # --- 3) TWIN TAIL FIN DECALS (clean flat fin surface: full-chord crimson band, louvered vent hatch, root hazard) ---
    for s in (-1, 1):
        bname = f"antenna_{s}"
        ob_a = by_bone.get(bname)
        if not ob_a:
            continue
        bvh = _bvh_from_obj(ob_a)
        bm = bmesh.new()
        uv = bm.loops.layers.uv.new("Stock")
        y_c = s * 14.0
        for side_n in (-1, 1):
            u_ax = (1, 0, 0) if side_n == -1 else (-1, 0, 0)
            # Full-chord razor-sharp crimson tactical band + charcoal pinstripe across upper tail fin
            _add_decal_patch(bm, uv, bvh, (-58.6, y_c + side_n * 1.5, 107.2), u_ax, (0, 0, 1), 13.6, 4.0, "red_stripe", nx=6, ny=2, offset=0.20, u_repeat=0.55)
            # Clean louvered vent hatch on flat mid tail fin (ZERO raised-box collision!)
            _add_decal_patch(bm, uv, bvh, (-53.5, y_c + side_n * 1.5, 99.2), u_ax, (0, 0, 1), 8.6, 4.8, "hatch_vent", nx=3, ny=2, offset=0.20)
            # Crisp charcoal hazard strip along fin root
            _add_decal_patch(bm, uv, bvh, (-50.5, y_c + side_n * 1.5, 94.0), u_ax, (0, 0, 1), 10.6, 2.3, "hazard_band", nx=4, ny=2, offset=0.20, u_repeat=0.5)
        d_a = _finalize_decal_obj(bm, f"WB_lod0_{bname}_decals", collection, mats, bname)
        if d_a:
            decal_objs.append(d_a)

    # --- 4) VECTOR POD DECALS (6 pods get razor-sharp crimson stripe + exhaust stencils; 2 grey primer pods get hatches/ports!) ---
    primer_pods = {(-1, 1), (1, 2)}
    for s in (-1, 1):
        for j in range(4):
            dname = f"Drive_{s}_{j}"
            ob_p = by_bone.get(dname)
            if not ob_p:
                continue
            bvh = _bvh_from_obj(ob_p)
            bm = bmesh.new()
            uv = bm.loops.layers.uv.new("Stock")

            px = -51.0 + 31.0 * j
            py = s * (62.0 - 8.6 * j)
            pz = 86.0 - 2.1 * j
            # Local pod world helper matching q(u, v, w) mirrored for s == 1
            def q_world(u_l, v_l, w_l):
                lx = u_l - 0.36 * v_l
                ly = s * v_l  # s=-1 -> -v_l; s=+1 -> +v_l (mirrored!)
                lz = w_l - 0.27 * max(v_l, 0.0)
                return Vector((px + lx, py + ly, pz + lz))

            # Pod outboard axis along hood top & perpendicular wrap axis (strictly right-handed u x v = +Z up!)
            v_out = (q_world(0.0, 10.0, 8.0) - q_world(0.0, 0.0, 8.0)).normalized()
            u_across = v_out.cross(Vector((0.0, 0.0, 1.0))).normalized()
            # Ensure u_across x v_out points UP (+Z)
            if u_across.cross(v_out).z < 0:
                u_across = -u_across

            if (s, j) not in primer_pods:
                # 1) RAZOR-SHARP crimson tactical stripe + pinstripe wrapped cleanly over curved pod hood (nx=20 avoids step-pinch!)
                _add_decal_patch(
                    bm, uv, bvh,
                    origin=q_world(0.8, 3.8, 12.8),
                    u_axis=u_across,
                    v_axis=v_out,
                    width_u=24.0,
                    height_v=10.6,
                    uv_name="red_stripe",
                    nx=20,
                    ny=2,
                    offset=0.22,
                    u_repeat=0.85,
                    wrap_deg=116.0,
                    wrap_center_drop=9.5,
                )
                # 2) Crisp stenciled charcoal hazard/alignment band aft of the crimson stripe!
                _add_decal_patch(
                    bm, uv, bvh,
                    origin=q_world(0.8, 13.8, 11.2),
                    u_axis=u_across,
                    v_axis=v_out,
                    width_u=18.5,
                    height_v=4.4,
                    uv_name="hazard_band",
                    nx=16,
                    ny=2,
                    offset=0.22,
                    u_repeat=0.75,
                    wrap_deg=92.0,
                    wrap_center_drop=8.5,
                )
                # 3) Forward sheet-metal seam + countersunk rivet row centered cleanly on flat top ceramic cap!
                _add_decal_patch(
                    bm, uv, bvh,
                    origin=q_world(1.5, -6.2, 13.8),
                    u_axis=u_across,
                    v_axis=v_out,
                    width_u=12.6,
                    height_v=3.2,
                    uv_name="seam_rivets",
                    nx=6,
                    ny=2,
                    offset=0.22,
                    u_repeat=0.65,
                )
                # 4) Cleanly legible EXHAUST / JET BLAST stencil on flat upper-aft beige nozzle lip (ZERO overhang clipping!)
                _add_decal_patch(
                    bm, uv, bvh,
                    origin=q_world(1.0, 19.2, 9.2),
                    u_axis=u_across,
                    v_axis=v_out,
                    width_u=6.4,
                    height_v=6.8,
                    uv_name="stencil_exhaust",
                    nx=3,
                    ny=2,
                    offset=0.22,
                )
            else:
                # Grey primer replacement hoods (NO red stripe!): field-bolted service hatch + Dzus port + clean top rivet seam!
                _add_decal_patch(
                    bm, uv, bvh,
                    origin=q_world(1.0, 10.5, 13.0),
                    u_axis=u_across,
                    v_axis=v_out,
                    width_u=11.0,
                    height_v=6.8,
                    uv_name="hatch_service",
                    nx=5,
                    ny=2,
                    offset=0.23,
                )
                _add_decal_patch(
                    bm, uv, bvh,
                    origin=q_world(1.5, -6.2, 13.8),
                    u_axis=u_across,
                    v_axis=v_out,
                    width_u=12.6,
                    height_v=3.2,
                    uv_name="seam_rivets",
                    nx=6,
                    ny=2,
                    offset=0.23,
                    u_repeat=0.65,
                )
                _add_decal_patch(
                    bm, uv, bvh,
                    origin=q_world(1.0, 17.5, 9.8),
                    u_axis=u_across,
                    v_axis=v_out,
                    width_u=6.2,
                    height_v=6.8,
                    uv_name="stencil_access",
                    nx=3,
                    ny=2,
                    offset=0.23,
                )

            d_p = _finalize_decal_obj(bm, f"WB_lod0_{dname}_decals", collection, mats, dname)
            if d_p:
                decal_objs.append(d_p)

    return decal_objs
