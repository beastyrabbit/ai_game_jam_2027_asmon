"""Phase-1 Blockmodell für Schrotflinte („04 Schleuse“ / „Door Opener“).

Baut das Proportions- und Baugruppen-Blockmodell in Blender (Einheiten: cm,
+X nach vorn, +Y nach links, +Z nach oben, Ursprung Grip_R = (0, 0, 0)),
prüft Repetierweg (bolt: 0 bis -3,35 cm über 25 Stellungen), Baugruppen-
Kollisionen, Socket-Abstände und Hüllmaße gegen Schleuse.json und rendert
volle 1920x1080 Grau- und Draht-Prüfbilder.

Aufruf (immer über gemeinsame Sperre):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/weapons/schleuse_v2/blockmodell.py
"""

from __future__ import annotations

import json
import math
import os
import subprocess
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree

REPO_ROOT = Path(__file__).resolve().parents[3]
WEBP_DIR = REPO_ROOT / "_bmad-output" / "3d-schrotflinte" / "bilder"
LOCAL_OUT = Path.home() / ".local" / "share" / "down-comes-heaven" / "schrotflinte-block"

PUMP_TRAVEL_CM = 3.35

# Exakte Knochenköpfe (Blender cm) aus Schleuse.json / schleuse.py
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

# Exakte Sockets in Blender-Koordinaten (Y_Blender = -Y_UE)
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


def reset_scene() -> bpy.types.Scene:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01  # 1 Blender unit = 1 cm
    return scene


def make_obj(name: str, bm: bmesh.types.BMesh, col: bpy.types.Collection) -> bpy.types.Object:
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    col.objects.link(obj)
    return obj


def add_bevel(obj: bpy.types.Object, width: float = 0.10, segments: int = 2, angle_deg: float = 28.0) -> bpy.types.Object:
    if width <= 0:
        return obj
    mod = obj.modifiers.new("Bevel", "BEVEL")
    mod.width = width
    mod.segments = segments
    mod.limit_method = "ANGLE"
    mod.angle_limit = math.radians(angle_deg)
    mod.miter_outer = "MITER_ARC"
    mod.harden_normals = False
    apply_modifiers(obj)
    return obj


def apply_modifiers(obj: bpy.types.Object) -> None:
    depsgraph = bpy.context.evaluated_depsgraph_get()
    eval_obj = obj.evaluated_get(depsgraph)
    new_mesh = bpy.data.meshes.new_from_object(eval_obj)
    old_mesh = obj.data
    obj.modifiers.clear()
    obj.data = new_mesh
    if old_mesh.users == 0:
        bpy.data.meshes.remove(old_mesh)


def bool_cut(target: bpy.types.Object, cutter: bpy.types.Object) -> None:
    mod = target.modifiers.new("Cut", "BOOLEAN")
    mod.operation = "DIFFERENCE"
    mod.solver = "EXACT"
    mod.object = cutter
    apply_modifiers(target)
    bpy.data.objects.remove(cutter, do_unlink=True)


def set_auto_smooth(obj: bpy.types.Object, angle_deg: float = 34.0) -> None:
    mesh = obj.data
    # Smooth shading with weighted sharp edges by angle
    n = len(mesh.polygons)
    mesh.polygons.foreach_set("use_smooth", [True] * n)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    thresh = math.radians(angle_deg)
    for e in bm.edges:
        if len(e.link_faces) == 2:
            e.smooth = e.calc_face_angle(0.0) < thresh
        else:
            e.smooth = False
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()


def box_part(
    name: str,
    x0: float,
    x1: float,
    y0: float,
    y1: float,
    z0: float,
    z1: float,
    col: bpy.types.Collection,
    bevel: float = 0.08,
    seg: int = 2,
) -> bpy.types.Object:
    bm = bmesh.new()
    sx, sy, sz = x1 - x0, y1 - y0, z1 - z0
    cx, cy, cz = (x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(sx, sy, sz), verts=bm.verts)
    bmesh.ops.translate(bm, vec=(cx, cy, cz), verts=bm.verts)
    obj = make_obj(name, bm, col)
    if bevel > 0:
        add_bevel(obj, bevel, seg)
    return obj


def prism_xz(
    name: str,
    pts_xz: list[tuple[float, float]],
    y0: float,
    y1: float,
    col: bpy.types.Collection,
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
    obj = make_obj(name, bm, col)
    if bevel > 0:
        add_bevel(obj, bevel, seg)
    return obj


def cyl_x(
    name: str,
    x0: float,
    x1: float,
    cy: float,
    cz: float,
    r0: float,
    r1: float | None,
    col: bpy.types.Collection,
    segs: int = 32,
    bevel: float = 0.05,
) -> bpy.types.Object:
    if r1 is None:
        r1 = r0
    bm = bmesh.new()
    length = x1 - x0
    bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segs,
        radius1=r0,
        radius2=r1,
        depth=length,
    )
    rot = Matrix.Rotation(math.pi * 0.5, 4, "Y")
    bmesh.ops.transform(bm, matrix=rot, verts=bm.verts)
    bmesh.ops.translate(bm, vec=((x0 + x1) * 0.5, cy, cz), verts=bm.verts)
    obj = make_obj(name, bm, col)
    if bevel > 0:
        add_bevel(obj, bevel, 2)
    return obj


def cyl_y(
    name: str,
    cx: float,
    y0: float,
    y1: float,
    cz: float,
    r: float,
    col: bpy.types.Collection,
    segs: int = 20,
    bevel: float = 0.03,
) -> bpy.types.Object:
    bm = bmesh.new()
    length = y1 - y0
    bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segs,
        radius1=r,
        radius2=r,
        depth=length,
    )
    rot = Matrix.Rotation(-math.pi * 0.5, 4, "X")
    bmesh.ops.transform(bm, matrix=rot, verts=bm.verts)
    bmesh.ops.translate(bm, vec=(cx, (y0 + y1) * 0.5, cz), verts=bm.verts)
    obj = make_obj(name, bm, col)
    if bevel > 0:
        add_bevel(obj, bevel, 1)
    return obj


def loft_x(
    name: str,
    stations: list[tuple[float, list[tuple[float, float]]]],
    col: bpy.types.Collection,
    bevel: float = 0.12,
    seg: int = 2,
) -> bpy.types.Object:
    bm = bmesh.new()
    rings = []
    for x, profile_yz in stations:
        rings.append([bm.verts.new((x, y, z)) for y, z in profile_yz])
    for r0, r1 in zip(rings, rings[1:]):
        n = len(r0)
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([r0[i], r1[i], r1[j], r0[j]])
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    obj = make_obj(name, bm, col)
    if bevel > 0:
        add_bevel(obj, bevel, seg)
    return obj


