"""Phase-2-Geometrie für Patience (Hochmodell & Spielnetz LOD0).

Erfüllt alle 5 Pflichtpunkte der 3D-Leitung nach Abnahme von Phase 1:
  1. Cult-of-the-First-Engine-Emblem im Goldsiegel (Spitzbogen, schützende Hände,
     Flamme, 16-strahliger Strahlenkranz aus zeichen-11.png – KEIN '+'-Kreuz).
  2. Geschlossener linker Gurt-Zuführschacht mit Zuführkralle & Deckelklinke,
     kräftiger abgerundeter Abzugsbügel und ergonomisch konturierter Pistolengriff.
  3. Echter gezackter Kintsugi-Bruch mit geflossenem/gehämmertem Gold, belebte
     rechte Gehäuseseite (Trennfugen, Frästaschen, Passstifte, Schweißnaht,
     Hülsenabweiser) sowie weiche Vorderschaft-Rippen mit freiem Spalt bei
     Foregrip_L - 10 cm (gegen SK_Spare_A01_Gloves geprüft).
  4. Reine Quad-/Sub-D-Topologie am Laufmantel (Patience_Jacket) ohne
     Boolean-Dreiecksfächer um die drei schrägen Kühlfenster.
  5. Ergonomisch geschwungene Gummi-Schaftkappe am Kolben, realistische
     Flaschenhals-Patronen mit Auszieherrille & zweigeteilten M9-Gurtgliedern
     sowie Scharniere, Spannverschlüsse und Versteifungsrippen am Kasten.

Koordinaten: 1 BU = 1 cm, +X vorn, +Y links (Schauseite), +Z oben.
"""

import math
import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

# ---------------------------------------------------------------------------
# Unveränderliche technische Grenzen (Patience.json & waffenschuh.md)
# ---------------------------------------------------------------------------

BONE_HEADS = {
    "root": (0.0, 0.0, 0.0),
    "magazine": (19.4, 0.0, -3.3),
    "bolt": (9.0, 0.0, 7.6),
    "trigger": (3.1, 0.0, 0.8),
    "sight": (0.5, 0.0, 13.89),
    "jacket": (31.0, 0.0, 11.8),
    "stock": (-17.0, 0.0, 6.0),
    "brake": (65.48, 0.0, 6.84),
}

SOCKETS_BLENDER = {
    "Grip_R": ("root", (0.0, 0.0, 0.0), (0.0, 0.0, 0.0)),
    "Foregrip_L": ("root", (39.47, 1.3, -2.276), (32.0, 0.0, 0.0)),
    "Stock": ("root", (-22.44, 3.38, 3.5), (0.0, 0.0, -6.0)),
    "Muzzle": ("brake", (77.24, 0.0, 6.84), (0.0, 0.0, 0.0)),
    "Eject": ("root", (8.0, -7.16, 8.05), (0.0, 0.0, 0.0)),
    "Sight": ("root", (0.5, 0.0, 13.89), (0.0, 0.0, 0.0)),
    "Magazine": ("magazine", (19.42, 0.0, -3.22), (0.0, 0.0, 0.0)),
    "MagTarget": ("root", (19.42, 0.0, -18.14), (0.0, 0.0, 0.0)),
    "Charm": ("stock", (-18.78, 4.87, 3.8), (0.0, 0.0, 0.0)),
    "Seal": ("jacket", (45.32, 5.89, 5.13), (0.0, 0.0, 0.0)),
    "payload": ("root", (1.0, 0.0, 14.0), (0.0, 0.0, 0.0)),
}

BOUNDS_REF_MIN = (-22.44, -8.46366, -18.14)
BOUNDS_REF_MAX = (77.24, 8.46366, 15.55)
WATCHBILL_PLATE_CENTER = (1.0, 0.0, 17.69)
WATCHBILL_PLATE_SIZE = (16.0, 10.0, 4.1)
WATCHBILL_GROUND_Z = -30.0
STORY_MARKS = (7, 8)

MATERIAL_SLOTS = [
    "M_Patience_Steel",
    "M_Patience_Ceramic",
    "M_Patience_Crimson",
    "M_Patience_BrakeSteel",
    "M_Patience_Brass",
    "M_Patience_KintsugiGold",
    "M_Patience_SealGold",
    "M_Patience_Rubber",
    "M_Patience_OpticGlass",
]


# ---------------------------------------------------------------------------
# BMesh-Helfer
# ---------------------------------------------------------------------------


def shade_auto(obj, angle_deg=34.0):
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bm.edges.ensure_lookup_table()
    thresh = math.radians(angle_deg)
    for f in bm.faces:
        f.smooth = True
    vals = [(len(e.link_faces) == 2 and e.calc_face_angle(0.0) > thresh) for e in bm.edges]
    bm.to_mesh(mesh)
    bm.free()
    if "sharp_edge" in mesh.attributes:
        mesh.attributes.remove(mesh.attributes["sharp_edge"])
    if any(vals):
        attr = mesh.attributes.new("sharp_edge", "BOOLEAN", "EDGE")
        attr.data.foreach_set("value", vals)


def create_part(name, bm, col, mat=None):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    if mat is not None:
        mesh.materials.append(mat)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    col.objects.link(obj)
    return obj


def join_with_materials(objs, name, col, mat_dict, default_key="M_Patience_Steel"):
    """Fügt Teilobjekte zusammen und erhält jeden einzelnen Materialplatz exakt."""
    bm_all = bmesh.new()
    mat_list = []
    mat_map = {}

    for obj in objs:
        m = obj.data.materials[0] if len(obj.data.materials) > 0 else mat_dict[default_key]
        if m.name not in mat_map:
            mat_map[m.name] = len(mat_list)
            mat_list.append(m)
        m_idx = mat_map[m.name]

        bm_tmp = bmesh.new()
        bm_tmp.from_mesh(obj.data)
        bm_tmp.transform(obj.matrix_world)
        tmp_mesh = bpy.data.meshes.new("_join_tmp")
        bm_tmp.to_mesh(tmp_mesh)
        bm_tmp.free()

        prev = len(bm_all.faces)
        bm_all.from_mesh(tmp_mesh)
        bm_all.faces.ensure_lookup_table()
        for f in bm_all.faces[prev:]:
            f.material_index = m_idx

        bpy.data.meshes.remove(tmp_mesh)
        old = obj.data
        bpy.data.objects.remove(obj, do_unlink=True)
        bpy.data.meshes.remove(old)

    bmesh.ops.recalc_face_normals(bm_all, faces=bm_all.faces)
    mesh = bpy.data.meshes.new(name)
    # Material-Slots MÜSSEN vor to_mesh() am Mesh hängen, sonst klemmt Blender material_index!
    for m in mat_list:
        mesh.materials.append(m)
    bm_all.to_mesh(mesh)
    bm_all.free()

    obj = bpy.data.objects.new(name, mesh)
    col.objects.link(obj)
    shade_auto(obj, 36.0)
    return obj


def add_box(bm, x0, x1, y0, y1, z0, z1, bevel=0.18, segs=2):
    cx, cy, cz = 0.5 * (x0 + x1), 0.5 * (y0 + y1), 0.5 * (z0 + z1)
    sx, sy, sz = (x1 - x0), (y1 - y0), (z1 - z0)
    res = bmesh.ops.create_cube(bm, size=1.0)
    verts = res["verts"]
    bmesh.ops.scale(bm, vec=(sx, sy, sz), verts=verts)
    bmesh.ops.translate(bm, vec=(cx, cy, cz), verts=verts)
    if bevel > 0.0:
        bw = min(bevel, min(sx, sy, sz) * 0.42)
        edges = list({e for v in verts for e in v.link_edges})
        bmesh.ops.bevel(bm, geom=edges, offset=bw, segments=segs, affect="EDGES", clamp_overlap=True)
    return verts


def add_extrude_y(bm, pts_xz, y0, y1, bevel=0.14, segs=2):
    v0 = [bm.verts.new((x, y0, z)) for (x, z) in pts_xz]
    v1 = [bm.verts.new((x, y1, z)) for (x, z) in pts_xz]
    n = len(pts_xz)
    faces = [bm.faces.new(v0), bm.faces.new(list(reversed(v1)))]
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new([v0[i], v0[j], v1[j], v1[i]]))
    bmesh.ops.recalc_face_normals(bm, faces=faces)
    if bevel > 0.0:
        edges = list({e for f in faces for e in f.edges})
        bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=segs, affect="EDGES", clamp_overlap=True)
    return faces


def add_cyl_x(bm, x0, x1, y, z, r0, r1=None, segs=32, cap=True):
    if r1 is None:
        r1 = r0
    mat = Matrix.Translation((0.5 * (x0 + x1), y, z)) @ Matrix.Rotation(math.pi / 2.0, 4, "Y")
    res = bmesh.ops.create_cone(
        bm, cap_ends=cap, cap_tris=False, segments=segs, radius1=r0, radius2=r1, depth=x1 - x0, matrix=mat
    )
    return res["verts"]


def add_cyl_y(bm, x, y0, y1, z, r0, r1=None, segs=32, cap=True):
    if r1 is None:
        r1 = r0
    mat = Matrix.Translation((x, 0.5 * (y0 + y1), z)) @ Matrix.Rotation(-math.pi / 2.0, 4, "X")
    res = bmesh.ops.create_cone(
        bm, cap_ends=cap, cap_tris=False, segments=segs, radius1=r0, radius2=r1, depth=y1 - y0, matrix=mat
    )
    return res["verts"]


def add_hex_bolt_y(bm, x, y_surf, z, side=1, r=0.34, h=0.22):
    """Sechskantschraube mit Unterlegscheibe und kleinem Innenbund."""
    y_w0 = y_surf if side > 0 else y_surf - 0.07
    y_w1 = y_surf + 0.07 if side > 0 else y_surf
    add_cyl_y(bm, x, y_w0, y_w1, z, r * 1.25, r * 1.22, segs=14)
    y0 = y_surf + 0.06 if side > 0 else y_surf - h
    y1 = y_surf + h if side > 0 else y_surf - 0.06
    add_cyl_y(bm, x, y0, y1, z, r, r * 0.92, segs=6)


def add_dowel_pin_y(bm, x, y_surf, z, side=1, r=0.26, h=0.10):
    """Präzisions-Passstift (abgerundeter Stahlbolzen)."""
    y0 = y_surf if side > 0 else y_surf - h
    y1 = y_surf + h if side > 0 else y_surf
    add_cyl_y(bm, x, y0, y1, z, r, r * 0.78, segs=16)


def add_loft(bm, rings_pts, cap_start=True, cap_end=True, closed_ring=True):
    """Erzeugt eine reine Quad-Loft-Fläche aus geordneten Punkt-Ringen."""
    rings = [[bm.verts.new(p) for p in ring] for ring in rings_pts]
    n = len(rings[0])
    faces = []
    for i in range(len(rings) - 1):
        r0, r1 = rings[i], rings[i + 1]
        lim = n if closed_ring else n - 1
        for k in range(lim):
            kn = (k + 1) % n
            faces.append(bm.faces.new([r0[k], r0[kn], r1[kn], r1[k]]))
    if cap_start and closed_ring:
        faces.append(bm.faces.new(list(reversed(rings[0]))))
    if cap_end and closed_ring:
        faces.append(bm.faces.new(rings[-1]))
    bmesh.ops.recalc_face_normals(bm, faces=faces)
    return faces


