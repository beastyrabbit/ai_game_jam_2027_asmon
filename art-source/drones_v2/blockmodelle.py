"""Phase 1 realism block models for the 6 user-confirmed drones of Down Comes Heaven.

Confirmed scope ONLY (no unapproved Group 2 drones, no edits to art-source/export/drones/):
  1. D01 Mote       (17.4 x 24.1 x 16.4 cm)
  2. D02 Telltale   (75.5 x 63.9 x 24.0 cm)
  3. D07 Sextant    (115.5 x 128.9 x 81.8 cm)
  4. D12 Watchbill  (151.5 x 186.0 x 113.4 cm) - featured hero block model
  5. D15 Towline    (314.0 x 343.0 x 265.2 cm)
  6. D10 Skim       (299.6 x 381.7 x 99.0 cm)

Coordinate convention:
  - Origin at ground (0, 0, 0), +X forward, +Z up.
  - Geometry specified in centimetres, converted to metres (1 BU = 1 m) on build.
  - Gray clay renders use uniform matte gray without normal maps or painted lines.

Run via the shared render lock:
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/drones_v2/blockmodelle.py -- \
    --out-webp _bmad-output/3d-drohnen-muster/bilder \
    --out-local "$HOME/.local/share/down-comes-heaven/drohnen-block"
"""

import argparse
import json
import math
import os
import sys
import time
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

CM = 0.01  # centimetres -> Blender metres


# ---------------------------------------------------------------------------
# BMesh hard-surface construction primitives (all dimensions in cm)
# ---------------------------------------------------------------------------


def _v(pt):
    return Vector((pt[0] * CM, pt[1] * CM, pt[2] * CM))


def _basis_from_dir(direction: Vector):
    z = direction.normalized()
    ref = Vector((0.0, 0.0, 1.0)) if abs(z.z) < 0.92 else Vector((1.0, 0.0, 0.0))
    x = ref.cross(z).normalized()
    y = z.cross(x).normalized()
    return Matrix(((x.x, y.x, z.x, 0.0), (x.y, y.y, z.y, 0.0), (x.z, y.z, z.z, 0.0), (0.0, 0.0, 0.0, 1.0)))


def _bevel_geom(bm, edges, width_cm, segments=2):
    if width_cm <= 0.0 or not edges:
        return
    valid = [e for e in edges if e.is_valid and not e.is_boundary]
    if not valid:
        return
    bmesh.ops.bevel(
        bm,
        geom=valid,
        offset=width_cm * CM,
        offset_type="OFFSET",
        segments=segments,
        profile=0.5,
        affect="EDGES",
        clamp_overlap=True,
    )


def add_box(bm, center_cm, size_cm, rot_deg=(0.0, 0.0, 0.0), bevel_cm=0.3, segs=2):
    """Add a chamfered box at center_cm with full extents size_cm."""
    mat = (
        Matrix.Translation(_v(center_cm))
        @ Euler(tuple(math.radians(a) for a in rot_deg), "XYZ").to_matrix().to_4x4()
        @ Matrix.Diagonal((size_cm[0] * CM, size_cm[1] * CM, size_cm[2] * CM, 1.0))
    )
    res = bmesh.ops.create_cube(bm, size=1.0, matrix=mat)
    verts = set(res["verts"])
    edges = [e for e in bm.edges if e.verts[0] in verts and e.verts[1] in verts]
    _bevel_geom(bm, edges, bevel_cm, segs)


def add_cyl(bm, p0_cm, p1_cm, r0_cm, r1_cm=None, segs=20, bevel_cm=0.15):
    """Add a cylinder/frustum between p0_cm and p1_cm."""
    if r1_cm is None:
        r1_cm = r0_cm
    a, b = _v(p0_cm), _v(p1_cm)
    vec = b - a
    length = vec.length
    if length < 1e-6:
        return
    mid = (a + b) * 0.5
    mat = Matrix.Translation(mid) @ _basis_from_dir(vec)
    res = bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segs,
        radius1=r0_cm * CM,
        radius2=r1_cm * CM,
        depth=length,
        matrix=mat,
    )
    if bevel_cm > 0.0:
        verts = set(res["verts"])
        cap_edges = []
        for f in bm.faces:
            if len(f.verts) == segs and all(v in verts for v in f.verts):
                cap_edges.extend(f.edges)
        _bevel_geom(bm, list(set(cap_edges)), bevel_cm, segments=1)


def add_tube(bm, p0_cm, p1_cm, r_out_cm, r_in_cm, segs=24):
    """Add a hollow thick-walled tube/ring between p0_cm and p1_cm."""
    a, b = _v(p0_cm), _v(p1_cm)
    vec = b - a
    length = vec.length
    if length < 1e-6 or r_in_cm >= r_out_cm:
        return
    rot = _basis_from_dir(vec)
    ro, ri = r_out_cm * CM, r_in_cm * CM
    rings = []
    for base in (a, b):
        outer, inner = [], []
        for i in range(segs):
            ang = 2.0 * math.pi * i / segs
            ca, sa = math.cos(ang), math.sin(ang)
            outer.append(bm.verts.new(base + (rot @ Vector((ca * ro, sa * ro, 0.0)))))
            inner.append(bm.verts.new(base + (rot @ Vector((ca * ri, sa * ri, 0.0)))))
        rings.append((outer, inner))
    o0, i0 = rings[0]
    o1, i1 = rings[1]
    for k in range(segs):
        kn = (k + 1) % segs
        bm.faces.new((o0[k], o0[kn], o1[kn], o1[k]))
        bm.faces.new((i0[kn], i0[k], i1[k], i1[kn]))
        bm.faces.new((o0[kn], o0[k], i0[k], i0[kn]))
        bm.faces.new((o1[k], o1[kn], i1[kn], i1[k]))


def add_arc_ring(bm, center_cm, radius_cm, thick_r_cm, thick_z_cm, a0_deg, a1_deg, segs=24, rot_deg=(0.0, 0.0, 0.0)):
    """Add a rectangular-section curved arc/C-ring around local Z, transformed by rot_deg."""
    mat = Matrix.Translation(_v(center_cm)) @ Euler(tuple(math.radians(a) for a in rot_deg), "XYZ").to_matrix().to_4x4()
    closed = abs((a1_deg - a0_deg) - 360.0) < 1e-3
    n_pts = segs if closed else segs + 1
    r0 = (radius_cm - thick_r_cm * 0.5) * CM
    r1 = (radius_cm + thick_r_cm * 0.5) * CM
    hz = thick_z_cm * 0.5 * CM
    loops = []
    for k in range(n_pts):
        t = k / segs
        ang = math.radians(a0_deg + (a1_deg - a0_deg) * t)
        ca, sa = math.cos(ang), math.sin(ang)
        pts = [
            Vector((ca * r0, sa * r0, -hz)),
            Vector((ca * r1, sa * r1, -hz)),
            Vector((ca * r1, sa * r1, hz)),
            Vector((ca * r0, sa * r0, hz)),
        ]
        loops.append([bm.verts.new(mat @ p) for p in pts])
    count = segs
    for k in range(count):
        kn = (k + 1) % n_pts
        l0, l1 = loops[k], loops[kn]
        for j in range(4):
            jn = (j + 1) % 4
            bm.faces.new((l0[j], l0[jn], l1[jn], l1[j]))
    if not closed:
        bm.faces.new(list(reversed(loops[0])))
        bm.faces.new(loops[-1])


def add_loft(bm, sections_cm, bevel_cm=0.25, segs=1, cap_ends=True):
    """Loft a closed multi-section solid from list of polygon rings (each ring in cm)."""
    rings = [[bm.verts.new(_v(p)) for p in ring] for ring in sections_cm]
    n = len(rings[0])
    new_edges = []
    for s_idx in range(len(rings) - 1):
        r0, r1 = rings[s_idx], rings[s_idx + 1]
        for k in range(n):
            kn = (k + 1) % n
            f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
            new_edges.extend(f.edges)
    if cap_ends:
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
    if bevel_cm > 0.0:
        _bevel_geom(bm, list(set(new_edges)), bevel_cm, segments=segs)


def add_oct_hull(bm, profiles, bevel_cm=0.35, segs=1):
    """Loft an octagonal military hull from (x, y, z, half_w, half_h) profiles along +X."""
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
    sections = []
    for x, y, z, hw, hh in profiles:
        sections.append([(x, y + dy * hw, z + dz * hh) for dy, dz in oct_pts])
    add_loft(bm, sections, bevel_cm=bevel_cm, segs=segs, cap_ends=True)


def add_plate_poly(bm, pts_xy_cm, z0_cm, z1_cm, bevel_cm=0.25, segs=1):
    """Extrude a 2D XY polygon between z0_cm and z1_cm with chamfered edges."""
    if len(pts_xy_cm) < 3:
        return
    # Ensure CCW winding in XY
    area = 0.0
    for i in range(len(pts_xy_cm)):
        x1, y1 = pts_xy_cm[i]
        x2, y2 = pts_xy_cm[(i + 1) % len(pts_xy_cm)]
        area += x1 * y2 - x2 * y1
    pts = list(pts_xy_cm) if area > 0 else list(reversed(pts_xy_cm))
    v0 = [bm.verts.new(_v((x, y, z0_cm))) for x, y in pts]
    v1 = [bm.verts.new(_v((x, y, z1_cm))) for x, y in pts]
    edges = []
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        f = bm.faces.new((v0[i], v0[j], v1[j], v1[i]))
        edges.extend(f.edges)
    bm.faces.new(list(reversed(v0)))
    bm.faces.new(v1)
    if bevel_cm > 0.0:
        _bevel_geom(bm, list(set(edges)), bevel_cm, segments=segs)