def join_objects(name: str, objs: list[bpy.types.Object], col: bpy.types.Collection) -> bpy.types.Object:
    bm = bmesh.new()
    for o in objs:
        me = o.data
        temp_bm = bmesh.new()
        temp_bm.from_mesh(me)
        temp_bm.transform(o.matrix_world)
        # Copy into combined bmesh
        vert_map = [bm.verts.new(v.co) for v in temp_bm.verts]
        for f in temp_bm.faces:
            try:
                bm.faces.new([vert_map[v.index] for v in f.verts])
            except ValueError:
                pass
        temp_bm.free()
        bpy.data.objects.remove(o, do_unlink=True)
        if me.users == 0:
            bpy.data.meshes.remove(me)
    out = make_obj(name, bm, col)
    set_auto_smooth(out, 35.0)
    return out


def rounded_rect_yz(hw: float, z0: float, z1: float, ch_top: float, ch_bot: float) -> list[tuple[float, float]]:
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


def build_body(col: bpy.types.Collection) -> bpy.types.Object:
    parts: list[bpy.types.Object] = []

    # 1. Systemkasten-Grundkörper (Receiver Core):
    # Oben X=-9.0..16.2, unten abgestuft auf X=12.55 für vollen Pump-Rücklauf!
    upper_rec = loft_x(
        "rec_upper",
        [
            (-9.0, rounded_rect_yz(3.20, 3.60, 8.65, 0.70, 0.35)),
            (-6.5, rounded_rect_yz(3.75, 3.55, 9.15, 0.85, 0.35)),
            (13.2, rounded_rect_yz(3.85, 3.55, 9.15, 0.85, 0.35)),
            (16.2, rounded_rect_yz(3.70, 3.70, 8.75, 0.80, 0.40)),
        ],
        col,
        bevel=0.10,
    )
    # Unterer Systemkasten-Körper (endet bei X=11.95, damit erweiterter Pump-Vorderschaft bis X=12.05 frei läuft!)
    lower_rec = loft_x(
        "rec_lower",
        [
            (-8.8, rounded_rect_yz(2.85, 0.75, 4.10, 0.20, 0.55)),
            (-5.0, rounded_rect_yz(3.55, -0.35, 4.10, 0.20, 0.65)),
            (11.75, rounded_rect_yz(3.55, -0.35, 4.10, 0.20, 0.65)),
            (11.95, rounded_rect_yz(3.20, 0.35, 4.10, 0.20, 0.50)),
        ],
        col,
        bevel=0.09,
    )

    # Echte Auswurffenster-Tasche rechts (Y_bl < 0, um Eject = (10.0, -4.45, 6.51))
    eject_cut = box_part("eject_cut", 4.60, 12.90, -4.95, -1.80, 5.28, 7.76, col, bevel=0.22, seg=3)
    bool_cut(upper_rec, eject_cut)
    # Interner Rücklaufkanal im Systemkasten für den Verschlussblock (X = 2.00..12.90, Y = -3.66..-1.80)
    bolt_pocket = box_part("bolt_pocket", 2.00, 12.90, -3.66, -1.80, 5.28, 7.76, col, bevel=0.06, seg=1)
    bool_cut(upper_rec, bolt_pocket)

    # Gefräste Führungsnuten für die doppelten Repetierschienen (Y = ±3.18, außerhalb der Kassette!)
    for side in (-1, 1):
        y_lo = 2.92 if side > 0 else -3.75
        y_hi = 3.75 if side > 0 else -2.92
        rail_slot = box_part(
            f"rail_slot_{side}",
            8.50,
            16.60,
            y_lo,
            y_hi,
            2.36,
            3.34,
            col,
            bevel=0.04,
            seg=1,
        )
        bool_cut(lower_rec, rail_slot)

    # Magazinschacht-Aussparung unten (für 6-Schuss-Kassette X=8.38..11.70)
    mag_cut = box_part("mag_cut", 8.20, 11.88, -3.02, 3.02, -1.50, 5.25, col, bevel=0.06, seg=1)
    bool_cut(lower_rec, mag_cut)
    parts.extend([upper_rec, lower_rec])

    # 2. Abgeschrägte seitliche Schutzbleche (Spare/Sturmgewehr-Stil, |Y| bis 4.45)
    # Unten auf X<=11.95 zurückgenommen, damit der bis -10 cm nach hinten verlängerte Vorderschaft
    # und die Stützhand frei laufen; oben bis X=13.30 zum Einfassen von Auswurffenster & Siegel.
    plate_l = prism_xz(
        "armor_plate_l",
        [(-5.6, 2.0), (-2.2, 0.35), (11.82, 0.35), (11.92, 3.55), (13.30, 4.10), (13.30, 8.38), (-4.0, 8.38)],
        3.68,
        4.45,
        col,
        bevel=0.14,
        seg=2,
    )
    # Siegel-Vertiefung / Auflage links
    seal_frame = box_part("seal_pad", 6.25, 10.35, 4.30, 4.48, 5.20, 7.30, col, bevel=0.06)
    parts.extend([plate_l, seal_frame])

    # Rechts (mit sauberem Auswurffenster-Ausschnitt um Eject=(10.0, -4.45, 6.51))
    plate_r = prism_xz(
        "armor_plate_r",
        [(-5.6, 2.0), (-2.2, 0.35), (11.82, 0.35), (11.92, 3.55), (13.30, 4.10), (13.30, 8.38), (-4.0, 8.38)],
        -4.45,
        -3.68,
        col,
        bevel=0.14,
        seg=2,
    )
    eject_plate_cut = box_part("eject_p_cut", 4.62, 12.82, -4.95, -3.20, 5.26, 7.72, col, bevel=0.22, seg=3)
    bool_cut(plate_r, eject_plate_cut)
    parts.append(plate_r)

    # Auswurffenster-Rahmenfase / Deflektor-Lippe hinten
    parts.append(box_part("brass_deflector", 3.25, 4.45, -4.62, -3.85, 5.35, 7.65, col, bevel=0.10))

    # Schrauben & Querstifte am Systemkasten
    for side in (-1, 1):
        for bx, bz, r in [(-3.6, 7.2, 0.28), (-3.8, 2.2, 0.28), (11.0, 1.55, 0.26), (1.0, 1.45, 0.24), (5.4, 1.45, 0.24)]:
            y0, y1 = (4.20, 4.54) if side > 0 else (-4.54, -4.20)
            parts.append(cyl_y(f"rec_bolt_{side}_{bx}", bx, y0, y1, bz, r, col, segs=12, bevel=0.03))

    # Seitlicher Munitionsanzeige-Rahmen (Ammo_Schleuse sitzt tief gefasst darin)
    for side in (-1, 1):
        y0, y1 = (4.25, 4.56) if side > 0 else (-4.56, -4.25)
        frame = box_part(f"ammo_frame_{side}", 2.25, 9.15, y0, y1, 2.85, 4.05, col, bevel=0.07)
        cut = box_part(
            f"ammo_cut_{side}",
            2.65,
            8.75,
            y0 - 0.15 if side < 0 else y0 + 0.08,
            y1 + 0.15 if side > 0 else y1 - 0.08,
            3.12,
            3.78,
            col,
            bevel=0.04,
            seg=1,
        )
        bool_cut(frame, cut)
        parts.append(frame)

    # 3. Gefaster unterer Lade-/Magazinschacht + zurückgesetzte Ladeklappe (Vorderkante X<=11.92)
    magwell = loft_x(
        "magwell_collar",
        [
            (7.55, rounded_rect_yz(3.45, -1.35, 0.50, 0.15, 0.30)),
            (8.25, rounded_rect_yz(3.55, -1.45, 0.50, 0.15, 0.25)),
            (11.78, rounded_rect_yz(3.55, -1.45, 0.50, 0.15, 0.25)),
            (11.92, rounded_rect_yz(3.25, -1.15, 0.50, 0.15, 0.25)),
        ],
        col,
        bevel=0.08,
    )
    mw_cut = box_part("mw_cut", 8.22, 11.86, -3.02, 3.02, -2.00, 1.20, col, bevel=0.08, seg=1)
    bool_cut(magwell, mw_cut)
    parts.append(magwell)
    # Innenliegende/bündige Ladeklappen-Führungslippe am Schacht (endet bei X=11.92, kein Überstand in den Pumpweg)
    parts.append(box_part("lifter_lip", 11.72, 11.92, -2.10, 2.10, -1.25, -0.45, col, bevel=0.04, seg=1))
    # Magazin-Entriegelungshebel beidseitig am Schacht
    for side in (-1, 1):
        y0, y1 = (3.30, 3.82) if side > 0 else (-3.82, -3.30)
        parts.append(box_part(f"mag_release_{side}", 7.35, 8.35, y0, y1, -0.95, 0.05, col, bevel=0.06))

    # 4. Obere Picatinny-Schiene / Visiersockel (Oberkante genau Z = 9.92 für Socket Sight)
    parts.append(box_part("rail_base", -3.20, 13.60, -1.55, 1.55, 8.95, 9.55, col, bevel=0.06))
    # 13 Picatinny-Querrippen
    for i in range(13):
        rx = -2.80 + i * 1.25
        parts.append(box_part(f"pic_lug_{i}", rx, rx + 0.72, -1.68, 1.68, 9.48, 9.92, col, bevel=0.04, seg=1))

    # 5. Zwillingsläufe (Y = ±2.44, Z = 5.88, X = 13.8..42.15)
    for side in (-1, 1):
        y = 2.44 * side
        # Hauptlaufrohr (dickwandiger Gefechtslauf)
        barrel = cyl_x(f"barrel_{side}", 14.0, 42.15, y, 5.88, 1.88, 1.84, col, segs=32, bevel=0.04)
        # Lauf-Kammerbund am Übergang zum Systemkasten
        breech = cyl_x(f"breech_{side}", 13.6, 17.6, y, 5.88, 2.08, 2.02, col, segs=28, bevel=0.06)
        parts.extend([barrel, breech])

    # Zentraler oberer Laufsteg (Verbindungsrippe zwischen den beiden Läufen)
    parts.append(box_part("barrel_rib", 13.8, 44.6, -0.82, 0.82, 6.70, 8.45, col, bevel=0.08))
    # Vordere Lauf-/Führungsrohr-Klemmbrücke (X = 38.0..40.4)
    clamp = prism_xz(
        "barrel_clamp",
        [(38.0, 0.05), (40.4, 0.05), (40.4, 7.65), (38.0, 7.65)],
        -2.35,
        2.35,
        col,
        bevel=0.10,
    )
    parts.append(clamp)
    for side in (-1, 1):
        parts.append(cyl_x(f"clamp_ring_{side}", 38.05, 40.35, 2.44 * side, 5.88, 2.10, 2.10, col, segs=28, bevel=0.06))
        parts.append(cyl_y(f"clamp_bolt_{side}", 39.20, 2.20 * side, 2.75 * side, 3.45, 0.34, col, segs=12, bevel=0.03))
    parts.append(cyl_x("clamp_tube_ring", 38.05, 40.35, 0.0, 1.27, 1.92, 1.92, col, segs=24, bevel=0.06))

    # 6. Gelochter Hitzeschild über den Zwillingsläufen (mit echtem Luftspalt!)
    shield_outer = loft_x(
        "heat_shield",
        [
            (17.7, [(-4.52, 5.55), (-4.42, 7.45), (-3.25, 8.38), (3.25, 8.38), (4.42, 7.45), (4.52, 5.55),
                    (4.20, 5.55), (4.10, 7.25), (3.08, 8.08), (-3.08, 8.08), (-4.10, 7.25), (-4.20, 5.55)]),
            (37.7, [(-4.48, 5.55), (-4.38, 7.42), (-3.22, 8.35), (3.22, 8.35), (4.38, 7.42), (4.48, 5.55),
                    (4.16, 5.55), (4.06, 7.22), (3.05, 8.05), (-3.05, 8.05), (-4.06, 7.22), (-4.16, 5.55)]),
        ],
        col,
        bevel=0.04,
        seg=1,
    )
    # Echte geometrische Kühlschlitze im Hitzeschild (seitlich & oben-schräg)
    for i in range(7):
        sx = 19.2 + i * 2.55
        slot_side = box_part(f"hs_slot_s_{i}", sx, sx + 1.55, -5.0, 5.0, 6.20, 7.05, col, bevel=0.14, seg=2)
        bool_cut(shield_outer, slot_side)
        for side in (-1, 1):
            slot_top = box_part(
                f"hs_slot_t_{side}_{i}",
                sx + 0.15,
                sx + 1.40,
                side * 2.35 - 0.52,
                side * 2.35 + 0.52,
                7.65,
                8.80,
                col,
                bevel=0.12,
                seg=2,
            )
            bool_cut(shield_outer, slot_top)
    parts.append(shield_outer)
    # Vordere & hintere Hitzeschild-Spannbänder
    for bx in (17.7, 36.8):
        parts.append(box_part(f"hs_band_{bx}", bx, bx + 0.90, -4.58, 4.58, 5.45, 5.95, col, bevel=0.04))

    # 7. Zentrales unteres Führungs- & Magazinrohr (Z = 1.27, R = 1.50, X = 11.85..43.6)
    parts.append(cyl_x("guide_tube", 11.85, 41.6, 0.0, 1.27, 1.50, 1.50, col, segs=28, bevel=0.04))
    # Gerändelte Endkappe vorn
    parts.append(cyl_x("tube_cap", 41.1, 44.05, 0.0, 1.27, 1.88, 1.82, col, segs=24, bevel=0.08))
    parts.append(cyl_x("tube_cap_nose", 43.95, 44.30, 0.0, 1.27, 1.42, 1.32, col, segs=24, bevel=0.04))

    # 8. Ergonomischer Pistolengriff (zentriert auf Grip_R = (0,0,0), Boden Z = -11.15)
    grip_core = prism_xz(
        "pistol_grip",
        [
            (-5.40, 1.30),
            (0.62, 1.28),
            (0.60, -1.50),
            (-0.25, -2.45),
            (-0.70, -4.20),
            (-1.60, -8.10),
            (-1.72, -10.55),
            (-7.15, -10.55),
            (-6.95, -8.60),
            (-5.25, -2.50),
            (-5.50, -1.65),
            (-6.35, -0.80),
        ],
        -1.65,
        1.65,
        col,
        bevel=0.45,
        seg=3,
    )
    parts.append(grip_core)
    # Griffschalen mit rutschfesten Querrippen
    for side in (-1, 1):
        y0, y1 = (1.35, 1.82) if side > 0 else (-1.82, -1.35)
        parts.append(
            prism_xz(
                f"grip_panel_{side}",
                [(-4.4, -1.2), (-1.1, -1.6), (-1.25, -3.5), (-2.45, -9.6), (-6.25, -9.6), (-6.15, -8.5)],
                y0,
                y1,
                col,
                bevel=0.14,
                seg=2,
            )
        )
        for i in range(9):
            gx = -4.25 - i * 0.17
            gz = -2.65 - i * 0.72
            ry0, ry1 = (1.76, 1.94) if side > 0 else (-1.94, -1.76)
            parts.append(
                prism_xz(
                    f"grip_rib_{side}_{i}",
                    [(gx, gz), (gx + 2.30, gz - 0.45), (gx + 2.26, gz - 0.72), (gx - 0.05, gz - 0.27)],
                    ry0,
                    ry1,
                    col,
                    bevel=0.03,
                    seg=1,
                )
            )
    # Geflanschtes Griff-Bodenstück (Z = -11.15..-10.25)
    parts.append(box_part("grip_heel", -7.55, -1.50, -1.88, 1.88, -11.15, -10.25, col, bevel=0.12))

    # 9. Großzügiger Handschuh-Abzugsbügel (X = -1.2..7.95, Z = -4.15..1.05)
    guard = prism_xz(
        "trigger_guard",
        [(-1.05, 0.95), (7.90, 1.05), (7.45, -2.75), (6.15, -4.15), (0.15, -4.20), (-1.35, -3.20)],
        -0.92,
        0.92,
        col,
        bevel=0.14,
        seg=2,
    )
    guard_hole = prism_xz(
        "trigger_guard_hole",
        [(0.65, 1.50), (7.10, 1.38), (6.72, -2.45), (5.75, -3.45), (0.58, -3.50), (-0.18, -2.85)],
        -1.50,
        1.50,
        col,
        bevel=0.12,
        seg=2,
    )
    bool_cut(guard, guard_hole)
    parts.append(guard)

    return join_objects("Schleuse_Body", parts, col)