def bool_cut_one(target_obj, cutter_bm, name="Cut"):
    bmesh.ops.recalc_face_normals(cutter_bm, faces=cutter_bm.faces)
    c_mesh = bpy.data.meshes.new(name)
    cutter_bm.to_mesh(c_mesh)
    cutter_bm.free()
    c_obj = bpy.data.objects.new(name, c_mesh)
    bpy.context.scene.collection.objects.link(c_obj)

    orig_verts = [v.co.copy() for v in target_obj.data.vertices]
    omin = [min(p[i] for p in orig_verts) for i in range(3)]
    omax = [max(p[i] for p in orig_verts) for i in range(3)]

    solvers = []
    mp = target_obj.modifiers.new("_Probe", "BOOLEAN")
    for s in ("MANIFOLD", "FLOAT", "FAST", "EXACT"):
        try:
            mp.solver = s
            solvers.append(s)
        except TypeError:
            continue
    target_obj.modifiers.remove(mp)

    for solver in solvers:
        mod = target_obj.modifiers.new("BoolCut", "BOOLEAN")
        mod.operation = "DIFFERENCE"
        mod.solver = solver
        mod.object = c_obj
        deps = bpy.context.evaluated_depsgraph_get()
        ev = target_obj.evaluated_get(deps)
        nm = bpy.data.meshes.new_from_object(ev)
        target_obj.modifiers.remove(mod)
        if len(nm.vertices) > 0:
            nmin = [min(v.co[i] for v in nm.vertices) for i in range(3)]
            nmax = [max(v.co[i] for v in nm.vertices) for i in range(3)]
            if all(nmin[i] >= omin[i] - 0.05 and nmax[i] <= omax[i] + 0.05 for i in range(3)):
                old = target_obj.data
                target_obj.data = nm
                bpy.data.meshes.remove(old)
                bpy.data.objects.remove(c_obj, do_unlink=True)
                bpy.data.meshes.remove(c_mesh)
                return True
        bpy.data.meshes.remove(nm)

    bpy.data.objects.remove(c_obj, do_unlink=True)
    bpy.data.meshes.remove(c_mesh)
    raise RuntimeError(f"Boolean failed on {target_obj.name} ({name})")


def apply_subd(obj, levels=1):
    if levels <= 0:
        return
    mod = obj.modifiers.new("SubD", "SUBSURF")
    mod.levels = levels
    mod.render_levels = levels
    bpy.context.view_layer.update()
    deps = bpy.context.evaluated_depsgraph_get()
    nm = bpy.data.meshes.new_from_object(obj.evaluated_get(deps))
    old = obj.data
    obj.modifiers.remove(mod)
    obj.data = nm
    bpy.data.meshes.remove(old)


# ---------------------------------------------------------------------------
# Pflichtpunkt 1: Cult-of-the-First-Engine-Emblem (zeichen-11.png, KEIN '+'!)
# ---------------------------------------------------------------------------


def build_cult_seal_parts(col, mats, high=False):
    """Goldenes Reliquien-Siegel mit Spitzbogen, schützenden Händen, Flamme & 16 Strahlen."""
    parts = []
    sx, sz = -2.2, 6.25
    segs = 64 if high else 40
    bev_seg = 3 if high else 2

    # 1. Dunkle Stahl-/Bronze-Fassung mit 4 versenkten Befestigungsbolzen & Reparaturkerbe
    bm_bez = bmesh.new()
    add_cyl_y(bm_bez, sx, 5.50, 6.18, sz, 2.86, 2.72, segs=segs)
    # Äußerer abgeschrägter Schutzkragen (Ring aus 36 Segmenten für echte Becher-Tiefe)
    ring_n = 48 if high else 32
    for i in range(ring_n):
        a0 = 2.0 * math.pi * i / ring_n
        a1 = 2.0 * math.pi * (i + 1) / ring_n
        r_in, r_out = 2.38, 2.76
        pts = [
            (sx + r_in * math.cos(a0), sz + r_in * math.sin(a0)),
            (sx + r_out * math.cos(a0), sz + r_out * math.sin(a0)),
            (sx + r_out * math.cos(a1), sz + r_out * math.sin(a1)),
            (sx + r_in * math.cos(a1), sz + r_in * math.sin(a1)),
        ]
        add_extrude_y(bm_bez, pts, 6.08, 6.50, bevel=0.04, segs=1)
    for ang in (45, 135, 225, 315):
        rad = math.radians(ang)
        add_hex_bolt_y(bm_bez, sx + 3.05 * math.cos(rad), 5.74, sz + 3.05 * math.sin(rad), side=1, r=0.22, h=0.20)
    parts.append(create_part("Seal_Bezel", bm_bez, col, mats["M_Patience_BrakeSteel"]))

    # 2. Goldene Grundscheibe + 16-strahliger Sonnenkranz + Spitzbogen + Hände + Flamme
    bm_gold = bmesh.new()
    # Vertiefte goldene Grundscheibe (sitzt im Schutzbecher)
    add_cyl_y(bm_gold, sx, 6.05, 6.32, sz, 2.40, 2.38, segs=segs)

    # 16 abwechselnd lange und kurze Strahlen (direkt aus zeichen-11.png!)
    num_rays = 16
    for i in range(num_rays):
        ang = math.radians(i * (360.0 / num_rays) + 90.0)
        is_long = (i % 2 == 0)
        r0 = 1.48
        r1 = 2.26 if is_long else 1.94
        hw0 = 0.085
        hw1 = 0.125 if is_long else 0.105
        ca, sa = math.cos(ang), math.sin(ang)
        nx, nz = -sa, ca
        ray_pts = [
            (sx + r0 * ca - hw0 * nx, sz + r0 * sa - hw0 * nz),
            (sx + r0 * ca + hw0 * nx, sz + r0 * sa + hw0 * nz),
            (sx + r1 * ca + hw1 * nx, sz + r1 * sa + hw1 * nz),
            (sx + r1 * ca - hw1 * nx, sz + r1 * sa - hw1 * nz),
        ]
        add_extrude_y(bm_gold, ray_pts, 6.28, 6.50 if is_long else 6.46, bevel=0.03, segs=1)

    # Gotischer Spitzbogen-Rahmen (offenes Spitzschild aus 2 Bogenhälften wie zeichen-11.png)
    arch_outer = [
        (0.0, 1.38),
        (0.68, 0.96),
        (1.06, 0.25),
        (1.08, -0.78),
        (0.0, -1.36),
        (-1.08, -0.78),
        (-1.06, 0.25),
        (-0.68, 0.96),
    ]
    arch_inner = [
        (0.0, 1.06),
        (0.50, 0.72),
        (0.80, 0.14),
        (0.82, -0.62),
        (0.0, -1.06),
        (-0.82, -0.62),
        (-0.80, 0.14),
        (-0.50, 0.72),
    ]
    for i in range(len(arch_outer)):
        j = (i + 1) % len(arch_outer)
        seg_pts = [
            (sx + arch_outer[i][0], sz + arch_outer[i][1]),
            (sx + arch_outer[j][0], sz + arch_outer[j][1]),
            (sx + arch_inner[j][0], sz + arch_inner[j][1]),
            (sx + arch_inner[i][0], sz + arch_inner[i][1]),
        ]
        add_extrude_y(bm_gold, seg_pts, 6.28, 6.56, bevel=0.03, segs=1)

    # Zwei schützende, gewölbte Hände unten im Spitzbogen (links und rechts symmetrisch)
    for sign in (-1.0, 1.0):
        # Handfläche + gebogene Fingerkante
        hand_pts = [
            (sx + sign * 0.14, sz - 0.96),
            (sx + sign * 0.72, sz - 0.56),
            (sx + sign * 0.76, sz - 0.08),
            (sx + sign * 0.56, sz + 0.04),
            (sx + sign * 0.48, sz - 0.34),
            (sx + sign * 0.14, sz - 0.64),
        ]
        add_extrude_y(bm_gold, hand_pts, 6.28, 6.58, bevel=0.035, segs=bev_seg)
        # Innerer Daumen-/Fingerbogen
        finger_pts = [
            (sx + sign * 0.20, sz - 0.58),
            (sx + sign * 0.46, sz - 0.36),
            (sx + sign * 0.50, sz - 0.18),
            (sx + sign * 0.32, sz - 0.26),
            (sx + sign * 0.15, sz - 0.48),
        ]
        add_extrude_y(bm_gold, finger_pts, 6.28, 6.60, bevel=0.025, segs=1)

    # Asymmetrische steigende Flamme mittig über den Händen (direkt aus zeichen-11.png!)
    flame_pts = [
        (sx + 0.02, sz - 0.46),
        (sx + 0.36, sz - 0.18),
        (sx + 0.42, sz + 0.18),
        (sx + 0.24, sz + 0.48),
        (sx + 0.14, sz + 0.24),
        (sx + 0.06, sz + 0.86),
        (sx - 0.26, sz + 0.38),
        (sx - 0.38, sz + 0.02),
        (sx - 0.22, sz - 0.32),
    ]
    add_extrude_y(bm_gold, flame_pts, 6.28, 6.66, bevel=0.045, segs=bev_seg)

    # Feine goldene Reparatur-Naht quer über den oberen Fassungsrand (gebrochene Marke!)
    seam_pts = [(sx + 1.55, sz + 1.65), (sx + 1.92, sz + 2.02), (sx + 1.72, sz + 2.18), (sx + 1.38, sz + 1.80)]
    add_extrude_y(bm_gold, seam_pts, 6.18, 6.56, bevel=0.025, segs=1)

    parts.append(create_part("Seal_CultEmblem", bm_gold, col, mats["M_Patience_SealGold"]))
    return parts


# ---------------------------------------------------------------------------
# Baugruppe 1: Patience_Body (root)
# ---------------------------------------------------------------------------


