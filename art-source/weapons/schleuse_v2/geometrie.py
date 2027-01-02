"""Parametrischer Hoch- und Spielmodell-Generator für Schrotflinte („04 Schleuse“ / „Door Opener“).

Erzeugt wahlweise:
  - detail="high": Hochmodell mit feinen Fasen, Sub-D-Hitzeschild, echten Torx-/Innensechskant-
    Senkschrauben, gerändelter Rohrkappe, Gummigriff-Texturierung, Kult-Siegel-Medaillon,
    geschlossener gefaster Magazinwanne mit Ladeklappen-Zunge, Auszieherkralle & Kammer-Innenleben.
  - detail="game": Spielmodell (Ziel 50.000–80.000 Dreiecke) mit identischer Silhouette,
    sauberer Quad-Topologie am Hitzeschild, 8 exakten Knochen, 13 Sockets, 8 Werkstoffplätzen
    und kollisionsfreiem Repetierweg (0 bis -3,35 cm) inkl. -10 cm Greifzone.

Koordinatensystem (Blender cm): +X vorn, +Y links, +Z oben, Ursprung Grip_R = (0, 0, 0).
"""

from __future__ import annotations

import math
from typing import Iterable

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

PUMP_TRAVEL_CM = 3.35

# Material-Slot-Indizes (streng getrennt je Werkstoff, keine geteilten Oberflächen)
MAT_STEEL_DARK = 0
MAT_STEEL_RAW = 1
MAT_PLATE_IVORY = 2
MAT_POLYMER = 3
MAT_RUBBER = 4
MAT_BRASS = 5
MAT_SHELL_RED = 6
MAT_AMMO = 7

MATERIAL_NAMES = [
    "M_Schleuse_SteelDark",
    "M_Schleuse_SteelRaw",
    "M_Schleuse_PlateIvory",
    "M_Schleuse_Polymer",
    "M_Schleuse_Rubber",
    "M_Schleuse_Brass",
    "M_Schleuse_ShellRed",
    "M_Ammo_Schleuse",
]

# Exakte 8 Knochen (Blender cm) aus Schleuse.json / schleuse.py
BONE_HEADS = {
    "root": (0.0, 0.0, 0.0),
    "magazine": (10.04, 0.0, -0.55),
    "bolt": (25.0, 0.0, 1.3),
    "trigger": (3.1, 0.0, 0.8),
    "sight": (2.65, 0.0, 9.92),
    "loops": (-18.0, 0.0, 4.0),
    "stock": (-9.0, 0.0, 4.4),
    "bells": (42.0, 0.0, 5.88),
}

MESH_TO_BONE = {
    "Schleuse_Body": "root",
    "Schleuse_Bolt": "bolt",
    "Schleuse_Trigger": "trigger",
    "Schleuse_Magazine": "magazine",
    "Schleuse_Loops": "loops",
    "Schleuse_Sight": "sight",
    "Schleuse_Stock": "stock",
    "Schleuse_Bells": "bells",
    "Ammo_Schleuse": "root",
}

# Exakte 13 Sockets (Blender cm; Y_UE = -Y_Blender)
SOCKETS_BLENDER = {
    "Grip_R": ("root", (0.0, 0.0, 0.0)),
    "Foregrip_L": ("bolt", (26.25, -2.44, -2.02)),
    "Stock": ("root", (-33.54, 2.38, -4.25)),
    "Muzzle": ("bells", (51.0, 0.0, 5.88)),
    "Muzzle_L": ("bells", (51.0, 2.44, 5.88)),
    "Muzzle_R": ("bells", (51.0, -2.44, 5.88)),
    "Eject": ("root", (10.0, -4.45, 6.51)),
    "Sight": ("root", (2.65, 0.0, 9.92)),
    "Magazine": ("magazine", (10.04, 2.84, -0.83)),
    "MagTarget": ("root", (10.04, 0.0, -2.66)),
    "Charm": ("stock", (-28.13, 3.18, -1.34)),
    "Seal": ("root", (8.3, 4.45, 6.25)),
    "ShellLoop": ("stock", (-18.5, 2.75, 4.0)),
}

PICKUP_MIN_UE = Vector((-34.68406, -6.2745, -12.20))
PICKUP_MAX_UE = Vector((52.00, 6.2745, 12.06))


def ensure_materials() -> list[bpy.types.Material]:
    mats = []
    for name in MATERIAL_NAMES:
        m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
        mats.append(m)
    return mats


def _tag_mat(bm: bmesh.types.BMesh, mat_idx: int) -> None:
    for f in bm.faces:
        f.material_index = mat_idx


def _make_obj(name: str, bm: bmesh.types.BMesh, col: bpy.types.Collection, mat_idx: int = 0) -> bpy.types.Object:
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    _tag_mat(bm, mat_idx)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    mats = ensure_materials()
    for m in mats:
        mesh.materials.append(m)
    obj = bpy.data.objects.new(name, mesh)
    col.objects.link(obj)
    return obj


def _apply_modifiers(obj: bpy.types.Object) -> None:
    deps = bpy.context.evaluated_depsgraph_get()
    ev = obj.evaluated_get(deps)
    new_me = bpy.data.meshes.new_from_object(ev)
    old_me = obj.data
    obj.modifiers.clear()
    obj.data = new_me
    if old_me.users == 0:
        bpy.data.meshes.remove(old_me)


def _bevel(obj: bpy.types.Object, width: float, segs: int = 2, angle_deg: float = 28.0) -> bpy.types.Object:
    if width <= 0 or segs <= 0:
        return obj
    mod = obj.modifiers.new("Bevel", "BEVEL")
    mod.width = width
    mod.segments = segs
    mod.limit_method = "ANGLE"
    mod.angle_limit = math.radians(angle_deg)
    mod.miter_outer = "MITER_ARC"
    _apply_modifiers(obj)
    return obj


def _subsurf(obj: bpy.types.Object, levels: int) -> bpy.types.Object:
    if levels <= 0:
        return obj
    mod = obj.modifiers.new("Subd", "SUBSURF")
    mod.levels = levels
    mod.render_levels = levels
    _apply_modifiers(obj)
    return obj


def _bool_cut(target: bpy.types.Object, cutter: bpy.types.Object) -> None:
    mod = target.modifiers.new("Cut", "BOOLEAN")
    mod.operation = "DIFFERENCE"
    mod.solver = "EXACT"
    mod.object = cutter
    _apply_modifiers(target)
    me = cutter.data
    bpy.data.objects.remove(cutter, do_unlink=True)
    if me.users == 0:
        bpy.data.meshes.remove(me)


def _set_smooth(obj: bpy.types.Object, angle_deg: float = 34.0) -> None:
    me = obj.data
    me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
    bm = bmesh.new()
    bm.from_mesh(me)
    thresh = math.radians(angle_deg)
    for e in bm.edges:
        if len(e.link_faces) == 2:
            e.smooth = e.calc_face_angle(0.0) < thresh
        else:
            e.smooth = False
    bm.to_mesh(me)
    bm.free()
    me.update()
    # Face-Area Weighted Normals halten plane Panzerplatten/Fasen exakt eben (kein Schräg-Schattieren oder schiefe Bake-Strahlen!)
    try:
        mod = obj.modifiers.new("WeightedNormal", "WEIGHTED_NORMAL")
        mod.mode = "FACE_AREA"
        mod.weight = 50
        mod.keep_sharp = True
        _apply_modifiers(obj)
    except Exception:
        pass


def _tag_bake_group(objs: bpy.types.Object | Iterable[bpy.types.Object], grp_id: int) -> None:
    """Weist einem oder mehreren Teilobjekten eine eindeutige Bake-Gruppe zu (verhindert Übersprechen/Doppelbilder!)."""
    if isinstance(objs, bpy.types.Object):
        objs = [objs]
    for o in objs:
        o["bake_grp"] = int(grp_id)


def _box(
    name: str,
    x0: float,
    x1: float,
    y0: float,
    y1: float,
    z0: float,
    z1: float,
    col: bpy.types.Collection,
    mat_idx: int,
    bevel: float = 0.07,
    seg: int = 2,
) -> bpy.types.Object:
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(x1 - x0, y1 - y0, z1 - z0), verts=bm.verts)
    bmesh.ops.translate(bm, vec=((x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5), verts=bm.verts)
    obj = _make_obj(name, bm, col, mat_idx)
    if bevel > 0:
        _bevel(obj, bevel, seg)
    return obj


def _prism_xz(
    name: str,
    pts_xz: list[tuple[float, float]],
    y0: float,
    y1: float,
    col: bpy.types.Collection,
    mat_idx: int,
    bevel: float = 0.08,
    seg: int = 2,
) -> bpy.types.Object:
    bm = bmesh.new()
    front = [bm.verts.new((x, y0, z)) for x, z in pts_xz]
    back = [bm.verts.new((x, y1, z)) for x, z in pts_xz]
    bm.faces.new(front)
    bm.faces.new(list(reversed(back)))
    n = len(pts_xz)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new([front[i], front[j], back[j], back[i]])
    obj = _make_obj(name, bm, col, mat_idx)
    if bevel > 0:
        _bevel(obj, bevel, seg)
    return obj


def _cyl_x(
    name: str,
    x0: float,
    x1: float,
    cy: float,
    cz: float,
    r0: float,
    r1: float | None,
    col: bpy.types.Collection,
    mat_idx: int,
    segs: int = 36,
    bevel: float = 0.04,
    bseg: int = 2,
) -> bpy.types.Object:
    if r1 is None:
        r1 = r0
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r0, radius2=r1, depth=x1 - x0
    )
    bmesh.ops.transform(bm, matrix=Matrix.Rotation(math.pi * 0.5, 4, "Y"), verts=bm.verts)
    bmesh.ops.translate(bm, vec=((x0 + x1) * 0.5, cy, cz), verts=bm.verts)
    obj = _make_obj(name, bm, col, mat_idx)
    if bevel > 0:
        _bevel(obj, bevel, bseg)
    return obj


def _cyl_y(
    name: str,
    cx: float,
    y0: float,
    y1: float,
    cz: float,
    r0: float,
    r1: float | None,
    col: bpy.types.Collection,
    mat_idx: int,
    segs: int = 24,
    bevel: float = 0.025,
    bseg: int = 2,
) -> bpy.types.Object:
    if r1 is None:
        r1 = r0
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r0, radius2=r1, depth=y1 - y0
    )
    bmesh.ops.transform(bm, matrix=Matrix.Rotation(-math.pi * 0.5, 4, "X"), verts=bm.verts)
    bmesh.ops.translate(bm, vec=(cx, (y0 + y1) * 0.5, cz), verts=bm.verts)
    obj = _make_obj(name, bm, col, mat_idx)
    if bevel > 0:
        _bevel(obj, bevel, bseg)
    return obj


def _loft_x(
    name: str,
    stations: list[tuple[float, list[tuple[float, float]]]],
    col: bpy.types.Collection,
    mat_idx: int,
    bevel: float = 0.08,
    seg: int = 2,
) -> bpy.types.Object:
    bm = bmesh.new()
    rings = [[bm.verts.new((x, y, z)) for y, z in prof] for x, prof in stations]
    for r0, r1 in zip(rings, rings[1:]):
        n = len(r0)
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([r0[i], r1[i], r1[j], r0[j]])
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    obj = _make_obj(name, bm, col, mat_idx)
    if bevel > 0:
        _bevel(obj, bevel, seg)
    return obj