def build_bolt(col: bpy.types.Collection) -> bpy.types.Object:
    """Beweglicher Pump-Vorderschaft + doppelte Repetierschienen + Verschlussblock."""
    parts: list[bpy.types.Object] = []

    # 1. Ergonomischer Pump-Vorderschaft (X = 15.40..35.60 cm, 20.2 cm Greifzone!)
    # Deckt Foregrip_L = (26.25, -2.44, -2.02) UND bis zu 10 cm weiter hinten (16.25, -2.44, -2.02)
    # flächenbündig ab; fährt bei -3.35 cm auf X = 12.05 cm zurück (frei von Kassette X<=11.72 & Gehäuse X<=11.95).
    def forend_prof(w_top: float, w_mid: float, w_bot: float, z_bot: float, z_top: float) -> list[tuple[float, float]]:
        return [
            (-w_bot, z_bot),
            (w_bot, z_bot),
            (w_mid, z_bot + 1.05),
            (w_mid, z_top - 0.95),
            (w_top, z_top),
            (-w_top, z_top),
            (-w_mid, z_top - 0.95),
            (-w_mid, z_bot + 1.05),
        ]

    forend = loft_x(
        "pump_forend",
        [
            (15.40, forend_prof(2.55, 3.60, 2.30, -1.72, 3.25)),
            (16.15, forend_prof(2.85, 4.18, 2.68, -2.02, 3.35)),
            (34.55, forend_prof(2.85, 4.18, 2.68, -2.02, 3.35)),
            (35.60, forend_prof(2.50, 3.60, 2.25, -1.60, 3.25)),
        ],
        col,
        bevel=0.14,
        seg=2,
    )
    # Innenbohrung für das Führungsrohr (R = 1.68 -> 0.18 cm Laufspiel über R = 1.50!)
    bore = cyl_x("forend_bore", 14.90, 36.10, 0.0, 1.27, 1.68, 1.68, col, segs=28, bevel=0.0)
    bool_cut(forend, bore)
    # 10 tiefe griffige Querrillen (durchgehende taktische Pump-Riffelung von X=17.0 bis 33.8)
    for i in range(10):
        gx = 17.00 + i * 1.65
        groove = box_part(f"pump_groove_{i}", gx, gx + 0.62, -4.45, 4.45, -2.15, 2.55, col, bevel=0.08, seg=1)
        # Nur die äußere Haut einkerben (Kernrohr bleibt dickwandig)
        core_keep = cyl_x(f"keep_{i}", gx - 0.2, gx + 0.82, 0.0, 1.27, 2.85, 2.85, col, segs=24, bevel=0.0)
        bool_cut(groove, core_keep)
        bool_cut(forend, groove)
    parts.append(forend)

    # Integrierte, sauber gefaste Handstopp-Lippen vorn & hinten am Pumpgriff
    parts.append(
        prism_xz(
            "pump_stop_rear",
            [(15.48, -1.38), (16.45, -1.38), (16.28, -2.02), (15.62, -2.02)],
            -2.45,
            2.45,
            col,
            bevel=0.10,
            seg=2,
        )
    )
    parts.append(
        prism_xz(
            "pump_stop_front",
            [(34.35, -1.35), (35.55, -1.35), (35.40, -1.98), (34.55, -1.98)],
            -2.45,
            2.45,
            col,
            bevel=0.10,
            seg=2,
        )
    )

    # 2. Doppelte stählerne Repetierschienen (Action Bars, Y = ±3.18, außerhalb der Kassette |Y|<=2.84!)
    # Laufen von X = 12.70 (Ruhe) -> X = 9.35 (voll hinten) sauber in den gefrästen Gehäusenuten!
    for side in (-1, 1):
        bar = box_part(
            f"action_bar_{side}",
            12.70,
            21.50,
            side * 3.18 - 0.17,
            side * 3.18 + 0.17,
            2.52,
            3.18,
            col,
            bevel=0.04,
            seg=1,
        )
        parts.append(bar)

    # 3. Gekoppelter sichtbarer Verschlussblock im rechten Auswurffenster (Y_bl = -3.56..-2.05)
    # In Ruhe X = 6.15..12.45, bei -3.35 cm fährt er auf X = 2.80..9.10 sauber in die interne Tasche!
    bolt_block = box_part("bolt_carrier", 6.15, 12.45, -3.56, -2.05, 5.48, 7.54, col, bevel=0.09, seg=2)
    # Griff-/Auszieher-Nut auf der sichtbaren Verschlussflanke
    bolt_notch = box_part("bolt_notch", 7.30, 10.60, -3.80, -3.28, 6.15, 6.88, col, bevel=0.06, seg=1)
    bool_cut(bolt_block, bolt_notch)
    parts.append(bolt_block)

    return join_objects("Schleuse_Bolt", parts, col)