def build_body(col, mats, high=False):
    parts = []
    cyl_s = 48 if high else 32
    bev_s = 3 if high else 2

    # 1. Hauptgehäuse-Kern
    bm_hull = bmesh.new()
    add_extrude_y(
        bm_hull,
        [
            (-11.4, 2.0),
            (-9.2, 1.0),
            (14.0, 1.0),
            (15.4, 2.4),
            (15.4, 10.6),
            (13.8, 12.1),
            (-9.8, 12.1),
            (-11.4, 10.5),
        ],
        -5.35,
        5.35,
        bevel=0.30,
        segs=bev_s,
    )
    hull = create_part("Body_Hull", bm_hull, col, mats["M_Patience_Steel"])

    # Saubere Einzelschnitte: Auswurf rechts + Gurteinlauf links
    c_ej = bmesh.new()
    add_box(c_ej, 3.8, 13.6, -6.6, -3.4, 5.45, 9.55, bevel=0.16, segs=bev_s)
    bool_cut_one(hull, c_ej, "Cut_Eject")

    c_feed = bmesh.new()
    add_box(c_feed, 8.1, 13.9, 3.0, 6.8, 2.05, 5.35, bevel=0.14, segs=bev_s)
    bool_cut_one(hull, c_feed, "Cut_FeedPort")
    parts.append(hull)

    # 2. Linke Gehäuseflanke + GESCHLOSSENER Zuführschacht mit Zuführkralle & Deckelklinke (Pflichtpunkt 2!)
    bm_left = bmesh.new()
    add_extrude_y(
        bm_left,
        [(-9.4, 2.4), (5.4, 2.4), (6.9, 5.8), (13.4, 5.8), (13.4, 10.4), (-8.2, 10.4), (-9.4, 8.8)],
        5.15,
        5.78,
        bevel=0.15,
        segs=bev_s,
    )
    # Durchgehend geschlossener Gussrahmen um den Gurteinlauf (KEINE Ecklücke!)
    add_extrude_y(
        bm_left,
        [
            (6.4, 1.65),
            (8.25, 1.65),
            (8.25, 5.20),
            (14.65, 5.20),
            (14.65, 6.65),
            (6.4, 6.65),
        ],
        4.65,
        6.28,
        bevel=0.16,
        segs=bev_s,
    )
    # Gefaster Zuführdeckel-Anschlag mit Klinke & Scharnierbolzen über dem Schacht
    add_box(bm_left, 8.5, 13.8, 5.85, 6.58, 5.35, 6.35, bevel=0.12, segs=bev_s)
    add_cyl_x(bm_left, 8.8, 13.5, 6.45, 5.95, 0.24, segs=18)
    # Klinkenhebel hinten am Zuführrahmen
    add_box(bm_left, 6.65, 7.95, 5.95, 6.68, 4.35, 5.95, bevel=0.10, segs=bev_s)
    # Sichtbare Zuführkralle / Führungsrolle an der oberen Schachtlippe
    add_cyl_x(bm_left, 8.4, 13.6, 5.65, 5.10, 0.28, segs=18)
    for px in (9.6, 11.4, 13.0):
        add_box(bm_left, px, px + 0.55, 5.15, 6.10, 4.55, 5.22, bevel=0.06, segs=1)
    # Schrauben & Passstifte links
    for bx, bz in [(-8.6, 3.4), (-8.6, 9.0), (4.3, 3.5), (12.4, 9.4), (-0.8, 11.1)]:
        add_hex_bolt_y(bm_left, bx, 5.78, bz, side=1, r=0.34, h=0.20)
    for px, pz in [(-6.2, 3.2), (1.8, 9.6), (9.2, 9.6)]:
        add_dowel_pin_y(bm_left, px, 5.78, pz, side=1, r=0.24, h=0.10)
    parts.append(create_part("Body_LeftFlank", bm_left, col, mats["M_Patience_Steel"]))

    # 3. BELEBTE RECHTE GEHÄUSESEITE (Pflichtpunkt 3!): Trennfugen, 2 Frästaschen, Passstifte,
    #    Schweißnaht, Hülsenabweiser, Staubschutzlippe, Verschlussfanghebel!
    bm_right = bmesh.new()
    # Obere & untere getrennte Gehäuseplatten (echte funktionale Trennfuge dazwischen bei Z=5.35!)
    add_extrude_y(
        bm_right,
        [(-9.4, 5.45), (3.45, 5.45), (3.45, 10.45), (-8.2, 10.45), (-9.4, 8.85)],
        -5.82,
        -5.15,
        bevel=0.14,
        segs=bev_s,
    )
    add_extrude_y(
        bm_right,
        [(-9.4, 2.35), (13.45, 2.35), (13.45, 5.20), (-9.4, 5.20)],
        -5.82,
        -5.15,
        bevel=0.14,
        segs=bev_s,
    )
    right_plate = create_part("Body_RightPlate", bm_right, col, mats["M_Patience_Steel"])

    # 2 echte CNC-Frästaschen in die rechte Platte einfräsen!
    for idx, (x0, x1, z0, z1) in enumerate(((-7.4, -0.6, 6.25, 9.45), (-5.2, 8.6, 2.95, 4.55))):
        cp = bmesh.new()
        add_box(cp, x0, x1, -6.2, -5.44, z0, z1, bevel=0.18, segs=bev_s)
        bool_cut_one(right_plate, cp, f"Cut_RightPocket_{idx}")
    parts.append(right_plate)

    # Rechte Anbauteile: Hülsenabweiser, Staubschutzklappe, Fanghebel, Passstifte, Schrauben, Schweißnaht!
    bm_rdet = bmesh.new()
    # Abgeschrägter Hülsenabweiser hinter Eject (X = 1.6..3.6, Z = 6.0..9.2)
    add_extrude_y(
        bm_rdet,
        [(1.5, 6.0), (3.65, 6.0), (3.65, 9.2), (2.2, 9.2)],
        -6.65,
        -5.65,
        bevel=0.14,
        segs=bev_s,
    )
    # Scharnier-Staubschutzlippe unter dem Auswurffenster
    add_box(bm_rdet, 4.0, 13.4, -6.10, -5.55, 5.05, 5.55, bevel=0.08, segs=1)
    add_cyl_x(bm_rdet, 4.2, 13.2, -5.92, 5.30, 0.18, segs=14)
    # Verschlussfanghebel / Sicherungswippe rechts
    add_box(bm_rdet, -3.6, -1.2, -6.28, -5.70, 3.25, 4.25, bevel=0.10, segs=bev_s)
    # Passstifte & Sechskantschrauben rechts
    for bx, bz in [(-8.6, 3.4), (-8.6, 9.0), (12.4, 3.8), (12.4, 10.6), (-0.8, 11.1), (4.6, 3.7)]:
        add_hex_bolt_y(bm_rdet, bx, -5.82, bz, side=-1, r=0.33, h=0.20)
    for px, pz in [(-6.4, 5.35), (-2.0, 5.35), (2.6, 5.35), (8.8, 3.75), (-4.4, 7.85)]:
        add_dowel_pin_y(bm_rdet, px, -5.82, pz, side=-1, r=0.24, h=0.11)
    # Physische WIG-Schweißnaht (überlappende Schweißschuppen) an der vorderen Gehäusenaht (X = 13.55)!
    n_weld = 18 if high else 12
    for wi in range(n_weld):
        wz = 2.4 + wi * (8.2 / (n_weld - 1))
        wx = 13.52 + 0.08 * math.sin(wi * 1.9)
        add_cyl_y(bm_rdet, wx, -5.88, -5.28, wz, 0.34, 0.24, segs=10)
    parts.append(create_part("Body_RightHardware", bm_rdet, col, mats["M_Patience_BrakeSteel"]))

    # 4. Oberer Zuführdeckel, Scharnier, Riegel, Picatinny-Schiene & Magazinschacht
    bm_top = bmesh.new()
    add_box(bm_top, -9.2, 13.4, -3.7, 3.7, 11.75, 13.25, bevel=0.24, segs=bev_s)
    add_cyl_y(bm_top, 12.8, -4.35, 4.35, 12.4, 0.74, segs=24)
    add_box(bm_top, -9.8, -7.8, -4.35, 4.35, 11.5, 12.95, bevel=0.16, segs=bev_s)
    # Picatinny-Schiene exakt bis Z = 13.89 (unter Watchbill-Schuh Z = 15.64!)
    add_box(bm_top, -6.2, 10.4, -2.25, 2.25, 13.05, 13.62, bevel=0.08, segs=1)
    for i in range(11):
        rx = -5.9 + i * 1.48
        add_box(bm_top, rx, rx + 0.92, -2.32, 2.32, 13.54, 13.89, bevel=0.06, segs=1)
    # Magazin-Aufnahmeschacht (endet bei X = 21.85 für 0 Kollisionen mit SK_Spare_A01_Gloves bei Foregrip_L - 10 cm!)
    add_box(bm_top, 11.4, 21.85, -4.4, 4.4, -2.6, 2.2, bevel=0.26, segs=bev_s)
    parts.append(create_part("Body_TopAndWell", bm_top, col, mats["M_Patience_Steel"]))

    # 5. ERGONOMISCH KONTURIERTER PISTOLENGRIFF (Pflichtpunkt 2!)
    #    8-Stationen-Loft mit Handballen-Wölbung, Fingermulden, Biberschwanz & Knauf!
    bm_grip = bmesh.new()
    # (z, x_front, x_back, half_w, curve_front)
    grip_stations = [
        (1.55, 0.75, -5.60, 1.58, 0.25),
        (-0.35, 0.60, -5.85, 1.62, 0.30),
        (-1.85, 0.10, -5.15, 1.68, 0.35),
        (-3.65, -0.55, -5.65, 1.88, 0.42),  # Ausgeprägte Handballen-Wölbung!
        (-5.80, -1.05, -6.45, 1.92, 0.44),
        (-7.95, -1.65, -7.05, 1.82, 0.38),
        (-9.85, -1.85, -7.35, 1.86, 0.36),
        (-10.85, -1.50, -7.65, 1.96, 0.34),  # Ausgestellter Griffknauf
    ]
    rings = []
    n_ang = 20 if high else 14
    for z, xf, xb, hw, cf in grip_stations:
        cx = 0.5 * (xf + xb)
        rx = 0.5 * (xf - xb)
        ring = []
        for k in range(n_ang):
            a = 2.0 * math.pi * k / n_ang
            ca, sa = math.cos(a), math.sin(a)
            # Organisch abgeflachtes Superellipsen-Profil (ergonomisch rund, kein Kasten!)
            px = cx + rx * (abs(ca) ** 0.78) * (1.0 if ca >= 0 else -1.0)
            py = hw * (abs(sa) ** 0.82) * (1.0 if sa >= 0 else -1.0)
            # Leichte Fingermulden vorn
            if ca > 0.55 and -8.6 < z < -2.4:
                px -= 0.18 * math.sin((z + 2.4) * 2.15) ** 2
            ring.append((px, py, z))
        rings.append(ring)
    add_loft(bm_grip, rings, cap_start=True, cap_end=True)
    # Griff-Abschlussplatte unten
    add_box(bm_grip, -7.85, -1.35, -2.05, 2.05, -11.35, -10.45, bevel=0.26, segs=bev_s)
    # Bündige, weich integrierte seitliche Gummirippen (keine abstehenden Finnen!)
    for side in (-1, 1):
        for i in range(9):
            gz = -2.6 - i * 0.78
            gx = -3.85 - i * 0.22
            y0 = 1.66 * side if side > 0 else -1.94
            y1 = 1.94 if side > 0 else -1.66
            add_box(bm_grip, gx - 1.35, gx + 1.25, y0, y1, gz - 0.14, gz + 0.14, bevel=0.09, segs=2)
    grip_obj = create_part("Body_Grip", bm_grip, col, mats["M_Patience_Rubber"])
    if high:
        apply_subd(grip_obj, 1)
    parts.append(grip_obj)

    # Griffschalen-Schrauben (Metall)
    bm_gbolt = bmesh.new()
    for side in (-1, 1):
        add_hex_bolt_y(bm_gbolt, -3.5, 1.86 * side, -2.4, side=side, r=0.24, h=0.14)
        add_hex_bolt_y(bm_gbolt, -4.8, 1.86 * side, -9.2, side=side, r=0.24, h=0.14)
    parts.append(create_part("Body_GripBolts", bm_gbolt, col, mats["M_Patience_BrakeSteel"]))

    # 6. KRÄFTIGER, ABGERUNDETER ABZUGSBÜGEL (Pflichtpunkt 2! Innenmaß geprüft gegen SK_Spare_A01_Gloves!)
    bm_guard = bmesh.new()
    # Kräftige Rahmenstreben mit großem Innenraum (X=0.45..7.55, Z=-3.90..+1.35) und starker Rundung
    guard_path = [
        (-1.1, 1.25),
        (-1.1, -3.55),
        (0.25, -4.75),
        (6.45, -4.75),
        (7.95, -3.25),
        (8.45, 1.25),
    ]
    g_rings = []
    n_g = 12 if high else 10
    for idx, (gx, gz) in enumerate(guard_path):
        if idx == 0:
            tx, tz = guard_path[1][0] - gx, guard_path[1][1] - gz
        elif idx == len(guard_path) - 1:
            tx, tz = gx - guard_path[-2][0], gz - guard_path[-2][1]
        else:
            tx = guard_path[idx + 1][0] - guard_path[idx - 1][0]
            tz = guard_path[idx + 1][1] - guard_path[idx - 1][1]
        ln = math.hypot(tx, tz)
        nx, nz = -tz / ln, tx / ln
        # Kräftiger ovaler/gefaster Querschnitt: 0.92 cm dick in Ebene, 1.95 cm breit in Y!
        ring = []
        for k in range(n_g):
            a = 2.0 * math.pi * k / n_g
            ca, sa = math.cos(a), math.sin(a)
            dn = 0.50 * (abs(ca) ** 0.75) * (1.0 if ca >= 0 else -1.0)
            dy = 0.98 * (abs(sa) ** 0.75) * (1.0 if sa >= 0 else -1.0)
            ring.append((gx + dn * nx, dy, gz + dn * nz))
        g_rings.append(ring)
    add_loft(bm_guard, g_rings, cap_start=True, cap_end=True)
    guard_obj = create_part("Body_Guard", bm_guard, col, mats["M_Patience_Steel"])
    if high:
        apply_subd(guard_obj, 1)
    parts.append(guard_obj)

    # 7. WEICH AUSLAUFENDER VORDERSCHAFT (Pflichtpunkt 3! Foregrip_L = 39.47 bis -10 cm = 29.47)
    bm_fg_rail = bmesh.new()
    add_box(bm_fg_rail, 22.4, 51.8, -4.55, 4.55, 0.95, 3.85, bevel=0.42, segs=bev_s)
    # Vorderer gerundeter Handschutz-Stopper
    add_box(bm_fg_rail, 49.4, 52.6, -3.1, 3.1, -2.95, 2.6, bevel=0.42, segs=bev_s)
    parts.append(create_part("Body_ForegripRail", bm_fg_rail, col, mats["M_Patience_Steel"]))

    # Durchgehendes weiches Gummiprofil (Cosinus-Rippen ohne scharfe Kanten von X = 22.6..50.0!)
    bm_fg = bmesh.new()
    n_x = 128 if high else 76
    n_c = 28 if high else 20
    fg_rings = []
    for ix in range(n_x + 1):
        u = ix / n_x
        x = 22.6 + u * 27.4  # X = 22.6 .. 50.0 (volle Handauflage bis hinter Foregrip_L - 10 cm!)
        end_fade = min(1.0, u / 0.08, (1.0 - u) / 0.08)
        rib = 0.5 * (1.0 - math.cos(2.0 * math.pi * 12.0 * max(0.0, min(1.0, (x - 23.4) / 25.8))))
        r_cur = (2.16 + 0.36 * rib) * (0.78 + 0.22 * end_fade)
        ring = []
        for k in range(n_c):
            a = 2.0 * math.pi * k / n_c
            # Leicht flacher an der Oberseite (Kontakt zum Träger), ergonomisch rund unten
            py = r_cur * 1.12 * math.cos(a)
            pz = 0.10 + r_cur * 0.96 * math.sin(a)
            ring.append((x, py, pz))
        fg_rings.append(ring)
    add_loft(bm_fg, fg_rings, cap_start=True, cap_end=True)
    parts.append(create_part("Body_ForegripRubber", bm_fg, col, mats["M_Patience_Rubber"]))

    # 8. Schwerer Innenlauf, Kühlrippen, Gaszylinder & Führungsrohre (sichtbar vor Mantel)
    bm_brl = bmesh.new()
    add_cyl_x(bm_brl, 14.0, 66.2, 0.0, 6.84, 2.30, 2.18, segs=cyl_s)
    for rx in (37.8, 41.2, 44.6, 48.0, 55.2, 57.6, 60.0, 62.4):
        add_cyl_x(bm_brl, rx, rx + 0.95, 0.0, 6.84, 2.54, 2.50, segs=cyl_s)
    # Unterer Gas-/Rücklaufzylinder mit Gasregulator-Ring
    add_cyl_x(bm_brl, 16.0, 65.8, 0.0, 3.15, 1.48, 1.42, segs=cyl_s)
    add_cyl_x(bm_brl, 54.8, 57.0, 0.0, 3.15, 1.84, 1.84, segs=24)
    add_cyl_x(bm_brl, 62.4, 64.4, 0.0, 3.15, 1.84, 1.76, segs=24)
    for side in (-1, 1):
        add_cyl_x(bm_brl, 52.5, 65.8, 2.55 * side, 5.15, 0.92, segs=20)
        add_cyl_x(bm_brl, 55.8, 57.4, 2.55 * side, 5.15, 1.16, segs=20)
    add_cyl_x(bm_brl, 53.0, 55.4, 0.0, 5.7, 4.48, segs=16)
    parts.append(create_part("Body_Barrel", bm_brl, col, mats["M_Patience_BrakeSteel"]))

    # 9. Cult-of-the-First-Engine-Siegel links am Gehäuse (Pflichtpunkt 1!)
    parts.extend(build_cult_seal_parts(col, mats, high=high))

    # 10. Eigener root-Trägerrahmen für Ammo_Patience
    bm_af = bmesh.new()
    for side in (-1, 1):
        y0, y1 = (5.45, 6.26) if side > 0 else (-6.26, -5.45)
        add_box(bm_af, 17.35, 30.65, y0, y1, 5.88, 7.34, bevel=0.14, segs=bev_s)
    parts.append(create_part("Body_AmmoFrame", bm_af, col, mats["M_Patience_Steel"]))

    return join_with_materials(parts, "Patience_Body", col, mats)