def add_fin_xz(bm, pts_xz_cm, y_center_cm, half_thick_cm, bevel_cm=0.2):
    """Extrude a 2D XZ fin polygon centered on y_center_cm."""
    area = 0.0
    for i in range(len(pts_xz_cm)):
        x1, z1 = pts_xz_cm[i]
        x2, z2 = pts_xz_cm[(i + 1) % len(pts_xz_cm)]
        area += x1 * z2 - x2 * z1
    pts = list(pts_xz_cm) if area > 0 else list(reversed(pts_xz_cm))
    y0, y1 = y_center_cm - half_thick_cm, y_center_cm + half_thick_cm
    v0 = [bm.verts.new(_v((x, y0, z))) for x, z in pts]
    v1 = [bm.verts.new(_v((x, y1, z))) for x, z in pts]
    edges = []
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        f = bm.faces.new((v0[i], v1[i], v1[j], v0[j]))
        edges.extend(f.edges)
    bm.faces.new(v0)
    bm.faces.new(list(reversed(v1)))
    if bevel_cm > 0.0:
        _bevel_geom(bm, list(set(edges)), bevel_cm, segments=1)


def add_bolts_line(bm, p0_cm, p1_cm, count, axis_cm, r_cm=0.45, h_cm=0.35):
    """Add a row of hexagonal fastener heads along p0->p1 pointing along axis_cm."""
    ax = Vector(axis_cm).normalized()
    for i in range(count):
        t = i / max(1, count - 1) if count > 1 else 0.5
        base = Vector(p0_cm).lerp(Vector(p1_cm), t)
        add_cyl(bm, tuple(base), tuple(base + ax * h_cm), r_cm, r_cm * 0.92, segs=6, bevel_cm=0.05)


def add_sphere(bm, center_cm, rx_cm, ry_cm=None, rz_cm=None, u_segs=20, v_segs=14):
    if ry_cm is None:
        ry_cm = rx_cm
    if rz_cm is None:
        rz_cm = rx_cm
    mat = Matrix.Translation(_v(center_cm)) @ Matrix.Diagonal((rx_cm * CM, ry_cm * CM, rz_cm * CM, 1.0))
    bmesh.ops.create_uvsphere(bm, u_segments=u_segs, v_segments=v_segs, radius=1.0, matrix=mat)


def finalize_mesh(bm, name, collection):
    """Recalculate normals, apply smooth shading with weighted-normal modifier, return object."""
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    # Smooth shading on curved polygons; Weighted Normal modifier keeps flat armor panels crisp
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    mod = obj.modifiers.new("WeightedNormal", "WEIGHTED_NORMAL")
    mod.mode = "FACE_AREA_WITH_ANGLE"
    mod.weight = 50
    mod.keep_sharp = False
    return obj


# ---------------------------------------------------------------------------
# 1. D12 WATCHBILL — Hero Block Model (151.5 x 186.0 x 113.4 cm)
# ---------------------------------------------------------------------------