def build_trigger(col: bpy.types.Collection) -> bpy.types.Object:
    trig = prism_xz(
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
        bevel=0.11,
        seg=2,
    )
    set_auto_smooth(trig, 35.0)
    return trig


def build_magazine(col: bpy.types.Collection) -> bpy.types.Object:
    """6-Schuss-Wechselkassette (unten bündig auf MagTarget Z=-2.66, Flanke Magazine Y=+2.84)."""
    parts: list[bpy.types.Object] = []
    # Oberer Kassettenkörper (bleibt unter Z = 5.05, frei vom Verschlussblock)
    cassette = box_part("mag_body", 8.40, 11.68, -2.84, 2.84, -1.45, 5.05, col, bevel=0.10, seg=2)
    parts.append(cassette)
    # Griffiger Kassetten-Schuh / Bodenplatte (Z = -2.66..-1.35, X <= 11.72 für vollen -10cm-Vorderschaft-Rücklauf)
    shoe = box_part("mag_shoe", 8.28, 11.72, -3.08, 3.08, -2.66, -1.35, col, bevel=0.12, seg=2)
    parts.append(shoe)
    # 5 Griffrippen seitlich am Kassetten-Schuh
    for side in (-1, 1):
        y0, y1 = (2.98, 3.16) if side > 0 else (-3.16, -2.98)
        for i in range(5):
            rx = 8.65 + i * 0.62
            parts.append(box_part(f"mag_rib_{side}_{i}", rx, rx + 0.24, y0, y1, -2.42, -1.58, col, bevel=0.03, seg=1))
    # Sichtfenster-Streifen / Patronenanzeige im oberen Kassettenkörper (beim Nachladen sichtbar)
    for side in (-1, 1):
        y0, y1 = (2.78, 2.94) if side > 0 else (-2.94, -2.78)
        for x0 in (8.85, 10.12):
            parts.append(box_part(f"mag_shell_win_{side}_{x0}", x0, x0 + 0.92, y0, y1, 0.45, 4.45, col, bevel=0.04, seg=1))
    return join_objects("Schleuse_Magazine", parts, col)