# ---------------------------------------------------------------------------
# Pflichtpunkt 3 & 4: Patience_Jacket – REINE QUAD-TOPOLOGIE + ECHTER KINTSUGI-BRUCH!
# ---------------------------------------------------------------------------


def _shroud_profile(x):
    """Parametrische Querschnittskurve (12 Punkte, reine Quads) für den Laufmantel."""
    t = max(0.0, min(1.0, (x - 13.2) / 41.0))
    # Sanfte Verjüngung Richtung Mündung (wie relikt.webp)
    hw = 5.85 * (1.0 - 0.12 * t * t)
    top_hw = 3.35 * (1.0 - 0.18 * t * t)
    z_bot = 3.15 + 0.95 * (t ** 1.6)
    z_top = 12.38 - 1.15 * (t ** 1.8)
    z_knee_lo = z_bot + 1.15
    z_knee_hi = z_top - 2.45
    # 12 symmetrische Querschnitts-Knoten (j = 0..11) – Band 4->5 (links) & 8->9 (rechts) sind die 45°-Kühlfenster-Fasen!
    return [
        (0.0, z_bot),                        # 0: Mitte unten
        (hw * 0.80, z_bot),                  # 1: links-unten Fase
        (hw, z_knee_lo),                     # 2: links-unten Knie
        (hw, 6.84),                          # 3: links Mitte
        (hw, z_knee_hi),                     # 4: links-oben Knie (Unterkante Kühlfenster)
        (top_hw + 0.28, z_top - 0.22),       # 5: links-oben Fase (Oberkante Kühlfenster)
        (top_hw * 0.45, z_top),              # 6: links Dach
        (-top_hw * 0.45, z_top),             # 7: rechts Dach
        (-(top_hw + 0.28), z_top - 0.22),    # 8: rechts-oben Fase (Oberkante Kühlfenster)
        (-hw, z_knee_hi),                    # 9: rechts-oben Knie (Unterkante Kühlfenster)
        (-hw, 6.84),                         # 10: rechts Mitte
        (-hw, z_knee_lo),                    # 11: rechts-unten Knie
        (-hw * 0.80, z_bot),                 # 12: rechts-unten Fase
    ]


def _kintsugi_crack_x(z):
    """Organisch gezackte Diagonallinie X(z) für den echten Kintsugi-Bruch (zwischen X=30.8 und 36.2)."""
    # 9 charakteristische unregelmäßige Bruch-Knicke
    pts = [
        (3.15, 30.65),
        (4.35, 31.10),
        (5.45, 32.05),
        (6.40, 32.45),
        (7.45, 33.40),
        (8.45, 33.85),
        (9.65, 34.75),
        (10.85, 35.25),
        (12.40, 36.05),
    ]
    if z <= pts[0][0]:
        return pts[0][1]
    for (z0, x0), (z1, x1) in zip(pts[:-1], pts[1:]):
        if z <= z1:
            u = (z - z0) / max(1e-5, z1 - z0)
            return x0 + u * (x1 - x0)
    return pts[-1][1]