def build_watchbill(collection):
    """Build detailed mechanical realism block model of D12 Watchbill + Patience envelope."""
    bm = bmesh.new()
    datum = 78.0  # chassis Z in cm

    # --- A. Inner structural steel keel (visible inside panel gaps) ---
    add_oct_hull(
        bm,
        [
            (-71.5, 0, datum - 1.0, 10.5, 6.2),
            (-56.0, 0, datum + 0.0, 18.2, 10.8),
            (-18.0, 0, datum + 1.0, 20.5, 12.6),
            (32.0, 0, datum + 0.0, 16.5, 10.8),
            (58.0, 0, datum - 2.0, 10.0, 7.2),
        ],
        bevel_cm=0.45,
    )
    # Armored lower keel sump with recessed equipment ribs
    add_oct_hull(
        bm,
        [
            (-48.0, 0, datum - 9.5, 12.2, 4.2),
            (-14.0, 0, datum - 12.5, 15.2, 4.8),
            (22.0, 0, datum - 12.5, 14.0, 4.5),
            (44.0, 0, datum - 7.5, 9.2, 3.6),
        ],
        bevel_cm=0.4,
    )

    # --- B. Separated upper armor shells with true 0.4-0.6 cm panel seams ---
    # 1) Aft dorsal engine deck cowl (separated from mid spine hatch)
    add_oct_hull(
        bm,
        [
            (-64.0, 0, datum + 10.5, 10.5, 2.2),
            (-48.0, 0, datum + 13.8, 14.5, 4.2),
            (-26.0, 0, datum + 14.8, 14.2, 4.2),
        ],
        bevel_cm=0.35,
    )
    # 2) Central removable service hatch (0.8 cm gap aft & fore)
    add_oct_hull(
        bm,
        [
            (-24.8, 0, datum + 15.0, 13.6, 4.0),
            (12.0, 0, datum + 14.5, 12.2, 3.8),
            (24.0, 0, datum + 12.2, 8.8, 2.6),
        ],
        bevel_cm=0.32,
    )
    # Raised bolted spine inspection plate + real intake louver slats
    add_plate_poly(
        bm,
        [(-34.0, -6.2), (14.0, -6.2), (24.0, 0.0), (14.0, 6.2), (-34.0, 6.2), (-40.0, 0.0)],
        datum + 18.0,
        datum + 19.6,
        bevel_cm=0.25,
    )
    # Recessed intake louver fins on central spine
    for i in range(6):
        lx = -26.0 + i * 3.6
        add_box(bm, (lx, 0.0, datum + 19.6), (1.3, 8.4, 0.9), rot_deg=(0.0, -24.0, 0.0), bevel_cm=0.12)
    # Fastener bolt rows along dorsal hatch rim
    for s in (-1, 1):
        add_bolts_line(bm, (-32.0, s * 5.2, datum + 19.5), (12.0, s * 5.2, datum + 19.5), 6, (0, 0, 1), 0.42, 0.3)
        # Side shoulder armor cowlings (separated from central spine by real trench)
        add_oct_hull(
            bm,
            [
                (-66.0, s * 16.5, datum + 1.5, 5.8, 6.6),
                (-48.0, s * 20.5, datum + 3.5, 8.5, 9.2),
                (-22.0, s * 19.5, datum + 4.5, 8.0, 9.6),
                (14.0, s * 14.5, datum + 5.5, 6.2, 7.2),
            ],
            bevel_cm=0.35,
        )
        # Upper ceramic shoulder cheek armor (distinct panel thickness)
        add_oct_hull(
            bm,
            [
                (-58.0, s * 18.0, datum + 9.2, 5.6, 2.2),
                (-44.0, s * 20.0, datum + 12.2, 7.0, 2.4),
                (-24.0, s * 19.0, datum + 12.6, 6.8, 2.4),
                (-14.0, s * 17.5, datum + 12.2, 4.8, 1.8),
            ],
            bevel_cm=0.25,
        )
        add_bolts_line(bm, (-52.0, s * 19.5, datum + 14.0), (-20.0, s * 18.8, datum + 14.3), 4, (0, 0, 1), 0.38, 0.25)

    # --- C. Face / Brow (Optical Sensor Turret + Glare Shield + 2 Calm Amber Nav Bezels) ---
    # Pivot brow at (59, 0, 78)
    # Armored cantilevered brow hood (separated left/right plates with central sight channel)
    for s in (-1, 1):
        add_oct_hull(
            bm,
            [
                (20.0, s * 9.8, datum + 8.5, 7.4, 5.4),
                (48.0, s * 9.0, datum + 7.5, 7.6, 4.8),
                (68.0, s * 6.2, datum + 3.8, 6.2, 2.8),
                (74.0, s * 4.2, datum + 1.8, 4.0, 1.2),
            ],
            bevel_cm=0.3,
        )
        # Lower armored cheek guards framing optical bay
        add_oct_hull(
            bm,
            [
                (29.0, s * 13.5, datum - 6.8, 4.0, 4.6),
                (55.0, s * 12.4, datum - 7.8, 3.8, 3.6),
                (69.5, s * 7.4, datum - 7.5, 3.0, 1.8),
            ],
            bevel_cm=0.25,
        )
        # Side intake cooling slits along nose flanks
        for k in range(4):
            add_box(bm, (32.0 + k * 4.2, s * 16.8, datum + 1.2), (2.2, 1.4, 4.4), rot_deg=(0, 18, 0), bevel_cm=0.12)

    # Recessed armored optical housing behind overhanging brow hood
    add_box(bm, (64.5, 0.0, datum - 2.2), (11.0, 19.6, 8.6), bevel_cm=0.35)
    # Overhanging glare-shield visor lip (Blendschutz)
    add_plate_poly(
        bm,
        [(62.0, -11.5), (73.8, -8.5), (73.8, 8.5), (62.0, 11.5)],
        datum + 1.6,
        datum + 3.1,
        bevel_cm=0.2,
    )
    # Stepped multi-element main optical barrel (center-left) + FLIR window (center-right)
    add_tube(bm, (68.5, -2.4, datum - 2.2), (71.6, -2.4, datum - 2.2), 3.3, 2.35, segs=24)
    add_tube(bm, (69.5, -2.4, datum - 2.2), (72.0, -2.4, datum - 2.2), 2.35, 1.85, segs=24)
    add_cyl(bm, (68.6, -2.4, datum - 2.2), (70.4, -2.4, datum - 2.2), 1.85, 1.85, segs=24, bevel_cm=0.1)
    # Secondary FLIR / laser rangefinder recessed aperture
    add_box(bm, (70.2, 4.0, datum - 2.2), (2.6, 5.2, 4.4), bevel_cm=0.2)
    add_box(bm, (71.2, 4.0, datum - 2.2), (0.8, 3.8, 3.0), bevel_cm=0.1)
    # Bolts on sensor bezel frame
    for sy in (-8.4, 8.4):
        for sz in (-4.8, 0.4):
            add_cyl(bm, (69.8, sy, datum + sz), (70.6, sy, datum + sz), 0.35, 0.32, segs=6, bevel_cm=0.04)
    # EXACTLY TWO calm amber navigation lights in armored cheek bezels
    for s in (-1, 1):
        add_box(bm, (69.6, s * 10.6, datum - 2.6), (2.6, 3.0, 2.2), rot_deg=(0, 0, s * -16), bevel_cm=0.18)
        add_box(bm, (70.6, s * 10.9, datum - 2.6), (1.0, 1.9, 1.1), rot_deg=(0, 0, s * -16), bevel_cm=0.08)

    # --- D. Antenna / Paired Fins (antenna_±1 at (-48, ±14, 90)) ---
    for s in (-1, 1):
        # Bolted root mounting flange
        add_box(bm, (-48.0, s * 14.0, 91.2), (18.5, 4.6, 2.6), bevel_cm=0.22)
        add_bolts_line(bm, (-55.0, s * 15.6, 92.4), (-41.0, s * 15.6, 92.4), 4, (0, 0, 1), 0.32, 0.22)
        # Swept armored stabilizer/antenna fin reaching Z = 113.4 cm
        add_fin_xz(
            bm,
            [(-57.0, 91.5), (-43.2, 91.5), (-61.5, 113.4), (-64.8, 113.4)],
            s * 14.0,
            1.35,
            bevel_cm=0.22,
        )
        # Leading-edge structural stiffener rib
        add_cyl(bm, (-45.0, s * 14.0, 92.5), (-61.8, s * 14.0, 112.8), 0.65, 0.45, segs=10, bevel_cm=0.05)

    # --- E. Swept Wing Boxes + 8 Realistic Armored Vector-Thrust Nozzles (Drive_±1_0..3) ---
    for s in (-1, 1):
        # Structural swept wing spar box (connects keel to all 4 vector pods)
        add_plate_poly(
            bm,
            [(-60.0, s * 14.0), (-68.0, s * 56.0), (-48.0, s * 66.0), (34.0, s * 35.0), (49.0, s * 13.0)],
            datum - 3.6,
            datum + 3.4,
            bevel_cm=0.4,
        )
        # Stepped upper wing armor fairing plate (separated panel)
        add_plate_poly(
            bm,
            [(-56.0, s * 19.0), (-61.0, s * 42.0), (-42.0, s * 56.0), (24.0, s * 33.0), (41.0, s * 18.0)],
            datum + 3.8,
            datum + 6.6,
            bevel_cm=0.28,
        )
        add_bolts_line(bm, (-52.0, s * 22.0, datum + 6.6), (34.0, s * 20.0, datum + 6.6), 7, (0, 0, 1), 0.42, 0.25)

        for j in range(4):
            px = -51.0 + 31.0 * j
            py = s * (62.0 - 8.6 * j)
            pz = 86.0 - 2.1 * j
            # Exact flap pivot from Watchbill.json:
            fx = px - 7.2
            fy = py + s * 20.0
            fz = pz - 18.4

            def q(u, v, w, px=px, py=py, pz=pz, s=s):
                # Local pod frame: v outward (+outboard), u forward, w up
                return (px + u - 0.36 * v, py + s * v, pz + w - 0.27 * max(v, 0.0))

            def pod_shell(sections, bev=0.24):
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
                sec_list = []
                for v_loc, u_loc, h_loc, hw, hh in sections:
                    sec_list.append([q(u_loc + dx * hw, v_loc, h_loc + dz * hh) for dx, dz in ring_tpl])
                add_loft(bm, sec_list, bevel_cm=bev, segs=1, cap_ends=True)

            # 1) Bolted root collar connecting pod to wing box
            add_cyl(bm, q(0, -24, 0), q(0, -14, 0), 7.2, 8.0, segs=16, bevel_cm=0.2)
            # 2) Inner dark structural nozzle duct housing
            pod_shell(
                [
                    (-21.0, 0.0, -1.0, 8.8, 5.2),
                    (-8.0, 0.0, 0.0, 12.2, 8.6),
                    (10.0, 0.0, 0.0, 12.0, 9.2),
                    (18.5, 0.0, -2.5, 9.6, 7.6),
                ],
                bev=0.26,
            )
            # 3) Separated upper armored thermal hood (distinct 0.4 cm gap over duct)
            pod_shell(
                [
                    (-17.0, 0.5, 4.2, 9.8, 3.6),
                    (-5.0, 1.0, 7.8, 11.8, 5.6),
                    (10.0, 1.0, 7.4, 10.6, 5.0),
                    (24.5, 0.5, 3.8, 6.8, 2.2),
                ],
                bev=0.25,
            )
            # 4) Top ceramic armor cap plate with recessed ridge & fasteners
            pod_shell(
                [
                    (-11.0, 1.5, 10.6, 8.4, 1.8),
                    (-3.0, 1.8, 12.8, 9.2, 2.2),
                    (11.0, 1.5, 11.6, 7.6, 2.0),
                    (21.0, 1.2, 8.0, 4.8, 1.2),
                ],
                bev=0.2,
            )
            # 5) Real recessed exhaust throat cavity (hollow stepped duct + internal baffle ribs)
            add_tube(bm, q(0.0, 15.0, -2.8), q(0.0, 22.8, -4.6), 7.8, 5.6, segs=12)
            for rib in (-2.8, 0.0, 2.8):
                add_box(bm, q(0.0, 19.2, -3.7 + rib * 0.72), (10.2, 4.2, 0.65), rot_deg=(s * -16.0, 0.0, s * 20.0), bevel_cm=0.08)
            # 6) Side louver heat vents on pod duct
            for lv in range(3):
                add_box(bm, q(11.8, -2.0 + lv * 4.2, -1.2), (1.4, 2.2, 5.2), rot_deg=(0, 0, s * 20.0), bevel_cm=0.08)
            # 7) Machined trunnion bearing blocks + flush pivot pin at exact flap_±1_j hinge
            for side_u in (-9.6, 9.6):
                p_ear0 = (fx + side_u * 0.90, fy - s * 2.2, fz + 3.4)
                p_ear1 = (fx + side_u * 0.96, fy + s * 0.8, fz - 0.2)
                add_cyl(bm, p_ear0, p_ear1, 1.9, 1.8, segs=12, bevel_cm=0.12)
            # Trunnion cross-axle pin flush with ear blocks
            add_cyl(bm, (fx - 9.8, fy, fz), (fx + 9.8, fy, fz), 1.05, 1.05, segs=12, bevel_cm=0.08)
            # 8) Real angled hydraulic actuator cylinder + chrome pushrod attached to flap clevis lugs
            for side_u in (-7.8, 7.8):
                act_root = q(side_u * 0.92, 2.0, -0.8)
                act_mid = q(side_u * 0.94, 12.0, -5.8)
                act_tip = (fx + side_u * 0.92, fy + s * 4.2, fz - 3.6)
                add_cyl(bm, act_root, act_mid, 1.35, 1.35, segs=12, bevel_cm=0.1)  # hydraulic barrel
                add_cyl(bm, act_mid, act_tip, 0.72, 0.72, segs=12, bevel_cm=0.06)   # chrome rod
                add_box(bm, act_tip, (1.8, 2.0, 1.6), bevel_cm=0.1)                 # clevis lug on flap
            # 9) Thick double-walled articulated lower thrust flap (flap_±1_j)
            add_box(
                bm,
                (fx - 0.8, fy + s * 4.5, fz - 4.0),
                (18.2, 11.8, 2.1),
                rot_deg=(s * -24.0, 0.0, s * 19.5),
                bevel_cm=0.22,
            )
            # Flap outer heat-shield stiffening ribs
            for ru in (-5.2, 0.0, 5.2):
                add_box(
                    bm,
                    (fx + ru - 0.8, fy + s * 4.9, fz - 5.1),
                    (1.4, 10.0, 0.9),
                    rot_deg=(s * -24.0, 0.0, s * 19.5),
                    bevel_cm=0.1,
                )

    # --- F. 4 Retractable Oleo Landing Struts (strut_±1_0/1 at (-32/+40, ±21, 58)) ---
    for s in (-1, 1):
        for x_st in (-32.0, 40.0):
            y_st = s * 21.0
            # Forged fuselage mounting clevis & retract trunnion at Z = 58 cm
            add_cyl(bm, (x_st, s * 12.5, 71.0), (x_st, y_st, 58.8), 2.8, 3.0, segs=12, bevel_cm=0.15)
            add_cyl(bm, (x_st - 3.6, y_st, 58.0), (x_st + 3.6, y_st, 58.0), 3.1, 3.1, segs=14, bevel_cm=0.18)
            # Angled hydraulic retraction cylinder terminating cleanly on an oleo barrel lug collar
            lug_pt = (x_st, y_st - s * 2.4, 41.5)
            mid_pt = (x_st - 1.5, y_st - s * 6.0, 53.0)
            root_pt = (x_st - 3.0, s * 11.5, 65.5)
            add_cyl(bm, root_pt, mid_pt, 1.55, 1.55, segs=12, bevel_cm=0.1)
            add_cyl(bm, mid_pt, lug_pt, 0.88, 0.88, segs=12, bevel_cm=0.06)
            add_cyl(bm, (x_st, y_st, 43.0), (x_st, y_st, 39.8), 3.45, 3.45, segs=16, bevel_cm=0.14)
            # Upper armored oleo cylinder barrel
            add_cyl(bm, (x_st, y_st, 57.5), (x_st, y_st, 30.5), 2.9, 2.75, segs=16, bevel_cm=0.18)
            # Machined seal collar ring
            add_cyl(bm, (x_st, y_st, 31.8), (x_st, y_st, 28.6), 3.4, 3.3, segs=16, bevel_cm=0.15)
            # Narrower polished chrome oleo piston rod
            add_cyl(bm, (x_st, y_st, 29.0), (x_st, y_st, 11.5), 1.85, 1.85, segs=16, bevel_cm=0.1)
            # Articulated scissor torque link (Knicklenker) behind oleo strut
            knee = (x_st - 6.8, y_st, 20.5)
            add_cyl(bm, (x_st - 2.2, y_st, 30.2), knee, 0.85, 0.85, segs=10, bevel_cm=0.06)
            add_cyl(bm, knee, (x_st - 2.2, y_st, 11.2), 0.85, 0.85, segs=10, bevel_cm=0.06)
            add_cyl(bm, (knee[0], y_st - 1.6, knee[2]), (knee[0], y_st + 1.6, knee[2]), 1.15, 1.15, segs=10, bevel_cm=0.06)
            # Lower axle housing & ankle clevis
            add_box(bm, (x_st, y_st, 8.8), (5.2, 5.4, 7.6), bevel_cm=0.3)
            # Forged skid footpad + beveled rubber/steel wear sole resting squarely on Z = 0.0
            add_box(bm, (x_st + 0.5, y_st, 3.4), (15.6, 7.8, 2.8), bevel_cm=0.35)
            add_box(bm, (x_st + 0.5, y_st, 1.0), (13.4, 6.8, 2.0), bevel_cm=0.2)
            # Turned-up front skid toe joined solidly into footpad nose
            add_box(bm, (x_st + 7.6, y_st, 3.7), (3.8, 7.2, 2.0), rot_deg=(0, -26, 0), bevel_cm=0.2)

    # --- G. Exact Patience Weapon Mount (swivel (0,0,63), shoe (2,0,50), payload (1,0,44)) ---
    # 1) Recessed bolted azimuth turret bearing ring at swivel (0, 0, 63)
    add_cyl(bm, (0.0, 0.0, 67.2), (0.0, 0.0, 61.5), 11.2, 10.6, segs=24, bevel_cm=0.25)
    add_tube(bm, (0.0, 0.0, 63.0), (0.0, 0.0, 60.2), 11.8, 9.2, segs=24)
    for k in range(8):
        ang = k * math.pi / 4.0
        add_cyl(
            bm,
            (math.cos(ang) * 10.4, math.sin(ang) * 10.4, 60.3),
            (math.cos(ang) * 10.4, math.sin(ang) * 10.4, 59.7),
            0.42,
            0.4,
            segs=6,
            bevel_cm=0.04,
        )
    # 2) Heavy cast U-yoke fork descending from swivel (0,0,63) to shoe (2,0,50)
    add_box(bm, (0.8, 0.0, 59.2), (12.0, 17.6, 3.2), bevel_cm=0.3)
    for s in (-1, 1):
        add_box(bm, (1.6, s * 7.6, 54.0), (9.2, 3.0, 11.2), bevel_cm=0.28)
        # Elevation trunnion bearing pin at shoe (2, 0, 50)
        add_cyl(bm, (2.0, s * 5.2, 50.0), (2.0, s * 10.2, 50.0), 2.3, 2.1, segs=16, bevel_cm=0.14)
        # Pitch hydraulic damper cylinder connecting swivel yoke to shoe side
        add_cyl(bm, (-4.5, s * 8.4, 58.2), (5.5, s * 7.4, 51.4), 1.1, 1.1, segs=10, bevel_cm=0.06)
    # 3) Exact Patience mount plate: 16 x 10 x 4.1 cm centered at (1.0, 0.0, 47.69)
    #    X in [-7, +9], Y in [-5, +5], Z in [45.64, 49.74]. NO rear blocking bulkhead!
    add_box(bm, (1.0, 0.0, 47.69), (16.0, 10.0, 4.1), bevel_cm=0.25)
    # Quick-release locking lugs along plate sides (staying above Z = 45.8 cm)
    for s in (-1, 1):
        for lx in (-4.5, 5.8):
            add_cyl(bm, (lx, s * 4.8, 47.8), (lx, s * 5.8, 47.8), 0.75, 0.7, segs=8, bevel_cm=0.06)
    # Armored power/feed umbilical curving CLEANLY ABOVE the receiver/stock (Z >= 50.5 cm)
    add_cyl(bm, (-5.5, 0.0, 59.5), (-14.0, 0.0, 55.2), 1.6, 1.5, segs=12, bevel_cm=0.1)
    add_cyl(bm, (-14.0, 0.0, 55.2), (-5.5, 0.0, 50.4), 1.5, 1.4, segs=12, bevel_cm=0.1)

    # --- H. Patience Clearance Envelope Blockout (Weapon slot, origin (0,0,30), payload (1,0,44)) ---
    # Accurately represents Patience's real bounding box: X[-12, 77.24], Y[-8.45, 8.45], Z[11.86, 45.53]
    # Top sight & socket clearance gap between plate bottom (45.64) and receiver top (~43.5) clearly visible!
    # Main receiver body
    add_box(bm, (14.0, 0.0, 36.2), (48.0, 10.2, 11.4), bevel_cm=0.35)
    # Upper rail / sight clearance block (stays cleanly below Z = 45.53 cm, no clip with mount plate!)
    add_box(bm, (8.0, 0.0, 43.2), (24.0, 5.2, 4.4), bevel_cm=0.2)
    # Rear stock / buffer housing (ending at X = -12.0 cm, unobstructed behind mount plate!)
    add_box(bm, (-6.5, 0.0, 36.8), (11.0, 7.6, 9.2), bevel_cm=0.3)
    # Side feed tray / drum latch details
    for s in (-1, 1):
        add_box(bm, (22.0, s * 6.8, 35.4), (16.0, 3.2, 7.4), bevel_cm=0.2)
    # Ventilated barrel shroud + heavy barrel + muzzle brake reaching X = 77.24 cm
    add_box(bm, (49.0, 0.0, 37.2), (24.0, 7.4, 7.8), bevel_cm=0.3)
    add_cyl(bm, (38.0, 0.0, 37.2), (71.0, 0.0, 37.2), 2.5, 2.3, segs=18, bevel_cm=0.12)
    # Heavy ribbed muzzle brake
    add_cyl(bm, (70.5, 0.0, 37.2), (77.24, 0.0, 37.2), 3.3, 3.1, segs=16, bevel_cm=0.18)
    # Under-barrel gas tube & recoil block
    add_cyl(bm, (38.0, 0.0, 31.8), (62.0, 0.0, 31.8), 1.45, 1.45, segs=12, bevel_cm=0.08)
    # Underslung heavy ammo box magazine — EXACT lowest face at Z = 11.86 cm!
    # Height 18.64 cm -> center Z = 11.86 + 9.32 = 21.18 cm
    add_box(bm, (22.0, 0.0, 21.18), (19.0, 12.6, 18.64), bevel_cm=0.35)
    # Magazine reinforcement ribs & latch handle
    for s in (-1, 1):
        for rx in (16.0, 22.0, 28.0):
            add_box(bm, (rx, s * 6.6, 21.4), (1.8, 0.9, 14.2), bevel_cm=0.1)

    return finalize_mesh(bm, "D12_Watchbill_Block", collection)