def build_stock(col: bpy.types.Collection) -> bpy.types.Object:
    """Verstärkter taktischer Kolben + belüftete Gummischaftkappe + Charm-Öse."""
    parts: list[bpy.types.Object] = []

    # Hauptkörper des Kolbens (X = -30.75..-8.95, sauberer Flansch am Systemkasten)
    stock_body = loft_x(
        "stock_core",
        [
            (-30.75, rounded_rect_yz(2.65, -5.85, 5.75, 0.65, 0.55)),
            (-24.50, rounded_rect_yz(2.62, -3.55, 6.45, 0.72, 0.55)),
            (-16.00, rounded_rect_yz(2.55, -0.35, 7.25, 0.75, 0.55)),
            (-10.50, rounded_rect_yz(2.75, 1.05, 7.80, 0.65, 0.45)),
            (-8.95, rounded_rect_yz(3.05, 1.15, 8.20, 0.65, 0.40)),
        ],
        col,
        bevel=0.16,
        seg=2,
    )
    parts.append(stock_body)

    # Angedeutete ergonomische Wangenauflage (Cheek Rest)
    cheek = loft_x(
        "cheek_rest",
        [
            (-26.5, rounded_rect_yz(2.78, 4.90, 6.55, 0.85, 0.25)),
            (-20.0, rounded_rect_yz(2.82, 5.45, 7.15, 0.90, 0.25)),
            (-13.0, rounded_rect_yz(2.70, 5.95, 7.55, 0.85, 0.25)),
        ],
        col,
        bevel=0.12,
        seg=2,
    )
    parts.append(cheek)

    # Verschraubter Metall-Flansch am Übergang Kolben / Systemkasten
    parts.append(box_part("stock_collar", -10.10, -8.85, -3.15, 3.15, 1.25, 8.15, col, bevel=0.10))
    for side in (-1, 1):
        y0, y1 = (2.95, 3.28) if side > 0 else (-3.28, -2.95)
        parts.append(cyl_y(f"stock_bolt_{side}", -9.45, y0, y1, 4.70, 0.28, col, segs=12, bevel=0.03))

    # Belüftete Gummischaftkappe (X = -33.65..-30.78, Rückfläche berührt Stock=(-33.54, +2.38, -4.25))
    pad = prism_xz(
        "recoil_pad",
        [(-33.65, -6.35), (-30.80, -5.95), (-30.40, 5.85), (-33.10, 6.25)],
        -2.78,
        2.78,
        col,
        bevel=0.18,
        seg=2,
    )
    # 6 horizontale Kompressionsschlitze in der Gummischaftkappe
    for j in range(6):
        pz = -4.65 + j * 1.72
        px = -33.05 + j * 0.08
        vent = box_part(f"pad_vent_{j}", px, px + 1.55, -3.00, 3.00, pz, pz + 0.42, col, bevel=0.05, seg=1)
        bool_cut(pad, vent)
    # 2 versenkte Schraubenlöcher hinten in der Gummischaftkappe (wie im Referenzfoto 10)
    for sz in (-3.2, 3.1):
        hole = cyl_x(f"pad_screw_{sz}", -34.2, -32.2, 0.0, sz, 0.34, 0.34, col, segs=16, bevel=0.0)
        bool_cut(pad, hole)
    parts.append(pad)

    # Charm- / Riemenöse links am Kolben bei Charm = (-28.13, +3.18, -1.34)
    parts.append(cyl_y("charm_base", -28.13, 2.50, 3.18, -1.34, 0.72, col, segs=20, bevel=0.05))
    ring_o = cyl_y("charm_ring_o", -28.13, 3.02, 3.30, -1.34, 0.50, col, segs=20, bevel=0.03)
    ring_i = cyl_y("charm_ring_i", -28.13, 2.80, 3.55, -1.34, 0.28, col, segs=16, bevel=0.0)
    bool_cut(ring_o, ring_i)
    parts.append(ring_o)

    return join_objects("Schleuse_Stock", parts, col)