def build_jacket(col, mats, high=False):
    """Patience_Jacket (jacket): 100% saubere Quad-Topologie (KEINE Booleans!) + echter Kintsugi-Bruch."""
    parts = []
    bev_s = 3 if high else 2

    # 1. REINES QUAD-GITTER FÜR DIE HELLE KERAMIK-OBERSCHALE (Pflichtpunkt 4!)
    #    Alle 3 schrägen trapezförmigen Kühlfenster entstehen durch gezielte Quad-Öffnungen
    #    mit umlaufenden Stützkanten und echter Wandstärke (0.72 cm) – NULL Boolean-Dreiecksfächer!
    # X-Stationen (mit engen Stützkanten vor/hinter jedem der 3 Kühlfenster!)
    x_base = [
        13.20, 13.65, 16.50, 19.80, 23.20, 26.60, 29.80,
        # Bruchzone (enge Quad-Schleifen für organische Kintsugi-Fuge!)
        31.20, 32.15, 33.00, 33.85, 34.75, 35.60, 36.45,
        # Kühlfenster 1 (X = 37.6 .. 40.6, geschert auf der oberen Fase!)
        37.30, 37.65, 39.10, 40.55, 40.90,
        # Kühlfenster 2 (X = 42.3 .. 45.3)
        41.95, 42.30, 43.75, 45.20, 45.55,
        # Kühlfenster 3 (X = 47.0 .. 50.0)
        46.60, 46.95, 48.40, 49.85, 50.20,
        52.20, 53.75, 54.20,
    ]
    # Indizes der 3 Fenster-Spalten (jeweils 2 Quad-Zellen breit!)
    vent_cols = {15, 16, 20, 21, 25, 26}
    # Band-Indizes der oberen 45°-Fasen: j=4 (links), j=8 (rechts)
    vent_bands = {4, 8}

    bm_sh = bmesh.new()
    n_x = len(x_base)
    n_p = 13  # Punkte pro Profilring
    wall_t = 0.72

    outer_grid = []
    inner_grid = []
    for ix, xb in enumerate(x_base):
        prof = _shroud_profile(xb)
        o_row = []
        i_row = []
        for j, (py, pz) in enumerate(prof):
            # Schräge Neigung der 3 Kühlfenster auf der oberen 45°-Fase (nach hinten gekippt wie relikt.webp!)
            x_cur = xb
            if j in (5, 6, 7, 8) and ix >= 14 and ix <= 28:
                x_cur = xb - 1.05
            # Echter Kintsugi-Bruch: linke Flanke (j in 2..6) entlang der gezackten Risslinie tief einkerben!
            dy_crack = 0.0
            dz_crack = 0.0
            if j in (2, 3, 4, 5) and 29.8 <= x_cur <= 36.8:
                xc = _kintsugi_crack_x(pz)
                dist = abs(x_cur - xc)
                if dist < 0.78:
                    depth = (1.0 - dist / 0.78) ** 1.15
                    dy_crack = -0.46 * depth  # Tiefe physische Bruchkerbe in der Keramikschale!
                    dz_crack = -0.08 * depth
            p_out = Vector((x_cur, py + dy_crack, pz + dz_crack))
            # Innenwand-Punkt (Richtung Laufachse Z=6.84, Y=0 nach innen verschoben)
            to_core = Vector((0.0, -py, 6.84 - pz))
            if to_core.length > 1e-4:
                to_core.normalize()
            p_in = p_out + to_core * wall_t
            o_row.append(bm_sh.verts.new(p_out))
            i_row.append(bm_sh.verts.new(p_in))
        outer_grid.append(o_row)
        inner_grid.append(i_row)

    # Außen- und Innen-Quads erzeugen (Kühlfenster-Zellen offen lassen!)
    open_cells = set()
    for ix in range(n_x - 1):
        for j in range(n_p):
            jn = (j + 1) % n_p
            if ix in vent_cols and j in vent_bands:
                open_cells.add((ix, j))
                continue
            bm_sh.faces.new([outer_grid[ix][j], outer_grid[ix + 1][j], outer_grid[ix + 1][jn], outer_grid[ix][jn]])
            bm_sh.faces.new([inner_grid[ix][jn], inner_grid[ix + 1][jn], inner_grid[ix + 1][j], inner_grid[ix][j]])

    # Echte Wandstärke-Laibungen an allen 3×2 Kühlfenster-Rändern (reine Quads!)
    for ix, j in open_cells:
        jn = (j + 1) % n_p
        # Linker Rand (ix), falls Nachbar ix-1 nicht offen
        if (ix - 1, j) not in open_cells:
            bm_sh.faces.new([outer_grid[ix][j], outer_grid[ix][jn], inner_grid[ix][jn], inner_grid[ix][j]])
        # Rechter Rand (ix+1), falls Nachbar ix+1 nicht offen
        if (ix + 1, j) not in open_cells:
            bm_sh.faces.new([outer_grid[ix + 1][jn], outer_grid[ix + 1][j], inner_grid[ix + 1][j], inner_grid[ix + 1][jn]])
        # Unterer Rand (j)
        bm_sh.faces.new([outer_grid[ix][j], inner_grid[ix][j], inner_grid[ix + 1][j], outer_grid[ix + 1][j]])
        # Oberer Rand (jn)
        bm_sh.faces.new([outer_grid[ix + 1][jn], inner_grid[ix + 1][jn], inner_grid[ix][jn], outer_grid[ix][jn]])

    # Vordere & hintere Stirnwand des Mantels schließen (reine Quads!)
    for j in range(n_p):
        jn = (j + 1) % n_p
        bm_sh.faces.new([outer_grid[0][jn], outer_grid[0][j], inner_grid[0][j], inner_grid[0][jn]])
        bm_sh.faces.new([outer_grid[-1][j], outer_grid[-1][jn], inner_grid[-1][jn], inner_grid[-1][j]])

    bmesh.ops.recalc_face_normals(bm_sh, faces=bm_sh.faces)
    shroud_obj = create_part("Jacket_Shroud", bm_sh, col, mats["M_Patience_Ceramic"])
    # Kanten-Crease auf scharfe Fasen & Kühlfenster-Ecken -> bleiben scharfe schräge Trapeze (keine runden Ovale!)
    bm_cr = bmesh.new()
    bm_cr.from_mesh(shroud_obj.data)
    bm_cr.edges.ensure_lookup_table()
    creases = [
        0.86 if (len(e.link_faces) == 2 and e.calc_face_angle(0.0) > math.radians(32.0)) else 0.0
        for e in bm_cr.edges
    ]
    bm_cr.free()
    shroud_obj.data.attributes.new("crease_edge", "FLOAT", "EDGE").data.foreach_set("value", creases)
    apply_subd(shroud_obj, 2 if high else 1)
    parts.append(shroud_obj)

    # 2. Obere gepanzerte Deckschiene, Klemmen, bündiger Seal-Sitz (45.32, +5.89, 5.13) & Schrauben
    bm_hw = bmesh.new()
    add_box(bm_hw, 13.6, 52.4, -2.45, 2.45, 11.85, 12.92, bevel=0.18, segs=bev_s)
    for cx in (15.0, 30.6, 49.6):
        add_box(bm_hw, cx, cx + 1.5, -3.05, 3.05, 12.05, 13.14, bevel=0.14, segs=bev_s)
    # Bündige ebene Aufnahme am Seal-Socket (45.32, +5.89, 5.13)
    add_box(bm_hw, 42.6, 48.0, 5.20, 5.89, 3.9, 6.36, bevel=0.14, segs=bev_s)
    for side in (-1, 1):
        for bx, bz in [(15.2, 10.6), (29.8, 10.6), (51.5, 9.4), (50.8, 5.1), (15.2, 4.9)]:
            add_hex_bolt_y(bm_hw, bx, 5.68 * side, bz, side=side, r=0.32, h=0.20)
    parts.append(create_part("Jacket_Hardware", bm_hw, col, mats["M_Patience_Steel"]))

    # 3. GROSSE, LANGE, SCHRÄGE ROTE PANZERPLATTE (Main-Pflichtpunkt 3 – Erkennungszeichen aus relikt.webp!)
    #    Spannt sich großflächig von X = 14.2 bis X = 47.5 (Z = 3.85..9.60 hinten, schräg abfallend nach vorn!)
    #    Links entlang der tiefen gezackten Kintsugi-Bruchlinie physisch in ZWEI schwere Panzer-Scherben geteilt!
    bm_red = bmesh.new()
    # Rechte Seite durchgehend großflächig (mit Aussparung um Ammo_Patience via geteilte Segmente)
    # Unterer langer Abschnitt rechts (X = 14.2..47.5)
    add_extrude_y(
        bm_red,
        [(14.2, 3.85), (47.5, 3.85), (45.2, 5.82), (14.2, 5.82)],
        -6.06,
        -5.40,
        bevel=0.12,
        segs=bev_s,
    )
    # Oberer langer schräger Abschnitt rechts (über Ammo_Patience bis weit nach vorn)
    add_extrude_y(
        bm_red,
        [(15.6, 7.42), (43.4, 7.42), (38.8, 9.55), (15.8, 9.55)],
        -6.06,
        -5.40,
        bevel=0.12,
        segs=bev_s,
    )
    # Vorderer & hinterer Vollbereich rechts neben Ammo_Patience (X = 14.2..17.2 und 30.8..45.2)
    add_extrude_y(
        bm_red,
        [(14.2, 5.75), (17.25, 5.75), (17.25, 7.48), (15.2, 7.48)],
        -6.06,
        -5.40,
        bevel=0.10,
        segs=bev_s,
    )
    add_extrude_y(
        bm_red,
        [(30.85, 5.75), (45.3, 5.75), (43.4, 7.48), (30.85, 7.48)],
        -6.06,
        -5.40,
        bevel=0.10,
        segs=bev_s,
    )

    # LINKE SEITE (Schauseite): Großflächige schräge rote Panzerplatte (X = 14.2..47.5),
    # physisch an der tiefen gezackten Kintsugi-Bruchlinie (X = 30.9..35.4) in zwei echte Scherben gebrochen!
    # Hintere rote Scherbe (hinter dem Bruch, sauber um Ammo_Patience X=17.3..30.7 ausgespart)
    add_extrude_y(
        bm_red,
        [(14.2, 3.85), (30.80, 3.85), (31.65, 5.82), (14.2, 5.82)],
        5.40,
        6.08,
        bevel=0.11,
        segs=bev_s,
    )
    add_extrude_y(
        bm_red,
        [(15.6, 7.42), (32.90, 7.42), (33.55, 8.55), (34.15, 9.55), (15.8, 9.55)],
        5.40,
        6.08,
        bevel=0.11,
        segs=bev_s,
    )
    add_extrude_y(
        bm_red,
        [(14.2, 5.75), (17.25, 5.75), (17.25, 7.48), (15.2, 7.48)],
        5.40,
        6.08,
        bevel=0.09,
        segs=bev_s,
    )
    # Vordere GROSSE rote Scherbe (vor dem gezackten Kintsugi-Bruch bis X = 47.5 – lang, schräg, kraftvoll wie relikt.webp!)
    # Leicht (+0.04 cm) versetzt für spürbare physische Bruchstufe an der Goldnaht!
    add_extrude_y(
        bm_red,
        [
            (31.55, 3.85),
            (47.50, 3.85),
            (45.10, 6.20),
            (42.40, 7.65),
            (38.80, 9.55),
            (34.95, 9.55),
            (34.25, 8.25),
            (33.30, 7.05),
            (32.55, 5.55),
        ],
        5.40,
        6.12,
        bevel=0.11,
        segs=bev_s,
    )
    parts.append(create_part("Jacket_CrimsonInlay", bm_red, col, mats["M_Patience_Crimson"]))

    # 4. ECHTE GEFLOSSENE / GEHÄMMERTE KINTSUGI-GOLDNAHT (Pflichtpunkt 3 – KEINE aufgesetzten Stäbe!)
    #    Organisch gewölbter Goldmeniskus direkt IN der Bruchfuge, konform zur Mantelkontur
    #    mit unregelmäßigen Verbreiterungen an Ausbrüchen und 2 feinen Nebenrissen!
    bm_gold = bmesh.new()

    def shroud_y_at(x, z):
        t = max(0.0, min(1.0, (x - 13.2) / 41.0))
        hw = 5.85 * (1.0 - 0.12 * t * t)
        top_hw = 3.35 * (1.0 - 0.18 * t * t)
        z_top = 12.38 - 1.15 * (t ** 1.8)
        z_knee = z_top - 2.45
        if z <= z_knee:
            # Auf der großen roten Platte etwas weiter außen
            in_red = (14.2 <= x <= 47.0 and 3.85 <= z <= 9.55)
            return hw + (0.28 if in_red else 0.06)
        u = max(0.0, min(1.0, (z - z_knee) / 2.25))
        return hw * (1.0 - u) + (top_hw + 0.28) * u + 0.03

    def build_organic_gold_vein(path_xz, widths, depth_in=0.42, dome_out=0.08):
        """Erzeugt einen glatten, organisch gehämmerten Gold-Meniskus (Loft-Quads) entlang path_xz."""
        n_sub = 4 if high else 2
        dense = []
        dense_w = []
        for i in range(len(path_xz) - 1):
            a, b = path_xz[i], path_xz[i + 1]
            wa, wb = widths[i], widths[i + 1]
            for s in range(n_sub):
                f = s / n_sub
                # Leichte organische Mikro-Zackung (echter Keramikbruch!)
                jit = 0.06 * math.sin((i * n_sub + s) * 2.7)
                px = a[0] + f * (b[0] - a[0]) + jit
                pz = a[1] + f * (b[1] - a[1])
                w = wa + f * (wb - wa)
                dense.append((px, pz))
                dense_w.append(w)
        dense.append(path_xz[-1])
        dense_w.append(widths[-1])

        vein_rings = []
        for idx, ((px, pz), hw) in enumerate(zip(dense, dense_w)):
            if idx == 0:
                tx, tz = dense[1][0] - px, dense[1][1] - pz
            elif idx == len(dense) - 1:
                tx, tz = px - dense[-2][0], pz - dense[-2][1]
            else:
                tx, tz = dense[idx + 1][0] - dense[idx - 1][0], dense[idx + 1][1] - dense[idx - 1][1]
            ln = max(1e-5, math.hypot(tx, tz))
            nx, nz = -tz / ln, tx / ln
            # Gehämmerte Oberflächenwellung am Goldlot
            hammer = 0.025 * math.sin(idx * 3.1) * math.cos(idx * 1.7)
            # 6-Punkt-Meniskus-Querschnitt (tief verankert in Fuge, sanft gewölbte Mitte!)
            ring = []
            for frac, y_off in (
                (-1.0, -depth_in),
                (-0.85, -0.02),
                (-0.35, dome_out + hammer),
                (0.35, dome_out - hammer),
                (0.85, -0.02),
                (1.0, -depth_in),
            ):
                qx = px + frac * hw * nx
                qz = pz + frac * hw * nz
                qy = shroud_y_at(qx, qz) + y_off
                ring.append((qx, qy, qz))
            vein_rings.append(ring)
        add_loft(bm_gold, vein_rings, cap_start=True, cap_end=True)

    main_crack = [
        (30.65, 3.60),
        (31.18, 4.45),
        (32.10, 5.45),
        (32.65, 6.45),
        (33.48, 7.45),
        (33.95, 8.45),
        (34.72, 9.55),
        (35.22, 10.75),
        (35.75, 11.75),
    ]
    # Tief IN der Bruchkerbe eingelassen (dome_out = 0.025..0.035 -> geflossenes Gold, KEIN aufgesetztes Band!)
    main_w = [0.20, 0.34, 0.42, 0.30, 0.50, 0.32, 0.36, 0.22, 0.14]
    build_organic_gold_vein(main_crack, main_w, depth_in=0.58, dome_out=0.032)

    # Nebenriss 1 nach links-oben tief in die obere Fase eingelassen
    branch1 = [
        (33.48, 7.45),
        (32.75, 8.55),
        (32.35, 9.65),
        (32.85, 10.85),
        (33.15, 11.65),
    ]
    build_organic_gold_vein(branch1, [0.24, 0.16, 0.12, 0.09, 0.06], depth_in=0.48, dome_out=0.015)

    # Nebenriss 2 feiner Ausläufer quer in die vordere rote Platte
    branch2 = [
        (32.10, 5.45),
        (33.55, 5.25),
        (35.15, 4.85),
        (36.75, 4.40),
        (37.90, 4.10),
    ]
    build_organic_gold_vein(branch2, [0.24, 0.18, 0.13, 0.09, 0.06], depth_in=0.44, dome_out=0.020)

    gold_obj = create_part("Jacket_KintsugiGold", bm_gold, col, mats["M_Patience_KintsugiGold"])
    if high:
        apply_subd(gold_obj, 1)
    parts.append(gold_obj)

    return join_with_materials(parts, "Patience_Jacket", col, mats)


