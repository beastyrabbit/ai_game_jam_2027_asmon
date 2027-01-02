"""High-poly & game-mesh parametric builder for D12 Watchbill (Phase 2 exemplar).

Strictly scoped to D12 Watchbill ONLY. Preserves exact Watchbill.json dimensions,
28-bone skeleton hinges, origin at ground (0,0,0), +X forward, +Z up, and exact
Patience weapon mount clearance (payload (1,0,44), plate 16x10x4.1 at (1,0,47.69),
11.86 cm ground clearance, hover-only reload).

Fixes all 3D-Leitung Phase 1 review defects:
  1. True recessed louver bays (5 angled slats inside framed cavity) on all 8 pods,
     machined actuator clevis brackets & bushings, smooth 28-segment corrugated
     armored umbilical hose with strain-relief glands & bolted clamps.
  2. Smooth 48/64-seg chamfered multi-step optical turret bezel with 8 socket bolts,
     AR baffle rings & convex dark lens; true recessed landing-gear stowage bays
     (Fahrwerksbuchten) with bulkhead ribs & hinge clevises at all 4 strut stations.
  3. Mechanically massive oleo legs with forged H-section scissor torque links,
     clamped hydraulic fluid lines, forged ankle clevis & rubber-tread skids;
     ribbed U-yoke with 12-bolt azimuth bearing race & dovetail recoil rails.

All coordinates are in centimetres (Blender scene scale_length = 0.01, 1 BU = 1 cm).
"""

import math
import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

# Material slot indices (strict physical separation)
MAT_NAMES = [
    "M_WB_CeramicBeige",   # 0: Matte worn CARC desert beige + red tactical stripes
    "M_WB_DarkSteel",      # 1: Structural gunmetal cast/rolled dark steel
    "M_WB_HeatMetal",      # 2: Titanium/Inconel exhaust throat & inner flaps (heat/soot)
    "M_WB_MachinedSteel",  # 3: Chrome oleo rods, hydraulic pushrods, trunnion pins, recoil rails
    "M_WB_Brass",          # 4: Aged military brass bolts, bushings, hose ferrules
    "M_WB_Rubber",         # 5: Matte vulcanized rubber skid treads, braided hose jacket, seals
    "M_WB_OpticsGlass",    # 6: Deep anti-reflective dark optical lens glass
    "M_WB_AmberLight",     # 7: EXACTLY TWO calm amber navigation lamps on visor cheeks
]

M_BEIGE = 0
M_STEEL = 1
M_HEAT = 2
M_CHROME = 3
M_BRASS = 4
M_RUBBER = 5
M_GLASS = 6
M_AMBER = 7

# Exact 28-bone rest hinges from Watchbill.json (cm, ground origin, +X fwd, +Z up)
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
    if width <= 0.0 or not edges:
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


def add_box(bm, center, size, mat_idx, rot_deg=(0, 0, 0), bevel=0.28, segs=2):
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


def add_cyl(bm, p0, p1, r0, r1, mat_idx, segs=24, bevel=0.14, bsegs=2):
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
    if bevel > 0.0:
        cap_edges = []
        for f in faces:
            if len(f.verts) == segs:
                cap_edges.extend(f.edges)
        _bevel_edges(bm, list(set(cap_edges)), bevel, bsegs, mat_idx)


def add_lathe(bm, origin, axis_dir, profile_zr, mat_idx, segs=48, cap_ends=False):
    """Revolve a 2D (axial_z, radius) profile around axis_dir from origin.
    Provides crisp chamfered stepped bezels with zero shading waves!
    """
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


def add_loft(bm, sections, mat_idx, bevel=0.25, segs=2, cap_ends=True):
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
    if bevel > 0.0:
        _bevel_edges(bm, list(set(edges)), bevel, segs, mat_idx)


def add_oct_hull(bm, profiles, mat_idx, bevel=0.32, segs=2):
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


def add_plate_poly(bm, pts_xy, z0, z1, mat_idx, bevel=0.25, segs=2):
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
    if bevel > 0.0:
        _bevel_edges(bm, list(set(edges)), bevel, segs, mat_idx)


def add_fin_xz(bm, pts_xz, y_center, half_thick, mat_idx, bevel=0.2, segs=2):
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
    if bevel > 0.0:
        _bevel_edges(bm, list(set(edges)), bevel, segs, mat_idx)


def add_hex_bolt(bm, base_pt, normal_dir, radius, height, mat_idx=M_BRASS, hi=False):
    n = Vector(normal_dir).normalized()
    p0 = Vector(base_pt)
    # Washer + hex head (+ socket dimple in high-poly)
    add_cyl(bm, p0, p0 + n * (height * 0.25), radius * 1.28, radius * 1.25, M_STEEL, segs=12 if hi else 8, bevel=0.02, bsegs=1)
    add_cyl(bm, p0 + n * (height * 0.22), p0 + n * height, radius, radius * 0.94, mat_idx, segs=6, bevel=0.04, bsegs=1)


def add_bolt_row(bm, p0, p1, count, normal_dir, radius=0.45, height=0.35, mat_idx=M_BRASS, hi=False):
    for i in range(count):
        t = i / max(1, count - 1) if count > 1 else 0.5
        pt = Vector(p0).lerp(Vector(p1), t)
        add_hex_bolt(bm, pt, normal_dir, radius, height, mat_idx, hi=hi)


def add_bezier_corrugated_hose(bm, ctrl_pts, r_core, r_rib, mat_hose, mat_ferrule, segs_along=28, segs_rad=18, n_ribs=16):
    """Smooth continuous cubic Bezier armored umbilical hose with strain-relief glands & corrugations."""
    p0, p1, p2, p3 = [Vector(p) for p in ctrl_pts]

    def eval_pt(t):
        u = 1.0 - t
        return (u**3) * p0 + 3 * (u**2) * t * p1 + 3 * u * (t**2) * p2 + (t**3) * p3

    def eval_tan(t):
        u = 1.0 - t
        return (3 * (u**2) * (p1 - p0) + 6 * u * t * (p2 - p1) + 3 * (t**2) * (p3 - p2)).normalized()

    # Build smooth corrugated loft along spline
    rings = []
    # Parallel transport frame so rings never twist
    t0 = eval_tan(0.0)
    ref = Vector((0, 1, 0)) if abs(t0.y) < 0.9 else Vector((1, 0, 0))
    n_vec = ref.cross(t0).normalized()
    prev_t = t0

    steps = segs_along * 2  # double samples to shape crisp sinusoidal bellows ribs
    for i in range(steps + 1):
        t = i / steps
        pt = eval_pt(t)
        tan = eval_tan(t)
        rot_q = prev_t.rotation_difference(tan)
        n_vec = (rot_q @ n_vec).normalized()
        b_vec = tan.cross(n_vec).normalized()
        prev_t = tan

        # Corrugation envelope fades cleanly near gland ends (t < 0.08 or t > 0.92)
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

    # Strain-relief gland collars (Tüllen) at both ends + 2 bolted steel clamps (Schellen)
    for t_end, sign in ((0.0, 1.0), (1.0, -1.0)):
        ep = eval_pt(t_end)
        et = eval_tan(t_end) * sign
        add_cyl(bm, ep - et * 0.6, ep + et * 2.2, r_rib * 1.38, r_rib * 1.25, mat_ferrule, segs=segs_rad, bevel=0.12, bsegs=1)
        add_cyl(bm, ep + et * 2.0, ep + et * 3.4, r_rib * 1.20, r_rib * 1.05, M_BRASS, segs=6, bevel=0.08, bsegs=1)
    for t_cl in (0.32, 0.68):
        cp = eval_pt(t_cl)
        ct = eval_tan(t_cl)
        add_cyl(bm, cp - ct * 0.9, cp + ct * 0.9, r_rib * 1.28, r_rib * 1.28, M_STEEL, segs=segs_rad, bevel=0.08, bsegs=1)
        # Clamp tightening ear + bolt
        add_box(bm, cp + Vector((0, r_rib * 1.32, 0)), (1.4, 1.2, 1.6), M_BRASS, bevel=0.08, segs=1)