# ---------------------------------------------------------------------------
# 2. D01 MOTE — Compact Work-Light Scout (17.4 x 24.1 x 16.4 cm)
# ---------------------------------------------------------------------------


def build_mote(collection):
    bm = bmesh.new()
    # Domed 2-shell button chassis centered at (0, 0, 9.0)
    add_sphere(bm, (0.0, 0.0, 9.2), 5.6, 6.2, 4.3, u_segs=24, v_segs=14)
    # Separated equatorial armored collar band with seam
    add_tube(bm, (0.0, 0.0, 7.8), (0.0, 0.0, 9.4), 6.1, 5.1, segs=24)
    # Top recessed service hatch & latch
    add_cyl(bm, (0.0, 0.0, 13.0), (0.0, 0.0, 13.7), 2.4, 2.2, segs=16, bevel_cm=0.08)
    # Twin splayed landing skids resting on Z = 0.0
    for s in (-1, 1):
        add_cyl(bm, (0.0, s * 3.6, 6.2), (0.0, s * 6.4, 1.2), 0.55, 0.5, segs=10, bevel_cm=0.05)
        add_box(bm, (0.0, s * 6.6, 0.65), (7.6, 1.8, 1.3), bevel_cm=0.12)
    # Face / cyclops visor (mask at (4, 0, 9)) with recessed bezel + 2 calm amber vertical slits
    add_tube(bm, (4.2, 0.0, 9.0), (6.8, 0.0, 9.0), 3.1, 2.3, segs=22)
    add_cyl(bm, (4.4, 0.0, 9.0), (6.3, 0.0, 9.0), 2.35, 2.35, segs=20, bevel_cm=0.08)
    for s in (-1, 1):
        add_box(bm, (6.5, s * 0.9, 9.0), (0.5, 0.45, 2.1), bevel_cm=0.05)
    # Antenna / fireflies (receiver at (-3, 0, 12)) reaching Z = 16.4 cm
    for s in (-1, 1):
        add_cyl(bm, (-3.0, s * 2.2, 12.2), (-3.8, s * 3.4, 15.8), 0.35, 0.25, segs=10, bevel_cm=0.04)
        add_cyl(bm, (-3.8, s * 3.4, 15.4), (-3.8, s * 3.4, 16.4), 0.62, 0.56, segs=12, bevel_cm=0.06)
    # Tool / gimbaled work lantern (tool at (4.5, 0, 5.4))
    add_box(bm, (4.5, 0.0, 5.6), (2.2, 3.0, 1.2), bevel_cm=0.1)
    add_tube(bm, (4.5, 0.0, 5.2), (4.5, 0.0, 2.4), 1.9, 1.4, segs=18)
    add_cyl(bm, (4.5, 0.0, 4.8), (4.5, 0.0, 2.6), 1.35, 1.35, segs=16, bevel_cm=0.08)
    # Drive / 4 open R05 levitation coils (Drive at (0, 0, 10)), total span 17.4 x 24.1 cm
    coil_pts = [(-5.4, -8.5), (5.4, -8.5), (-5.4, 8.5), (5.4, 8.5)]
    for cx, cy in coil_pts:
        # Cast radial strut arm
        add_cyl(bm, (cx * 0.45, cy * 0.45, 9.6), (cx, cy, 9.8), 0.68, 0.58, segs=10, bevel_cm=0.05)
        # Central coil spindle core
        add_cyl(bm, (cx, cy, 8.3), (cx, cy, 11.4), 1.25, 1.15, segs=16, bevel_cm=0.08)
        # Three stacked open C-coil rings
        ang_open = math.degrees(math.atan2(cy, cx))
        for cz in (8.6, 9.8, 11.0):
            add_arc_ring(bm, (cx, cy, cz), 3.15, 0.52, 0.46, ang_open + 32, ang_open + 328, segs=20)
        # Outer steel C-clamp spine holding the 3 rings
        for deg_off in (120, 180, 240):
            a = math.radians(ang_open + deg_off)
            add_box(bm, (cx + math.cos(a) * 3.3, cy + math.sin(a) * 3.3, 9.8), (0.6, 0.6, 3.1), bevel_cm=0.06)

    return finalize_mesh(bm, "D01_Mote_Block", collection)