def _loft_z(
    name: str,
    stations: list[tuple[float, list[tuple[float, float]]]],
    col: bpy.types.Collection,
    mat_idx: int,
    bevel: float = 0.0,
    seg: int = 1,
) -> bpy.types.Object:
    bm = bmesh.new()
    rings = [[bm.verts.new((x, y, z)) for x, y in prof] for z, prof in stations]
    for r0, r1 in zip(rings, rings[1:]):
        n = len(r0)
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([r0[i], r0[j], r1[j], r1[i]])
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    obj = _make_obj(name, bm, col, mat_idx)
    if bevel > 0:
        _bevel(obj, bevel, seg)
    return obj


def _torx_bolt_y(
    name: str,
    cx: float,
    y_surface: float,
    side: int,
    cz: float,
    radius: float,
    col: bpy.types.Collection,
    mat_idx: int,
    high: bool,
) -> bpy.types.Object:
    """Echte Senk-/Zylinderkopfschraube mit tiefem Innensechskant-/Torx-Antrieb (kein glatter Stift)."""
    bm = bmesh.new()
    n_outer = 24 if high else 14
    n_inner = 12 if high else 6  # 6-lobe Torx in High, Hex in Game
    depth_in = 0.16 * side
    head_h = 0.095 * side
    sink_h = 0.025 * side
    r_collar = radius * 1.18
    r_head = radius * 0.94
    r_drive = radius * 0.50

    def ring(y_val: float, r_base: float, n: int, star: float = 0.0) -> list[bmesh.types.BMVert]:
        verts = []
        for i in range(n):
            ang = i * math.tau / n
            r = r_base * (1.0 + star * math.cos(6.0 * ang)) if star > 0 else r_base
            verts.append(bm.verts.new((cx + math.cos(ang) * r, y_val, cz + math.sin(ang) * r)))
        return verts

    # Äußerer Senkring (Fase ins Blech)
    r0 = ring(y_surface - depth_in, r_collar, n_outer)
    r1 = ring(y_surface + sink_h, r_collar, n_outer)
    r2 = ring(y_surface + head_h * 0.65, r_head, n_outer)
    r3 = ring(y_surface + head_h, r_head * 0.88, n_outer)
    # Übergang auf Antriebs-Profil (n_outer -> n_inner über Brückenring)
    r4 = ring(y_surface + head_h, r_drive, n_outer, star=0.14 if high else 0.0)
    r5 = ring(y_surface - 0.03 * side, r_drive * 0.92, n_outer, star=0.14 if high else 0.0)

    rings = [r0, r1, r2, r3, r4, r5]
    for a, b in zip(rings, rings[1:]):
        for i in range(n_outer):
            j = (i + 1) % n_outer
            face = [a[i], a[j], b[j], b[i]] if side > 0 else [a[i], b[i], b[j], a[j]]
            bm.faces.new(face)
    bm.faces.new(list(reversed(r0)) if side > 0 else r0)
    bm.faces.new(r5 if side > 0 else list(reversed(r5)))
    return _make_obj(name, bm, col, mat_idx)


def _dowel_pin_y(
    name: str,
    cx: float,
    y_surface: float,
    side: int,
    cz: float,
    radius: float,
    col: bpy.types.Collection,
    mat_idx: int,
    high: bool,
) -> bpy.types.Object:
    """Bündiger gehärteter Stahl-Passstift mit gefaster Stirnfläche und leichter Körnermulde."""
    bm = bmesh.new()
    n = 20 if high else 12
    r_hole = radius * 1.12
    r_pin = radius * 0.96
    r_dimp = radius * 0.36

    def ring(yv: float, r: float) -> list[bmesh.types.BMVert]:
        return [bm.verts.new((cx + math.cos(i * math.tau / n) * r, yv, cz + math.sin(i * math.tau / n) * r)) for i in range(n)]

    r0 = ring(y_surface - 0.14 * side, r_hole)
    r1 = ring(y_surface - 0.01 * side, r_hole)
    r2 = ring(y_surface + 0.025 * side, r_pin)
    r3 = ring(y_surface + 0.035 * side, r_pin * 0.80)
    r4 = ring(y_surface + 0.035 * side, r_dimp)
    r5 = ring(y_surface - 0.015 * side, r_dimp * 0.5)
    rings = [r0, r1, r2, r3, r4, r5]
    for a, b in zip(rings, rings[1:]):
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([a[i], a[j], b[j], b[i]] if side > 0 else [a[i], b[i], b[j], a[j]])
    bm.faces.new(list(reversed(r0)) if side > 0 else r0)
    bm.faces.new(r5 if side > 0 else list(reversed(r5)))
    return _make_obj(name, bm, col, mat_idx)