def add_recessed_louver_bay(bm, origin, u_axis, v_axis, w_normal, width_u, height_v, depth_w, n_slats=5, hi=False):
    """Build a TRUE recessed louver bay (dark plenum pocket, beveled frame rim, 5 angled slats & fasteners).
    Replaces flat surface-glued rectangles!
    """
    u = Vector(u_axis).normalized()
    v = Vector(v_axis).normalized()
    w = Vector(w_normal).normalized()
    orig = Vector(origin)
    basis = Matrix(((u.x, v.x, w.x, 0), (u.y, v.y, w.y, 0), (u.z, v.z, w.z, 0), (0, 0, 0, 1)))

    def loc_box(cu, cv, cw, su, sv, sw, mat_idx, pitch_u_deg=0.0, bev=0.08):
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
        edges = [e for e in bm.edges if e.verts[0] in verts and e.verts[1] in verts]
        _bevel_edges(bm, edges, bev, 1, mat_idx)

    # 1) Deep dark inner plenum backplate recessed inward (-depth_w)
    loc_box(0.0, 0.0, -depth_w, width_u + 0.6, height_v + 0.6, 0.5, M_HEAT, bev=0.04)
    # 2) Framed 4-sided beveled outer coaming rim (creates true physical recess!)
    rim_t = 0.85
    rim_d = depth_w + 0.55
    loc_box(0.0, (height_v + rim_t) * 0.5, -depth_w * 0.45, width_u + rim_t * 2.0, rim_t, rim_d, M_STEEL, bev=0.10)
    loc_box(0.0, -(height_v + rim_t) * 0.5, -depth_w * 0.45, width_u + rim_t * 2.0, rim_t, rim_d, M_STEEL, bev=0.10)
    loc_box((width_u + rim_t) * 0.5, 0.0, -depth_w * 0.45, rim_t, height_v, rim_d, M_STEEL, bev=0.10)
    loc_box(-(width_u + rim_t) * 0.5, 0.0, -depth_w * 0.45, rim_t, height_v, rim_d, M_STEEL, bev=0.10)
    # 3) Recessed angled cooling louver slats inside the pocket
    slat_step = width_u / (n_slats + 0.6)
    for i in range(n_slats):
        cu = -width_u * 0.5 + slat_step * (i + 0.8)
        loc_box(cu, 0.0, -depth_w * 0.35, 0.42, height_v - 0.15, depth_w * 0.85, M_STEEL, pitch_u_deg=-34.0, bev=0.05)
    # 4) Micro-fasteners along top & bottom frame rim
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
    """Build `chassis` bone geometry: structural keel, separated armor shells,
    4 true recessed landing-gear stowage bays (Fahrwerksbuchten), swept wing boxes.
    """
    bm = bmesh.new()
    bs = 3 if hi else 2
    cs = 32 if hi else 20

    # 1) Inner structural steel keel (recessed beneath separated carapace panels)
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
        bevel=0.42,
        segs=bs,
    )
    # Central keel lower equipment sump (narrowed cleanly between wheel bays Y ∈ [-13.5, +13.5])
    add_oct_hull(
        bm,
        [
            (-48.0, 0, DATUM - 9.5, 11.2, 4.2),
            (-14.0, 0, DATUM - 12.2, 13.0, 4.6),
            (22.0, 0, DATUM - 12.2, 12.6, 4.4),
            (44.0, 0, DATUM - 7.5, 9.2, 3.6),
        ],
        M_STEEL,
        bevel=0.35,
        segs=bs,
    )

    # 2) Separated upper CARC-beige armor shells with true 4-6 mm shadow seams
    # 2a) Aft engine-deck ceramic fairing
    add_oct_hull(
        bm,
        [
            (-64.5, 0, DATUM + 10.4, 10.5, 2.2),
            (-48.0, 0, DATUM + 13.8, 14.4, 4.2),
            (-26.2, 0, DATUM + 14.8, 14.2, 4.2),
        ],
        M_BEIGE,
        bevel=0.34,
        segs=bs,
    )
    # 2b) Central removable maintenance hatch (separated by 0.8 cm trench fore & aft)
    add_oct_hull(
        bm,
        [
            (-25.0, 0, DATUM + 15.0, 13.6, 4.0),
            (12.0, 0, DATUM + 14.5, 12.2, 3.8),
            (24.0, 0, DATUM + 12.2, 8.8, 2.6),
        ],
        M_BEIGE,
        bevel=0.30,
        segs=bs,
    )
    # Raised dark steel spine service deck + recessed intake louver bay
    add_plate_poly(
        bm,
        [(-34.0, -6.2), (14.0, -6.2), (24.0, 0.0), (14.0, 6.2), (-34.0, 6.2), (-40.0, 0.0)],
        DATUM + 18.0,
        DATUM + 19.6,
        M_STEEL,
        bevel=0.22,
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
    # Armored hoist / tie-down shackle loops on dorsal spine + bolt rows
    for lx in (-34.5, 15.5):
        add_box(bm, (lx, 0.0, DATUM + 20.1), (2.2, 3.6, 1.4), M_STEEL, bevel=0.14, segs=1)
        add_cyl(bm, (lx, -2.0, DATUM + 20.3), (lx, 2.0, DATUM + 20.3), 0.45, 0.45, M_CHROME, segs=10, bevel=0.04, bsegs=1)
    for s in (-1, 1):
        add_bolt_row(bm, (-32.0, s * 5.2, DATUM + 19.6), (12.0, s * 5.2, DATUM + 19.6), 7 if hi else 5, (0, 0, 1), 0.4, 0.28, M_BRASS, hi=hi)
        # Side shoulder structural steel ribs + separated ceramic cheek armor
        add_oct_hull(
            bm,
            [
                (-66.0, s * 16.5, DATUM + 1.5, 5.8, 6.6),
                (-48.0, s * 20.5, DATUM + 3.5, 8.5, 9.2),
                (-22.0, s * 19.5, DATUM + 4.5, 8.0, 9.6),
                (14.0, s * 14.5, DATUM + 5.5, 6.2, 7.2),
            ],
            M_STEEL,
            bevel=0.34,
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
            bevel=0.26,
            segs=bs,
        )
        add_bolt_row(bm, (-52.0, s * 19.5, DATUM + 14.2), (-20.0, s * 18.8, DATUM + 14.5), 5 if hi else 4, (0, 0, 1), 0.36, 0.24, M_BRASS, hi=hi)

        # Swept structural wing spar box + stepped upper ceramic fairing + root flange bolts
        add_plate_poly(
            bm,
            [(-60.0, s * 14.0), (-68.0, s * 56.0), (-48.0, s * 66.0), (34.0, s * 35.0), (49.0, s * 13.0)],
            DATUM - 3.6,
            DATUM + 3.4,
            M_STEEL,
            bevel=0.38,
            segs=bs,
        )
        add_plate_poly(
            bm,
            [(-56.0, s * 19.0), (-61.0, s * 42.0), (-42.0, s * 56.0), (24.0, s * 33.0), (41.0, s * 18.0)],
            DATUM + 3.8,
            DATUM + 6.6,
            M_BEIGE,
            bevel=0.26,
            segs=bs,
        )
        add_bolt_row(bm, (-52.0, s * 22.0, DATUM + 6.6), (34.0, s * 20.0, DATUM + 6.6), 8 if hi else 6, (0, 0, 1), 0.4, 0.24, M_BRASS, hi=hi)

        # 3) FIX 2 + MAIN POINT 1: HEAVY STRUCTURAL LANDING-GEAR CARRIER BEAM (mechanischer Träger)
        #    + DEEP RECESSED STOWAGE BAYS (Fahrwerksbuchten) accommodating the +1.35 rad retracted leg!
        #    Visible forged lateral carrier girder bolted across the belly bulkhead at each leg station.
        for x_st in (-32.0, 40.0):
            y_st = s * 21.0
            bay_x = x_st - 11.0  # extends deeply aft (-X) so retracted leg tucks inside bay!
            bay_len = 32.0
            bay_w = 12.6
            bay_top = 73.0
            bay_bot = 60.2
            # Forged transverse structural carrier beam bridging keel (Y=±11) -> wheel well (Y=±27)
            add_box(bm, (x_st + 2.0, s * 17.5, 65.8), (11.5, 16.5, 8.8), M_STEEL, bevel=0.35, segs=bs)
            # Diagonal forged gusset web under carrier beam (visibly transfers landing load into keel!)
            add_box(bm, (x_st + 2.0, s * 13.8, 60.8), (8.2, 6.4, 5.6), M_STEEL, rot_deg=(s * -32, 0, 0), bevel=0.22, segs=1)
            add_bolt_row(bm, (x_st - 2.0, s * 12.2, 62.0), (x_st + 6.0, s * 12.2, 62.0), 3, (0, -s, 0), 0.42, 0.3, M_BRASS, hi=hi)
            # Deep dark recessed bay ceiling
            add_box(bm, (bay_x, y_st, bay_top), (bay_len, bay_w, 1.8), M_HEAT, bevel=0.14, segs=1)
            # Framed bay side walls & forward/aft bulkheads (open downward for true stowage cavity)
            add_box(bm, (bay_x, y_st - s * (bay_w * 0.5), (bay_top + bay_bot) * 0.5), (bay_len, 1.9, bay_top - bay_bot), M_STEEL, bevel=0.18, segs=1)
            add_box(bm, (bay_x, y_st + s * (bay_w * 0.5), (bay_top + bay_bot) * 0.5), (bay_len, 1.9, bay_top - bay_bot), M_STEEL, bevel=0.18, segs=1)
            add_box(bm, (bay_x + bay_len * 0.5, y_st, (bay_top + bay_bot) * 0.5), (2.4, bay_w + 2.0, bay_top - bay_bot), M_STEEL, bevel=0.18, segs=1)
            add_box(bm, (bay_x - bay_len * 0.5, y_st, (bay_top + bay_bot) * 0.5), (2.4, bay_w + 2.0, bay_top - bay_bot), M_STEEL, bevel=0.18, segs=1)
            # Chamfered ceramic bay coaming rim & hinged open stowage bay side door lip
            add_box(bm, (bay_x, y_st - s * (bay_w * 0.5 + 0.8), bay_bot), (bay_len + 2.4, 2.0, 1.5), M_BEIGE, bevel=0.16, segs=1)
            add_box(bm, (bay_x, y_st + s * (bay_w * 0.5 + 0.8), bay_bot - 1.2), (bay_len + 2.4, 1.6, 4.2), M_BEIGE, rot_deg=(s * 18, 0, 0), bevel=0.16, segs=1)
            # Internal transverse structural bulkhead ribs inside the wheel well
            for rx in (-10.0, -2.0, 6.0):
                add_box(bm, (bay_x + rx, y_st, bay_top - 2.4), (1.4, bay_w - 1.6, 3.6), M_STEEL, bevel=0.1, segs=1)
            # Forged twin-ear trunnion carrier clevis anchored to forward bulkhead holding strut pivot (x_st, y_st, 58)
            for dy_ear in (-3.8, 3.8):
                add_box(bm, (x_st, y_st + dy_ear, 63.4), (7.6, 2.0, 11.8), M_STEEL, bevel=0.22, segs=1)
                add_cyl(bm, (x_st, y_st + dy_ear - 1.2, 58.0), (x_st, y_st + dy_ear + 1.2, 58.0), 3.6, 3.6, M_STEEL, segs=cs, bevel=0.18, bsegs=1)
            # Fixed chrome trunnion axle pin & brass end nuts
            add_cyl(bm, (x_st, y_st - 5.6, 58.0), (x_st, y_st + 5.6, 58.0), 2.05, 2.05, M_CHROME, segs=cs, bevel=0.1, bsegs=1)
            for dy_n in (-5.7, 5.7):
                add_hex_bolt(bm, (x_st, y_st + dy_n, 58.0), (0, 1 if dy_n > 0 else -1, 0), 1.45, 0.85, M_BRASS, hi=hi)
            # Upper hydraulic retract-actuator clevis mount & hydraulic manifold block inside bay ceiling
            add_box(bm, (x_st - 10.0, y_st, 68.8), (4.4, 4.8, 4.4), M_STEEL, bevel=0.15, segs=1)
            add_cyl(bm, (x_st - 10.0, y_st - 3.0, 67.6), (x_st - 10.0, y_st + 3.0, 67.6), 1.05, 1.05, M_BRASS, segs=10, bevel=0.06, bsegs=1)

    return bm


def build_brow_bm(hi=False):
    """Build `brow` bone geometry (Face/visor at (59, 0, 78)):
    Heavy cantilevered glare-shield hood, smooth 48/64-seg precision lathe optical bezel
    with 8 socket bolts, recessed AR dark convex glass, FLIR window, and EXACTLY TWO calm amber nav lamps.
    """
    bm = bmesh.new()
    bs = 3 if hi else 2
    ls = 64 if hi else 48

    # Separated left/right CARC-beige brow carapace plates + lower armored cheek guards
    for s in (-1, 1):
        add_oct_hull(
            bm,
            [
                (19.5, s * 9.8, DATUM + 8.5, 7.4, 5.4),
                (48.0, s * 9.0, DATUM + 7.5, 7.6, 4.8),
                (68.0, s * 6.2, DATUM + 3.8, 6.2, 2.8),
                (74.2, s * 4.2, DATUM + 1.8, 4.0, 1.2),
            ],
            M_BEIGE,
            bevel=0.30,
            segs=bs,
        )
        # Fasteners along brow hood top
        add_bolt_row(bm, (28.0, s * 10.2, DATUM + 13.0), (62.0, s * 6.8, DATUM + 7.4), 4 if hi else 3, (0.2, s * 0.25, 0.95), 0.34, 0.22, M_BRASS, hi=hi)
        # Lower armored cheek guards framing optical bay
        add_oct_hull(
            bm,
            [
                (29.0, s * 13.5, DATUM - 6.8, 4.0, 4.6),
                (55.0, s * 12.4, DATUM - 7.8, 3.8, 3.6),
                (69.5, s * 7.4, DATUM - 7.5, 3.0, 1.8),
            ],
            M_STEEL,
            bevel=0.25,
            segs=bs,
        )
        # True recessed cooling vents along nose flanks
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

    # MAIN POINT 3: DEEP RECESSED ARMORED OPTICS BAY (NOT a flat box with a glued-on ring!)
    # Recessed back bulkhead sits deep at X = 60.5..62.5 cm, framed by thick overhanging top glare shield,
    # lower chin guard lip, and angled left/right cheek armor baffles reaching out to X = 74.5 cm!
    add_box(bm, (60.8, 0.0, DATUM - 2.2), (4.2, 20.4, 9.2), M_HEAT, bevel=0.25, segs=1)
    # Overhanging thick beveled upper glare-shield visor hood (Blendschutz) reaching X = 74.8 cm
    add_plate_poly(
        bm,
        [(59.5, -12.4), (74.8, -9.2), (74.8, 9.2), (59.5, 12.4)],
        DATUM + 1.8,
        DATUM + 3.6,
        M_STEEL,
        bevel=0.26,
        segs=bs,
    )
    # Lower armored chin guard sill framing the bottom of the deep optical recess
    add_plate_poly(
        bm,
        [(59.5, -11.6), (72.6, -8.8), (72.6, 8.8), (59.5, 11.6)],
        DATUM - 7.8,
        DATUM - 6.3,
        M_STEEL,
        bevel=0.22,
        segs=bs,
    )
    # Angled left/right outer armor baffles creating an 8.5 cm deep shadowed optical tunnel!
    for s in (-1, 1):
        add_box(bm, (66.8, s * 10.6, DATUM - 2.2), (11.2, 2.2, 8.6), M_STEEL, rot_deg=(0, 0, s * -13), bevel=0.22, segs=bs)

    # Recessed gimbaled optical turret block seated DEEP inside the bay (X = 63.0 .. 68.5 cm)
    add_box(bm, (65.2, -2.5, DATUM - 2.2), (5.6, 8.6, 7.2), M_STEEL, bevel=0.25, segs=bs)
    # Precision-machined 48/64-seg stepped optical turret bezel recessed behind the glare shield!
    lens_ctr = (67.0, -2.5, DATUM - 2.2)
    bezel_profile = [
        (-1.4, 3.80),  # rear flange seat inside optical block
        (0.0, 3.80),
        (0.20, 3.60),  # crisp outer chamfer
        (1.05, 3.60),  # stepped main barrel collar
        (1.25, 3.32),  # chamfer to deep inner lens hood
        (3.45, 3.16),  # deep recessed outer glare hood (still tucked inside brow lip X=74.8!)
        (3.65, 2.94),  # front outer bevel
        (3.65, 2.58),  # front rim flat
        (3.42, 2.42),  # inner bevel
        (2.20, 2.34),  # inner anti-reflective baffle ridge 1
        (2.10, 2.04),
        (1.25, 2.00),  # inner baffle ridge 2
        (1.15, 1.78),
        (-0.2, 1.78),
    ]
    add_lathe(bm, lens_ctr, (1, 0, 0), bezel_profile, M_STEEL, segs=ls, cap_ends=False)
    # Brass optical focus/calibration ring seated cleanly on barrel step
    add_lathe(bm, lens_ctr, (1, 0, 0), [(1.02, 3.62), (1.12, 3.70), (1.52, 3.70), (1.62, 3.58)], M_BRASS, segs=ls)
    # Recessed internal optical aperture diaphragm ring behind glass
    add_lathe(bm, lens_ctr, (1, 0, 0), [(0.35, 1.76), (0.55, 1.25), (0.55, 1.05), (0.35, 1.05)], M_HEAT, segs=ls)
    # Deeply recessed convex dark anti-reflective optical glass meniscus lens (clean central disc -> 0 flat UV tris!)
    glass_prof = []
    for k in range(10):
        t = k / 9.0
        r = 1.82 * (1.0 - t) + 0.30 * t
        z = 0.72 + 0.68 * math.sqrt(max(0.0, 1.0 - (r / 2.12) ** 2))
        glass_prof.append((z, r))
    add_lathe(bm, lens_ctr, (1, 0, 0), glass_prof, M_GLASS, segs=ls, cap_ends=True)
    # 8 recessed socket bolts around optical flange ring
    for k in range(8):
        ang = k * math.pi / 4.0 + math.pi / 8.0
        bp = (lens_ctr[0] + 0.25, lens_ctr[1] + math.cos(ang) * 3.85, lens_ctr[2] + math.sin(ang) * 3.85)
        add_hex_bolt(bm, bp, (1, 0, 0), 0.22, 0.22, M_BRASS, hi=hi)

    # Secondary FLIR / laser rangefinder recessed aperture deep beside main lens
    add_box(bm, (66.4, 4.4, DATUM - 2.2), (6.2, 5.2, 5.4), M_STEEL, bevel=0.22, segs=bs)
    add_box(bm, (68.8, 4.4, DATUM - 2.2), (2.2, 4.0, 3.8), M_HEAT, bevel=0.12, segs=1)
    add_box(bm, (68.4, 4.4, DATUM - 2.2), (0.5, 3.4, 3.0), M_GLASS, bevel=0.06, segs=1)
    # Deep stepped protective hood + vertical guard bars over FLIR aperture
    for gy in (3.2, 5.6):
        add_cyl(bm, (70.4, gy, DATUM - 4.2), (70.4, gy, DATUM - 0.2), 0.22, 0.22, M_STEEL, segs=8, bevel=0.03, bsegs=1)

    # MAIN POINT 3: Clean armored sensor cable routing (saubere Kabelführung) inside optical cheek recess!
    for s in (-1, 1):
        # Smooth braided sensor data cable exiting optical turret side -> curving cleanly into sealed fuselage gland!
        add_bezier_corrugated_hose(
            bm,
            ctrl_pts=[
                (65.5, s * 6.8, DATUM - 4.2),
                (67.2, s * 9.0, DATUM - 5.2),
                (63.8, s * 11.4, DATUM - 5.0),
                (58.5, s * 12.2, DATUM - 3.6),
            ],
            r_core=0.48,
            r_rib=0.62,
            mat_hose=M_RUBBER,
            mat_ferrule=M_BRASS,
            segs_along=16 if hi else 12,
            segs_rad=10,
            n_ribs=10,
        )

    # EXACTLY TWO calm amber navigation lights in recessed armored cheek bezels
    for s in (-1, 1):
        add_box(bm, (69.6, s * 10.9, DATUM - 2.5), (3.0, 3.2, 2.4), M_STEEL, rot_deg=(0, 0, s * -16), bevel=0.18, segs=bs)
        add_box(bm, (70.8, s * 11.2, DATUM - 2.5), (0.8, 2.0, 1.25), M_AMBER, rot_deg=(0, 0, s * -16), bevel=0.08, segs=1)
        # Protective horizontal bezel crossbar over amber lens
        add_box(bm, (71.25, s * 11.3, DATUM - 2.5), (0.35, 2.4, 0.24), M_STEEL, rot_deg=(0, 0, s * -16), bevel=0.04, segs=1)

    return bm


def build_antenna_bm(s, hi=False):
    """Build `antenna_-1` or `antenna_1` bone geometry (paired swept armored dorsal fins)."""
    bm = bmesh.new()
    bs = 3 if hi else 2
    y_c = s * 14.0
    # Bolted armored root mounting flange
    add_box(bm, (-48.0, y_c, 91.2), (18.8, 4.8, 2.6), M_STEEL, bevel=0.22, segs=bs)
    add_bolt_row(bm, (-55.5, y_c + s * 1.7, 92.5), (-40.5, y_c + s * 1.7, 92.5), 5 if hi else 4, (0, 0, 1), 0.32, 0.22, M_BRASS, hi=hi)
    # Swept armored communication fin reaching exact Z = 113.4 cm
    add_fin_xz(bm, [(-57.0, 91.5), (-43.2, 91.5), (-61.5, 113.4), (-64.8, 113.4)], y_c, 1.35, M_BEIGE, bevel=0.22, segs=bs)
    # Leading-edge dark steel reinforcement spar + tip sensor cap
    add_cyl(bm, (-44.6, y_c, 92.2), (-61.6, y_c, 112.9), 0.72, 0.48, M_STEEL, segs=14 if hi else 10, bevel=0.06, bsegs=1)
    add_box(bm, (-63.0, y_c, 112.4), (3.8, 2.2, 2.0), M_STEEL, bevel=0.14, segs=1)
    # Side recessed transceiver access plate
    add_box(bm, (-52.0, y_c + s * 1.25, 98.5), (6.5, 0.6, 5.2), M_STEEL, bevel=0.08, segs=1)
    return bm


def build_canonical_strut_bm(hi=False):
    """Build ONE canonical retractable oleo landing leg in LOCAL strut space (origin = hinge (0,0,0),
    footpad sole resting at Z = -58.0 -> world Z = 0.00 cm!).
    Shared UV space across all 4 legs gives 4x texel density!

    FIX 3: Mechanically massive oleo cylinder, forged H-section scissor torque links,
    clamped hydraulic fluid line, retract cylinder clevis, forged ankle & rubber-tread skid!
    """
    bm = bmesh.new()
    bs = 3 if hi else 2
    cs = 32 if hi else 20

    # 1) Heavy forged upper strut head yoke engaging chassis trunnion at (0, 0, 0)
    add_cyl(bm, (0.0, -2.7, 0.0), (0.0, 2.7, 0.0), 3.6, 3.6, M_STEEL, segs=cs, bevel=0.18, bsegs=bs)
    add_box(bm, (0.0, 0.0, -3.4), (7.6, 5.6, 7.2), M_STEEL, bevel=0.28, segs=bs)

    # 2) Thick stepped outer oleo cylinder barrel + armored wraparound gunship leg fairing (NO stilt look!)
    add_cyl(bm, (0.0, 0.0, -4.0), (0.0, 0.0, -28.0), 3.55, 3.35, M_STEEL, segs=cs, bevel=0.18, bsegs=bs)
    # Tapered wraparound CARC-beige armored knee/shin fairing bolted to front & outer flank
    add_oct_hull(
        bm,
        [
            (-2.8, -1.8, -6.0, 3.2, 2.2),
            (3.6, -2.4, -14.5, 4.0, 9.2),
            (2.8, -2.2, -24.5, 3.6, 6.4),
        ],
        M_BEIGE,
        bevel=0.26,
        segs=bs,
    )
    add_bolt_row(bm, (1.8, -4.2, -9.5), (1.8, -4.0, -21.5), 3, (0, -1, 0), 0.34, 0.22, M_BRASS, hi=hi)
    # Structural diagonal folding drag-brace strut (triangulates leg load -> zero spindly stilt feel!)
    add_cyl(bm, (-5.8, 0.0, -2.2), (-2.6, 0.0, -24.0), 1.35, 1.25, M_STEEL, segs=14 if hi else 10, bevel=0.08, bsegs=1)
    # Machined retract-actuator lug collar at Z = -16.5 (world 41.5) + retract actuator rod
    add_cyl(bm, (0.0, 0.0, -15.0), (0.0, 0.0, -18.2), 4.05, 4.05, M_STEEL, segs=cs, bevel=0.16, bsegs=1)
    for dy_e in (-1.4, 1.4):
        add_box(bm, (-3.8, dy_e, -16.6), (3.8, 0.95, 3.0), M_STEEL, bevel=0.1, segs=1)
    add_cyl(bm, (-4.6, -2.2, -16.6), (-4.6, 2.2, -16.6), 0.78, 0.78, M_BRASS, segs=10, bevel=0.04, bsegs=1)
    add_cyl(bm, (-9.4, 0.0, 6.4), (-6.8, 0.0, -5.8), 1.75, 1.75, M_STEEL, segs=16 if hi else 12, bevel=0.1, bsegs=1)
    add_cyl(bm, (-6.8, 0.0, -5.8), (-4.6, 0.0, -16.6), 0.98, 0.98, M_CHROME, segs=14 if hi else 10, bevel=0.06, bsegs=1)

    # 3) Stepped brass/steel scraper seal gland (Z = -26.8 .. -30.0)
    add_cyl(bm, (0.0, 0.0, -26.8), (0.0, 0.0, -29.8), 3.9, 3.7, M_STEEL, segs=cs, bevel=0.16, bsegs=bs)
    add_cyl(bm, (0.0, 0.0, -29.6), (0.0, 0.0, -30.6), 3.3, 3.0, M_BRASS, segs=cs, bevel=0.1, bsegs=1)

    # 4) Polished chrome oleo piston rod (Z = -30.2 .. -47.2)
    add_cyl(bm, (0.0, 0.0, -30.2), (0.0, 0.0, -47.2), 2.15, 2.15, M_CHROME, segs=cs, bevel=0.08, bsegs=1)

    # External hydraulic brake/damping hose clamped down the inner side of the oleo barrel
    add_cyl(bm, (1.8, 2.9, -5.0), (1.8, 2.9, -27.5), 0.52, 0.52, M_RUBBER, segs=10, bevel=0.03, bsegs=1)
    for cz in (-8.5, -16.5, -24.5):
        add_box(bm, (1.6, 2.7, cz), (1.6, 1.5, 1.2), M_BRASS, bevel=0.06, segs=1)

    # 5) FIX 3: Mechanically massive FORGED H-SECTION SCISSOR TORQUE LINKS (Knicklenker)
    #    Anchored solidly to machined upper collar lug (Z=-28.2) & lower ankle lug (Z=-47.0)!
    upper_lug = Vector((-3.5, 0.0, -28.2))
    knee = Vector((-9.4, 0.0, -37.6))
    lower_lug = Vector((-3.5, 0.0, -47.0))
    # Upper & lower machined lug blocks on oleo collar and ankle housing
    add_box(bm, (-2.6, 0.0, -28.2), (4.6, 4.2, 3.2), M_STEEL, bevel=0.18, segs=1)
    add_box(bm, (-2.6, 0.0, -47.0), (4.6, 4.2, 3.2), M_STEEL, bevel=0.18, segs=1)

    def add_forged_link(pa: Vector, pb: Vector):
        mid = (pa + pb) * 0.5
        vec = pb - pa
        length = vec.length
        ang_y = math.degrees(math.atan2(vec.x, vec.z))
        # Twin heavy side cheeks + central recessed web = forged H-beam!
        for dy in (-1.35, 1.35):
            add_box(bm, (mid.x, dy, mid.z), (2.2, 0.9, length), M_STEEL, rot_deg=(0, ang_y, 0), bevel=0.14, segs=1)
        add_box(bm, (mid.x, 0.0, mid.z), (1.2, 2.1, length - 1.6), M_HEAT, rot_deg=(0, ang_y, 0), bevel=0.08, segs=1)

    add_forged_link(upper_lug, knee)
    add_forged_link(knee, lower_lug)
    # Heavy brass-bushed pivot pins & hex nuts at all 3 torque-link joints
    for jp in (upper_lug, knee, lower_lug):
        add_cyl(bm, (jp.x, -2.5, jp.z), (jp.x, 2.5, jp.z), 1.35, 1.35, M_CHROME, segs=16 if hi else 12, bevel=0.08, bsegs=1)
        for s_nut in (-1, 1):
            add_hex_bolt(bm, (jp.x, s_nut * 2.5, jp.z), (0, s_nut, 0), 0.95, 0.55, M_BRASS, hi=hi)

    # 6) Forged ankle clevis & articulated heavy-duty skid footpad resting on Z = -58.0 (world 0.00 cm)
    add_box(bm, (0.0, 0.0, -49.6), (6.0, 6.2, 8.2), M_STEEL, bevel=0.32, segs=bs)
    # Ankle pivot axle pin + side clevis cheeks
    add_cyl(bm, (0.0, -4.6, -53.2), (0.0, 4.6, -53.2), 1.65, 1.65, M_CHROME, segs=16 if hi else 12, bevel=0.08, bsegs=1)
    for dy_c in (-3.6, 3.6):
        add_box(bm, (0.4, dy_c, -53.6), (6.8, 1.4, 3.8), M_STEEL, bevel=0.16, segs=1)
    # Heavy ribbed forged steel skid base (Z = -56.2 .. -53.2) with monolithic turned-up fore & aft toes
    add_box(bm, (0.6, 0.0, -54.7), (16.4, 8.4, 3.0), M_STEEL, bevel=0.32, segs=bs)
    add_box(bm, (8.6, 0.0, -53.8), (4.0, 8.0, 2.4), M_STEEL, rot_deg=(0, -24, 0), bevel=0.22, segs=1)
    add_box(bm, (-7.4, 0.0, -54.0), (3.4, 8.0, 2.2), M_STEEL, rot_deg=(0, 22, 0), bevel=0.20, segs=1)
    # Bolted vulcanized rubber tread blocks resting squarely on Z = -58.0 (world Z = 0.00 cm!)
    for tx in (-4.4, 0.6, 5.6):
        add_box(bm, (tx, 0.0, -57.05), (4.2, 7.6, 1.9), M_RUBBER, bevel=0.18, segs=1)

    return bm


def build_canonical_pod_bm(hi=False):
    """Build ONE canonical vector-thrust pod (`Drive` housing + `flap` sub-mesh) in LOCAL pod space
    (origin = Drive_-1_j hinge, +u = +X forward, +v = -Y outboard, +w = +Z up; flap pivot at (-7.2, 20.0, -18.4)).

    Shared UV space across all 8 pods gives 8x effective texel density!
    FIX 1: True recessed cooling louver bays (5 slats inside cavity), machined actuator clevis housings,
    12 overlapping thermal throat tiles, heavy trunnion bearings & double-walled ribbed thrust flap!
    Returns (bm_pod, bm_flap).
    """
    bm_pod = bmesh.new()
    bm_flap = bmesh.new()
    bs = 3 if hi else 2
    cs = 32 if hi else 20

    # Local pod coordinates match Watchbill.json left-side pod (s = -1):
    # q(u, v, w) -> (u - 0.36*v, -v, w - 0.27*max(v, 0))
    def q(u, v, w):
        return (u - 0.36 * v, -v, w - 0.27 * max(v, 0.0))

    def pod_shell(bm_target, sections, mat_idx, bev=0.24):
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
        add_loft(bm_target, sec_list, mat_idx, bevel=bev, segs=bs, cap_ends=True)

    # 1) Heavy bolted root collar connecting pod to wing spar
    add_cyl(bm_pod, q(0, -23.0, 0), q(0, -13.5, 0), 7.2, 8.2, M_STEEL, segs=cs, bevel=0.22, bsegs=bs)
    add_cyl(bm_pod, q(0, -16.0, 0), q(0, -13.0, 0), 9.0, 9.0, M_STEEL, segs=cs, bevel=0.16, bsegs=1)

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
        bev=0.26,
    )

    # 3) Separated upper CARC-beige armored thermal hood (4 mm physical shadow gap over duct!)
    pod_shell(
        bm_pod,
        [
            (-17.0, 0.5, 4.4, 9.8, 3.6),
            (-5.0, 1.0, 8.0, 11.8, 5.6),
            (10.0, 1.0, 7.6, 10.6, 5.0),
            (24.5, 0.5, 4.0, 6.8, 2.2),
        ],
        M_BEIGE,
        bev=0.26,
    )
    # Top stepped ceramic spine cap with recessed fastener bosses
    pod_shell(
        bm_pod,
        [
            (-11.0, 1.5, 10.9, 8.4, 1.8),
            (-3.0, 1.8, 13.0, 9.2, 2.2),
            (11.0, 1.5, 11.8, 7.6, 2.0),
            (21.0, 1.2, 8.2, 4.8, 1.2),
        ],
        M_BEIGE,
        bev=0.22,
    )
    add_bolt_row(bm_pod, q(-6.0, -4.0, 14.2), q(-6.0, 10.0, 13.0), 4 if hi else 3, (0, 0, 1), 0.34, 0.22, M_BRASS, hi=hi)
    add_bolt_row(bm_pod, q(8.0, -4.0, 14.2), q(8.0, 10.0, 13.0), 4 if hi else 3, (0, 0, 1), 0.34, 0.22, M_BRASS, hi=hi)

    # 4) FIX 1: TRUE RECESSED COOLING LOUVER BAYS cleanly proud of pod duct flanks (hw=12.2 -> 12.35)!
    #    Deep recessed chamber + beveled frame + 5 angled slats + rim bolts (100% visible at 50 cm!)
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

    # 5) Precision stepped hollow exhaust nozzle throat (M_HEAT titanium/soot) + 12 overlapping thermal tiles
    nozzle_orig = Vector(q(0.0, 15.2, -2.8))
    nozzle_axis = (Vector(q(0.0, 23.0, -4.8)) - nozzle_orig).normalized()
    nozzle_prof = [
        (0.0, 8.2),
        (1.0, 8.2),
        (1.3, 7.9),
        (6.4, 7.5),
        (7.2, 7.1),   # outer heat lip
        (7.4, 6.7),
        (7.4, 6.1),   # lip thickness
        (6.9, 5.7),   # inner divergent throat
        (2.4, 5.2),   # throat constriction
        (0.0, 5.8),
    ]
    add_lathe(bm_pod, nozzle_orig, nozzle_axis, nozzle_prof, M_HEAT, segs=cs)
    # 12 overlapping outer nozzle petal shields (F-35B / F-16 detail!)
    rot_n = _basis_from_dir(nozzle_axis)
    for k in range(12):
        ang = 2.0 * math.pi * k / 12.0
        ca, sa = math.cos(ang), math.sin(ang)
        p_mid = nozzle_orig + (rot_n @ Vector((ca * 7.6, sa * 7.6, 4.4)))
        petal_rot = (rot_n @ Euler((0, 0, ang), "XYZ").to_matrix().to_4x4()).to_euler("XYZ")
        add_box(bm_pod, p_mid, (0.9, 3.6, 5.4), M_HEAT, rot_deg=tuple(math.degrees(a) for a in petal_rot), bevel=0.1, segs=1)
    # Recessed internal flame-holder / exhaust baffle vanes inside throat
    for rib in (-2.5, 0.0, 2.5):
        add_box(bm_pod, q(0.0, 18.8, -3.7 + rib * 0.72), (9.8, 3.8, 0.65), M_HEAT, rot_deg=(16.0, 0.0, -20.0), bevel=0.08, segs=1)

    # 6) FIX 1: Machined trunnion bearing blocks + REAL actuator clevis housings on BOTH pod cheeks!
    fx, fy, fz = -7.2, -20.0, -18.4  # exact flap_-1_j pivot in local pod space!
    for side_u in (-9.4, 9.4):
        # Heavy machined lower trunnion bracket bolted to pod belly
        add_box(bm_pod, (fx + side_u * 0.92, fy + 2.4, fz + 4.4), (3.4, 6.2, 8.8), M_STEEL, rot_deg=(15, 0, -18), bevel=0.2, segs=1)
        add_cyl(bm_pod, (fx + side_u * 0.85, fy, fz), (fx + side_u * 1.05, fy, fz), 2.2, 2.1, M_STEEL, segs=18 if hi else 14, bevel=0.12, bsegs=1)
        # Bolted machined ACTUATOR MOUNT BLISTER & CLEVIS YOKE on pod flank (NO rod piercing smooth skin!)
        act_root = Vector(q(side_u * 0.96, 2.4, -1.6))
        add_box(bm_pod, act_root + Vector((-0.6 if side_u > 0 else 0.6, 1.0, 0.6)), (3.4, 4.6, 4.0), M_STEEL, rot_deg=(0, 0, -18), bevel=0.18, segs=1)
        # Twin clevis ears + brass pivot bolt at upper actuator anchor
        add_cyl(bm_pod, act_root + Vector((-1.6, 0, 0)), act_root + Vector((1.6, 0, 0)), 1.05, 1.05, M_BRASS, segs=12, bevel=0.06, bsegs=1)
        # Upper hydraulic actuator barrel (belongs to pod housing; lower chrome rod connects to flap!)
        act_mid = Vector(q(side_u * 0.95, 11.4, -6.2))
        add_cyl(bm_pod, act_root, act_mid, 1.48, 1.42, M_STEEL, segs=16 if hi else 12, bevel=0.1, bsegs=1)
        add_cyl(bm_pod, act_mid + (act_root - act_mid).normalized() * 0.8, act_mid, 1.72, 1.65, M_BRASS, segs=16 if hi else 12, bevel=0.06, bsegs=1)
        # Chrome pushrod extending cleanly into flap clevis
        act_tip = Vector((fx + side_u * 0.86, fy - 4.0, fz - 3.6))
        add_cyl(bm_pod, act_mid, act_tip, 0.78, 0.78, M_CHROME, segs=14 if hi else 10, bevel=0.05, bsegs=1)

    # Flush chrome trunnion cross-axle pin + brass end caps
    add_cyl(bm_pod, (fx - 9.9, fy, fz), (fx + 9.9, fy, fz), 1.15, 1.15, M_CHROME, segs=16 if hi else 12, bevel=0.08, bsegs=1)
    for side_u in (-10.0, 10.0):
        add_hex_bolt(bm_pod, (fx + side_u, fy, fz), (1 if side_u > 0 else -1, 0, 0), 0.78, 0.45, M_BRASS, hi=hi)

    # 7) Articulated double-walled thrust flap (`flap_-1_j` sub-mesh) with clevis ears & heat-shield ribs
    add_box(bm_flap, (fx - 0.8, fy - 4.6, fz - 3.9), (18.4, 12.2, 2.2), M_HEAT, rot_deg=(24.0, 0.0, -19.5), bevel=0.22, segs=bs)
    # Outer ceramic thermal shield plate bolted to underside of flap
    add_box(bm_flap, (fx - 0.8, fy - 5.1, fz - 4.9), (15.6, 9.8, 0.9), M_BEIGE, rot_deg=(24.0, 0.0, -19.5), bevel=0.14, segs=1)
    # 3 heavy forged heat-shield stiffening ribs
    for ru in (-5.4, 0.0, 5.4):
        add_box(bm_flap, (fx + ru - 0.8, fy - 5.3, fz - 5.4), (1.5, 10.4, 1.0), M_STEEL, rot_deg=(24.0, 0.0, -19.5), bevel=0.1, segs=1)
    # Twin forged clevis brackets + cross-pins receiving the hydraulic pushrods on the flap
    for side_u in (-9.4, 9.4):
        tip = Vector((fx + side_u * 0.86, fy - 4.0, fz - 3.6))
        add_box(bm_flap, tip + Vector((0, 0.0, -0.3)), (2.4, 2.8, 2.2), M_STEEL, rot_deg=(24.0, 0.0, -19.5), bevel=0.12, segs=1)
        add_cyl(bm_flap, tip + Vector((-1.5, 0, 0)), tip + Vector((1.5, 0, 0)), 0.7, 0.7, M_BRASS, segs=10, bevel=0.05, bsegs=1)
    # Hinge sleeve knuckles wrapping around trunnion pin
    for ku in (-6.5, 6.5):
        add_cyl(bm_flap, (fx + ku - 1.8, fy, fz), (fx + ku + 1.8, fy, fz), 1.85, 1.85, M_STEEL, segs=16 if hi else 12, bevel=0.1, bsegs=1)

    return bm_pod, bm_flap