# ---------------------------------------------------------------------------
# 3. D02 TELLTALE — Wishbone Prospector (75.5 x 63.9 x 24.0 cm)
# ---------------------------------------------------------------------------


def build_telltale(collection):
    bm = bmesh.new()
    # Wishbone / Y-frame central spine (X[-29.5, 15], chassis at (0, 0, 9))
    add_oct_hull(
        bm,
        [
            (-29.5, 0, 10.2, 6.2, 3.4),
            (-10.0, 0, 11.4, 8.6, 4.6),
            (6.0, 0, 10.8, 7.6, 4.2),
            (15.0, 0, 9.8, 5.2, 3.2),
        ],
        bevel_cm=0.28,
    )
    # Separated upper armored spine shell + cooling rib block
    add_plate_poly(
        bm,
        [(-20.0, -5.8), (8.0, -5.2), (12.0, 0.0), (8.0, 5.2), (-20.0, 5.8)],
        14.6,
        16.6,
        bevel_cm=0.22,
    )
    for rx in range(-12, 3, 3):
        add_box(bm, (rx, 0.0, 16.7), (1.1, 6.4, 0.8), bevel_cm=0.08)

    # Twin tapered wishbone side booms aligned directly onto the R08 rail bridges + twin skids
    for s in (-1, 1):
        add_plate_poly(
            bm,
            [(-15.0, s * 6.0), (5.0, s * 6.5), (1.0, s * 25.5), (-13.0, s * 25.5)],
            8.4,
            12.4,
            bevel_cm=0.24,
        )
        # Stepped wing armor cover plate with panel gap
        add_plate_poly(
            bm,
            [(-12.0, s * 8.0), (2.0, s * 8.5), (-1.0, s * 23.5), (-10.0, s * 23.5)],
            12.5,
            13.8,
            bevel_cm=0.16,
        )
        # Skid leg down to Z = 0.0
        add_cyl(bm, (-2.0, s * 10.5, 8.4), (-2.0, s * 13.5, 1.4), 0.9, 0.8, segs=10, bevel_cm=0.06)
        add_box(bm, (-2.0, s * 13.8, 0.75), (16.0, 2.8, 1.5), bevel_cm=0.18)

    # Face / Ore reader brow (mask at (4, 0, 9)) extending to X = 18.7 cm + 2 calm amber lights
    add_oct_hull(
        bm,
        [
            (6.0, 0, 9.6, 5.8, 3.6),
            (15.5, 0, 9.2, 5.0, 3.2),
            (18.7, 0, 9.0, 3.6, 2.4),
        ],
        bevel_cm=0.2,
    )
    add_tube(bm, (16.5, 0.0, 9.0), (18.9, 0.0, 9.0), 1.85, 1.35, segs=16)
    for s in (-1, 1):
        add_box(bm, (17.2, s * 3.4, 9.0), (1.4, 1.2, 1.1), bevel_cm=0.08)

    # Antenna / Tines (receiver at (-3, 0, 12)) reaching Z = 24.0 cm
    for s in (-1, 1):
        add_fin_xz(
            bm,
            [(-15.0, 14.5), (-8.5, 14.5), (-16.8, 24.0), (-19.9, 24.0)],
            s * 2.8,
            0.65,
            bevel_cm=0.12,
        )

    # Drive / 3 pairs of R08 magnetic rails (2 wingtip pairs + 1 aft center pair)
    rail_stations = [
        (-8.0, -27.8, 10.4, 24.0),
        (-8.0, 27.8, 10.4, 24.0),
        (-30.5, 0.0, 10.4, 20.5),
    ]
    for rx, ry, rz, rlen in rail_stations:
        # Mounting bridge block
        add_box(bm, (rx + rlen * 0.15, ry, rz), (5.0, 8.2, 3.0), bevel_cm=0.2)
        for dy in (-3.2, 3.2):
            add_box(bm, (rx, ry + dy, rz), (rlen, 1.8, 2.4), bevel_cm=0.18)
            # Tapered ceramic tip & aft cap
            add_box(bm, (rx + rlen * 0.5 + 1.8, ry + dy, rz), (3.8, 1.4, 1.8), bevel_cm=0.14)
            # Insulator clamp bands along each rail
            for frac in (-0.3, 0.0, 0.3):
                add_box(bm, (rx + rlen * frac, ry + dy, rz), (1.5, 2.3, 2.9), bevel_cm=0.1)

    # Tool / Articulated twin prospector feeler fork (tool at (4.5, 0, 5.4)) reaching X = 34.7 cm
    add_box(bm, (6.0, 0.0, 4.4), (5.2, 8.4, 2.4), bevel_cm=0.2)
    for s in (-1, 1):
        # Articulated two-segment probe arm with knuckle
        add_cyl(bm, (7.0, s * 3.6, 4.4), (19.0, s * 4.8, 3.6), 0.9, 0.8, segs=12, bevel_cm=0.06)
        add_cyl(bm, (19.0, s * 4.8, 2.4), (19.0, s * 4.8, 4.8), 1.35, 1.35, segs=12, bevel_cm=0.08)
        add_cyl(bm, (19.0, s * 4.8, 3.6), (32.5, s * 5.2, 3.2), 0.78, 0.68, segs=12, bevel_cm=0.06)
        # Cylindrical ore-sensor head at tip
        add_cyl(bm, (33.0, s * 5.2, 1.6), (33.0, s * 5.2, 4.8), 1.75, 1.65, segs=16, bevel_cm=0.14)

    return finalize_mesh(bm, "D02_Telltale_Block", collection)


# ---------------------------------------------------------------------------
# 4. D07 SEXTANT — Hexagonal Crown with 6 Votive Drums (115.5 x 128.9 x 81.8 cm)
# ---------------------------------------------------------------------------


def build_sextant(collection):
    bm = bmesh.new()
    cz = 39.0

    # Central hexagonal crown chassis + stepped upper ring
    add_cyl(bm, (0.0, 0.0, cz - 7.5), (0.0, 0.0, cz + 7.5), 25.0, 22.0, segs=6, bevel_cm=0.6)
    add_tube(bm, (0.0, 0.0, cz + 6.8), (0.0, 0.0, cz + 11.2), 23.5, 17.5, segs=24)
    # 3 heavy tripod landing legs touching Z = 0.0 (at 60°, 180°, 300°)
    for deg in (60.0, 180.0, 300.0):
        a = math.radians(deg)
        ca, sa = math.cos(a), math.sin(a)
        hip = (ca * 21.0, sa * 21.0, cz - 4.0)
        knee = (ca * 35.0, sa * 35.0, 18.0)
        foot = (ca * 39.0, sa * 39.0, 2.2)
        add_cyl(bm, hip, knee, 2.4, 2.1, segs=12, bevel_cm=0.14)
        add_sphere(bm, knee, 2.35, 2.35, 2.35, u_segs=12, v_segs=8)
        add_cyl(bm, knee, foot, 1.9, 1.6, segs=12, bevel_cm=0.12)
        add_cyl(bm, (foot[0], foot[1], 0.0), (foot[0], foot[1], 2.8), 5.6, 4.4, segs=16, bevel_cm=0.2)

    # Central optical dome + front scanner brow (sensor at (23, 0, 39)) + 2 calm amber lights
    add_sphere(bm, (0.0, 0.0, cz + 11.5), 14.5, 14.5, 13.0, u_segs=24, v_segs=14)
    add_tube(bm, (0.0, 0.0, cz + 9.5), (0.0, 0.0, cz + 13.2), 16.4, 13.8, segs=24)
    # Front armored sensor visor
    add_box(bm, (24.5, 0.0, cz - 1.0), (11.5, 20.5, 11.0), bevel_cm=0.45)
    add_tube(bm, (28.5, 0.0, cz - 1.0), (31.0, 0.0, cz - 1.0), 4.0, 2.8, segs=18)
    for s in (-1, 1):
        add_box(bm, (29.8, s * 7.2, cz - 1.0), (1.8, 3.0, 2.0), bevel_cm=0.12)

    # Overhead astrolabe gimbal rings (instrument at (0, 0, 50)) reaching Z = 81.8 cm
    add_arc_ring(bm, (0.0, 0.0, 52.0), 28.0, 2.2, 1.8, 0, 360, segs=36, rot_deg=(0, 0, 0))
    add_arc_ring(bm, (0.0, 0.0, 54.5), 26.8, 2.0, 1.8, -10, 190, segs=28, rot_deg=(90, 0, 25))
    add_arc_ring(bm, (0.0, 0.0, 54.5), 26.8, 2.0, 1.8, -10, 190, segs=28, rot_deg=(90, 0, -65))
    # Crown pinnacle pivot bearing at top intersection (Z = 81.8 cm)
    add_cyl(bm, (0.0, 0.0, 79.2), (0.0, 0.0, 81.8), 2.4, 1.8, segs=14, bevel_cm=0.12)

    # 6 radial arms & vertical counter-rotating votive prayer drums in open cages (R02 votive)
    drum_pos = [
        (46.77, 27.0, 32.94),
        (0.0, 54.0, 39.0),
        (-46.77, 27.0, 45.06),
        (-46.77, -27.0, 45.06),
        (0.0, -54.0, 39.0),
        (46.77, -27.0, 32.94),
    ]
    for dx, dy, dz in drum_pos:
        # Heavy double-spar radial outrigger arm
        a = math.atan2(dy, dx)
        ca, sa = math.cos(a), math.sin(a)
        add_cyl(bm, (ca * 21.0, sa * 21.0, cz + 2.5), (dx - ca * 10.0, dy - sa * 10.0, dz + 5.5), 2.1, 1.9, segs=12, bevel_cm=0.12)
        add_cyl(bm, (ca * 21.0, sa * 21.0, cz - 3.5), (dx - ca * 10.0, dy - sa * 10.0, dz - 5.5), 2.1, 1.9, segs=12, bevel_cm=0.12)
        # Upper & lower bolted bearing bells of cage
        add_cyl(bm, (dx, dy, dz + 15.0), (dx, dy, dz + 21.5), 10.6, 8.2, segs=16, bevel_cm=0.25)
        add_cyl(bm, (dx, dy, dz + 21.2), (dx, dy, dz + 23.0), 4.2, 3.6, segs=14, bevel_cm=0.12)
        add_cyl(bm, (dx, dy, dz - 15.0), (dx, dy, dz - 20.5), 10.6, 7.6, segs=16, bevel_cm=0.25)
        # Tapered lower counterweight cone (stays above ground Z >= 4.4 cm)
        add_cyl(bm, (dx, dy, dz - 20.2), (dx, dy, dz - 28.0), 6.2, 1.8, segs=14, bevel_cm=0.14)
        # 4 vertical cage guard ribs
        for k in range(4):
            ka = a + k * (math.pi * 0.5) + math.pi * 0.25
            rx, ry = dx + math.cos(ka) * 9.8, dy + math.sin(ka) * 9.8
            add_cyl(bm, (rx, ry, dz - 15.5), (rx, ry, dz + 15.5), 1.15, 1.15, segs=10, bevel_cm=0.08)
        # Inner rotating dark drum with raised longitudinal inscription ribs
        add_cyl(bm, (dx, dy, dz - 14.2), (dx, dy, dz + 14.2), 7.2, 7.2, segs=18, bevel_cm=0.2)
        for k in range(6):
            ka = k * math.pi / 3.0
            add_box(
                bm,
                (dx + math.cos(ka) * 7.5, dy + math.sin(ka) * 7.5, dz),
                (1.1, 1.1, 22.0),
                rot_deg=(0, 0, math.degrees(ka)),
                bevel_cm=0.1,
            )

    return finalize_mesh(bm, "D07_Sextant_Block", collection)