def build_loops(col: bpy.types.Collection) -> bpy.types.Object:
    """5 realistische 12-Gauge-Reservepatronen in verschraubter Halterschiene (links am Kolben)."""
    parts: list[bpy.types.Object] = []
    # Trägerplatte bündig auf linker Kolbenflanke um ShellLoop = (-18.5, +2.75, 4.0)
    plate = prism_xz(
        "loop_plate",
        [(-25.8, 0.90), (-11.4, 2.40), (-11.4, 6.20), (-25.8, 5.10)],
        2.55,
        3.05,
        col,
        bevel=0.09,
        seg=2,
    )
    parts.append(plate)
    # 2 Befestigungsschrauben an der Trägerplatte
    for bx, bz in [(-25.1, 3.0), (-12.1, 4.3)]:
        parts.append(cyl_y(f"loop_mount_{bx}", bx, 2.95, 3.22, bz, 0.26, col, segs=12, bevel=0.02))

    # 5 zylindrische 12-Gauge-Patronen (gerippte Hülse + Messingkappe + Rand + Halteschlaufe)
    for i in range(5):
        sx = -23.65 + i * 2.55
        sz_base = 0.65 + i * 0.34
        tilt = math.radians(-11.0)
        rot = Matrix.Rotation(tilt, 4, "Y")

        def make_shell_part(name: str, z_lo: float, z_hi: float, r: float, segs: int = 22) -> bpy.types.Object:
            bm = bmesh.new()
            bmesh.ops.create_cone(
                bm,
                cap_ends=True,
                cap_tris=False,
                segments=segs,
                radius1=r,
                radius2=r,
                depth=z_hi - z_lo,
            )
            bmesh.ops.translate(bm, vec=(0.0, 0.0, (z_lo + z_hi) * 0.5), verts=bm.verts)
            bmesh.ops.transform(bm, matrix=rot, verts=bm.verts)
            bmesh.ops.translate(bm, vec=(sx, 3.92, sz_base), verts=bm.verts)
            o = make_obj(name, bm, col)
            add_bevel(o, 0.03, 1)
            return o

        # Kunststoffhülse
        parts.append(make_shell_part(f"shell_hull_{i}", 0.0, 4.95, 0.92))
        # Messingkappe (High-Brass)
        parts.append(make_shell_part(f"shell_brass_{i}", 4.90, 6.35, 0.97))
        # Auszieherrand oben
        parts.append(make_shell_part(f"shell_rim_{i}", 6.22, 6.46, 1.07))
        # Elastische/geklemmte Halteschlaufe rund um die Hülse
        parts.append(make_shell_part(f"shell_loop_{i}", 1.55, 3.95, 1.06, segs=18))

    # Durchgehende Klemmleiste mit Nieten vor den Schlaufen
    parts.append(
        prism_xz(
            "loop_strap",
            [(-25.1, 2.35), (-11.9, 3.70), (-11.9, 4.55), (-25.1, 3.20)],
            4.65,
            5.08,
            col,
            bevel=0.07,
            seg=2,
        )
    )
    return join_objects("Schleuse_Loops", parts, col)


def build_bells(col: bpy.types.Collection) -> bpy.types.Object:
    """Abnehmbare Zwillings-Breacher-Mündungsaufsätze (X = 42.0..51.0, Muzzle_L/R = ±2.44)."""
    parts: list[bpy.types.Object] = []

    for side in (-1, 1):
        y = 2.44 * side
        # Hauptkörper der Breacher-Krone
        body = cyl_x(f"breacher_{side}", 42.05, 51.00, y, 5.88, 2.16, 2.24, col, segs=32, bevel=0.05)
        # Tiefe echte Laufbohrung (bis X = 44.5)
        bore = cyl_x(f"breacher_bore_{side}", 44.50, 51.50, y, 5.88, 1.54, 1.54, col, segs=28, bevel=0.0)
        bool_cut(body, bore)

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
            tooth_cut = make_obj(f"tooth_cut_{side}_{k}", bm, col)
            bool_cut(body, tooth_cut)

        # 4 gefräste radiale Gasports dahinter (X = 45.2..48.2)
        for k in range(4):
            ang = k * (math.tau / 4.0) + math.pi / 4.0
            cy_p = y + math.cos(ang) * 1.85
            cz_p = 5.88 + math.sin(ang) * 1.85
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            bmesh.ops.scale(bm, vec=(2.45, 0.58, 1.40), verts=bm.verts)
            bmesh.ops.transform(bm, matrix=Matrix.Rotation(ang, 4, "X"), verts=bm.verts)
            bmesh.ops.translate(bm, vec=(46.65, cy_p, cz_p), verts=bm.verts)
            port_cut = make_obj(f"port_cut_{side}_{k}", bm, col)
            bool_cut(body, port_cut)

        parts.append(body)
        # Gestufter Klemm- & Hitzering am Ansatz
        parts.append(cyl_x(f"breacher_collar_{side}", 42.00, 43.45, y, 5.88, 2.34, 2.32, col, segs=32, bevel=0.06))
        parts.append(cyl_x(f"breacher_ring_{side}", 48.35, 48.88, y, 5.88, 2.30, 2.30, col, segs=32, bevel=0.04))

    # Massive mittlere Verbindungsbrücke zwischen beiden Breacher-Kronen
    parts.append(box_part("breacher_bridge", 42.15, 47.40, -0.68, 0.68, 4.95, 7.25, col, bevel=0.09))
    return join_objects("Schleuse_Bells", parts, col)


def build_sight(col: bpy.types.Collection) -> bpy.types.Object:
    """Abnehmbares geschütztes Ringvisier hinten (auf Sight Z=9.92) + geschütztes Korn vorn."""
    parts: list[bpy.types.Object] = []

    # Hinterer Visiersockel auf Picatinny-Schiene (X = -2.1..3.6, Z = 9.92..10.38)
    parts.append(box_part("rear_sight_base", -2.10, 3.60, -1.78, 1.78, 9.92, 10.36, col, bevel=0.06))
    # Zwei schützende Seitenwangen (Ohren) am Ringvisier (Z bis 11.04)
    for side in (-1, 1):
        y0, y1 = (0.78, 1.52) if side > 0 else (-1.52, -0.78)
        parts.append(
            prism_xz(
                f"rear_wing_{side}",
                [(-1.85, 10.28), (1.35, 10.28), (0.35, 11.04), (-1.55, 11.04)],
                y0,
                y1,
                col,
                bevel=0.06,
                seg=2,
            )
        )
    # Zentraler Ghost-Ring (Diopter, Oberkante <= 11.05 cm)
    ring = cyl_x("ghost_ring", -1.45, -0.75, 0.0, 10.58, 0.46, 0.46, col, segs=24, bevel=0.03)
    hole = cyl_x("ghost_hole", -1.80, -0.40, 0.0, 10.58, 0.28, 0.28, col, segs=20, bevel=0.0)
    bool_cut(ring, hole)
    parts.append(ring)
    # Verstellrad seitlich am Visier
    parts.append(cyl_y("sight_dial", -0.60, -2.02, -1.65, 10.45, 0.34, col, segs=16, bevel=0.03))

    # Geschütztes Korn vorn auf dem Laufsteg (X = 44.5..48.2, Z = 8.35..10.72)
    parts.append(
        prism_xz(
            "front_sight_base",
            [(44.50, 8.35), (48.20, 8.35), (47.90, 9.55), (45.20, 9.55)],
            -0.88,
            0.88,
            col,
            bevel=0.07,
        )
    )
    for side in (-1, 1):
        y0, y1 = (0.48, 0.85) if side > 0 else (-0.85, -0.48)
        parts.append(
            prism_xz(
                f"front_wing_{side}",
                [(45.55, 9.48), (47.85, 9.48), (47.60, 10.72), (46.15, 10.72)],
                y0,
                y1,
                col,
                bevel=0.05,
                seg=1,
            )
        )
    parts.append(box_part("front_post", 46.55, 47.15, -0.16, 0.16, 9.48, 10.62, col, bevel=0.03, seg=1))
    return join_objects("Schleuse_Sight", parts, col)