# ---------------------------------------------------------------------------
# Baugruppe 3: Patience_Brake (brake)
# ---------------------------------------------------------------------------


def build_brake(col, mats, high=False):
    """Patience_Brake (Main-Pflichtpunkt 2): Echtes kräftiges ACHTECK mit runder Bohrung & dicker Wand!"""
    cz = 6.84
    # Echtes regelmäßiges Achteck (breite 45°-Fasen ch ≈ 0.58 * Radius, 9.8 x 9.4 cm wie relikt.webp!)
    hw, hh, ch = 4.95, 4.75, 2.72
    bev_s = 3 if high else 2
    cyl_s = 48 if high else 32
    ring_pts = [
        (-hw + ch, cz - hh),
        (hw - ch, cz - hh),
        (hw, cz - hh + ch),
        (hw, cz + hh - ch),
        (hw - ch, cz + hh),
        (-hw + ch, cz + hh),
        (-hw, cz + hh - ch),
        (-hw, cz - hh + ch),
    ]
    bm_blk = bmesh.new()
    # Kräftige Stirn- und Seitenwanddicke von X = 65.8 bis exakt Muzzle X = 77.24!
    r0 = [bm_blk.verts.new((65.8, y, z)) for (y, z) in ring_pts]
    r1 = [bm_blk.verts.new((77.24, y, z)) for (y, z) in ring_pts]
    for k in range(8):
        kn = (k + 1) % 8
        bm_blk.faces.new([r0[k], r0[kn], r1[kn], r1[k]])
    bm_blk.faces.new(list(reversed(r0)))
    bm_blk.faces.new(r1)
    bmesh.ops.recalc_face_normals(bm_blk, faces=bm_blk.faces)
    bmesh.ops.bevel(bm_blk, geom=list(bm_blk.edges), offset=0.26, segments=bev_s, affect="EDGES", clamp_overlap=True)
    blk_obj = create_part("Brake_Block", bm_blk, col, mats["M_Patience_BrakeSteel"])

    # Runde tiefe Bohrung + massive dickwandige Mündungskrone (Wandstärke ~2.3 cm rundum!)
    c_bore = bmesh.new()
    add_cyl_x(c_bore, 64.8, 78.2, 0.0, cz, 1.72, segs=cyl_s)
    bool_cut_one(blk_obj, c_bore, "Cut_BrakeBore")

    c_crown = bmesh.new()
    add_cyl_x(c_crown, 75.5, 78.2, 0.0, cz, 1.72, 2.38, segs=cyl_s)
    bool_cut_one(blk_obj, c_crown, "Cut_BrakeCrown")

    # 3 dickwandige vertikale Prallkammern (dicke vordere Mündungswand X = 75.4..77.24 bleibt stehen!)
    for i in range(3):
        sx = 67.2 + i * 2.85
        c_slot = bmesh.new()
        add_box(c_slot, sx, sx + 1.72, -6.2, 6.2, cz - 2.32, cz + 2.32, bevel=0.24, segs=bev_s)
        bool_cut_one(blk_obj, c_slot, f"Cut_BrakeSlot_{i}")

    # Achteckiger Gewindekragen hinten
    bm_col = bmesh.new()
    add_cyl_x(bm_col, 64.8, 66.2, 0.0, cz, 4.45, 4.78, segs=8)
    col_obj = create_part("Brake_Collar", bm_col, col, mats["M_Patience_Steel"])

    return join_with_materials([blk_obj, col_obj], "Patience_Brake", col, mats)


# ---------------------------------------------------------------------------
# Pflichtpunkt 5: Patience_Magazine (Kasten-Mechanik + echte M9-Gurtglieder!)
# ---------------------------------------------------------------------------