# ---------------------------------------------------------------------------
# 5. D15 TOWLINE — Heavy Industrial Gantry Hauler (314.0 x 343.0 x 265.2 cm)
# ---------------------------------------------------------------------------


def build_towline(collection):
    bm = bmesh.new()
    cz = 191.0

    # --- A. Heavy Box-Girder Portal Gantry Frame ---
    # Longitudinal side main beams
    for s in (-1, 1):
        add_box(bm, (2.0, s * 74.0, cz + 14.0), (268.0, 22.0, 24.0), bevel_cm=0.8)
        # Separated upper armor deck slabs on gantry beams
        for bx in (-75.0, 0.0, 75.0):
            add_box(bm, (bx, s * 74.0, cz + 27.6), (68.0, 20.0, 3.8), bevel_cm=0.4)
        # Cross outrigger spars carrying the 3 piston lift chambers per side (Y = ±131)
        for ox in (-103.0, 0.0, 103.0):
            add_box(bm, (ox, s * 102.0, cz + 10.0), (28.0, 62.0, 18.0), bevel_cm=0.6)
            # Diagonal structural gusset struts
            add_cyl(bm, (ox, s * 76.0, cz - 8.0), (ox, s * 124.0, cz + 4.0), 3.6, 3.2, segs=12, bevel_cm=0.2)
    # Transverse gantry bridge arches fore & aft + elevated central winch bridge (reaching Z = 265.2 cm)
    for bx in (-112.0, 112.0):
        add_box(bm, (bx, 0.0, cz + 16.0), (26.0, 162.0, 24.0), bevel_cm=0.8)
    # Elevated central winch gantry arch with armored roof hatch & stiffening ribs
    add_box(bm, (0.0, 0.0, 250.5), (96.0, 148.0, 21.0), bevel_cm=0.9)
    add_box(bm, (0.0, 0.0, 263.1), (78.0, 126.0, 4.2), bevel_cm=0.5)
    for rx in (-32.0, 0.0, 32.0):
        add_box(bm, (rx, 0.0, 263.8), (6.0, 134.0, 2.8), bevel_cm=0.3)
    for s in (-1, 1):
        add_box(bm, (0.0, s * 66.0, 228.0), (76.0, 18.0, 36.0), bevel_cm=0.7)

    # --- B. 4 Long Portal Landing Legs touching Z = 0.0 (carry frame even unloaded) ---
    for sx in (-1, 1):
        for sy in (-1, 1):
            lx = sx * 102.0
            ly = sy * 88.0
            # Heavy upper corner gusset box
            add_box(bm, (lx, ly, cz - 14.0), (24.0, 20.0, 24.0), bevel_cm=0.6)
            # Vertical structural leg column + diagonal inward brace
            add_box(bm, (lx, ly, 92.0), (15.0, 14.0, 174.0), bevel_cm=0.5)
            add_cyl(bm, (lx, sy * 74.0, cz - 4.0), (lx, ly, 128.0), 3.8, 3.4, segs=12, bevel_cm=0.2)
            # Heavy industrial skid footplate resting on Z = 0.0
            add_box(bm, (lx, ly, 4.0), (36.0, 26.0, 8.0), bevel_cm=0.6)

    # --- C. Central Grooved Cable Winch Drum (sling at (0, 0, 227)) ---
    add_cyl(bm, (0.0, -48.0, 227.0), (0.0, 48.0, 227.0), 17.5, 17.5, segs=24, bevel_cm=0.4)
    # Cable grooves/wraps & end flanges on winch drum
    for gy in range(-40, 44, 8):
        add_cyl(bm, (0.0, gy - 2.0, 227.0), (0.0, gy + 2.0, 227.0), 19.0, 19.0, segs=24, bevel_cm=0.15)
    for s in (-1, 1):
        add_cyl(bm, (0.0, s * 48.0, 227.0), (0.0, s * 54.0, 227.0), 25.5, 25.5, segs=24, bevel_cm=0.35)

    # --- D. Face / Blunt Armored Tug-Head Grille (tug_head at (116, 0, 193)) + 2 Amber Lights ---
    add_oct_hull(
        bm,
        [
            (108.0, 0, 196.0, 32.0, 22.0),
            (146.0, 0, 195.0, 29.0, 20.0),
            (167.0, 0, 192.0, 22.0, 14.5),
        ],
        bevel_cm=0.8,
    )
    # Heavy protective grille bars across tug prow
    for gz in range(182, 206, 6):
        add_box(bm, (167.2, 0.0, gz), (2.4, 38.0, 2.0), bevel_cm=0.2)
    # Exactly 2 calm amber work lights in recessed armored housings on prow cheeks
    for s in (-1, 1):
        add_box(bm, (164.0, s * 19.5, 194.0), (5.5, 7.5, 6.5), bevel_cm=0.3)

    # --- E. Antenna / Twin Short Rear Fins (antenna_±1 at (-112, ±49, 214)) ---
    for s in (-1, 1):
        add_fin_xz(
            bm,
            [(-126.0, 214.0), (-107.0, 214.0), (-132.0, 251.4), (-138.0, 251.4)],
            s * 49.0,
            2.6,
            bevel_cm=0.35,
        )

    # --- F. Drive / 6 Twin-Acting Piston Lift Chambers (R04 piston) ---
    for s in (-1, 1):
        for ox in (-103.0, 0.0, 103.0):
            py = s * 131.0
            pz = 196.0
            # Main octagonal bolted cylinder chamber (Y span reaches ±171.5 cm -> 343 cm wide)
            add_cyl(bm, (ox, py, pz - 26.0), (ox, py, pz + 36.0), 37.5, 35.5, segs=8, bevel_cm=0.9)
            # Top pressure dome & bolted flange ring
            add_cyl(bm, (ox, py, pz + 35.0), (ox, py, pz + 46.8), 27.0, 20.0, segs=12, bevel_cm=0.6)
            # 4 vertical external steel tie-rods clamping the chamber
            for k in range(4):
                ka = k * math.pi * 0.5 + math.pi * 0.25
                tx, ty = ox + math.cos(ka) * 38.8, py + math.sin(ka) * 38.8
                add_cyl(bm, (tx, ty, pz - 28.0), (tx, ty, pz + 38.0), 2.4, 2.4, segs=10, bevel_cm=0.14)
            # Stepped descending hydraulic press piston (press_±1_j at Z = 148)
            add_cyl(bm, (ox, py, pz - 26.0), (ox, py, 152.0), 27.0, 24.0, segs=16, bevel_cm=0.6)
            add_cyl(bm, (ox, py, 152.0), (ox, py, 141.25), 21.0, 17.5, segs=16, bevel_cm=0.5)
            # Horizontal steam/exhaust vent louvers on outward side
            for vz in (176.0, 188.0, 200.0):
                add_box(bm, (ox, py + s * 37.5, vz), (24.0, 4.5, 4.2), bevel_cm=0.3)

    # --- G. Detachable Ore Skip Container (Z_min = 0.5 cm, 182 x 123 x 93 cm) & Taut Steel Slings ---
    # Container center Z = 0.5 + 46.5 = 47.0 cm -> top at 93.5 cm
    add_box(bm, (0.0, 0.0, 47.0), (182.0, 123.0, 93.0), bevel_cm=1.2)
    # Heavy ISO corner posts & vertical corrugated wall ribs
    for rx in range(-72, 76, 18):
        for s in (-1, 1):
            add_box(bm, (rx, s * 62.5, 47.0), (6.0, 3.6, 82.0), bevel_cm=0.35)
    # Corner lifting lugs + 4 taut sling cables directly connecting gantry hooks to container lugs
    for sx in (-1, 1):
        for sy in (-1, 1):
            lug = (sx * 73.0, sy * 54.0, 94.5)
            hook = (sx * 48.0, sy * 44.0, 219.5)
            add_box(bm, lug, (10.0, 8.0, 8.0), bevel_cm=0.3)
            add_cyl(bm, lug, hook, 2.2, 2.2, segs=10, bevel_cm=0.1)
            add_box(bm, hook, (9.0, 9.0, 9.0), bevel_cm=0.3)

    return finalize_mesh(bm, "D15_Towline_Block", collection)