def _weld_seam(
    name: str,
    p0: tuple[float, float, float],
    p1: tuple[float, float, float],
    radius: float,
    col: bpy.types.Collection,
    mat_idx: int,
    high: bool,
) -> list[bpy.types.Object]:
    """Funktionale Schweißnaht aus geschuppten Raupengliedern entlang einer Verbindungsfuge."""
    v0, v1 = Vector(p0), Vector(p1)
    dist = (v1 - v0).length
    count = max(6, int(dist / (radius * (0.95 if high else 1.45))))
    segs = 14 if high else 10
    lobes: list[bpy.types.Object] = []
    direction = (v1 - v0).normalized()
    rot = direction.to_track_quat("Z", "X").to_matrix().to_4x4()
    for i in range(count):
        t = i / max(1, count - 1)
        pos = v0.lerp(v1, t)
        # Leichte organische Variation der Schuppung (wie echte WIG-Schweißraupe)
        r_var = radius * (0.92 + 0.14 * math.sin(i * 1.9))
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=max(6, segs // 2), radius=r_var)
        bmesh.ops.scale(bm, vec=(1.15, 0.88, 1.28), verts=bm.verts)
        bmesh.ops.transform(bm, matrix=rot, verts=bm.verts)
        bmesh.ops.translate(bm, vec=pos, verts=bm.verts)
        lobes.append(_make_obj(f"{name}_{i}", bm, col, mat_idx))
    return lobes


def _join(name: str, objs: list[bpy.types.Object], col: bpy.types.Collection) -> bpy.types.Object:
    bm = bmesh.new()
    for o in objs:
        me = o.data
        tbm = bmesh.new()
        tbm.from_mesh(me)
        tbm.transform(o.matrix_world)
        vmap = [bm.verts.new(v.co) for v in tbm.verts]
        for f in tbm.faces:
            try:
                nf = bm.faces.new([vmap[v.index] for v in f.verts])
                nf.material_index = f.material_index
            except ValueError:
                pass
        tbm.free()
        bpy.data.objects.remove(o, do_unlink=True)
        if me.users == 0:
            bpy.data.meshes.remove(me)
    out = _make_obj(name, bm, col, 0)
    # _make_obj überschreibt material_index – daher direkt aus bmesh behalten:
    return out


def join_preserving_materials(name: str, objs: list[bpy.types.Object], col: bpy.types.Collection) -> bpy.types.Object:
    bm = bmesh.new()
    grp_layer = bm.faces.layers.int.new("bake_grp")
    for o in objs:
        grp_val = int(o.get("bake_grp", 0))
        me = o.data
        tbm = bmesh.new()
        tbm.from_mesh(me)
        tbm.transform(o.matrix_world)
        vmap = [bm.verts.new(v.co) for v in tbm.verts]
        for f in tbm.faces:
            try:
                nf = bm.faces.new([vmap[v.index] for v in f.verts])
                nf.material_index = f.material_index
                nf[grp_layer] = grp_val
            except ValueError:
                pass
        tbm.free()
        bpy.data.objects.remove(o, do_unlink=True)
        if me.users == 0:
            bpy.data.meshes.remove(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for m in ensure_materials():
        mesh.materials.append(m)
    out = bpy.data.objects.new(name, mesh)
    col.objects.link(out)
    _set_smooth(out, 34.0)
    return out


def _rounded_rect_yz(hw: float, z0: float, z1: float, ch_top: float, ch_bot: float) -> list[tuple[float, float]]:
    return [
        (-hw + ch_bot, z0),
        (hw - ch_bot, z0),
        (hw, z0 + ch_bot),
        (hw, z1 - ch_top),
        (hw - ch_top, z1),
        (-hw + ch_top, z1),
        (-hw, z1 - ch_top),
        (-hw, z0 + ch_bot),
    ]


def _smooth_oval_xy(cx: float, rx_front: float, rx_back: float, ry: float, n: int = 24, palm_bulge: float = 0.0) -> list[tuple[float, float]]:
    """Ergonomisches Griff-Querschnittsprofil (abgerundeter ovaler Querschnitt mit Handballen-Wölbung)."""
    pts = []
    for i in range(n):
        ang = i * math.tau / n
        ca, sa = math.cos(ang), math.sin(ang)
        rx = rx_front if ca >= 0 else rx_back
        # Leicht abgeflachte Seiten für natürlichen Griff
        sy = math.copysign(abs(sa) ** 0.88, sa) * ry
        sx = ca * rx - (palm_bulge * (max(0.0, -ca) ** 2))
        pts.append((cx + sx, sy))
    return pts


def _build_quad_heat_shield(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    """100 % saubere Quad-/Sub-D-Topologie für den gelochten Hitzeschild (KEINE Booleans, KEINE N-Gons!)
    mit gebördelten unteren Schildrändern (rolled edges) und 7×4 echten gelochten Kühlschlitzen."""
    # Parameterisierte U-Wölbung über beiden Zwillingsläufen (Y = ±2.44, Z = 5.88, R_barrel = 1.88 -> Luftspalt!)
    # Profil-Punkte (y, z) von links-unten gebördelt über oben nach rechts-unten gebördelt:
    half_profile = [
        # Gebördelter unterer Rand links (eingerolltes Stahlblech!)
        (4.24, 5.26),  # 0: innere Bördelkante
        (4.52, 5.28),  # 1: unterer Bördelwulst
        (4.64, 5.56),  # 2: äußerer Bördelrücken
        (4.52, 5.92),  # 3: untere Seitenwand vor Schlitz
        (4.46, 6.22),  # 4: Seiten-Schlitz Unterkante
        (4.36, 7.06),  # 5: Seiten-Schlitz Oberkante
        (4.18, 7.46),  # 6: obere Schulter
        (3.66, 7.98),  # 7: Dach-Schlitz Außenkante
        (2.85, 8.26),  # 8: Dach-Schlitz Mitte-außen
        (1.62, 8.38),  # 9: Dach-Schlitz Innenkante
        (0.95, 8.42),  # 10: zentraler Stegrand links
    ]
    # Spiegelung für rechte Seite (ohne Duplikat an Mitte)
    right_profile = [(-y, z) for y, z in reversed(half_profile)]
    prof = half_profile + right_profile
    n_u = len(prof)  # 22 Punkte -> 21 Quad-Streifen quer über den Bogen!

    # Längs-Stationen X: 7 Schlitze mit sauberem Rahmensteg (17.75 .. 37.65 cm)
    xs = [17.75, 18.05, 18.85]
    slot_x_indices: set[int] = set()
    for i in range(7):
        s0 = 19.15 + i * 2.55
        s1 = s0 + 1.50
        # Extra Stütz-Loops vor/nach jedem Schlitz für knackscharfe Sub-D-Kanten
        xs.extend([s0, s0 + 0.14, s1 - 0.14, s1])
        # Die mittleren 3 Streifen (idx of s0..s1) bilden das geöffnete Langloch!
        base = len(xs) - 4
        slot_x_indices.update({base, base + 1, base + 2})
        if i < 6:
            xs.append(s1 + 0.28)
    xs.extend([36.95, 37.45, 37.65])
    n_x = len(xs)

    # Welche U-Streifen sind Schlitze?
    # Links Seite: Strip 4 (zwischen idx 4 und 5)
    # Links Dach: Strip 7 & 8 (zwischen idx 7..9)
    # Rechts Dach: gespiegelt idx (21-9..21-7) -> Strip 12 & 13
    # Rechts Seite: gespiegelt Strip 16 (zwischen idx 16 und 17)
    slot_u_strips = {4, 7, 8, 12, 13, 16}

    bm = bmesh.new()
    grid: list[list[bmesh.types.BMVert]] = []
    for x in xs:
        row = []
        # Leichte Verjüngung vorn (0.04 cm)
        t = (x - xs[0]) / (xs[-1] - xs[0])
        scale_y = 1.0 - 0.012 * t
        for y, z in prof:
            row.append(bm.verts.new((x, y * scale_y, z)))
        grid.append(row)

    for ix in range(n_x - 1):
        for iu in range(n_u - 1):
            if ix in slot_x_indices and iu in slot_u_strips:
                continue  # Echtes gestanztes Quad-Langloch!
            bm.faces.new([grid[ix][iu], grid[ix + 1][iu], grid[ix + 1][iu + 1], grid[ix][iu + 1]])

    obj = _make_obj("heat_shield_quad", bm, col, MAT_STEEL_DARK)
    # Echte Blech-Wandstärke (0.20 cm) + sauberes Sub-D (High: Level 2, Game: Level 1)
    sol = obj.modifiers.new("Solidify", "SOLIDIFY")
    sol.thickness = 0.20
    sol.offset = -1.0  # nach innen, sodass Außenmaße exakt bleiben
    sol.use_even_offset = True
    sol.use_rim = True
    _apply_modifiers(obj)
    _bevel(obj, 0.035, 2 if high else 1, angle_deg=32.0)
    if high:
        _subsurf(obj, 1)
    return obj


def _build_kult_siegel(col: bpy.types.Collection, high: bool) -> list[bpy.types.Object]:
    """Plastisch eingelassenes Kult-Siegel / Medaillon auf der linken Gehäuseplatte
    (X = -0.35, Y = +4.45, Z = 5.30), angelehnt an schrotflinte.webp."""
    parts: list[bpy.types.Object] = []
    cx, cy, cz = -0.35, 4.45, 5.30
    segs = 40 if high else 28

    # Äußerer abgeschrägter Keramik-/Stahl-Rahmenring (M_Schleuse_PlateIvory)
    outer_ring = _cyl_y("siegel_outer", cx, cy - 0.14, cy + 0.18, cz, 2.24, 2.10, col, MAT_PLATE_IVORY, segs=segs, bevel=0.04)
    inner_cut = _cyl_y("siegel_cut", cx, cy - 0.05, cy + 0.35, cz, 1.84, 1.92, col, MAT_STEEL_DARK, segs=segs, bevel=0.0)
    _bool_cut(outer_ring, inner_cut)
    parts.append(outer_ring)

    # Vertiefte dunkle Stahl-Schale im Medaillon
    parts.append(_cyl_y("siegel_dish", cx, cy - 0.18, cy + 0.02, cz, 1.90, 1.90, col, MAT_STEEL_DARK, segs=segs, bevel=0.02))

    # Gealterter Messing-Innenring (M_Schleuse_Brass)
    brass_ring = _cyl_y("siegel_brass_ring", cx, cy - 0.02, cy + 0.14, cz, 1.72, 1.66, col, MAT_BRASS, segs=segs, bevel=0.025)
    brass_hole = _cyl_y("siegel_brass_hole", cx, cy - 0.10, cy + 0.25, cz, 1.42, 1.42, col, MAT_BRASS, segs=segs, bevel=0.0)
    _bool_cut(brass_ring, brass_hole)
    parts.append(brass_ring)

    # Plastisch erhabenes gespaltenes Tor-/Pfeil-Emblem (Original-Motiv aus schrotflinte.webp, 3D-Relief!)
    # Zwei parallele aufsteigende Säulen + abgewinkelte Pfeilflügel nach oben
    left_arm = _prism_xz(
        "siegel_emblem_l",
        [
            (cx - 0.42, cz - 1.02),
            (cx - 0.13, cz - 1.02),
            (cx - 0.13, cz + 0.98),
            (cx - 0.42, cz + 0.80),
            (cx - 1.02, cz + 0.18),
            (cx - 0.84, cz - 0.04),
            (cx - 0.42, cz + 0.36),
        ],
        cy - 0.02,
        cy + 0.20,
        col,
        MAT_BRASS,
        bevel=0.035,
        seg=2 if high else 1,
    )
    right_arm = _prism_xz(
        "siegel_emblem_r",
        [
            (cx + 0.13, cz - 1.02),
            (cx + 0.42, cz - 1.02),
            (cx + 0.42, cz + 0.36),
            (cx + 0.84, cz - 0.04),
            (cx + 1.02, cz + 0.18),
            (cx + 0.42, cz + 0.80),
            (cx + 0.13, cz + 0.98),
        ],
        cy - 0.02,
        cy + 0.20,
        col,
        MAT_BRASS,
        bevel=0.035,
        seg=2 if high else 1,
    )
    parts.extend([left_arm, right_arm])
    # 4 kleine Messing-Fixierstifte im Außenring (eigene Schrauben-Bake-Gruppe 2!)
    _tag_bake_group(parts, 3)
    for k in range(4):
        ang = k * math.pi * 0.5 + math.pi * 0.25
        px = cx + math.cos(ang) * 2.00
        pz = cz + math.sin(ang) * 2.00
        pin_obj = _torx_bolt_y(f"siegel_pin_{k}", px, cy + 0.11, 1, pz, 0.15, col, MAT_BRASS, high)
        _tag_bake_group(pin_obj, 2)
        parts.append(pin_obj)
    return parts


def _build_ergo_pistol_grip(col: bpy.types.Collection, high: bool) -> list[bpy.types.Object]:
    """Ergonomisch konturierter Gefechts-Pistolengriff (gerundeter Griffrücken, Fingerkonturen,
    sanfter Übergang zum Systemkasten, eingelassene Gummierung, integrierter Griffboden)."""
    parts: list[bpy.types.Object] = []
    n_ring = 32 if high else 20

    # 12 Z-Stationen von Z = -10.40 bis Z = +1.35 (sanfte Kurve + Handballen + Fingermulden!)
    # (z, cx, rx_front, rx_back, ry, palm_bulge)
    grip_spec = [
        (-10.45, -4.45, 2.72, 2.82, 1.72, 0.00),
        (-9.60, -4.32, 2.60, 2.76, 1.66, 0.04),
        (-8.40, -4.08, 2.52, 2.74, 1.68, 0.12),
        (-7.10, -3.76, 2.60, 2.82, 1.74, 0.22),  # Handballen-Wölbung + Finger-Rippe
        (-5.85, -3.48, 2.48, 2.85, 1.76, 0.28),
        (-4.60, -3.15, 2.58, 2.82, 1.74, 0.24),  # Mittelfinger-Kontur
        (-3.40, -2.85, 2.46, 2.76, 1.70, 0.14),
        (-2.25, -2.62, 2.68, 2.68, 1.64, 0.04),  # Daumenmulde (verjüngt!)
        (-1.15, -2.60, 2.88, 2.88, 1.62, 0.00),  # Griffhals
        (-0.20, -2.65, 3.08, 3.12, 1.74, 0.00),  # Sanfter Übergang zum Systemkasten
        (0.55, -2.60, 3.25, 3.25, 1.98, 0.00),   # Auslaufende Tang-Flanke
        (1.30, -2.50, 3.35, 3.20, 2.25, 0.00),
    ]
    stations = [
        (z, _smooth_oval_xy(cx, rxf, rxb, ry, n=n_ring, palm_bulge=pb))
        for z, cx, rxf, rxb, ry, pb in grip_spec
    ]
    grip_core = _loft_z("pistol_grip_core", stations, col, MAT_POLYMER, bevel=0.0)
    parts.append(grip_core)

    # Integrierter abgeschrägter Griffabschluss (Z = -11.12..-10.22, KEIN aufgeklebtes Brett!)
    heel_stations = [
        (-11.12, _smooth_oval_xy(-4.52, 2.95, 2.98, 1.82, n=n_ring)),
        (-10.88, _smooth_oval_xy(-4.50, 3.04, 3.06, 1.88, n=n_ring)),
        (-10.50, _smooth_oval_xy(-4.46, 2.86, 2.92, 1.78, n=n_ring)),
        (-10.20, _smooth_oval_xy(-4.42, 2.66, 2.74, 1.66, n=n_ring)),
    ]
    parts.append(_loft_z("grip_heel_ergo", heel_stations, col, MAT_STEEL_DARK, bevel=0.0))

    # Gummierte anatomische Griff-Einlagen (M_Schleuse_Rubber) mit feiner geometrischer Rauten-/Noppenstruktur!
    # Folgen exakt der Griffkrümmung entlang der Flanken + Griffrücken
    panel_spec = [
        (-9.45, -4.30, 2.02, 2.35, 1.76, 0.06),
        (-7.60, -3.90, 1.98, 2.44, 1.83, 0.22),
        (-5.60, -3.42, 1.96, 2.52, 1.87, 0.30),
        (-3.60, -2.92, 1.92, 2.40, 1.80, 0.16),
        (-1.85, -2.62, 1.75, 2.18, 1.70, 0.02),
    ]
    rub_stations = [
        (z, _smooth_oval_xy(cx, rxf, rxb, ry, n=n_ring, palm_bulge=pb))
        for z, cx, rxf, rxb, ry, pb in panel_spec
    ]
    rubber_wrap = _loft_z("grip_rubber_wrap", rub_stations, col, MAT_RUBBER, bevel=0.0)
    # Vorn etwas zurückschneiden, damit Polymer-Fingermulden klar hervortreten
    front_clear = _box("grip_front_cut", -1.45, 1.50, -2.4, 2.4, -9.8, -1.5, col, MAT_POLYMER, bevel=0.0)
    _bool_cut(rubber_wrap, front_clear)
    parts.append(rubber_wrap)

    # Geometrische feine Anti-Rutsch-Struktur am Gummigriff (High: feine dezente 0.025 cm Noppen für sauberen Bake;
    # Game: glatte konturierte Gummischale, die die Noppen sauber über die Normalenkarte trägt – keine Block-Artefakte!)
    if high:
        for row in range(14):
            z_r = -9.15 + row * 0.52
            t = row / 13.0
            cx_r = -4.22 + t * 1.48
            for side in (-1, 1):
                for col_i in range(5):
                    ox = cx_r - 1.45 + col_i * 0.58 + (0.28 if row % 2 else 0.0)
                    y_s = side * (1.76 + 0.09 * math.sin(t * math.pi))
                    parts.append(
                        _box(
                            f"grip_stud_{side}_{row}_{col_i}",
                            ox - 0.14,
                            ox + 0.14,
                            y_s - 0.03,
                            y_s + 0.03,
                            z_r - 0.12,
                            z_r + 0.12,
                            col,
                            MAT_RUBBER,
                            bevel=0.02,
                            seg=1,
                        )
                    )

    # 2 echte Torx-Griffschalen-Schrauben je Seite (Bake-Gruppe 2, getrennt vom Griff Gruppe 5!)
    _tag_bake_group(parts, 5)
    for side in (-1, 1):
        for gx, gz in [(-3.05, -2.55), (-4.15, -8.55)]:
            gb = _torx_bolt_y(f"grip_bolt_{side}_{gz}", gx, side * 1.80, side, gz, 0.23, col, MAT_STEEL_DARK, high)
            _tag_bake_group(gb, 2)
            parts.append(gb)

    return parts


def build_body(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    parts: list[bpy.types.Object] = []
    segs_cyl = 48 if high else 32
    bseg = 3 if high else 2

    # 1. Systemkasten-Grundkörper (M_Schleuse_SteelDark)
    upper_rec = _loft_x(
        "rec_upper",
        [
            (-9.0, _rounded_rect_yz(3.22, 3.60, 8.68, 0.72, 0.35)),
            (-6.5, _rounded_rect_yz(3.75, 3.55, 9.15, 0.85, 0.35)),
            (13.2, _rounded_rect_yz(3.85, 3.55, 9.15, 0.85, 0.35)),
            (16.2, _rounded_rect_yz(3.70, 3.70, 8.75, 0.80, 0.40)),
        ],
        col,
        MAT_STEEL_DARK,
        bevel=0.10,
        seg=bseg,
    )
    lower_rec = _loft_x(
        "rec_lower",
        [
            (-8.8, _rounded_rect_yz(2.88, 0.75, 4.10, 0.20, 0.55)),
            (-5.0, _rounded_rect_yz(3.55, -0.35, 4.10, 0.20, 0.65)),
            (11.75, _rounded_rect_yz(3.55, -0.35, 4.10, 0.20, 0.65)),
            (11.95, _rounded_rect_yz(3.20, 0.35, 4.10, 0.20, 0.50)),
        ],
        col,
        MAT_STEEL_DARK,
        bevel=0.09,
        seg=bseg,
    )

    # Echte tiefe Auswurffenster-Tasche rechts + interner Rücklaufkanal für Verschlussblock
    eject_cut = _box("eject_cut", 4.60, 12.90, -4.95, -1.55, 5.26, 7.78, col, MAT_STEEL_DARK, bevel=0.22, seg=3)
    _bool_cut(upper_rec, eject_cut)
    bolt_pocket = _box("bolt_pocket", 2.00, 12.90, -3.66, -1.55, 5.26, 7.78, col, MAT_STEEL_DARK, bevel=0.06, seg=1)
    _bool_cut(upper_rec, bolt_pocket)

    # Gefräste Führungsnuten für die doppelten Repetierschienen (Y = ±3.18)
    for side in (-1, 1):
        y_lo = 2.92 if side > 0 else -3.75
        y_hi = 3.75 if side > 0 else -2.92
        rail_slot = _box(f"rail_slot_{side}", 8.50, 16.60, y_lo, y_hi, 2.36, 3.34, col, MAT_STEEL_DARK, bevel=0.04, seg=1)
        _bool_cut(lower_rec, rail_slot)

    # Interner Magazinschacht in lower_rec (sauber um X = 8.30..11.72, KEIN Durchbruch vorn!)
    mag_cut = _box("mag_cut", 8.32, 11.70, -2.92, 2.92, -1.50, 5.15, col, MAT_STEEL_DARK, bevel=0.05, seg=1)
    _bool_cut(lower_rec, mag_cut)
    parts.extend([upper_rec, lower_rec])

    # 1b. Innenleben im geöffneten Auswurffenster (sichtbar bei pump-hinten! M_Schleuse_SteelRaw)
    # Zwillings-Laufansatz-Kammer (breech face + zwei dunkle Patronenkammer-Münder bei X=12.60..13.55)
    breech_block = _box("chamber_breech", 12.62, 13.75, -3.50, -1.65, 5.36, 7.66, col, MAT_STEEL_RAW, bevel=0.06, seg=1)
    chamber_mouth = _cyl_x("chamber_bore", 12.50, 13.65, -2.44, 6.28, 0.84, 0.84, col, MAT_STEEL_DARK, segs=24, bevel=0.0)
    _bool_cut(breech_block, chamber_mouth)
    parts.append(breech_block)
    # Schräge polierte Patronenrampe (Feed Ramp) unter der Kammer (Z <= 5.40, frei vom Verschluss Z >= 5.48!)
    parts.append(
        _prism_xz(
            "feed_ramp",
            [(9.45, 5.06), (12.60, 5.22), (12.60, 5.40), (9.65, 5.24)],
            -3.15,
            -1.75,
            col,
            MAT_STEEL_RAW,
            bevel=0.03,
            seg=1,
        )
    )
    # Interne Führungsschienen oben/unten im Auswurffenster
    parts.append(_box("eject_rail_top", 2.80, 12.60, -2.02, -1.60, 7.42, 7.72, col, MAT_STEEL_RAW, bevel=0.03, seg=1))
    parts.append(_box("eject_rail_bot", 2.80, 12.60, -2.02, -1.60, 5.30, 5.54, col, MAT_STEEL_RAW, bevel=0.03, seg=1))

    # 2. Abgeschrägte seitliche Schutzbleche im Spare-A01-/Sturmgewehr-Stil (M_Schleuse_PlateIvory)
    # Mit funktionalen Trennfugen, Frästaschen, Passstiften & Schweißnaht – eigene Bake-Gruppe 1 (KEIN Übersprechen von Schrauben/Medaillon!)
    plate_l = _prism_xz(
        "armor_plate_l",
        [(-5.6, 2.0), (-2.2, 0.35), (11.82, 0.35), (11.92, 3.55), (13.30, 4.10), (13.30, 8.38), (-4.0, 8.38)],
        3.68,
        4.45,
        col,
        MAT_PLATE_IVORY,
        bevel=0.14,
        seg=bseg,
    )
    # Saubere runde Aussparung links für das Kult-Siegel-Medaillon
    siegel_recess = _cyl_y("siegel_rec", -0.35, 4.25, 4.65, 5.30, 2.15, 2.15, col, MAT_STEEL_DARK, segs=36, bevel=0.0)
    _bool_cut(plate_l, siegel_recess)
    # KORREKTUR #2: Linke Oberseite aufgeräumt (KEIN schwarzes Dummy-Rechteck, KEINE leere Tasche über dem Display!)
    # Stattdessen ruhige flächige Service-/Gravurplatte mit feiner Wartungsnut + flachem unterem Entlastungsfeld,
    # sodass 6-Schuss-Display und Messing-Kult-Siegel klar führen (Socket Seal = (8.3, 4.45, 6.25) liegt 0.00 cm bündig!)
    l_service_groove = _box("l_service_groove", 2.55, 11.20, 4.37, 4.65, 7.12, 7.22, col, MAT_PLATE_IVORY, bevel=0.02, seg=1)
    _bool_cut(plate_l, l_service_groove)
    l_pocket_bot = _box("l_pocket_bot", 2.45, 9.25, 4.28, 4.65, 1.08, 2.18, col, MAT_PLATE_IVORY, bevel=0.14, seg=2)
    _bool_cut(plate_l, l_pocket_bot)
    l_seam = _box("l_seam", 1.72, 1.84, 4.28, 4.65, 0.25, 8.50, col, MAT_STEEL_DARK, bevel=0.02, seg=1)
    _bool_cut(plate_l, l_seam)
    _tag_bake_group(plate_l, 1)
    parts.append(plate_l)
    parts.extend(_build_kult_siegel(col, high))

    plate_r = _prism_xz(
        "armor_plate_r",
        [(-5.6, 2.0), (-2.2, 0.35), (11.82, 0.35), (11.92, 3.55), (13.30, 4.10), (13.30, 8.38), (-4.0, 8.38)],
        -4.45,
        -3.68,
        col,
        MAT_PLATE_IVORY,
        bevel=0.14,
        seg=bseg,
    )
    eject_plate_cut = _box("eject_p_cut", 4.62, 12.82, -4.95, -3.20, 5.26, 7.72, col, MAT_STEEL_DARK, bevel=0.22, seg=3)
    _bool_cut(plate_r, eject_plate_cut)
    # Funktionale Frästaschen & Wartungs-Trennfuge auf der großen rechten Seitenfläche
    r_pocket_top = _box("r_pocket_top", -3.25, 1.55, -4.65, -4.26, 5.35, 7.25, col, MAT_PLATE_IVORY, bevel=0.16, seg=2)
    _bool_cut(plate_r, r_pocket_top)
    r_pocket_mid = _box("r_pocket_mid", -3.55, 1.45, -4.65, -4.28, 2.65, 4.35, col, MAT_PLATE_IVORY, bevel=0.14, seg=2)
    _bool_cut(plate_r, r_pocket_mid)
    r_pocket_bot = _box("r_pocket_bot", 2.45, 9.25, -4.65, -4.28, 1.08, 2.18, col, MAT_PLATE_IVORY, bevel=0.14, seg=2)
    _bool_cut(plate_r, r_pocket_bot)
    r_seam = _box("r_seam", 1.72, 1.84, -4.65, -4.28, 0.25, 8.50, col, MAT_STEEL_DARK, bevel=0.02, seg=1)
    _bool_cut(plate_r, r_seam)
    _tag_bake_group(plate_r, 1)
    parts.append(plate_r)

    # Horizontale Ober-/Untergehäuse-Trennfuge hinten am Systemkasten (X=-8.8..-4.2, Z=3.85)
    for side in (-1, 1):
        y_lo = 3.40 if side > 0 else -3.95
        y_hi = 3.95 if side > 0 else -3.40
        sb = _box(f"rec_split_bead_{side}", -8.75, -4.80, y_lo, y_hi, 3.82, 3.94, col, MAT_STEEL_RAW, bevel=0.02, seg=1)
        _tag_bake_group(sb, 1)
        parts.append(sb)

    # Funktionale Schweißnähte (geschuppte WIG-Raupe) – eigene Bake-Gruppe 6 (kein Geisterbild auf Schutzplatte!)
    for side in (-1, 1):
        wb = _weld_seam(f"weld_breech_{side}", (13.48, side * 3.74, 4.25), (13.48, side * 3.74, 7.85), 0.14, col, MAT_STEEL_DARK, high)
        wm = _weld_seam(f"weld_magwell_{side}", (7.52, side * 3.44, -0.95), (7.52, side * 3.44, 0.35), 0.12, col, MAT_STEEL_DARK, high)
        _tag_bake_group(wb, 6)
        _tag_bake_group(wm, 6)
        parts.extend(wb)
        parts.extend(wm)

    # Massiver Hülsenabweiser (Brass Deflector) hinter dem rechten Auswurffenster (Bake-Gruppe 3)
    defl = _prism_xz(
        "brass_deflector",
        [(3.05, 5.32), (4.42, 5.32), (4.42, 7.68), (3.45, 7.68)],
        -4.68,
        -3.85,
        col,
        MAT_STEEL_DARK,
        bevel=0.10,
        seg=bseg,
    )
    _tag_bake_group(defl, 3)
    parts.append(defl)

    # Echte Torx-/Innensechskant-Senkschrauben & bündige Passstifte (Bake-Gruppe 2, isoliert von Platte Gruppe 1!)
    for side in (-1, 1):
        bolt_pts = [
            (-3.7, 7.45, 0.28, MAT_STEEL_DARK),
            (-3.9, 2.25, 0.28, MAT_STEEL_DARK),
            (11.0, 1.55, 0.27, MAT_STEEL_DARK),
            (12.35, 4.45, 0.24, MAT_BRASS),
        ]
        for bx, bz, r, mat_b in bolt_pts:
            tb = _torx_bolt_y(f"rec_torx_{side}_{bx}_{bz}", bx, side * 4.44, side, bz, r, col, mat_b, high)
            _tag_bake_group(tb, 2)
            parts.append(tb)
        # Präzisions-Passstifte (Abzugsgruppe, Gehäuse-Zerlegestift, Verschluss-Anschlag, Serviceplatte links)
        dowel_pts = [
            (1.0, 1.45, 0.24, 4.44),
            (5.4, 1.45, 0.24, 4.44),
            (-6.8, 3.88, 0.26, 3.74),
            (14.5, 4.65, 0.22, 3.74),
            (14.5, 7.65, 0.22, 3.74),
        ]
        if side > 0:
            dowel_pts.extend([(3.20, 7.72, 0.19, 4.44), (10.55, 7.72, 0.19, 4.44)])
        for dx, dz, dr, dy in dowel_pts:
            dp = _dowel_pin_y(f"rec_dowel_{side}_{dx}_{dz}", dx, side * dy, side, dz, dr, col, MAT_STEEL_RAW, high)
            _tag_bake_group(dp, 2)
            parts.append(dp)

    # Vertiefter gepanzerter Munitionsanzeige-Rahmen mit Blendschutz-Haube & Segmentstegen (Bake-Gruppe 3!)
    for side in (-1, 1):
        y0, y1 = (4.24, 4.62) if side > 0 else (-4.62, -4.24)
        frame = _box(f"ammo_frame_{side}", 2.22, 9.18, y0, y1, 2.82, 4.08, col, MAT_STEEL_DARK, bevel=0.07, seg=bseg)
        cut = _box(
            f"ammo_cut_{side}",
            2.62,
            8.78,
            y0 - 0.18 if side < 0 else y0 + 0.14,
            y1 + 0.18 if side > 0 else y1 - 0.14,
            3.08,
            3.82,
            col,
            MAT_STEEL_DARK,
            bevel=0.04,
            seg=1,
        )
        _bool_cut(frame, cut)
        _tag_bake_group(frame, 3)
        parts.append(frame)
        # 5 dünne Trennstege für die 6 Schuss-Segmente über dem Display (sauber vor Ammo_Schleuse bei Y=±4.49!)
        for seg_i in range(1, 6):
            sx = 2.75 + seg_i * (5.90 / 6.0)
            sy0, sy1 = (4.51, 4.58) if side > 0 else (-4.58, -4.51)
            dv = _box(f"ammo_div_{side}_{seg_i}", sx - 0.045, sx + 0.045, sy0, sy1, 3.12, 3.78, col, MAT_STEEL_DARK, bevel=0.01, seg=1)
            _tag_bake_group(dv, 3)
            parts.append(dv)

    # 3. FIX #1: Vollständig geschlossener, tief gefaster Magazinschacht (KEIN schwarzes Loch vorn!)
    # Dicke durchgehende Stahlwand vorn (X = 11.70..11.98), Unterkante bündig über Kassetten-Schuh (-1.34)!
    magwell = _loft_x(
        "magwell_collar",
        [
            (7.45, _rounded_rect_yz(3.48, -1.32, 0.55, 0.15, 0.26)),
            (8.20, _rounded_rect_yz(3.56, -1.34, 0.55, 0.15, 0.22)),
            (11.74, _rounded_rect_yz(3.56, -1.34, 0.55, 0.15, 0.22)),
            (11.98, _rounded_rect_yz(3.32, -1.28, 0.55, 0.15, 0.22)),
        ],
        col,
        MAT_STEEL_DARK,
        bevel=0.07,
        seg=bseg,
    )
    # Innenwanne endet sauber bei X = 11.70 (lässt 0.28 cm massive geschlossene Frontwand!)
    mw_cut = _box("mw_cut", 8.32, 11.70, -2.90, 2.90, -1.65, 1.15, col, MAT_STEEL_DARK, bevel=0.08, seg=1)
    _bool_cut(magwell, mw_cut)
    parts.append(magwell)

    # Echte polierte Ladeklappen-Zunge (Lifter / Loading Gate, M_Schleuse_SteelRaw) sauber im vorderen Schachtrand
    parts.append(
        _prism_xz(
            "loading_gate_tongue",
            [(11.72, -1.30), (11.96, -1.24), (11.96, -0.52), (11.74, -0.45)],
            -1.85,
            1.85,
            col,
            MAT_STEEL_RAW,
            bevel=0.035,
            seg=1,
        )
    )
    # Scharnierstift & beidseitiger geriffelter Magazin-Auslösehebel
    parts.append(_cyl_y("gate_pin", 11.78, -2.10, 2.10, -0.82, 0.14, None, col, MAT_STEEL_RAW, segs=12, bevel=0.02))
    for side in (-1, 1):
        y0, y1 = (3.32, 3.84) if side > 0 else (-3.84, -3.32)
        parts.append(_box(f"mag_release_{side}", 7.30, 8.35, y0, y1, -0.98, 0.08, col, MAT_STEEL_RAW, bevel=0.06, seg=bseg))

    # 4. Obere Picatinny-Schiene (M_Schleuse_SteelDark, Oberkante exakt Z = 9.92 für Socket Sight)
    parts.append(_box("rail_base", -3.20, 13.60, -1.52, 1.52, 8.95, 9.52, col, MAT_STEEL_DARK, bevel=0.05, seg=bseg))
    for i in range(13):
        rx = -2.80 + i * 1.25
        # Schwalbenschwanz-Profil der Picatinny-Rippen
        parts.append(
            _loft_x(
                f"pic_lug_{i}",
                [
                    (rx, [(-1.46, 9.48), (1.46, 9.48), (1.68, 9.72), (1.56, 9.92), (-1.56, 9.92), (-1.68, 9.72)]),
                    (rx + 0.72, [(-1.46, 9.48), (1.46, 9.48), (1.68, 9.72), (1.56, 9.92), (-1.56, 9.92), (-1.68, 9.72)]),
                ],
                col,
                MAT_STEEL_DARK,
                bevel=0.03,
                seg=1,
            )
        )

    # 5. Zwillingsläufe (Y = ±2.44, Z = 5.88, M_Schleuse_SteelDark) + Kammerbunde
    for side in (-1, 1):
        y = 2.44 * side
        parts.append(_cyl_x(f"barrel_{side}", 14.0, 42.15, y, 5.88, 1.88, 1.84, col, MAT_STEEL_DARK, segs=segs_cyl, bevel=0.04))
        parts.append(_cyl_x(f"breech_{side}", 13.6, 17.65, y, 5.88, 2.08, 2.02, col, MAT_STEEL_DARK, segs=segs_cyl, bevel=0.06))
        # Kleiner Messing-/Stahl-Spannring am Laufansatz
        parts.append(_cyl_x(f"breech_ring_{side}", 17.40, 17.80, y, 5.88, 2.12, 2.12, col, MAT_BRASS, segs=segs_cyl, bevel=0.03))

    # Zentraler oberer Laufsteg mit Längs-Sichtrille (Z <= 8.12, sauber unter Hitzeschild-Innenwand Z=8.22!)
    parts.append(_box("barrel_rib", 13.8, 44.6, -0.80, 0.80, 6.72, 8.12, col, MAT_STEEL_DARK, bevel=0.07, seg=bseg))

    # Vordere verschraubte Lauf-/Führungsrohr-Klemmbrücke (X = 38.0..40.4)
    clamp = _prism_xz(
        "barrel_clamp",
        [(38.05, 0.20), (40.35, 0.20), (40.35, 7.55), (38.05, 7.55)],
        -2.20,
        2.20,
        col,
        MAT_STEEL_DARK,
        bevel=0.10,
        seg=bseg,
    )
    parts.append(clamp)
    for side in (-1, 1):
        parts.append(_cyl_x(f"clamp_ring_{side}", 38.00, 40.40, 2.44 * side, 5.88, 2.10, 2.10, col, MAT_STEEL_DARK, segs=segs_cyl, bevel=0.06))
        cb = _torx_bolt_y(f"clamp_bolt_{side}", 39.20, side * 2.22, side, 3.45, 0.36, col, MAT_STEEL_RAW, high)
        _tag_bake_group(cb, 2)
        parts.append(cb)
    parts.append(_cyl_x("clamp_tube_ring", 38.00, 40.40, 0.0, 1.27, 1.94, 1.94, col, MAT_STEEL_DARK, segs=32, bevel=0.06))

    # 6. FIX #4: 100 % Quad-Topologie Hitzeschild mit gebördelten Rändern (eigene Bake-Gruppe 7!)
    hs_quad = _build_quad_heat_shield(col, high)
    _tag_bake_group(hs_quad, 7)
    parts.append(hs_quad)
    # Vordere & hintere verschraubte Hitzeschild-Spannschellen
    for bx in (17.70, 36.85):
        parts.append(_box(f"hs_band_{bx}", bx, bx + 0.85, -4.64, 4.64, 5.38, 5.88, col, MAT_STEEL_DARK, bevel=0.04, seg=1))
        for side in (-1, 1):
            hb = _torx_bolt_y(f"hs_bolt_{bx}_{side}", bx + 0.42, side * 4.62, side, 5.63, 0.17, col, MAT_STEEL_RAW, high)
            _tag_bake_group(hb, 2)
            parts.append(hb)

    # 7. Zentrales unteres Führungs- & Magazinrohr (blanker Gleitbereich + dunkle gerändelte Endkappe!)
    # Hinterer/mittlerer Gleitbereich blanker Funktionsstahl (Abriebspur durch Pumpgriff!)
    parts.append(_cyl_x("guide_tube_slide", 11.85, 36.20, 0.0, 1.27, 1.50, 1.50, col, MAT_STEEL_RAW, segs=segs_cyl, bevel=0.03))
    parts.append(_cyl_x("guide_tube_front", 36.15, 41.40, 0.0, 1.27, 1.52, 1.52, col, MAT_STEEL_DARK, segs=segs_cyl, bevel=0.03))
    # Gerändelte Endkappe vorn (M_Schleuse_SteelDark + Messing-Ring)
    parts.append(_cyl_x("tube_cap", 41.15, 44.05, 0.0, 1.27, 1.88, 1.82, col, MAT_STEEL_DARK, segs=segs_cyl, bevel=0.07))
    # Feine Rändelungs-Stege auf der Rohrkappe
    n_knurl = 24 if high else 14
    for k in range(n_knurl):
        ang = k * math.tau / n_knurl
        ky = math.cos(ang) * 1.86
        kz = 1.27 + math.sin(ang) * 1.86
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=(2.15, 0.12, 0.14), verts=bm.verts)
        bmesh.ops.transform(bm, matrix=Matrix.Rotation(ang, 4, "X"), verts=bm.verts)
        bmesh.ops.translate(bm, vec=(42.55, ky, kz), verts=bm.verts)
        parts.append(_make_obj(f"cap_knurl_{k}", bm, col, MAT_STEEL_DARK))
    parts.append(_cyl_x("tube_cap_ring", 43.80, 44.15, 0.0, 1.27, 1.56, 1.48, col, MAT_BRASS, segs=28, bevel=0.03))
    parts.append(_cyl_x("tube_cap_nose", 44.05, 44.32, 0.0, 1.27, 1.24, 1.15, col, MAT_STEEL_DARK, segs=28, bevel=0.03))

    # 8. FIX #2: Ergonomischer Pistolengriff
    parts.extend(_build_ergo_pistol_grip(col, high))

    # 9. MAIN FIX #3: Kräftiger, ergonomisch gerundeter Panzerhandschuh-Abzugsbügel!
    # Großes Innenmaß (X=0.25..7.10 = 6.85 cm, Z=-3.92..+1.05 = 4.97 cm), 2.16 cm breit, 0.86 cm starker Bogen!
    guard = _prism_xz(
        "trigger_guard",
        [
            (-1.25, 1.02),
            (8.18, 1.08),
            (8.05, -2.55),
            (7.35, -3.95),
            (6.20, -4.78),
            (0.45, -4.78),
            (-0.85, -4.05),
            (-1.55, -2.95),
        ],
        -1.08,
        1.08,
        col,
        MAT_STEEL_DARK,
        bevel=0.26,
        seg=4 if high else 3,
    )
    guard_hole = _prism_xz(
        "trigger_guard_hole",
        [
            (0.32, 1.50),
            (7.12, 1.42),
            (6.98, -2.35),
            (6.48, -3.38),
            (5.75, -3.92),
            (0.82, -3.92),
            (0.05, -3.32),
            (-0.30, -2.55),
        ],
        -1.65,
        1.65,
        col,
        MAT_STEEL_DARK,
        bevel=0.18,
        seg=3,
    )
    _bool_cut(guard, guard_hole)
    _tag_bake_group(guard, 4)  # Eigene Bake-Gruppe 4: strikt isoliert vom Pistolengriff Gruppe 5 (keine Zackennaht!)
    parts.append(guard)

    return join_preserving_materials("Schleuse_Body", parts, col)


def build_bolt(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    """Beweglicher Pump-Vorderschaft (20,2 cm inkl. -10 cm Greifzone) + doppelte blanke
    Repetierschienen + detaillierter Verschlussblock mit Auszieherkralle!"""
    parts: list[bpy.types.Object] = []
    bseg = 3 if high else 2

    def forend_prof(w_top: float, w_mid: float, w_bot: float, z_bot: float, z_top: float) -> list[tuple[float, float]]:
        return [
            (-w_bot, z_bot),
            (w_bot, z_bot),
            (w_mid, z_bot + 0.95),
            (w_mid, z_top - 0.85),
            (w_top, z_top),
            (-w_top, z_top),
            (-w_mid, z_top - 0.85),
            (-w_mid, z_bot + 0.95),
        ]

    # 1. MAIN FIX #2: Ergonomischer Polymer-Pumpvorderschaft mit bauchiger Griffkontur & weich auslaufenden Rippen!
    # Deckt Foregrip_L (26.25 cm), Main -6 cm (20.25 cm) und bis -10 cm (16.25 cm) bündig ab (X = 15.40..35.60 cm).
    n_f = 28 if high else 20

    def forend_ergo_ring(w_top: float, w_mid: float, w_bot: float, z_bot: float, z_top: float, rib_drop: float = 0.0) -> list[tuple[float, float]]:
        pts = []
        for i in range(n_f):
            ang = i * math.tau / n_f
            cy, cz = math.cos(ang), math.sin(ang)
            t = 0.5 * (cz + 1.0)  # 0 unten .. 1 oben
            # Sanfte bauchige Superellipsen-U-Schale: ergonomisch gerundet, aber breit genug
            # an der Unterkante, sodass Foregrip_L (Y=-2.44, Z=-2.02) und -6/-10 cm bündig anliegen!
            hw = w_bot * (1.0 - t) ** 1.4 + 2.0 * w_mid * (t * (1.0 - t)) * 1.15 + w_top * (t ** 1.5)
            # Weiche Daumenrinne an der oberen Schulter (t ~ 0.74)
            thumb_dip = 0.22 * math.exp(-((t - 0.74) ** 2) / 0.018)
            # Weich auslaufende Rippen-Tiefe nur im unteren/seitlichen Griffbereich (t < 0.65)!
            grip_mask = max(0.0, min(1.0, (0.68 - t) / 0.28))
            y = math.copysign(abs(cy) ** 0.58, cy) * (hw - thumb_dip - rib_drop * grip_mask)
            z_raw = z_bot + (z_top - z_bot) * (0.5 + 0.5 * math.copysign(abs(cz) ** 0.64, cz))
            z = z_raw + (rib_drop * 0.65 * grip_mask if cz < 0 else 0.0)
            pts.append((y, z))
        return pts

    # KORREKTUR #3: Präzise, griffig gefaste taktische Pumpgriff-Rippen (kein Knete-/Schaumstoff-Look!)
    # 9 ergonomisch gewölbte Rippen mit klarem Flachkamm, definierter 0.10-cm-Flanke und weichem Tiefenauslauf an beiden Enden!
    f_stations = [
        (15.40, forend_ergo_ring(2.45, 3.42, 2.24, -1.70, 3.22, 0.0)),
        (16.05, forend_ergo_ring(2.72, 3.92, 2.66, -2.02, 3.33, 0.0)),
        (16.85, forend_ergo_ring(2.78, 4.02, 2.74, -2.02, 3.35, 0.0)),
    ]
    for i in range(9):
        xc = 18.10 + i * 1.82
        env = 0.48 + 0.52 * math.sin(((i + 0.5) / 9.0) * math.pi)
        belly = 0.14 * math.sin(((i + 0.5) / 9.0) * math.pi)
        depth = 0.36 * env
        w_m = 4.04 + belly
        # 6 Stationen pro Rippe: scharfer Kamm-Übergang -> definierte Nut -> scharfer Kamm-Übergang (kein schwammiger Verlauf!)
        f_stations.append((xc - 0.56, forend_ergo_ring(2.80, w_m, 2.76, -2.02, 3.35, 0.0)))
        f_stations.append((xc - 0.42, forend_ergo_ring(2.80, w_m, 2.76, -2.02, 3.35, depth * 0.82)))
        f_stations.append((xc - 0.24, forend_ergo_ring(2.80, w_m, 2.76, -2.02, 3.35, depth)))
        f_stations.append((xc + 0.24, forend_ergo_ring(2.80, w_m, 2.76, -2.02, 3.35, depth)))
        f_stations.append((xc + 0.42, forend_ergo_ring(2.80, w_m, 2.76, -2.02, 3.35, depth * 0.82)))
        f_stations.append((xc + 0.56, forend_ergo_ring(2.80, w_m, 2.76, -2.02, 3.35, 0.0)))
    f_stations.extend([
        (34.55, forend_ergo_ring(2.74, 3.96, 2.66, -2.00, 3.34, 0.0)),
        (35.60, forend_ergo_ring(2.42, 3.38, 2.20, -1.62, 3.22, 0.0)),
    ])
    forend = _loft_x("pump_forend", f_stations, col, MAT_POLYMER, bevel=0.0)
    bore = _cyl_x("forend_bore", 14.90, 36.10, 0.0, 1.27, 1.68, 1.68, col, MAT_POLYMER, segs=32, bevel=0.0)
    _bool_cut(forend, bore)
    _tag_bake_group(forend, 10)
    parts.append(forend)

    # Weich integrierte gummierte Handstopp-Wulste vorn & hinten am Pumpgriff (Bake-Gruppe 10)
    stop_r = _prism_xz(
        "pump_stop_rear",
        [(15.48, -1.42), (16.55, -1.42), (16.35, -2.02), (15.65, -2.02)],
        -2.38,
        2.38,
        col,
        MAT_RUBBER,
        bevel=0.14,
        seg=bseg,
    )
    stop_f = _prism_xz(
        "pump_stop_front",
        [(34.35, -1.40), (35.55, -1.40), (35.38, -1.98), (34.55, -1.98)],
        -2.38,
        2.38,
        col,
        MAT_RUBBER,
        bevel=0.14,
        seg=bseg,
    )
    _tag_bake_group([stop_r, stop_f], 10)
    parts.extend([stop_r, stop_f])

    # Vordere stählerne Spannmutter am Vorderschaft (Bake-Gruppe 11)
    fnut = _cyl_x("forend_nut", 35.45, 36.05, 0.0, 1.27, 2.15, 2.05, col, MAT_STEEL_DARK, segs=28, bevel=0.04)
    fnut_bore = _cyl_x("forend_nut_bore", 35.20, 36.30, 0.0, 1.27, 1.68, 1.68, col, MAT_STEEL_DARK, segs=28, bevel=0.0)
    _bool_cut(fnut, fnut_bore)
    _tag_bake_group(fnut, 11)
    parts.append(fnut)

    # 2. Doppelte blanke Stahl-Repetierschienen (Action Bars, Y = ±3.18, Bake-Gruppe 11)
    for side in (-1, 1):
        bar = _box(
            f"action_bar_{side}",
            12.70,
            21.50,
            side * 3.18 - 0.17,
            side * 3.18 + 0.17,
            2.52,
            3.18,
            col,
            MAT_STEEL_RAW,
            bevel=0.04,
            seg=1,
        )
        pin = _cyl_y(f"bar_pin_{side}", 16.25, side * 3.30, side * 3.92, 2.85, 0.18, None, col, MAT_STEEL_DARK, segs=12, bevel=0.02)
        _tag_bake_group([bar, pin], 11)
        parts.extend([bar, pin])

    # 3. Detaillierter blanker Verschlussblock (Bake-Gruppe 12, strikt getrennt von Auszieherkralle Gruppe 13!)
    bolt_block = _box("bolt_carrier", 6.15, 12.45, -3.56, -2.05, 5.48, 7.54, col, MAT_STEEL_RAW, bevel=0.08, seg=bseg)
    bolt_flute = _box("bolt_flute", 6.80, 10.65, -3.82, -3.28, 6.22, 6.82, col, MAT_STEEL_RAW, bevel=0.05, seg=1)
    _bool_cut(bolt_block, bolt_flute)
    ext_slot = _box("ext_slot", 10.40, 12.60, -3.80, -3.12, 6.32, 6.96, col, MAT_STEEL_RAW, bevel=0.04, seg=1)
    _bool_cut(bolt_block, ext_slot)
    _tag_bake_group(bolt_block, 12)
    parts.append(bolt_block)

    # Echte gefederte Auszieherkralle + Verriegelungswarze + Messingstift (Bake-Gruppe 13!)
    ext_claw = _prism_xz(
        "extractor_claw",
        [(10.48, 6.40), (12.42, 6.40), (12.42, 6.88), (11.95, 6.88), (11.82, 6.78), (10.48, 6.78)],
        -3.58,
        -3.16,
        col,
        MAT_STEEL_DARK,
        bevel=0.03,
        seg=1,
    )
    b_lug = _box("bolt_lug", 7.40, 9.60, -3.30, -2.18, 7.42, 7.64, col, MAT_STEEL_DARK, bevel=0.04, seg=1)
    e_pin = _cyl_y("ext_pin", 11.10, -3.60, -3.10, 6.62, 0.12, None, col, MAT_BRASS, segs=12, bevel=0.02)
    _tag_bake_group([ext_claw, b_lug, e_pin], 13)
    parts.extend([ext_claw, b_lug, e_pin])

    return join_preserving_materials("Schleuse_Bolt", parts, col)


def build_trigger(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    trig = _prism_xz(
        "Schleuse_Trigger",
        [
            (2.48, 1.32),
            (3.92, 0.82),
            (3.12, -0.85),
            (3.22, -1.80),
            (3.90, -2.62),
            (3.42, -2.72),
            (2.48, -1.90),
            (2.14, -0.82),
        ],
        -0.42,
        0.42,
        col,
        MAT_STEEL_RAW,
        bevel=0.11,
        seg=3 if high else 2,
    )
    _set_smooth(trig, 36.0)
    return trig


def build_magazine(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    """6-Schuss-Wechselkassette (bündig auf MagTarget Z=-2.66, Flanke Magazine Y=+2.84)."""
    parts: list[bpy.types.Object] = []
    bseg = 3 if high else 2
    parts.append(_box("mag_body", 8.40, 11.68, -2.84, 2.84, -1.45, 5.05, col, MAT_STEEL_DARK, bevel=0.09, seg=bseg))
    parts.append(_box("mag_shoe", 8.28, 11.72, -3.08, 3.08, -2.66, -1.35, col, MAT_POLYMER, bevel=0.12, seg=bseg))
    # Griffrippen seitlich am Schuh + Messing-Verriegelungspunkt
    for side in (-1, 1):
        y0, y1 = (2.98, 3.16) if side > 0 else (-3.16, -2.98)
        for i in range(5):
            rx = 8.62 + i * 0.61
            parts.append(_box(f"mag_rib_{side}_{i}", rx, rx + 0.24, y0, y1, -2.42, -1.58, col, MAT_RUBBER, bevel=0.03, seg=1))
        # Sichtfenster mit sichtbaren roten Patronen + Messingkappen (beim Nachladen sichtbar!)
        wy0, wy1 = (2.78, 2.92) if side > 0 else (-2.92, -2.78)
        for x0 in (8.82, 10.10):
            parts.append(_box(f"mag_shell_red_{side}_{x0}", x0, x0 + 0.90, wy0, wy1, 0.45, 3.65, col, MAT_SHELL_RED, bevel=0.03, seg=1))
            parts.append(_box(f"mag_shell_brass_{side}_{x0}", x0, x0 + 0.90, wy0, wy1, 3.62, 4.52, col, MAT_BRASS, bevel=0.03, seg=1))
    return join_preserving_materials("Schleuse_Magazine", parts, col)


def build_stock(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    """FIX #2: Ergonomisch konturierter Gefechtskolben (gerundeter Hals, geschwungene
    Wangenauflage, belüftete Gummischaftkappe mit 2 Senkschrauben, Charm-Öse)."""
    parts: list[bpy.types.Object] = []
    n_ring = 32 if high else 22
    bseg = 3 if high else 2

    def stock_ring(hw_top: float, hw_mid: float, hw_bot: float, z_bot: float, z_top: float, pinch: float = 0.0) -> list[tuple[float, float]]:
        pts = []
        for i in range(n_ring):
            ang = i * math.tau / n_ring
            # ang=0 -> rechts (+Y=hw), ang=pi/2 -> oben (z_top), ang=pi -> links, ang=3pi/2 -> unten
            sy = math.cos(ang)
            sz = math.sin(ang)
            t = 0.5 * (sz + 1.0)  # 0 unten .. 1 oben
            # Weiche Kontur: oben rund (Wangenauflage), Mitte leicht tailliert (pinch), unten stabil
            hw = hw_bot * (1.0 - t) ** 2 + 2.0 * (hw_mid - pinch) * t * (1.0 - t) + hw_top * (t ** 2)
            y = math.copysign(abs(sy) ** 0.85, sy) * hw
            z = z_bot + (z_top - z_bot) * (0.5 + 0.5 * math.copysign(abs(sz) ** 0.92, sz))
            pts.append((y, z))
        return pts

    # 9 ergonomische Längsstationen von X = -30.78 bis X = -8.92 (sanfter Übergang zum Systemkasten!)
    stock_stations = [
        (-30.78, stock_ring(2.55, 2.72, 2.52, -5.92, 5.78, pinch=0.08)),
        (-28.00, stock_ring(2.52, 2.70, 2.46, -4.95, 6.18, pinch=0.14)),
        (-24.50, stock_ring(2.50, 2.68, 2.40, -3.65, 6.62, pinch=0.18)),
        (-20.50, stock_ring(2.56, 2.66, 2.32, -2.05, 7.05, pinch=0.22)),
        (-16.50, stock_ring(2.52, 2.58, 2.24, -0.45, 7.36, pinch=0.24)),
        (-13.20, stock_ring(2.42, 2.52, 2.22, 0.45, 7.52, pinch=0.18)),   # Ergonomischer Kolbenhals!
        (-11.00, stock_ring(2.62, 2.76, 2.52, 0.95, 7.82, pinch=0.06)),
        (-9.60, stock_ring(2.90, 3.04, 2.82, 1.15, 8.15, pinch=0.00)),
        (-8.92, stock_ring(3.04, 3.12, 2.95, 1.25, 8.26, pinch=0.00)),
    ]
    parts.append(_loft_x("stock_ergo_core", stock_stations, col, MAT_POLYMER, bevel=0.0))

    # Abgesetzte helle Wangenauflage (Spare-Farbfamilie M_Schleuse_PlateIvory, eigene Bake-Gruppe 21!)
    cheek_stations = [
        (-26.8, stock_ring(2.32, 2.46, 2.40, 5.15, 6.62, pinch=0.0)),
        (-21.0, stock_ring(2.36, 2.48, 2.42, 5.65, 7.22, pinch=0.0)),
        (-15.2, stock_ring(2.28, 2.42, 2.36, 6.08, 7.56, pinch=0.0)),
    ]
    cheek = _loft_x("stock_cheek_pad", cheek_stations, col, MAT_PLATE_IVORY, bevel=0.0)
    _tag_bake_group(cheek, 21)
    parts.append(cheek)

    # Verschraubter Stahl-Anschlusskragen am Systemkasten
    parts.append(_box("stock_collar", -10.05, -8.85, -3.14, 3.14, 1.22, 8.20, col, MAT_STEEL_DARK, bevel=0.10, seg=bseg))
    for side in (-1, 1):
        sb = _torx_bolt_y(f"stock_bolt_{side}", -9.45, side * 3.12, side, 4.75, 0.28, col, MAT_STEEL_RAW, high)
        _tag_bake_group(sb, 22)
        parts.append(sb)

    # Belüftete ergonomische Gummischaftkappe (M_Schleuse_Rubber, bündig auf Stock = (-33.54, +2.38, -4.25))
    pad_stations = [
        (-33.64, stock_ring(2.60, 2.84, 2.60, -6.34, 6.18, pinch=0.02)),
        (-33.20, stock_ring(2.64, 2.86, 2.62, -6.36, 6.22, pinch=0.02)),
        (-30.90, stock_ring(2.58, 2.78, 2.56, -5.98, 5.84, pinch=0.05)),
        (-30.72, stock_ring(2.48, 2.68, 2.46, -5.88, 5.72, pinch=0.05)),
    ]
    pad = _loft_x("recoil_pad", pad_stations, col, MAT_RUBBER, bevel=0.0)
    # 6 ovale Kompressionsschlitze (M_Schleuse_Rubber)
    for j in range(6):
        pz = -4.60 + j * 1.72
        px = -33.00 + j * 0.06
        vent = _box(f"pad_vent_{j}", px, px + 1.48, -3.20, 3.20, pz, pz + 0.40, col, MAT_RUBBER, bevel=0.12, seg=2)
        _bool_cut(pad, vent)
    # 2 tiefe versenkte Schraubenlöcher hinten in der Gummischaftkappe
    for sz in (-3.25, 3.10):
        hole = _cyl_x(f"pad_screw_hole_{sz}", -34.2, -32.1, 0.0, sz, 0.34, 0.34, col, MAT_RUBBER, segs=18, bevel=0.0)
        _bool_cut(pad, hole)
    parts.append(pad)

    # Charm- / Riemenöse links am Kolben bei Charm = (-28.13, +3.18, -1.34) (Bake-Gruppe 22)
    cb_base = _cyl_y("charm_base", -28.13, 2.48, 3.18, -1.34, 0.70, 0.64, col, MAT_BRASS, segs=24, bevel=0.05)
    ring_o = _cyl_y("charm_ring_o", -28.13, 3.00, 3.30, -1.34, 0.50, 0.50, col, MAT_BRASS, segs=24, bevel=0.03)
    ring_i = _cyl_y("charm_ring_i", -28.13, 2.75, 3.55, -1.34, 0.28, 0.28, col, MAT_BRASS, segs=18, bevel=0.0)
    _bool_cut(ring_o, ring_i)
    _tag_bake_group([cb_base, ring_o], 22)
    parts.extend([cb_base, ring_o])

    return join_preserving_materials("Schleuse_Stock", parts, col)


def build_loops(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    """5 realistische 12-Gauge-Reservepatronen (gerippte rote Hülse, Messingkappe mit Rand
    & Zündhütchen) in verschraubter Halterschiene links am Kolben."""
    parts: list[bpy.types.Object] = []
    segs = 32 if high else 20
    bseg = 2 if high else 1

    plate = _prism_xz(
        "loop_plate",
        [(-25.8, 0.92), (-11.4, 2.42), (-11.4, 6.18), (-25.8, 5.08)],
        2.52,
        3.04,
        col,
        MAT_POLYMER,
        bevel=0.09,
        seg=bseg,
    )
    _tag_bake_group(plate, 31)
    parts.append(plate)
    for bx, bz in [(-25.1, 3.0), (-12.1, 4.3)]:
        lb = _torx_bolt_y(f"loop_bolt_{bx}", bx, 3.03, 1, bz, 0.26, col, MAT_STEEL_DARK, high)
        _tag_bake_group(lb, 32)
        parts.append(lb)

    for i in range(5):
        sx = -23.65 + i * 2.55
        sz_base = 0.65 + i * 0.34
        rot = Matrix.Rotation(math.radians(-11.0), 4, "Y")

        def shell_cyl(name: str, z_lo: float, z_hi: float, r0: float, r1: float, mat: int, s: int = segs) -> bpy.types.Object:
            bm = bmesh.new()
            bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=s, radius1=r0, radius2=r1, depth=z_hi - z_lo)
            bmesh.ops.translate(bm, vec=(0.0, 0.0, (z_lo + z_hi) * 0.5), verts=bm.verts)
            bmesh.ops.transform(bm, matrix=rot, verts=bm.verts)
            bmesh.ops.translate(bm, vec=(sx, 3.92, sz_base), verts=bm.verts)
            o = _make_obj(name, bm, col, mat)
            _bevel(o, 0.025, 1)
            return o

        # Rote 12ga-Kunststoffhülse (mit leicht eingezogenem Sterncrimp unten)
        parts.append(shell_cyl(f"shell_crimp_{i}", 0.00, 0.32, 0.84, 0.92, MAT_SHELL_RED))
        parts.append(shell_cyl(f"shell_hull_{i}", 0.28, 4.95, 0.92, 0.92, MAT_SHELL_RED))
        # Gealterte High-Brass-Kappe + Auszieherrand + Zündhütchen oben
        parts.append(shell_cyl(f"shell_brass_{i}", 4.90, 6.32, 0.96, 0.96, MAT_BRASS))
        parts.append(shell_cyl(f"shell_rim_{i}", 6.22, 6.46, 1.07, 1.06, MAT_BRASS))
        parts.append(shell_cyl(f"shell_primer_{i}", 6.40, 6.49, 0.30, 0.28, MAT_STEEL_RAW, s=14))
        # Geklemmte Polymer-Halteschlaufe
        parts.append(shell_cyl(f"shell_loop_{i}", 1.55, 3.95, 1.05, 1.05, MAT_POLYMER, s=20))

    # Durchgehende Klemmleiste + Nieten (getrennte Bake-Gruppen 31 & 32)
    lstrap = _prism_xz(
        "loop_strap",
        [(-25.1, 2.38), (-11.9, 3.72), (-11.9, 4.52), (-25.1, 3.18)],
        4.64,
        5.06,
        col,
        MAT_POLYMER,
        bevel=0.07,
        seg=bseg,
    )
    _tag_bake_group(lstrap, 31)
    parts.append(lstrap)
    for i in range(4):
        rx = -22.38 + i * 2.55
        rz = 3.05 + i * 0.34
        sr = _torx_bolt_y(f"strap_rivet_{i}", rx, 5.05, 1, rz, 0.17, col, MAT_BRASS, high)
        _tag_bake_group(sr, 32)
        parts.append(sr)
    return join_preserving_materials("Schleuse_Loops", parts, col)


def build_bells(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    """Abnehmbare Zwillings-Breacher-Mündungsaufsätze (X = 42.0..51.0, Muzzle_L/R = ±2.44)."""
    parts: list[bpy.types.Object] = []
    segs = 48 if high else 32
    bseg = 3 if high else 2

    for side in (-1, 1):
        y = 2.44 * side
        body = _cyl_x(f"breacher_{side}", 42.05, 51.00, y, 5.88, 2.16, 2.24, col, MAT_STEEL_DARK, segs=segs, bevel=0.05)
        bore = _cyl_x(f"breacher_bore_{side}", 44.50, 51.50, y, 5.88, 1.54, 1.54, col, MAT_STEEL_RAW, segs=segs, bevel=0.0)
        _bool_cut(body, bore)

        # 6 gezahnte Breacher-Abstandszacken vorn (X = 49.55..51.00)
        for k in range(6):
            ang = k * (math.tau / 6.0) + math.pi / 6.0
            cy_n = y + math.cos(ang) * 1.95
            cz_n = 5.88 + math.sin(ang) * 1.95
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            bmesh.ops.scale(bm, vec=(1.85, 0.88, 1.35), verts=bm.verts)
            bmesh.ops.transform(bm, matrix=Matrix.Rotation(ang, 4, "X"), verts=bm.verts)
            bmesh.ops.translate(bm, vec=(50.45, cy_n, cz_n), verts=bm.verts)
            _bool_cut(body, _make_obj(f"tooth_cut_{side}_{k}", bm, col, MAT_STEEL_DARK))

        # 4 radiale Gasports (X = 45.2..48.2)
        for k in range(4):
            ang = k * (math.tau / 4.0) + math.pi / 4.0
            cy_p = y + math.cos(ang) * 1.85
            cz_p = 5.88 + math.sin(ang) * 1.85
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            bmesh.ops.scale(bm, vec=(2.45, 0.58, 1.40), verts=bm.verts)
            bmesh.ops.transform(bm, matrix=Matrix.Rotation(ang, 4, "X"), verts=bm.verts)
            bmesh.ops.translate(bm, vec=(46.65, cy_p, cz_p), verts=bm.verts)
            _bool_cut(body, _make_obj(f"port_cut_{side}_{k}", bm, col, MAT_STEEL_DARK))

        parts.append(body)
        # Blanker Stahl-Laufkragen innen an der Bohrungsfase (leicht abgenutzt)
        parts.append(_cyl_x(f"breacher_collar_{side}", 42.00, 43.45, y, 5.88, 2.34, 2.32, col, MAT_STEEL_DARK, segs=segs, bevel=0.06))
        parts.append(_cyl_x(f"breacher_ring_{side}", 48.35, 48.88, y, 5.88, 2.31, 2.31, col, MAT_BRASS, segs=segs, bevel=0.04))

    parts.append(_box("breacher_bridge", 42.15, 47.40, -0.68, 0.68, 4.95, 7.25, col, MAT_STEEL_DARK, bevel=0.09, seg=bseg))
    return join_preserving_materials("Schleuse_Bells", parts, col)


def build_sight(col: bpy.types.Collection, high: bool) -> bpy.types.Object:
    """Abnehmbares geschütztes Ringvisier hinten (auf Sight Z=9.92) + geschütztes Korn vorn."""
    parts: list[bpy.types.Object] = []
    bseg = 3 if high else 2

    parts.append(_box("rear_sight_base", -2.10, 3.60, -1.78, 1.78, 9.92, 10.36, col, MAT_STEEL_DARK, bevel=0.06, seg=bseg))
    for side in (-1, 1):
        y0, y1 = (0.78, 1.52) if side > 0 else (-1.52, -0.78)
        parts.append(
            _prism_xz(
                f"rear_wing_{side}",
                [(-1.85, 10.28), (1.35, 10.28), (0.35, 11.04), (-1.55, 11.04)],
                y0,
                y1,
                col,
                MAT_STEEL_DARK,
                bevel=0.06,
                seg=bseg,
            )
        )
    ring = _cyl_x("ghost_ring", -1.45, -0.75, 0.0, 10.58, 0.46, 0.46, col, MAT_STEEL_DARK, segs=28, bevel=0.03)
    hole = _cyl_x("ghost_hole", -1.80, -0.40, 0.0, 10.58, 0.28, 0.28, col, MAT_STEEL_DARK, segs=24, bevel=0.0)
    _bool_cut(ring, hole)
    parts.append(ring)
    # Messing-Verstellrad & Kontrastpunkte
    parts.append(_cyl_y("sight_dial", -0.60, -2.04, -1.65, 10.45, 0.34, 0.34, col, MAT_BRASS, segs=20, bevel=0.03))
    parts.append(_torx_bolt_y("sight_clamp_bolt", 2.15, 1.76, 1, 10.14, 0.18, col, MAT_STEEL_RAW, high))

    parts.append(
        _prism_xz(
            "front_sight_base",
            [(44.50, 8.35), (48.20, 8.35), (47.90, 9.55), (45.20, 9.55)],
            -0.88,
            0.88,
            col,
            MAT_STEEL_DARK,
            bevel=0.07,
            seg=bseg,
        )
    )
    for side in (-1, 1):
        y0, y1 = (0.48, 0.85) if side > 0 else (-0.85, -0.48)
        parts.append(
            _prism_xz(
                f"front_wing_{side}",
                [(45.55, 9.48), (47.85, 9.48), (47.60, 10.72), (46.15, 10.72)],
                y0,
                y1,
                col,
                MAT_STEEL_DARK,
                bevel=0.05,
                seg=1,
            )
        )
    parts.append(_box("front_post", 46.55, 47.15, -0.16, 0.16, 9.48, 10.60, col, MAT_BRASS, bevel=0.03, seg=1))
    return join_preserving_materials("Schleuse_Sight", parts, col)


def build_ammo_gauge(col: bpy.types.Collection) -> bpy.types.Object:
    """Ammo_Schleuse mit exakten 0..1 UVs (U=0 vorn -> U=1 hinten, UV0.x < Fill)."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    # Zwei Seitenflächen, U läuft von Mündung (+X) nach hinten (-X); Y=±4.49 sichtbar vor armor_plate (±4.45)!
    quads = [
        ([(8.65, 4.49, 3.16), (2.75, 4.49, 3.16), (2.75, 4.49, 3.74), (8.65, 4.49, 3.74)],
         [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]),
        ([(8.65, -4.49, 3.74), (2.75, -4.49, 3.74), (2.75, -4.49, 3.16), (8.65, -4.49, 3.16)],
         [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]),
    ]
    for coords, uvs in quads:
        verts = [bm.verts.new(c) for c in coords]
        f = bm.faces.new(verts)
        f.material_index = MAT_AMMO
        for loop, uv in zip(f.loops, uvs):
            loop[uv_layer].uv = uv
    mesh = bpy.data.meshes.new("Ammo_Schleuse")
    bm.to_mesh(mesh)
    bm.free()
    for m in ensure_materials():
        mesh.materials.append(m)
    obj = bpy.data.objects.new("Ammo_Schleuse", mesh)
    col.objects.link(obj)
    return obj


def build_armature(col: bpy.types.Collection, name: str = "SK_Schleuse") -> bpy.types.Object:
    arm_data = bpy.data.armatures.new(name)
    arm_obj = bpy.data.objects.new(name, arm_data)
    col.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm_data.edit_bones
    created = {}
    for bname, head in BONE_HEADS.items():
        b = eb.new(bname)
        b.head = Vector(head)
        b.tail = Vector((head[0] + 2.0, head[1], head[2]))
        created[bname] = b
    for bname, b in created.items():
        if bname != "root":
            b.parent = created["root"]
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm_obj


def build_weapon(col: bpy.types.Collection, detail: str = "game") -> dict[str, bpy.types.Object]:
    high = detail == "high"
    return {
        "Schleuse_Body": build_body(col, high),
        "Schleuse_Bolt": build_bolt(col, high),
        "Schleuse_Trigger": build_trigger(col, high),
        "Schleuse_Magazine": build_magazine(col, high),
        "Schleuse_Stock": build_stock(col, high),
        "Schleuse_Loops": build_loops(col, high),
        "Schleuse_Bells": build_bells(col, high),
        "Schleuse_Sight": build_sight(col, high),
        "Ammo_Schleuse": build_ammo_gauge(col),
    }


def bvh_of(obj: bpy.types.Object, dx: float = 0.0) -> BVHTree:
    me = obj.data
    me.calc_loop_triangles()
    verts = [v.co + Vector((dx, 0.0, 0.0)) for v in me.vertices]
    tris = [t.vertices[:] for t in me.loop_triangles]
    return BVHTree.FromPolygons(verts, tris, all_triangles=True)


def verify_geometry(meshes: dict[str, bpy.types.Object]) -> dict:
    all_pts = []
    tri_counts = {}
    for name, obj in meshes.items():
        obj.data.calc_loop_triangles()
        tri_counts[name] = len(obj.data.loop_triangles)
        for v in obj.data.vertices:
            all_pts.append((v.co.x, -v.co.y, v.co.z))
    xs = [p[0] for p in all_pts]
    ys = [p[1] for p in all_pts]
    zs = [p[2] for p in all_pts]
    lo = Vector((min(xs), min(ys), min(zs)))
    hi = Vector((max(xs), max(ys), max(zs)))
    inside_pickup = all(lo[i] >= PICKUP_MIN_UE[i] and hi[i] <= PICKUP_MAX_UE[i] for i in range(3))

    body_bvh = bvh_of(meshes["Schleuse_Body"])
    mag_bvh = bvh_of(meshes["Schleuse_Magazine"])
    trig_bvh = bvh_of(meshes["Schleuse_Trigger"])
    bells_bvh = bvh_of(meshes["Schleuse_Bells"])
    pump_overlaps = {}
    for step in range(25):
        dx = -PUMP_TRAVEL_CM * (step / 24.0)
        bolt_bvh = bvh_of(meshes["Schleuse_Bolt"], dx=dx)
        for tname, tbvh in [
            ("Schleuse_Body", body_bvh),
            ("Schleuse_Magazine", mag_bvh),
            ("Schleuse_Trigger", trig_bvh),
            ("Schleuse_Bells", bells_bvh),
        ]:
            hits = bolt_bvh.overlap(tbvh)
            if hits:
                pump_overlaps[f"{tname}@step{step}"] = len(hits)

    bone_to_mesh = {v: k for k, v in MESH_TO_BONE.items() if k != "Ammo_Schleuse"}
    bvhs = {mname: bvh_of(obj) for mname, obj in meshes.items()}
    socket_dist = {}
    for sname, (bone, pt) in SOCKETS_BLENDER.items():
        if sname == "Stock":
            tmesh = "Schleuse_Stock"
        elif sname == "MagTarget":
            tmesh = "Schleuse_Magazine"
        else:
            tmesh = bone_to_mesh[bone]
        _, _, _, dist = bvhs[tmesh].find_nearest(Vector(pt))
        socket_dist[sname] = round(float(dist), 4)
    _, _, _, dist_m6 = bvhs["Schleuse_Bolt"].find_nearest(Vector((20.25, -2.44, -2.02)))
    socket_dist["Foregrip_L_minus6cm"] = round(float(dist_m6), 4)
    _, _, _, dist_m10 = bvhs["Schleuse_Bolt"].find_nearest(Vector((16.25, -2.44, -2.02)))
    socket_dist["Foregrip_L_minus10cm"] = round(float(dist_m10), 4)

    bolt_xs = [v.co.x for v in meshes["Schleuse_Bolt"].data.vertices if v.co.z < 2.2]
    forend_rear_rest = min(bolt_xs)
    forend_rear_back = forend_rear_rest - PUMP_TRAVEL_CM
    mag_front = max(v.co.x for v in meshes["Schleuse_Magazine"].data.vertices)

    return {
        "triangles": tri_counts,
        "triangles_total": sum(tri_counts.values()),
        "ue_bounds_cm": {
            "min": [round(lo.x, 3), round(lo.y, 3), round(lo.z, 3)],
            "max": [round(hi.x, 3), round(hi.y, 3), round(hi.z, 3)],
            "size": [round(hi.x - lo.x, 3), round(hi.y - lo.y, 3), round(hi.z - lo.z, 3)],
        },
        "inside_pickup_collision": inside_pickup,
        "pump_positions_checked": 25,
        "pump_travel_cm": PUMP_TRAVEL_CM,
        "pump_overlaps": pump_overlaps,
        "forend_rear_rest_cm": round(forend_rear_rest, 3),
        "forend_rear_full_back_cm": round(forend_rear_back, 3),
        "clearance_to_magazine_cm": round(forend_rear_back - mag_front, 3),
        "socket_surface_distance_cm": socket_dist,
    }