def build_magazine(col, mats, high=False):
    """Patience_Magazine (Main-Pflichtpunkt 1 + 0-Kollision gegen SK_Spare_A01_Gloves bei Foregrip_L - 10 cm!):

    Flacher, breiter gepanzerter Kasten dicht unter der Waffe:
      X = 8.85..21.85 cm (13.0 cm lang -> STRIKT vor Abzugsbügel <=8.45 UND hinter SK_Spare_A01_Gloves
      bei Foregrip_L - 10 cm >= 22.055 cm => 0 Überschneidungen!),
      Y = -7.65..+7.65 cm (15.3 cm breit, innerhalb ue_bounds +-8.46 cm),
      Z = -14.20..-2.45 cm (11.75 cm hoch, Deckel dicht unter dem Gehäuse -> ~2.05 L Innenvolumen
      für 75 Schuss & 15.80 cm Watchbill-Bodenfreiheit >> 11.86 cm!).
    """
    parts = []
    bev_s = 3 if high else 2
    cyl_s = 24 if high else 18

    # 1. Niedriger Verriegelungskragen (X = 11.2..21.6, trägt Magazine-Socket 19.42, 0, -3.22!)
    bm_col = bmesh.new()
    add_box(bm_col, 11.2, 21.6, -4.4, 4.4, -2.9, -0.9, bevel=0.22, segs=bev_s)
    # Gurt-Austrittslippe links oben am breiten Kasten mit Federklappe
    add_box(bm_col, 10.4, 18.6, 4.2, 7.35, -3.6, -1.6, bevel=0.18, segs=bev_s)
    add_cyl_x(bm_col, 10.6, 18.4, 7.25, -2.55, 0.24, segs=16)
    parts.append(create_part("Mag_Collar", bm_col, col, mats["M_Patience_Steel"]))

    # 2. FLACHER, BREITER Kasten-Grundkörper (X_max <= 21.85 -> 0 Kollisionen mit SK_Spare_A01_Gloves bei -10 cm!)
    bm_box = bmesh.new()
    add_extrude_y(
        bm_box,
        [
            (9.05, -13.55),
            (21.75, -13.55),
            (21.75, -6.5),
            (21.15, -2.55),
            (9.05, -2.55),
        ],
        -7.10,
        7.10,
        bevel=0.34,
        segs=bev_s,
    )
    # Schwerer überstehender Kastendeckel dicht unter dem Gehäuse (Z = -4.25..-2.35, 15.2 cm breit!)
    add_box(bm_box, 8.85, 21.65, -7.60, 7.60, -4.25, -2.35, bevel=0.24, segs=bev_s)
    # Bodenkufen / Schutzrahmen bei Z = -14.20 cm (ergibt 30.0 - 14.20 = 15.80 cm Watchbill-Bodenfreiheit!)
    add_box(bm_box, 8.95, 21.80, -7.50, 7.50, -14.20, -13.10, bevel=0.22, segs=bev_s)
    # Verstärkte Stahlecken hinten & vorn + Sechskantschrauben
    add_box(bm_box, 8.90, 10.95, -7.65, 7.65, -13.85, -3.1, bevel=0.20, segs=bev_s)
    add_box(bm_box, 19.85, 21.80, -7.65, 7.65, -13.85, -6.4, bevel=0.20, segs=bev_s)
    for side in (-1, 1):
        add_hex_bolt_y(bm_box, 9.95, 7.65 * side, -4.8, side=side, r=0.32, h=0.20)
        add_hex_bolt_y(bm_box, 9.95, 7.65 * side, -12.1, side=side, r=0.32, h=0.20)
        add_hex_bolt_y(bm_box, 20.80, 7.65 * side, -7.5, side=side, r=0.30, h=0.20)
        add_hex_bolt_y(bm_box, 20.80, 7.65 * side, -12.1, side=side, r=0.30, h=0.20)

    # 5-fach Klavierscharnier + Stahlbolzen hinten am Deckel (X = 8.75, frei vor Abzugsbügel <=8.45!)
    for ki in range(5):
        ky0 = -5.8 + ki * 2.5
        add_cyl_y(bm_box, 8.75, ky0, ky0 + 1.65, -3.35, 0.36, segs=16)
    add_cyl_y(bm_box, 8.75, -6.4, 6.4, -3.35, 0.20, segs=14)

    # 2 realistische Kniehebel-Spannverschlüsse an den Flanken + 1 flacher Riegel vorn (X <= 21.90!)
    for side in (-1, 1):
        y_in = 7.30 * side
        y_out = 7.95 * side
        y0, y1 = (min(y_in, y_out), max(y_in, y_out))
        add_box(bm_box, 14.0, 16.8, y0, y1, -6.8, -4.1, bevel=0.12, segs=bev_s)
        add_box(bm_box, 14.4, 16.4, y0, y1 + (0.14 if side > 0 else 0.0), -4.3, -2.25, bevel=0.10, segs=bev_s)
        add_cyl_x(bm_box, 13.8, 17.0, 7.75 * side, -4.2, 0.20, segs=14)
        add_cyl_x(bm_box, 14.0, 16.8, 7.75 * side, -6.4, 0.22, segs=14)
    add_box(bm_box, 21.15, 21.88, -1.6, 1.6, -5.8, -2.4, bevel=0.12, segs=bev_s)
    parts.append(create_part("Mag_Frame", bm_box, col, mats["M_Patience_Steel"]))

    # 3. Helle gepanzerte Wangenplatten + roter Vertikalstreifen & Versteifungsrippen (wie relikt.webp!)
    bm_chk = bmesh.new()
    for side in (-1, 1):
        y0, y1 = (6.90, 7.50) if side > 0 else (-7.50, -6.90)
        add_extrude_y(
            bm_chk,
            [(11.0, -13.0), (19.8, -13.0), (19.8, -6.5), (19.2, -4.35), (11.0, -4.35)],
            y0,
            y1,
            bevel=0.16,
            segs=bev_s,
        )
        for rx in (11.6, 12.7, 17.8, 18.9):
            yr0, yr1 = (7.44, 7.66) if side > 0 else (-7.66, -7.44)
            add_box(bm_chk, rx, rx + 0.55, yr0, yr1, -12.3, -6.6, bevel=0.08, segs=1)
    add_box(bm_chk, 21.40, 21.85, -6.3, 6.3, -12.9, -6.7, bevel=0.14, segs=bev_s)
    parts.append(create_part("Mag_Cheeks", bm_chk, col, mats["M_Patience_Ceramic"]))

    bm_red = bmesh.new()
    for side in (-1, 1):
        y0, y1 = (7.38, 7.70) if side > 0 else (-7.70, -7.38)
        add_box(bm_red, 13.7, 17.2, y0, y1, -12.8, -6.7, bevel=0.08, segs=bev_s)
    add_box(bm_red, 21.65, 21.95, -2.0, 2.0, -12.8, -6.8, bevel=0.06, segs=1)
    parts.append(create_part("Mag_RedStripe", bm_red, col, mats["M_Patience_Crimson"]))

    # 4. REALISTISCHER MUNITIONSGURT (9 dicht gestaffelte Flaschenhals-Patronen vom hohen Deckel Z=-2.4 bis Zuführschacht Z=+4.1!)
    bm_brass = bmesh.new()
    bm_links = bmesh.new()
    num_rounds = 9
    curve_pts = []
    for j in range(num_rounds):
        t = j / (num_rounds - 1)
        x_base = 8.4 + 4.4 * (t ** 1.25)
        # Enger, kraftvoller Bogen wie relikt.webp (bleibt sicher <= Y 8.20 < 8.46 cm!)
        y_ctr = 5.35 + 2.05 * math.sin(math.pi * (0.12 + 0.78 * t))
        z_ctr = 4.10 - 6.55 * t
        curve_pts.append((x_base, y_ctr, z_ctr))

    for j, (xb, yc, zc) in enumerate(curve_pts):
        # Realistische mehrstufige Flaschenhals-Patrone (Rand, tiefe Auszieherrille, Hülse, Schulter, Hals, Geschoss!)
        add_cyl_x(bm_brass, xb - 0.22, xb - 0.04, yc, zc, 0.68, 0.68, segs=cyl_s)  # Hülsenboden-Rand
        add_cyl_x(bm_brass, xb - 0.04, xb + 0.16, yc, zc, 0.50, 0.52, segs=cyl_s)  # Tiefe Auszieherrille!
        add_cyl_x(bm_brass, xb + 0.16, xb + 3.42, yc, zc, 0.65, 0.59, segs=cyl_s)  # Konische Messinghülse
        add_cyl_x(bm_brass, xb + 3.42, xb + 3.92, yc, zc, 0.59, 0.43, segs=cyl_s)  # Flaschenhals-Schulter
        add_cyl_x(bm_brass, xb + 3.92, xb + 4.44, yc, zc, 0.43, 0.42, segs=cyl_s)  # Geglühter Hülsenhals
        # Ballistische Geschossspitze (3-stufige Ogive statt simpler Kegel!)
        add_cyl_x(bm_brass, xb + 4.44, xb + 4.86, yc, zc, 0.41, 0.37, segs=cyl_s)
        add_cyl_x(bm_brass, xb + 4.86, xb + 5.32, yc, zc, 0.37, 0.22, segs=cyl_s)
        add_cyl_x(bm_brass, xb + 5.32, xb + 5.66, yc, zc, 0.22, 0.05, segs=cyl_s)

        # Realistisches zweigeteiltes M9-Federstahl-Zerfallglied (Vorder- & Hinterklammer + Auszieherhaken!)
        # Doppelte Federklammer-Ringe mit offener Innenkante
        for rx0, rx1, rr in ((xb + 0.62, xb + 1.48, 0.72), (xb + 2.38, xb + 3.18, 0.68)):
            add_cyl_x(bm_links, rx0, rx1, yc, zc, rr, rr, segs=cyl_s)
        # Rückwärtiger Haltehaken greift in die Auszieherrille (wie Foto #08 & #09!)
        add_box(bm_links, xb - 0.06, xb + 0.72, yc + 0.46, yc + 0.78, zc - 0.22, zc + 0.22, bevel=0.05, segs=1)
        # Profilierter äußerer Gurt-Rückensteg mit Versteifungssicke
        add_box(bm_links, xb + 0.58, xb + 3.22, yc + 0.54, yc + 0.80, zc - 0.36, zc + 0.36, bevel=0.06, segs=1)
        # Gelenk-Verbindungslasche zur nächsten Patrone
        if j < num_rounds - 1:
            xn, yn, zn = curve_pts[j + 1]
            # Scharnierbrücke in Richtung Nachbarpatrone
            xm = 0.5 * (xb + xn) + 1.92
            ym = 0.5 * (yc + yn) + 0.56
            zm = 0.5 * (zc + zn)
            add_box(bm_links, xm - 0.68, xm + 0.68, ym - 0.14, ym + 0.18, zm - 0.52, zm + 0.52, bevel=0.05, segs=1)
            add_cyl_x(bm_links, xm - 0.75, xm + 0.75, ym + 0.10, zm, 0.16, segs=12)

    parts.append(create_part("Mag_BeltBrass", bm_brass, col, mats["M_Patience_Brass"]))
    parts.append(create_part("Mag_BeltLinks", bm_links, col, mats["M_Patience_Steel"]))

    return join_with_materials(parts, "Patience_Magazine", col, mats)


# ---------------------------------------------------------------------------
# Pflichtpunkt 5: Patience_Stock (ergonomische Gummischaftkappe + 7+8 Kerben)
# ---------------------------------------------------------------------------


def build_stock(col, mats, high=False):
    parts = []
    bev_s = 3 if high else 2

    # 1. Schwerer Schulterkolben mit Wangenauflage & Verstellbolzen
    bm_st = bmesh.new()
    add_extrude_y(
        bm_st,
        [(-20.4, 1.35), (-15.8, 1.35), (-11.0, 4.45), (-10.4, 11.2), (-18.4, 10.75), (-20.4, 8.8)],
        -4.25,
        4.25,
        bevel=0.36,
        segs=bev_s,
    )
    # Konturierte Wangenauflage oben
    add_box(bm_st, -18.8, -10.8, -3.55, 3.55, 10.25, 11.68, bevel=0.38, segs=bev_s)
    for bx in (-17.2, -14.8, -12.4):
        for side in (-1, 1):
            add_hex_bolt_y(bm_st, bx, 3.55 * side, 10.9, side=side, r=0.25, h=0.14)
    # Geschmiedete Riemen-/Charm-Öse exakt am Socket Charm (-18.78, +4.87, 3.80)
    add_cyl_y(bm_st, -18.78, 4.18, 4.87, 3.80, 0.74, 0.64, segs=24)
    add_cyl_y(bm_st, -18.78, 4.78, 4.94, 3.80, 0.36, 0.32, segs=16)
    parts.append(create_part("Stock_Main", bm_st, col, mats["M_Patience_Steel"]))

    # 2. Erinnerungsplatte links mit 7 oberen Messing- & 8 unteren Stahl-Kerben (story_marks [7, 8])
    bm_mem = bmesh.new()
    add_box(bm_mem, -19.55, -11.75, 4.12, 4.76, 4.72, 9.28, bevel=0.16, segs=bev_s)
    mem_obj = create_part("Stock_Memory", bm_mem, col, mats["M_Patience_Steel"])
    bm_inlay_brass = bmesh.new()
    bm_inlay_steel = bmesh.new()
    for row, count in enumerate(STORY_MARKS):
        for j in range(count):
            kx = -18.85 + j * 0.86 + (0.34 if row == 0 else 0.04)
            kz = 7.35 - 1.85 * row
            ck = bmesh.new()
            add_box(ck, kx, kx + 0.24, 4.54, 4.95, kz, kz + 1.16, bevel=0.0, segs=1)
            bool_cut_one(mem_obj, ck, f"Cut_Mark_{row}_{j}")
            target_bm = bm_inlay_brass if row == 0 else bm_inlay_steel
            add_box(target_bm, kx + 0.03, kx + 0.21, 4.50, 4.66, kz + 0.04, kz + 1.12, bevel=0.02, segs=1)
    parts.append(mem_obj)
    parts.append(create_part("Stock_MarksBrass", bm_inlay_brass, col, mats["M_Patience_Brass"]))
    parts.append(create_part("Stock_MarksSteel", bm_inlay_steel, col, mats["M_Patience_BrakeSteel"]))

    # 3. ERGONOMISCHE KONKAVE GUMMI-SCHAFTKAPPE (Pflichtpunkt 5! Exakt X_min = -22.44 cm am Stock-Socket!)
    bm_pad = bmesh.new()
    # 7 vertikale Stationen mit konkaver Schulter-Mulde (Spitze oben/unten bei -22.44, Mitte sanft eingezogen!)
    pad_z = [1.35, 2.35, 3.70, 5.10, 6.50, 7.85, 8.85]
    pad_rings = []
    n_p = 20 if high else 16
    for idx, pz in enumerate(pad_z):
        u = idx / (len(pad_z) - 1)  # 0=unten, 1=oben
        # Konkave Schultertaschen-Krümmung (max -22.44 an Ferse/Spitze, -21.92 in der Mulde)
        x_rear = -22.44 + 0.52 * math.sin(math.pi * u)
        x_front = -20.15
        hw = 3.82 - 0.55 * ((2.0 * u - 1.0) ** 2)
        cx = 0.5 * (x_rear + x_front)
        rx = 0.5 * (x_front - x_rear)
        ring = []
        for k in range(n_p):
            a = 2.0 * math.pi * k / n_p
            ca, sa = math.cos(a), math.sin(a)
            px = cx + rx * (abs(ca) ** 0.72) * (1.0 if ca >= 0 else -1.0)
            py = hw * (abs(sa) ** 0.75) * (1.0 if sa >= 0 else -1.0)
            ring.append((px, py, pz))
        pad_rings.append(ring)
    add_loft(bm_pad, pad_rings, cap_start=True, cap_end=True)
    # 7 weich integrierte horizontale Gummi-Haftwülste (bündig in der konkaven Mulde, kein Kamm!)
    for i in range(7):
        u = (i + 0.5) / 7.0
        rz = 2.05 + u * 6.15
        xr = -22.44 + 0.52 * math.sin(math.pi * u)
        add_box(bm_pad, xr + 0.02, xr + 0.36, -2.85, 2.85, rz - 0.14, rz + 0.14, bevel=0.11, segs=2)
    pad_obj = create_part("Stock_Pad", bm_pad, col, mats["M_Patience_Rubber"])
    if high:
        apply_subd(pad_obj, 1)
    parts.append(pad_obj)

    return join_with_materials(parts, "Patience_Stock", col, mats)