# ---------------------------------------------------------------------------
# 6. D10 SKIM — Delta-Wing Field-Sail Courier (299.6 x 381.7 x 99.0 cm)
# ---------------------------------------------------------------------------


def build_skim(collection):
    bm = bmesh.new()
    cz = 46.0

    # --- A. Sleek Faceted Delta-Wing Fuselage (X[-94, 128], chassis at (0, 0, 46)) ---
    add_oct_hull(
        bm,
        [
            (-94.0, 0, cz + 2.0, 20.0, 10.5),
            (-30.0, 0, cz + 3.0, 27.5, 13.5),
            (46.0, 0, cz + 1.0, 24.0, 12.0),
            (95.0, 0, cz - 2.0, 16.5, 8.5),
            (128.0, 0, cz - 5.0, 7.5, 4.2),
        ],
        bevel_cm=0.55,
    )
    # Separated dorsal fuselage spine panels
    add_oct_hull(
        bm,
        [
            (-76.0, 0, cz + 13.8, 13.5, 4.8),
            (-16.0, 0, cz + 16.8, 16.0, 5.8),
            (42.0, 0, cz + 13.2, 13.0, 4.5),
        ],
        bevel_cm=0.4,
    )
    # Face / Slit sensor canopy (snout at (95, 0, 42)) + 2 calm amber cheek lights
    add_oct_hull(
        bm,
        [
            (48.0, 0, cz + 8.5, 11.0, 4.6),
            (84.0, 0, cz + 6.5, 8.5, 3.8),
            (116.0, 0, cz + 1.5, 4.8, 2.0),
        ],
        bevel_cm=0.3,
    )
    for s in (-1, 1):
        add_box(bm, (108.0, s * 10.8, cz - 3.5), (8.5, 2.2, 2.4), rot_deg=(0, 0, s * -18), bevel_cm=0.14)

    # Twin aerodynamic landing skids resting on Z = 0.0 (protecting folded sails)
    for s in (-1, 1):
        add_cyl(bm, (-36.0, s * 18.0, cz - 9.0), (-36.0, s * 25.0, 3.2), 2.4, 2.0, segs=12, bevel_cm=0.14)
        add_cyl(bm, (48.0, s * 16.0, cz - 9.0), (48.0, s * 25.0, 3.2), 2.4, 2.0, segs=12, bevel_cm=0.14)
        add_box(bm, (6.0, s * 25.5, 2.0), (118.0, 6.2, 4.0), bevel_cm=0.45)

    # --- B. Swept Delta Wings (wing_±1 at (0, ±21, 46)) + Canted Tail Rudders + Aft Jets ---
    for s in (-1, 1):
        # Main delta wing plate extending to Y = ±158 cm
        add_plate_poly(
            bm,
            [(72.0, s * 21.0), (-102.0, s * 21.0), (-104.0, s * 155.0), (-32.0, s * 155.0)],
            cz - 3.0,
            cz + 5.8,
            bevel_cm=0.5,
        )
        # Upper separated inspection panel on wing surface
        add_plate_poly(
            bm,
            [(18.0, s * 36.0), (-74.0, s * 36.0), (-76.0, s * 116.0), (-26.0, s * 116.0)],
            cz + 5.9,
            cz + 7.6,
            bevel_cm=0.25,
        )
        # Twin canted vertical tail stabilizers (keel_±1 at (-70, ±41, 60)) reaching Z = 99.0 cm
        add_fin_xz(
            bm,
            [(-102.0, 54.0), (-46.0, 54.0), (-86.0, 99.0), (-105.0, 99.0)],
            s * 42.0,
            2.4,
            bevel_cm=0.32,
        )
        # Twin aft auxiliary jet pods (jet_±1 at (-52, ±41, 46))
        add_cyl(bm, (-86.0, s * 41.0, cz), (-32.0, s * 41.0, cz), 7.8, 9.2, segs=16, bevel_cm=0.3)
        add_tube(bm, (-96.0, s * 41.0, cz), (-85.0, s * 41.0, cz), 7.6, 5.4, segs=16)

        # --- C. Wingtip Field-Sail Nacelle (Drive_±1) + 3 Articulated Curved Lamellae (R03 sail) ---
        # Forward-offset armored mounting nacelle (Y = ±152..168, clears wing in bank)
        add_oct_hull(
            bm,
            [
                (-102.0, s * 156.0, cz + 2.0, 9.5, 11.0),
                (-54.0, s * 158.0, cz + 2.5, 11.5, 14.5),
                (-10.0, s * 154.0, cz + 2.0, 9.5, 10.0),
                (44.0, s * 150.0, cz + 1.0, 4.5, 5.0),
            ],
            bevel_cm=0.45,
        )
        # 3 hinged, fanned curved field-sail lamellae at sail_±1_-1/0/1 ((-52, ±168, 37/50/63))
        sail_cfg = [
            (-1, 37.0, -22.0),
            (0, 50.0, 2.0),
            (1, 63.0, 26.0),
        ]
        for idx, sz, pitch_deg in sail_cfg:
            # Machined clevis hinge block
            add_cyl(bm, (-52.0, s * 163.0, sz), (-52.0, s * 172.0, sz), 3.4, 3.2, segs=14, bevel_cm=0.2)
            # Wide, crisp curved crescent field-sail blade (chord in Z, camber in Y, sweep along -X)
            pts_sec = []
            for k in range(7):
                t = k / 6.0
                lx = -46.0 - t * 124.0
                ly = s * (169.5 + math.sin(t * math.pi * 0.78) * 21.0)
                lz = sz + math.sin(math.radians(pitch_deg)) * (t * 64.0) + (t * t) * idx * 3.5
                blade_h = (1.0 - 0.65 * t) * 7.2
                blade_t = (1.0 - 0.50 * t) * 1.9
                pts_sec.append(
                    [
                        (lx + 4.5 * (1.0 - 0.4 * t), ly - s * blade_t, lz - blade_h),
                        (lx + 4.5 * (1.0 - 0.4 * t), ly + s * blade_t, lz - blade_h),
                        (lx - 4.5 * (1.0 - 0.4 * t), ly + s * blade_t * 0.7, lz + blade_h),
                        (lx - 4.5 * (1.0 - 0.4 * t), ly - s * blade_t * 0.7, lz + blade_h),
                    ]
                )
            add_loft(bm, pts_sec, bevel_cm=0.22, segs=1, cap_ends=True)

    return finalize_mesh(bm, "D10_Skim_Block", collection)


# ---------------------------------------------------------------------------
# Scene setup, measurement, ultra-fast gray/wireframe rendering & WebP export
# ---------------------------------------------------------------------------


def measure_object_cm(obj):
    deps = bpy.context.evaluated_depsgraph_get()
    eval_obj = obj.evaluated_get(deps)
    mesh = eval_obj.to_mesh()
    mesh.calc_loop_triangles()
    tris = len(mesh.loop_triangles)
    xs, ys, zs = [], [], []
    mw = eval_obj.matrix_world
    for v in mesh.vertices:
        p = mw @ v.co
        xs.append(p.x / CM)
        ys.append(p.y / CM)
        zs.append(p.z / CM)
    eval_obj.to_mesh_clear()
    lo = (round(min(xs), 2), round(min(ys), 2), round(min(zs), 2))
    hi = (round(max(xs), 2), round(max(ys), 2), round(max(zs), 2))
    size = (round(hi[0] - lo[0], 2), round(hi[1] - lo[1], 2), round(hi[2] - lo[2], 2))
    return {"triangles": tris, "min_cm": lo, "max_cm": hi, "size_cm": size}


def make_wb_material(name, rgba, metallic=0.0, roughness=0.65):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = rgba
    mat.metallic = metallic
    mat.roughness = roughness
    return mat


def build_studio_floor(collection, floor_mat, grid_mat):
    """Dark matte studio floor with crisp 50 cm geometric metric grid lines at Z = 0."""
    bpy.ops.mesh.primitive_plane_add(size=36.0, location=(0.0, 0.0, -0.002))
    floor = bpy.context.active_object
    floor.name = "StudioFloor"
    floor.data.materials.append(floor_mat)

    bm = bmesh.new()
    span = 1200.0  # ±12 m
    step = 50.0    # 50 cm grid
    w = 0.35       # 3.5 mm line width
    n = int(span / step)
    for i in range(-n, n + 1):
        c = i * step
        thick = w * (2.2 if i % 2 == 0 else 1.0)
        add_box(bm, (c, 0.0, -0.08), (thick, span * 2.0, 0.08), bevel_cm=0.0)
        add_box(bm, (0.0, c, -0.08), (span * 2.0, thick, 0.08), bevel_cm=0.0)
    grid = finalize_mesh(bm, "StudioGrid", collection)
    grid.data.materials.append(grid_mat)
    return floor, grid