def build_ammo_gauge(col: bpy.types.Collection) -> bpy.types.Object:
    bm = bmesh.new()
    for y, flip in ((4.44, False), (-4.44, True)):
        verts = [
            bm.verts.new((8.65, y, 3.16)),
            bm.verts.new((2.75, y, 3.16)),
            bm.verts.new((2.75, y, 3.74)),
            bm.verts.new((8.65, y, 3.74)),
        ]
        bm.faces.new(list(reversed(verts)) if flip else verts)
    return make_obj("Ammo_Schleuse", bm, col)


def build_armature(col: bpy.types.Collection) -> bpy.types.Object:
    arm_data = bpy.data.armatures.new("SK_Schleuse_Block")
    arm_obj = bpy.data.objects.new("SK_Schleuse_Block", arm_data)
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


def bvh_of(obj: bpy.types.Object, dx: float = 0.0) -> BVHTree:
    me = obj.data
    me.calc_loop_triangles()
    verts = [v.co + Vector((dx, 0.0, 0.0)) for v in me.vertices]
    tris = [t.vertices[:] for t in me.loop_triangles]
    return BVHTree.FromPolygons(verts, tris, all_triangles=True)


def verify_model(meshes: dict[str, bpy.types.Object]) -> dict:
    # 1. Bounds in UE-Achsen (Y gespiegelt)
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

    # 2. Repetierweg-Kollisionsprüfung über 25 Stellungen (0 bis -3.35 cm)
    body_bvh = bvh_of(meshes["Schleuse_Body"])
    mag_bvh = bvh_of(meshes["Schleuse_Magazine"])
    trig_bvh = bvh_of(meshes["Schleuse_Trigger"])
    bells_bvh = bvh_of(meshes["Schleuse_Bells"])
    pump_overlaps = {}
    for step in range(25):
        frac = step / 24.0
        dx = -PUMP_TRAVEL_CM * frac
        bolt_bvh = bvh_of(meshes["Schleuse_Bolt"], dx=dx)
        for target_name, tbvh in [
            ("Schleuse_Body", body_bvh),
            ("Schleuse_Magazine", mag_bvh),
            ("Schleuse_Trigger", trig_bvh),
            ("Schleuse_Bells", bells_bvh),
        ]:
            hits = bolt_bvh.overlap(tbvh)
            if hits:
                key = f"{target_name}@step{step}"
                pump_overlaps[key] = len(hits)

    # 3. Socket-Abstände zur jeweils zugehörigen Baugruppe (cm)
    bone_to_mesh = {
        "root": "Schleuse_Body",
        "bolt": "Schleuse_Bolt",
        "trigger": "Schleuse_Trigger",
        "magazine": "Schleuse_Magazine",
        "loops": "Schleuse_Loops",
        "sight": "Schleuse_Sight",
        "stock": "Schleuse_Stock",
        "bells": "Schleuse_Bells",
    }
    bvhs = {mname: bvh_of(obj) for mname, obj in meshes.items()}
    socket_dist = {}
    for sname, (bone, pt) in SOCKETS_BLENDER.items():
        # Stock-Socket sitzt am Kolben-Mesh, MagTarget am unteren Kassetten-Schuh
        if sname == "Stock":
            target_mesh = "Schleuse_Stock"
        elif sname == "MagTarget":
            target_mesh = "Schleuse_Magazine"
        else:
            target_mesh = bone_to_mesh[bone]
        loc, _, _, dist = bvhs[target_mesh].find_nearest(Vector(pt))
        socket_dist[sname] = round(float(dist), 4)

    # 4. Mindestabstand Vorderschaft-Rückkante bei -3.35 cm zu Kassette & Abzugsbügel
    bolt_xs = [v.co.x for v in meshes["Schleuse_Bolt"].data.vertices if v.co.z < 2.2]
    forend_rear_rest = min(bolt_xs)
    forend_rear_back = forend_rear_rest - PUMP_TRAVEL_CM
    mag_front = max(v.co.x for v in meshes["Schleuse_Magazine"].data.vertices)
    guard_front = max(v.co.x for v in meshes["Schleuse_Body"].data.vertices if v.co.z < -1.5)

    # 5. Prüfung der erweiterten Greifzone bis -10 cm hinter Foregrip_L (X = 16.25 cm, Main „Dritte Runde“)
    _, _, _, dist_m10 = bvhs["Schleuse_Bolt"].find_nearest(Vector((16.25, -2.44, -2.02)))
    socket_dist["Foregrip_L_minus10cm"] = round(float(dist_m10), 4)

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
        "clearance_to_trigger_guard_cm": round(forend_rear_back - guard_front, 3),
        "socket_surface_distance_cm": socket_dist,
    }