def build_mount_bms(hi=False):
    """Build `swivel` and `shoe` bone geometries (Mount/yoke):
    FIX 1 + FIX 3:
      - 12-bolt armored azimuth bearing race at swivel (0,0,63)
      - Ribbed cast/machined U-yoke fork with external gusset stiffening ribs & bolted bearing caps
      - Smooth 28-segment corrugated armored umbilical hose with glands & clamps (cleanly >= Z 49.4!)
      - Exact Patience plate 16x10x4.1 cm at (1,0,47.69) (X[-7,+9], Y[-5,+5]) with dovetail recoil
        guide rails & flanking recoil buffers strictly above Z=46.0 (0.00 mm clip with Patience!).
    Returns (bm_swivel, bm_shoe).
    """
    bm_sw = bmesh.new()
    bm_sh = bmesh.new()
    bs = 3 if hi else 2
    cs = 36 if hi else 24

    # --- A. `swivel` (0, 0, 63): Bolted azimuth bearing ring + ribbed U-yoke + smooth armored hose ---
    # Stepped azimuth turret ring (precision lathe!)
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
    # Armored rubber dust-seal collar ring
    add_lathe(bm_sw, (0.0, 0.0, 0.0), (0, 0, 1), [(63.6, 11.5), (63.6, 12.0), (62.8, 12.0), (62.8, 11.5)], M_RUBBER, segs=cs)
    # 12 hex flange bolts around azimuth bearing race
    for k in range(12):
        ang = k * (2.0 * math.pi / 12.0)
        add_hex_bolt(bm_sw, (math.cos(ang) * 10.7, math.sin(ang) * 10.7, 60.2), (0, 0, -1), 0.44, 0.36, M_BRASS, hi=hi)

    # Heavy cast U-yoke crown block + external structural stiffening ribs
    add_box(bm_sw, (0.8, 0.0, 59.0), (13.2, 18.2, 3.6), M_STEEL, bevel=0.3, segs=bs)
    for rx in (-4.4, 0.8, 5.8):
        add_box(bm_sw, (rx, 0.0, 57.0), (1.4, 16.0, 1.8), M_STEEL, bevel=0.12, segs=1)

    for s in (-1, 1):
        # Main vertical yoke fork cheeks descending from Z=59 to elevation trunnion Z=50
        add_box(bm_sw, (1.6, s * 7.8, 54.0), (10.0, 3.0, 11.4), M_STEEL, bevel=0.28, segs=bs)
        # FIX 3: External triangular gusset stiffening ribs on outer yoke cheeks
        for gx in (-2.4, 5.2):
            add_box(bm_sw, (gx, s * 9.5, 55.4), (1.6, 1.4, 7.6), M_STEEL, rot_deg=(s * -12, 0, 0), bevel=0.12, segs=1)
        # Bolted trunnion bearing cap housing around `shoe` pivot (2, 0, 50)
        add_cyl(bm_sw, (2.0, s * 5.6, 50.0), (2.0, s * 10.4, 50.0), 2.8, 2.5, M_STEEL, segs=cs, bevel=0.18, bsegs=bs)
        add_cyl(bm_sw, (2.0, s * 5.2, 50.0), (2.0, s * 10.9, 50.0), 1.65, 1.65, M_CHROME, segs=18 if hi else 14, bevel=0.1, bsegs=1)
        for bx_cap in (-0.2, 4.2):
            add_hex_bolt(bm_sw, (bx_cap, s * 9.4, 52.8), (0, s, 0), 0.36, 0.28, M_BRASS, hi=hi)
        # Flanking hydraulic pitch-damper cylinder with real clevis lugs
        p_top = Vector((-3.8, s * 8.6, 58.0))
        p_mid = Vector((1.2, s * 8.2, 54.6))
        p_bot = Vector((5.8, s * 7.8, 51.4))
        add_box(bm_sw, p_top, (2.2, 1.8, 2.2), M_STEEL, bevel=0.1, segs=1)
        add_cyl(bm_sw, p_top, p_mid, 1.15, 1.15, M_STEEL, segs=14 if hi else 10, bevel=0.08, bsegs=1)
        add_cyl(bm_sw, p_mid, p_bot, 0.62, 0.62, M_CHROME, segs=12 if hi else 8, bevel=0.04, bsegs=1)

    # FIX 1: Smooth 28-segment corrugated armored umbilical hose behind U-yoke (NO kinked V-pipe!)
    # Curving cleanly from belly bulkhead (-8.5, 0, 61.2) -> (-16.8, 0, 56.8) -> (-15.5, 0, 50.8) -> (-6.8, 0, 49.6)
    # Stays strictly ABOVE Z >= 49.0 cm & aft of Patience's sight/stock!
    add_bezier_corrugated_hose(
        bm_sw,
        ctrl_pts=[(-7.8, 0.0, 60.8), (-18.5, 0.0, 58.5), (-18.0, 0.0, 50.2), (-6.8, 0.0, 49.3)],
        r_core=1.35,
        r_rib=1.72,
        mat_hose=M_RUBBER,
        mat_ferrule=M_STEEL,
        segs_along=28 if hi else 20,
        segs_rad=18 if hi else 12,
        n_ribs=18 if hi else 14,
    )
    # Hose support bracket arm from swivel rear to upper clamp
    add_box(bm_sw, (-9.0, 0.0, 57.6), (7.6, 2.6, 1.8), M_STEEL, rot_deg=(0, 18, 0), bevel=0.12, segs=1)

    # --- B. `shoe` (2, 0, 50): EXACT Patience mount plate + recoil guide rails + buffers ---
    # Exact mounting plate: 16 x 10 x 4.1 cm centered at (1.0, 0.0, 47.69) -> X[-7,+9], Y[-5,+5], Z[45.64, 49.74]
    # NO rear blocking bulkhead! Bottom face at Z = 45.64 clears Patience's sight & socket cleanly!
    add_box(bm_sh, (1.0, 0.0, 47.69), (16.0, 10.0, 4.1), M_STEEL, bevel=0.22, segs=bs)
    # Top reinforcement saddle bridging from mount plate up to shoe pivot (2, 0, 50)
    add_box(bm_sh, (1.5, 0.0, 50.6), (11.6, 9.6, 2.4), M_BEIGE, bevel=0.2, segs=bs)
    # FIX 3: Machined dovetail recoil guide rails & flanking hydraulic recoil buffer tubes
    # Strictly seated along the sides above Z >= 46.2 cm so Patience's envelope stays 100% clear!
    for s in (-1, 1):
        # Precision chrome recoil slide rail along plate flank
        add_box(bm_sh, (1.0, s * 5.25, 47.7), (15.4, 0.9, 1.6), M_CHROME, bevel=0.12, segs=1)
        # Compact upper recoil buffer cylinder & brass end plug at Z = 49.2
        add_cyl(bm_sh, (-6.2, s * 5.4, 49.2), (8.2, s * 5.4, 49.2), 0.95, 0.95, M_STEEL, segs=14 if hi else 10, bevel=0.08, bsegs=1)
        add_cyl(bm_sh, (8.0, s * 5.4, 49.2), (8.9, s * 5.4, 49.2), 0.72, 0.72, M_BRASS, segs=10, bevel=0.04, bsegs=1)
        # Quick-release locking hex bolts on mount plate cheeks
        for lx in (-4.4, 1.0, 6.2):
            add_hex_bolt(bm_sh, (lx, s * 5.5, 47.6), (0, s, 0), 0.52, 0.42, M_BRASS, hi=hi)
        # Pitch-damper lower clevis lug on shoe
        add_box(bm_sh, (5.8, s * 6.4, 51.0), (2.4, 2.6, 2.0), M_STEEL, bevel=0.1, segs=1)

    return bm_sw, bm_sh