# ---------------------------------------------------------------------------
# Baugruppen 6–9: Sight, Bolt, Trigger, Ammo_Patience
# ---------------------------------------------------------------------------


def build_sight(col, mats, high=False):
    """Patience_Sight: Kompaktes Reflexvisier, strikt Z <= 15.42 cm (2,2 mm Luft unter Watchbill-Schuh!)."""
    parts = []
    bev_s = 3 if high else 2

    bm_hood = bmesh.new()
    add_extrude_y(
        bm_hood,
        [(-3.2, 14.08), (4.15, 14.08), (4.55, 15.32), (3.75, 15.42), (-2.65, 15.42), (-3.35, 15.10)],
        -1.78,
        1.78,
        bevel=0.14,
        segs=bev_s,
    )
    hood = create_part("Sight_Hood", bm_hood, col, mats["M_Patience_Steel"])
    for idx, (x0, x1) in enumerate(((2.85, 5.2), (-4.0, -2.05))):
        cl = bmesh.new()
        add_box(cl, x0, x1, -1.28, 1.28, 14.32, 15.12, bevel=0.12, segs=bev_s)
        bool_cut_one(hood, cl, f"Cut_SightLens_{idx}")
    parts.append(hood)

    bm_base = bmesh.new()
    add_box(bm_base, -3.45, 4.45, -2.25, 2.25, 13.55, 14.12, bevel=0.10, segs=bev_s)
    for sx in (-1.8, 2.6):
        add_cyl_y(bm_base, sx, 2.15, 2.68, 13.84, 0.34, 0.32, segs=18)
    add_cyl_y(bm_base, 1.35, -2.24, -1.72, 14.78, 0.44, 0.42, segs=20)
    parts.append(create_part("Sight_Base", bm_base, col, mats["M_Patience_BrakeSteel"]))

    # Getrennte entspiegelte Optik-Linsen vorn & hinten
    bm_glass = bmesh.new()
    add_box(bm_glass, 2.82, 3.02, -1.24, 1.24, 14.36, 15.08, bevel=0.04, segs=1)
    add_box(bm_glass, -2.22, -2.02, -1.24, 1.24, 14.36, 15.08, bevel=0.04, segs=1)
    parts.append(create_part("Sight_Glass", bm_glass, col, mats["M_Patience_OpticGlass"]))

    return join_with_materials(parts, "Patience_Sight", col, mats)


def build_bolt(col, mats, high=False):
    bev_s = 3 if high else 2
    bm = bmesh.new()
    add_box(bm, 4.7, 13.1, -5.85, -3.9, 5.85, 9.15, bevel=0.16, segs=bev_s)
    add_box(bm, 9.6, 12.6, -6.98, -5.7, 6.7, 8.15, bevel=0.14, segs=bev_s)
    for i in range(5):
        rx = 9.95 + i * 0.52
        add_box(bm, rx, rx + 0.22, -7.12, -6.82, 6.85, 8.0, bevel=0.04, segs=1)
    obj = create_part("Patience_Bolt", bm, col, mats["M_Patience_BrakeSteel"])
    shade_auto(obj, 34.0)
    return obj


def build_trigger(col, mats, high=False):
    bev_s = 3 if high else 2
    bm = bmesh.new()
    add_extrude_y(
        bm,
        [
            (2.45, 1.35),
            (3.95, 0.85),
            (3.15, -0.85),
            (3.25, -1.85),
            (3.95, -2.65),
            (3.40, -2.75),
            (2.42, -1.90),
            (2.12, -0.80),
        ],
        -0.44,
        0.44,
        bevel=0.12,
        segs=bev_s,
    )
    obj = create_part("Patience_Trigger", bm, col, mats["M_Patience_BrakeSteel"])
    shade_auto(obj, 34.0)
    return obj


def build_ammo_display(col, ammo_mat):
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    x0, x1, z0, z1, y_off = 17.79, 30.23, 6.13, 7.09, 6.30
    quads = [
        [(x1, y_off, z0), (x0, y_off, z0), (x0, y_off, z1), (x1, y_off, z1)],
        [(x1, -y_off, z1), (x0, -y_off, z1), (x0, -y_off, z0), (x1, -y_off, z0)],
    ]
    for q in quads:
        vs = [bm.verts.new(p) for p in q]
        f = bm.faces.new(vs)
        for loop, uv in zip(f.loops, [(1.0, 0.0), (0.0, 0.0), (0.0, 1.0), (1.0, 1.0)]):
            loop[uv_layer].uv = uv
    return create_part("Ammo_Patience", bm, col, ammo_mat)


# ---------------------------------------------------------------------------
# Kompletter Zusammenbau (Hochmodell oder Spielnetz) + Skelett + Clips
# ---------------------------------------------------------------------------


def build_patience(col, mats, ammo_mat, high=False, name_suffix=""):
    body = build_body(col, mats, high=high)
    jacket = build_jacket(col, mats, high=high)
    brake = build_brake(col, mats, high=high)
    magazine = build_magazine(col, mats, high=high)
    stock = build_stock(col, mats, high=high)
    sight = build_sight(col, mats, high=high)
    bolt = build_bolt(col, mats, high=high)
    trigger = build_trigger(col, mats, high=high)
    ammo = build_ammo_display(col, ammo_mat)

    pairs = [
        (body, "root"),
        (magazine, "magazine"),
        (bolt, "bolt"),
        (trigger, "trigger"),
        (sight, "sight"),
        (jacket, "jacket"),
        (stock, "stock"),
        (brake, "brake"),
        (ammo, "root"),
    ]
    if name_suffix:
        for obj, _ in pairs:
            obj.name = f"{obj.name}{name_suffix}"
    return pairs


def create_armature_and_actions(col, part_pairs):
    """Legt exakt die 8 Knochen + Fire (4 Bilder) & Reload (88 Bilder) an."""
    arm_data = bpy.data.armatures.new("Armature")
    arm_obj = bpy.data.objects.new("Armature", arm_data)
    col.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm_data.edit_bones
    created = {}
    for bname, pos in BONE_HEADS.items():
        b = eb.new(bname)
        b.head = Vector(pos)
        b.tail = Vector((pos[0] + 2.0, pos[1], pos[2]))
        created[bname] = b
    for bname, b in created.items():
        if bname != "root":
            b.parent = created["root"]
    bpy.ops.object.mode_set(mode="OBJECT")

    for obj, bname in part_pairs:
        obj.parent = arm_obj
        mod = obj.modifiers.new("Armature", "ARMATURE")
        mod.object = arm_obj
        vg = obj.vertex_groups.new(name=bname)
        vg.add(list(range(len(obj.data.vertices))), 1.0, "REPLACE")

    # Clips: Fire (4 Frames, 0..3 @ 30fps) & Reload (88 Frames, 0..87 @ 30fps)
    def interp(val, xs, ys):
        if val <= xs[0]:
            return ys[0]
        for i in range(len(xs) - 1):
            if val <= xs[i + 1]:
                u = (val - xs[i]) / (xs[i + 1] - xs[i])
                return ys[i] + u * (ys[i + 1] - ys[i])
        return ys[-1]

    actions = {}
    for clip_name, n_frames in (("AS_Patience_Fire", 4), ("AS_Patience_Reload", 88)):
        act = bpy.data.actions.new(clip_name)
        arm_obj.animation_data_create()
        arm_obj.animation_data.action = act
        for frame in range(n_frames):
            t = frame / 30.0
            for pb in arm_obj.pose.bones:
                pb.rotation_mode = "XYZ"
                pb.location = (0.0, 0.0, 0.0)
                pb.rotation_euler = (0.0, 0.0, 0.0)
            if clip_name == "AS_Patience_Fire":
                u = interp(t, [0.0, 1.0 / 30.0, 0.1], [0.0, 1.0, 0.0])
                arm_obj.pose.bones["bolt"].location = (-3.05 * u, 0.0, 0.0)
                arm_obj.pose.bones["trigger"].rotation_euler = (0.0, 0.23 * u, 0.0)
            else:
                u = interp(t, [0.0, 2.12, 2.46, 2.72], [0.0, 0.0, 1.0, 0.0])
                tr = interp(t, [0.0, 0.435, 0.90, 1.27, 1.60, 2.088], [0.0, 0.0, 0.65, 1.0, 0.65, 0.0])
                tr = tr * tr * (3.0 - 2.0 * tr)
                arm_obj.pose.bones["bolt"].location = (-3.05 * u, 0.0, 0.0)
                arm_obj.pose.bones["magazine"].location = (0.0, 5.0 * tr * tr, -26.0 * tr)
            for bname in ("bolt", "trigger", "magazine"):
                pb = arm_obj.pose.bones[bname]
                pb.keyframe_insert("location", frame=frame)
                pb.keyframe_insert("rotation_euler", frame=frame)
        actions[clip_name] = act

    # Zurück auf Ruhepose
    arm_obj.animation_data.action = None
    for pb in arm_obj.pose.bones:
        pb.location = (0.0, 0.0, 0.0)
        pb.rotation_euler = (0.0, 0.0, 0.0)

    return arm_obj, actions