def make_clay_material() -> bpy.types.Material:
    """Einheitliches mattes neutrales Graubild-Material ohne Textur/Normalenkarte."""
    mat = bpy.data.materials.new("Clay_Neutral")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.44, 0.45, 0.47, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.56
    bsdf.inputs["Metallic"].default_value = 0.0
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = 0.35
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.samples = 8
    ao.inputs["Distance"].default_value = 3.2
    ao.inputs["Color"].default_value = (0.46, 0.47, 0.49, 1.0)
    mix = nt.nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    mix.inputs["Factor"].default_value = 0.35
    mix.inputs[6].default_value = (0.46, 0.47, 0.49, 1.0)
    nt.links.new(ao.outputs["AO"], mix.inputs[7])
    nt.links.new(mix.outputs[2], bsdf.inputs["Base Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def make_wire_material() -> bpy.types.Material:
    mat = bpy.data.materials.new("Clay_Wire")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.04, 0.045, 0.055, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.85
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def setup_studio(scene: bpy.types.Scene) -> bpy.types.Object:
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 36
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.render.resolution_x = 1920
    scene.render.resolution_y = 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.use_stamp = False
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass

    world = bpy.data.worlds.new("Studio")
    scene.world = world
    world.use_nodes = True
    wn = world.node_tree.nodes
    wn.clear()
    w_out = wn.new("ShaderNodeOutputWorld")
    bg = wn.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = (0.13, 0.145, 0.165, 1.0)
    bg.inputs["Strength"].default_value = 0.75
    world.node_tree.links.new(bg.outputs["Background"], w_out.inputs["Surface"])

    # Drei-Punkt-Studiosetup mit Streiflicht für plastische Fasenlesbarkeit im Graubild
    lights = [
        ("Key_Right", (35.0, -78.0, 62.0), (10.0, 0.0, 3.0), 48000.0, (1.0, 0.96, 0.90), 52.0, 26.0),
        ("Key_Left", (18.0, 78.0, 52.0), (10.0, 0.0, 3.0), 34000.0, (0.86, 0.93, 1.0), 50.0, 24.0),
        ("Rim_Top", (-25.0, -18.0, 88.0), (12.0, 0.0, 5.0), 42000.0, (0.95, 0.97, 1.0), 70.0, 18.0),
        ("Fill_Under", (16.0, -28.0, -52.0), (14.0, 0.0, -1.0), 14000.0, (0.88, 0.90, 0.95), 60.0, 35.0),
    ]
    for lname, pos, tgt, energy, color, sx, sy in lights:
        ld = bpy.data.lights.new(lname, "AREA")
        ld.energy = energy
        ld.color = color
        ld.shape = "RECTANGLE"
        ld.size = sx
        ld.size_y = sy
        lo = bpy.data.objects.new(lname, ld)
        scene.collection.objects.link(lo)
        lo.location = Vector(pos)
        lo.rotation_euler = (Vector(tgt) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.clip_start = 0.5
    cam_data.clip_end = 2000.0
    cam_obj = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj
    return cam_obj


def point_camera(
    cam: bpy.types.Object,
    pos: tuple[float, float, float],
    target: tuple[float, float, float],
    lens: float = 65.0,
    ortho_scale: float | None = None,
) -> None:
    cam.location = Vector(pos)
    cam.rotation_euler = (Vector(target) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    if ortho_scale is not None:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = "PERSP"
        cam.data.lens = lens


def save_webp_clean(png_path: Path, webp_path: Path, quality: int = 88) -> None:
    """Konvertiert PNG nach WebP ohne Metadaten über System-Python + Pillow."""
    code = (
        "from PIL import Image; import sys; "
        "im = Image.open(sys.argv[1]).convert('RGB'); "
        "im.save(sys.argv[2], 'WEBP', quality=int(sys.argv[3]), method=6)"
    )
    subprocess.run(["/usr/bin/python3", "-c", code, str(png_path), str(webp_path), str(quality)], check=True)


def render_shot(scene: bpy.types.Scene, slug: str) -> Path:
    LOCAL_OUT.mkdir(parents=True, exist_ok=True)
    WEBP_DIR.mkdir(parents=True, exist_ok=True)
    png_path = LOCAL_OUT / f"{slug}.png"
    webp_path = WEBP_DIR / f"{slug}.webp"
    scene.render.filepath = str(png_path)
    bpy.ops.render.render(write_still=True)
    save_webp_clean(png_path, webp_path)
    return webp_path


def main() -> None:
    scene = reset_scene()
    col = bpy.data.collections.new("Schleuse_v2_Block")
    scene.collection.children.link(col)

    meshes = {
        "Schleuse_Body": build_body(col),
        "Schleuse_Bolt": build_bolt(col),
        "Schleuse_Trigger": build_trigger(col),
        "Schleuse_Magazine": build_magazine(col),
        "Schleuse_Stock": build_stock(col),
        "Schleuse_Loops": build_loops(col),
        "Schleuse_Bells": build_bells(col),
        "Schleuse_Sight": build_sight(col),
        "Ammo_Schleuse": build_ammo_gauge(col),
    }
    arm = build_armature(col)
    for name, obj in meshes.items():
        obj.parent = arm

    report = verify_model(meshes)
    LOCAL_OUT.mkdir(parents=True, exist_ok=True)
    (LOCAL_OUT / "blockmodell_checks.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("=== BLOCKMODELL CHECKS ===")
    print(json.dumps(report, indent=2))
    assert not report["pump_overlaps"], f"Pump-Kollision erkannt: {report['pump_overlaps']}"
    assert report["inside_pickup_collision"], "Modell überschreitet pickup_collision!"

    clay_mat = make_clay_material()
    wire_mat = make_wire_material()
    for obj in meshes.values():
        obj.data.materials.clear()
        obj.data.materials.append(clay_mat)

    cam = setup_studio(scene)

    # 1. Gesamt schräg (volle Waffe von Gummischaftkappe bis Breacher-Mündung im Bild!)
    point_camera(cam, (76.0, -116.0, 34.0), (8.5, 0.0, 0.5), lens=50.0)
    render_shot(scene, "schrotflinte-block-gesamt")

    # 2. Seite rechts (orthografisch: Auswurffenster, Verschluss, Ladeöffnung, Repetierschiene)
    point_camera(cam, (8.6, -120.0, 0.8), (8.6, 0.0, 0.8), ortho_scale=94.0)
    render_shot(scene, "schrotflinte-block-seite-rechts")

    # 3. Seite links (orthografisch: Schutzblech, Siegel-Fläche, Munitionsdisplay, Reservepatronen am Kolben)
    point_camera(cam, (8.6, 120.0, 0.8), (8.6, 0.0, 0.8), ortho_scale=94.0)
    render_shot(scene, "schrotflinte-block-seite-links")

    # 4. 50-cm-Detail (Systemkasten, Auswurffenster, Ladeklappe/Kassette, Repetierschienen, Pumpführung)
    point_camera(cam, (26.0, -45.0, -4.5), (14.5, -1.0, 2.2), lens=55.0)
    render_shot(scene, "schrotflinte-block-detail-50cm")

    # 5. Pumpstellung ganz hinten (-3,35 cm: Vorderschaft zurück, Verschluss im Auswurffenster geöffnet!)
    bolt_obj = meshes["Schleuse_Bolt"]
    bolt_obj.location.x = -PUMP_TRAVEL_CM
    bpy.context.view_layer.update()
    point_camera(cam, (28.0, -48.0, 6.0), (15.5, -1.0, 2.6), lens=58.0)
    render_shot(scene, "schrotflinte-block-pump-hinten")
    bolt_obj.location.x = 0.0
    bpy.context.view_layer.update()

    # 6. Gitternetz-Prüfbild (Wireframe-Overlay auf sauberem Graubild)
    wire_clones = []
    for obj in meshes.values():
        w = obj.copy()
        w.data = obj.data.copy()
        col.objects.link(w)
        w.data.materials.clear()
        w.data.materials.append(wire_mat)
        mod = w.modifiers.new("Wire", "WIREFRAME")
        mod.thickness = 0.032
        mod.offset = 0.015
        mod.use_replace = True
        mod.use_even_offset = False
        wire_clones.append(w)
    point_camera(cam, (76.0, -116.0, 34.0), (8.5, 0.0, 0.5), lens=50.0)
    render_shot(scene, "schrotflinte-block-draht")
    for w in wire_clones:
        me = w.data
        bpy.data.objects.remove(w, do_unlink=True)
        if me.users == 0:
            bpy.data.meshes.remove(me)

    # Lokale .blend-Sicherung außerhalb des Repos
    scene.render.filepath = "//"
    bpy.ops.wm.save_as_mainfile(filepath=str(LOCAL_OUT / "schleuse_v2_block.blend"), compress=True)
    print("FERTIG:", LOCAL_OUT)


if __name__ == "__main__":
    main()