def build_weapon_lod2_fallback_bm():
    """Lightweight static weapon silhouette strictly for LOD2 fallback & Sky traffic
    (in LOD0 and LOD1, Unreal swaps `Weapon` slot with unaltered SK_Patience!).
    Matches exact Patience bounds: X[-12, 77.24], Y[-8.45, 8.45], Z[11.86, 45.53].
    """
    bm = bmesh.new()
    add_box(bm, (14.0, 0.0, 36.2), (48.0, 10.0, 11.2), M_BEIGE, bevel=0.25, segs=1)
    add_box(bm, (-6.5, 0.0, 36.8), (11.0, 7.6, 9.0), M_STEEL, bevel=0.2, segs=1)
    add_box(bm, (49.0, 0.0, 37.2), (24.0, 7.2, 7.6), M_STEEL, bevel=0.2, segs=1)
    add_cyl(bm, (38.0, 0.0, 37.2), (77.24, 0.0, 37.2), 2.4, 2.9, M_HEAT, segs=12, bevel=0.1, bsegs=1)
    add_box(bm, (22.0, 0.0, 21.18), (19.0, 12.4, 18.64), M_STEEL, bevel=0.25, segs=1)
    return bm


# ---------------------------------------------------------------------------
# High-level Assembly Helper (canonical UV sharing + clean object creation)
# ---------------------------------------------------------------------------