def setup_studio(scene, collection):
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.render_aa = "16"
    sh = scene.display.shading
    sh.light = "STUDIO"
    sh.studio_light = "studio.sl"
    sh.color_type = "MATERIAL"
    sh.show_shadows = True
    sh.shadow_intensity = 0.52
    sh.show_cavity = True
    sh.cavity_type = "BOTH"
    sh.cavity_ridge_factor = 1.0
    sh.cavity_valley_factor = 1.35
    sh.curvature_ridge_factor = 1.05
    sh.curvature_valley_factor = 1.25
    sh.show_specular_highlight = True

    scene.display.light_direction = (0.52, -0.46, 0.72)
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "Standard"

    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.color = (0.14, 0.15, 0.165)

    floor_mat = make_wb_material("M_Floor_Dark", (0.19, 0.20, 0.215, 1.0), metallic=0.0, roughness=0.92)
    grid_mat = make_wb_material("M_Floor_Grid", (0.28, 0.295, 0.315, 1.0), metallic=0.0, roughness=0.9)
    floor, grid = build_studio_floor(collection, floor_mat, grid_mat)

    cam_data = bpy.data.cameras.new("StudioCam")
    cam_data.clip_start = 0.02
    cam_data.clip_end = 200.0
    cam = bpy.data.objects.new("StudioCam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    return cam, floor, grid


def place_camera(cam, eye_cm, target_cm, lens_mm=50.0, ortho_scale_cm=None):
    eye = _v(eye_cm)
    tgt = _v(target_cm)
    cam.location = eye
    cam.rotation_euler = (tgt - eye).to_track_quat("-Z", "Y").to_euler()
    if ortho_scale_cm is not None:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale_cm * CM
    else:
        cam.data.type = "PERSP"
        cam.data.lens = lens_mm


def set_material_all(objs, mat):
    for ob in objs:
        ob.data.materials.clear()
        ob.data.materials.append(mat)


def render_shot(scene, png_path, webp_path, res_x, res_y):
    t0 = time.time()
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.filepath = str(png_path)
    bpy.ops.render.render(write_still=True)
    dt = time.time() - t0
    try:
        from PIL import Image

        with Image.open(png_path) as im:
            im.save(webp_path, format="WEBP", quality=90, method=4)
    except ImportError:
        pass
    print(f"RENDER {png_path.name} ({res_x}x{res_y}) in {dt:.2f}s", flush=True)


def build_scale_bar(collection, x_cm, y_cm):
    """Build a 190 cm reference pole (Spare human height) with 50 cm tick collars."""
    bm = bmesh.new()
    add_cyl(bm, (x_cm, y_cm, 0.0), (x_cm, y_cm, 190.0), 1.6, 1.6, segs=12, bevel_cm=0.1)
    for tz in (0.0, 50.0, 100.0, 150.0, 190.0):
        add_cyl(bm, (x_cm, y_cm, max(0.0, tz - 1.2)), (x_cm, y_cm, tz + 1.2), 3.6, 3.6, segs=12, bevel_cm=0.1)
    return finalize_mesh(bm, "ScaleBar_190cm", collection)


def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--out-webp", required=True)
    ap.add_argument("--out-local", required=True)
    args = ap.parse_args(argv)

    out_webp = Path(args.out_webp)
    out_local = Path(args.out_local)
    out_webp.mkdir(parents=True, exist_ok=True)
    out_local.mkdir(parents=True, exist_ok=True)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    col = bpy.data.collections.new("DronesV2_Block")
    scene.collection.children.link(col)

    cam, floor, grid = setup_studio(scene, col)
    clay_mat = make_wb_material("M_Clay_Uniform", (0.52, 0.52, 0.52, 1.0), metallic=0.05, roughness=0.68)
    clay_light = make_wb_material("M_Clay_WireBase", (0.68, 0.68, 0.68, 1.0), metallic=0.0, roughness=0.78)
    wire_dark = make_wb_material("M_Wire_Dark", (0.05, 0.06, 0.07, 1.0), metallic=0.0, roughness=0.9)

    builders = [
        ("D01_Mote", build_mote),
        ("D02_Telltale", build_telltale),
        ("D07_Sextant", build_sextant),
        ("D12_Watchbill", build_watchbill),
        ("D15_Towline", build_towline),
        ("D10_Skim", build_skim),
    ]
    drones = {}
    metrics = {}
    for key, fn in builders:
        ob = fn(col)
        drones[key] = ob
        metrics[key] = measure_object_cm(ob)
        print(f"BUILT {key}: {metrics[key]}", flush=True)

    all_drones = list(drones.values())
    set_material_all(all_drones, clay_mat)

    # Save local .blend backup of all 6 drones at origin (outside public repo)
    blend_path = out_local / "drohnen_blockmodelle.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_path))
    (out_local / "metrics.json").write_text(json.dumps(metrics, indent=2), encoding="utf-8")

    def isolate(active_keys):
        for k, ob in drones.items():
            vis = k in active_keys
            ob.hide_render = not vis
            ob.hide_viewport = not vis
            ob.location = (0.0, 0.0, 0.0)

    # --- 1. Watchbill featured views (full resolution, uniform matte gray clay + wireframe) ---
    isolate(["D12_Watchbill"])
    wb = drones["D12_Watchbill"]

    # 1a. Watchbill Gesamt (front-left 3/4, full breathing room on all sides)
    place_camera(cam, (268.0, -252.0, 168.0), (2.0, 0.0, 56.0), lens_mm=50.0)
    render_shot(scene, out_local / "watchbill-gesamt.png", out_webp / "watchbill-gesamt.webp", 1920, 1200)

    # 1b. Watchbill Seite (exact left profile, ortho to verify 11.86 cm ground gap & proportions)
    place_camera(cam, (4.0, -320.0, 58.0), (4.0, 0.0, 58.0), ortho_scale_cm=225.0)
    render_shot(scene, out_local / "watchbill-seite.png", out_webp / "watchbill-seite.webp", 1920, 1200)

    # 1c. Watchbill 50 cm Detail: Visor optics + glare shield + nav bezel + front vector nozzle & actuator
    place_camera(cam, (118.0, -64.0, 79.0), (54.0, -14.0, 72.0), lens_mm=42.0)
    render_shot(scene, out_local / "watchbill-detail-50cm.png", out_webp / "watchbill-detail-50cm.webp", 1920, 1200)

    # 1d. Watchbill 50 cm Detail: Patience weapon shoe, yoke, sight clearance & 11.86 cm ground gap
    place_camera(cam, (48.0, -112.0, 38.0), (14.0, 0.0, 34.0), lens_mm=48.0)
    render_shot(
        scene,
        out_local / "watchbill-waffenschuh-50cm.png",
        out_webp / "watchbill-waffenschuh-50cm.webp",
        1920,
        1200,
    )

    # 1e. Watchbill Wireframe (crisp dark wireframe cage over light matte gray clay)
    wb_wire = wb.copy()
    wb_wire.data = wb.data.copy()
    wb_wire.name = "D12_Watchbill_WireOverlay"
    wb_wire.modifiers.clear()
    wf_mod = wb_wire.modifiers.new("Wireframe", "WIREFRAME")
    wf_mod.thickness = 0.0016
    wf_mod.offset = 1.0
    wf_mod.use_replace = True
    wf_mod.use_even_offset = True
    col.objects.link(wb_wire)
    set_material_all([wb], clay_light)
    set_material_all([wb_wire], wire_dark)
    place_camera(cam, (268.0, -252.0, 168.0), (2.0, 0.0, 56.0), lens_mm=50.0)
    render_shot(scene, out_local / "watchbill-draht.png", out_webp / "watchbill-draht.webp", 1920, 1200)
    bpy.data.objects.remove(wb_wire, do_unlink=True)
    set_material_all([wb], clay_mat)

    # --- 2. Individual oblique views of the other 5 confirmed drones ---
    singles = [
        ("D01_Mote", "mote-schraeg", (37.0, -32.0, 25.0), (0.5, 0.0, 8.2), 52.0),
        ("D02_Telltale", "telltale-schraeg", (92.0, -78.0, 58.0), (-2.0, 0.0, 10.5), 52.0),
        ("D07_Sextant", "sextant-schraeg", (185.0, -162.0, 124.0), (0.0, 0.0, 41.0), 52.0),
        ("D15_Towline", "towline-schraeg", (535.0, -515.0, 355.0), (6.0, 0.0, 130.0), 50.0),
        ("D10_Skim", "skim-schraeg", (505.0, -455.0, 290.0), (-22.0, 0.0, 48.0), 48.0),
    ]
    for key, stem, eye, tgt, lens in singles:
        isolate([key])
        place_camera(cam, eye, tgt, lens_mm=lens)
        render_shot(scene, out_local / f"{stem}.png", out_webp / f"{stem}.webp", 1440, 1080)

    # --- 3. Scale lineup of all 6 confirmed drones side-by-side (+ 190 cm Spare scale bar) ---
    isolate(list(drones.keys()))
    lineup_y = {
        "D01_Mote": -325.0,
        "D02_Telltale": -245.0,
        "D07_Sextant": -130.0,
        "D12_Watchbill": 30.0,
        "D15_Towline": 305.0,
        "D10_Skim": 675.0,
    }
    for k, y_cm in lineup_y.items():
        drones[k].location = (0.0, y_cm * CM, 0.0)
    scale_bar = build_scale_bar(col, 0.0, -380.0)
    set_material_all([scale_bar], clay_mat)

    place_camera(cam, (1320.0, -680.0, 465.0), (0.0, 165.0, 95.0), lens_mm=42.0)
    render_shot(scene, out_local / "flotte-massstab.png", out_webp / "flotte-massstab.webp", 1920, 1080)

    print("ALL DONE.", flush=True)


if __name__ == "__main__":
    main()