def make_materials():
    mats = []
    # Viewport preview diffuse colors (full PBR node trees are wired in bake/render scripts)
    preview_rgba = {
        "M_WB_CeramicBeige": (0.64, 0.56, 0.43, 1.0),
        "M_WB_DarkSteel": (0.16, 0.18, 0.20, 1.0),
        "M_WB_HeatMetal": (0.24, 0.22, 0.21, 1.0),
        "M_WB_MachinedSteel": (0.62, 0.65, 0.68, 1.0),
        "M_WB_Brass": (0.58, 0.44, 0.20, 1.0),
        "M_WB_Rubber": (0.08, 0.085, 0.09, 1.0),
        "M_WB_OpticsGlass": (0.03, 0.05, 0.07, 1.0),
        "M_WB_AmberLight": (0.95, 0.56, 0.12, 1.0),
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


def smart_unwrap_object(obj, uv_name="Stock", angle_deg=64.0, island_margin=0.012):
    """Unwrap an isolated object cleanly with hard-edge splits and non-zero UV area."""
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
    """Remap an object's [0,1]^2 UVs cleanly into sub-rectangle [u0,u1] x [v0,v1]."""
    uv = obj.data.uv_layers[uv_name].data
    du, dv = u1 - u0, v1 - v0
    for loop_uv in uv:
        loop_uv.uv.x = u0 + loop_uv.uv.x * du
        loop_uv.uv.y = v0 + loop_uv.uv.y * dv


def clone_transformed(proto_obj, new_name, collection, matrix, bone_name, mirror_y=False):
    """Duplicate a UV-unwrapped canonical prototype object, apply transform (and flip winding if mirrored),
    preserving its shared UVs identically!
    """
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
    """Build complete D12 Watchbill separated by bone & canonical bake prototypes.

    Returns dict with:
      - 'prototypes': {'chassis', 'brow', 'antenna_l', 'antenna_r', 'swivel', 'shoe', 'strut_proto', 'pod_proto', 'flap_proto'}
      - 'instances':  list of all positioned bone objects ready for joining into slots / rigging
    """
    hi = detail == "high"
    mats = make_materials()

    # 1) Unique Body pieces
    ob_chassis = bm_to_object(build_chassis_bm(hi), f"WB_{detail}_chassis", collection, mats, "chassis")
    ob_brow = bm_to_object(build_brow_bm(hi), f"WB_{detail}_brow", collection, mats, "brow")
    ob_ant_l = bm_to_object(build_antenna_bm(-1, hi), f"WB_{detail}_antenna_-1", collection, mats, "antenna_-1")
    ob_ant_r = bm_to_object(build_antenna_bm(1, hi), f"WB_{detail}_antenna_1", collection, mats, "antenna_1")
    bm_sw, bm_sh = build_mount_bms(hi)
    ob_swivel = bm_to_object(bm_sw, f"WB_{detail}_swivel", collection, mats, "swivel")
    ob_shoe = bm_to_object(bm_sh, f"WB_{detail}_shoe", collection, mats, "shoe")

    # 2) Canonical reusable prototypes (4 identical oleo legs & 8 identical vector pods!)
    ob_strut_proto = bm_to_object(build_canonical_strut_bm(hi), f"WB_{detail}_strut_proto", collection, mats, "strut_-1_0")
    bm_pod, bm_flap = build_canonical_pod_bm(hi)
    ob_pod_proto = bm_to_object(bm_pod, f"WB_{detail}_pod_proto", collection, mats, "Drive_-1_0")
    ob_flap_proto = bm_to_object(bm_flap, f"WB_{detail}_flap_proto", collection, mats, "flap_-1_0")

    # 3) Clean, non-overlapping Atlas UV packing (only needed on game mesh; High-Poly needs no UVs!)
    if unwrap:
        # Atlas 1: T_WB_Body (2048x2048) — non-overlapping dedicated quadrants per sub-assembly!
        #   chassis:     [0.005, 0.005] -> [0.645, 0.695] (largest surface area)
        #   strut_proto: [0.655, 0.005] -> [0.995, 0.495] (shared by all 4 legs -> 4x texel density!)
        #   brow:        [0.655, 0.505] -> [0.995, 0.795] (hero visor & optical turret)
        #   swivel:      [0.005, 0.705] -> [0.345, 0.995] (turret ring, ribbed yoke, hose)
        #   shoe:        [0.355, 0.705] -> [0.645, 0.995] (Patience plate, recoil rails)
        #   antenna_-1:  [0.655, 0.805] -> [0.820, 0.995]
        #   antenna_1:   [0.830, 0.805] -> [0.995, 0.995]
        body_rects = [
            (ob_chassis, 0.005, 0.005, 0.645, 0.695, 0.010),
            (ob_strut_proto, 0.655, 0.005, 0.995, 0.495, 0.014),
            (ob_brow, 0.655, 0.505, 0.995, 0.795, 0.014),
            (ob_swivel, 0.005, 0.705, 0.345, 0.995, 0.014),
            (ob_shoe, 0.355, 0.705, 0.645, 0.995, 0.016),
            (ob_ant_l, 0.655, 0.805, 0.820, 0.995, 0.018),
            (ob_ant_r, 0.830, 0.805, 0.995, 0.995, 0.018),
        ]
        for ob, u0, v0, u1, v1, margin in body_rects:
            smart_unwrap_object(ob, "Stock", angle_deg=62.0, island_margin=margin)
            offset_uv_rect(ob, u0, v0, u1, v1, "Stock")

        # Atlas 2: T_WB_Drive (shared across all 8 identical vector-thrust pods -> 8x texel density!)
        #   pod_proto:     [0.005, 0.005] -> [0.995, 0.735]
        #   flap_proto:    [0.005, 0.745] -> [0.800, 0.995]
        #   retrofit_var:  [0.815, 0.745] -> [0.995, 0.995] (clean unbaked neutral-normal corner!)
        smart_unwrap_object(ob_pod_proto, "Stock", angle_deg=62.0, island_margin=0.012)
        offset_uv_rect(ob_pod_proto, 0.005, 0.005, 0.995, 0.735, "Stock")
        smart_unwrap_object(ob_flap_proto, "Stock", angle_deg=62.0, island_margin=0.015)
        offset_uv_rect(ob_flap_proto, 0.005, 0.745, 0.800, 0.995, "Stock")

    # 4) Place all 4 legs & 8 pods from canonical prototypes (preserving shared UVs!)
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

            # MAIN POINT 2: Per-pod variation WITHOUT extra texture sets (10-MB budget preserved!)
            # 1) Deterministic per-pod vertex-color `Wear` mask (R=soot/grime boost, G=paint fade, B=chip boost)
            wear_presets = {
                (-1, 0): (0.48, 0.12, 0.35),
                (-1, 1): (0.78, 0.32, 0.72),  # field-repaired pod: heavier soot & edge wear
                (-1, 2): (0.34, 0.08, 0.28),
                (-1, 3): (0.62, 0.22, 0.58),  # front debris-guard pod: pitted leading wear
                (1, 0): (0.70, 0.28, 0.55),   # diagnostic-probe retrofit pod
                (1, 1): (0.40, 0.15, 0.32),
                (1, 2): (0.55, 0.18, 0.44),
                (1, 3): (0.38, 0.10, 0.30),
            }
            w_r, w_g, w_b = wear_presets[(s, j)]
            for ob_target in (pod_ob, flap_ob):
                ca = ob_target.data.color_attributes.get("Wear") or ob_target.data.color_attributes.new(
                    name="Wear", type="FLOAT_COLOR", domain="POINT"
                )
                n_v = len(ob_target.data.vertices)
                ca.data.foreach_set("color", [w_r, w_g, w_b, 1.0] * n_v)

            # 2) Physical small field-retrofit / repair parts on 3 specific pods (mapped onto shared Drive UV!)
            if (s, j) in ((-1, 1), (1, 0), (-1, 3)):
                bm_var = bmesh.new()

                def qv(u, v, w):
                    return (u - 0.36 * v, -v, w - 0.27 * max(v, 0.0))

                if (s, j) == (-1, 1):
                    # Field-bolted dark steel replacement repair patch plate (Ersatzplatte) across upper cowl flank!
                    add_box(bm_var, qv(6.2, 1.5, 11.4), (9.8, 12.6, 1.15), M_STEEL, rot_deg=(12, 22, -19), bevel=0.14, segs=1)
                    for bu in (2.4, 6.2, 10.0):
                        for bv in (-3.2, 5.8):
                            add_hex_bolt(bm_var, qv(bu, bv, 12.2), (0.25, -0.1, 0.96), 0.34, 0.28, M_BRASS, hi=hi)
                elif (s, j) == (1, 0):
                    # Bolted auxiliary thermal-sensor probe & armored diagnostic conduit retrofit (Nachrüstung)
                    add_box(bm_var, qv(-8.6, 2.0, 9.8), (3.4, 8.2, 2.8), M_STEEL, rot_deg=(0, 0, -19), bevel=0.16, segs=1)
                    add_cyl(bm_var, qv(-9.6, 5.5, 9.8), qv(-9.6, 14.5, 8.4), 0.65, 0.45, M_BRASS, segs=12, bevel=0.05, bsegs=1)
                    add_cyl(bm_var, qv(-9.6, -2.0, 9.8), qv(-9.6, -11.5, 9.2), 0.55, 0.55, M_RUBBER, segs=10, bevel=0.03, bsegs=1)
                    # Brass clamping strap band across dorsal spine
                    add_box(bm_var, qv(1.2, 2.5, 13.8), (15.8, 2.4, 1.2), M_BRASS, rot_deg=(0, 0, -19), bevel=0.1, segs=1)
                elif (s, j) == (-1, 3):
                    # Bolted forward armored debris-deflector lip & stone-guard bars (Nachrüstung)
                    add_box(bm_var, qv(2.2, -13.5, 6.8), (16.4, 3.8, 1.4), M_STEEL, rot_deg=(28, 0, -19), bevel=0.16, segs=1)
                    for gu in (-5.0, 0.0, 5.0):
                        add_cyl(bm_var, qv(gu, -14.8, 3.0), qv(gu, -14.0, 8.2), 0.42, 0.42, M_CHROME, segs=8, bevel=0.04, bsegs=1)

                ob_var = bm_to_object(bm_var, f"WB_{detail}_{dname}_var", collection, mats, dname)
                if unwrap:
                    smart_unwrap_object(ob_var, "Stock", angle_deg=64.0, island_margin=0.02)
                    # Pack tiny retrofit piece cleanly into dedicated unbaked corner of Drive UV!
                    offset_uv_rect(ob_var, 0.815, 0.745, 0.995, 0.995, "Stock")
                # Transform to pod world position & merge directly into pod_ob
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

    # Lightweight LOD2 weapon fallback
    ob_wep = bm_to_object(build_weapon_lod2_fallback_bm(), f"WB_{detail}_weapon_fallback", collection, mats, "payload")
    if unwrap:
        smart_unwrap_object(ob_wep, "Stock", angle_deg=64.0, island_margin=0.02)
    instances.append(ob_wep)

    # Ensure every instance carries a clean `Wear` vertex-color attribute
    for ob in instances:
        if not ob.data.color_attributes.get("Wear"):
            ca = ob.data.color_attributes.new(name="Wear", type="FLOAT_COLOR", domain="POINT")
            ca.data.foreach_set("color", [0.45, 0.15, 0.35, 1.0] * len(ob.data.vertices))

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
