"""Phase-1-Blockmodell für Patience (Schweres Maschinengewehr).

Erzeugt das Proportions- und Baugruppen-Blockmodell samt 8-Knochen-Skelett,
11 Referenz-Sockets, Watchbill-Schuh- und Spare-Hand-Prüfkonturen sowie
fünf Graubild- und Draht-Prüfbildern in voller Auflösung (1920x1080).

Koordinatensystem (Blender-Arbeitsraum, 1 Einheit = 1 cm):
  +X vorn (Mündung), +Y links (Schauseite wie relikt.webp), +Z oben.
  Für Unreal Engine wird Y beim späteren Export gespiegelt (Y_UE = -Y_Blender).

Aufruf (immer über die gemeinsame Render-Sperre):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 blender -b \
    --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/weapons/patience_v2/blockmodell.py -- \
    --webp-dir _bmad-output/3d-patience/bilder
"""

import argparse
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

# ---------------------------------------------------------------------------
# Unveränderliche technische Grenzen (aus Patience.json & waffenschuh.md)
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

# Blender-Achsen (+Y = links, Y_Blender = -Y_UE)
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

# Watchbill ce823c74 in Waffenachsen (Waffenursprung liegt bei Z=+30 cm am Boden)
WATCHBILL_PLATE_CENTER = (1.0, 0.0, 17.69)
WATCHBILL_PLATE_SIZE = (16.0, 10.0, 4.1)  # Z in [15.64, 19.74]
WATCHBILL_GROUND_Z = -30.0
STORY_MARKS = (7, 8)


# ---------------------------------------------------------------------------
# Hilfsfunktionen für saubere BMesh-Hard-Surface-Geometrie
# ---------------------------------------------------------------------------


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01  # 1 BU = 1 cm
    return scene


def make_collection(name, parent=None):
    col = bpy.data.collections.new(name)
    (parent or bpy.context.scene.collection).children.link(col)
    return col


def make_clay_mat(name, gray, roughness=0.58, alpha=1.0, wire=False):
    mat = bpy.data.materials.new(name)
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Roughness"].default_value = roughness
    col = (*gray[:3], 1.0) if isinstance(gray, (tuple, list)) else (gray, gray, gray, 1.0)

    if wire:
        wf = nt.nodes.new("ShaderNodeWireframe")
        wf.use_pixel_size = True
        wf.inputs["Size"].default_value = 1.15
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.inputs[6].default_value = col
        mix.inputs[7].default_value = (0.04, 0.045, 0.055, 1.0)
        nt.links.new(wf.outputs["Fac"], mix.inputs[0])
        nt.links.new(mix.outputs[2], bsdf.inputs["Base Color"])
    else:
        bsdf.inputs["Base Color"].default_value = col

    if alpha < 0.999:
        bsdf.inputs["Alpha"].default_value = alpha
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def create_mesh_obj(name, bm, col, mat=None):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    col.objects.link(obj)
    if mat is not None:
        obj.data.materials.append(mat)
    return obj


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
    if any(vals):
        if "sharp_edge" in mesh.attributes:
            mesh.attributes.remove(mesh.attributes["sharp_edge"])
        attr = mesh.attributes.new("sharp_edge", "BOOLEAN", "EDGE")
        attr.data.foreach_set("value", vals)


def add_chamfer_box(bm, x0, x1, y0, y1, z0, z1, bevel=0.22, segs=1):
    cx, cy, cz = 0.5 * (x0 + x1), 0.5 * (y0 + y1), 0.5 * (z0 + z1)
    sx, sy, sz = (x1 - x0), (y1 - y0), (z1 - z0)
    res = bmesh.ops.create_cube(bm, size=1.0)
    verts = res["verts"]
    bmesh.ops.scale(bm, vec=(sx, sy, sz), verts=verts)
    bmesh.ops.translate(bm, vec=(cx, cy, cz), verts=verts)
    if bevel > 0.0:
        bw = min(bevel, min(sx, sy, sz) * 0.42)
        edges = list({e for v in verts for e in v.link_edges})
        bmesh.ops.bevel(
            bm,
            geom=edges,
            offset=bw,
            segments=segs,
            affect="EDGES",
            clamp_overlap=True,
        )
    return verts


def add_profile_extrude_y(bm, pts_xz, y0, y1, bevel=0.18, segs=1):
    """Extrudiert ein geschlossenes 2D-Profil (X, Z) von y0 nach y1 entlang Y."""
    v_front = [bm.verts.new((x, y0, z)) for (x, z) in pts_xz]
    v_back = [bm.verts.new((x, y1, z)) for (x, z) in pts_xz]
    faces = []
    n = len(pts_xz)
    faces.append(bm.faces.new(v_front))
    faces.append(bm.faces.new(list(reversed(v_back))))
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new([v_front[i], v_front[j], v_back[j], v_back[i]]))
    bmesh.ops.recalc_face_normals(bm, faces=faces)
    if bevel > 0.0:
        edges = list({e for f in faces for e in f.edges})
        bmesh.ops.bevel(
            bm,
            geom=edges,
            offset=bevel,
            segments=segs,
            affect="EDGES",
            clamp_overlap=True,
        )
    return faces


def add_cyl_x(bm, x0, x1, y, z, r0, r1=None, segs=24, cap=True):
    if r1 is None:
        r1 = r0
    mat = Matrix.Translation((0.5 * (x0 + x1), y, z)) @ Matrix.Rotation(math.pi / 2.0, 4, "Y")
    res = bmesh.ops.create_cone(
        bm,
        cap_ends=cap,
        cap_tris=False,
        segments=segs,
        radius1=r0,
        radius2=r1,
        depth=x1 - x0,
        matrix=mat,
    )
    return res["verts"]


def add_cyl_y(bm, x, y0, y1, z, r0, r1=None, segs=24, cap=True):
    if r1 is None:
        r1 = r0
    mat = Matrix.Translation((x, 0.5 * (y0 + y1), z)) @ Matrix.Rotation(-math.pi / 2.0, 4, "X")
    res = bmesh.ops.create_cone(
        bm,
        cap_ends=cap,
        cap_tris=False,
        segments=segs,
        radius1=r0,
        radius2=r1,
        depth=y1 - y0,
        matrix=mat,
    )
    return res["verts"]


def add_bolthead_y(bm, x, y_surf, z, side=1, r=0.34, h=0.20):
    y0 = y_surf if side > 0 else y_surf - h
    y1 = y_surf + h if side > 0 else y_surf
    add_cyl_y(bm, x, y0, y1, z, r, r * 0.9, segs=6)


def bool_cut_one(target_obj, cutter_bm, name="Cutter"):
    """Führt exakt einen sauberen Boolean-Schnitt aus und prüft das Ergebnis."""
    bmesh.ops.recalc_face_normals(cutter_bm, faces=cutter_bm.faces)
    cutter_mesh = bpy.data.meshes.new(name)
    cutter_bm.to_mesh(cutter_mesh)
    cutter_bm.free()
    cutter = bpy.data.objects.new(name, cutter_mesh)
    bpy.context.scene.collection.objects.link(cutter)

    orig_verts = [v.co.copy() for v in target_obj.data.vertices]
    orig_min = [min(p[i] for p in orig_verts) for i in range(3)]
    orig_max = [max(p[i] for p in orig_verts) for i in range(3)]

    solvers = []
    mod_probe = target_obj.modifiers.new("_Probe", "BOOLEAN")
    for s in ("MANIFOLD", "FLOAT", "FAST", "EXACT"):
        try:
            mod_probe.solver = s
            solvers.append(s)
        except TypeError:
            continue
    target_obj.modifiers.remove(mod_probe)

    for solver in solvers:
        mod = target_obj.modifiers.new("BoolCut", "BOOLEAN")
        mod.operation = "DIFFERENCE"
        mod.solver = solver
        mod.object = cutter
        deps = bpy.context.evaluated_depsgraph_get()
        eval_obj = target_obj.evaluated_get(deps)
        new_mesh = bpy.data.meshes.new_from_object(eval_obj)
        target_obj.modifiers.remove(mod)

        if len(new_mesh.vertices) > 0:
            nmin = [min(v.co[i] for v in new_mesh.vertices) for i in range(3)]
            nmax = [max(v.co[i] for v in new_mesh.vertices) for i in range(3)]
            valid = all(
                nmin[i] >= orig_min[i] - 0.05 and nmax[i] <= orig_max[i] + 0.05
                for i in range(3)
            )
            if valid:
                old_mesh = target_obj.data
                target_obj.data = new_mesh
                bpy.data.meshes.remove(old_mesh)
                bpy.data.objects.remove(cutter, do_unlink=True)
                bpy.data.meshes.remove(cutter_mesh)
                return True
        bpy.data.meshes.remove(new_mesh)

    bpy.data.objects.remove(cutter, do_unlink=True)
    bpy.data.meshes.remove(cutter_mesh)
    raise RuntimeError(f"Boolean cut failed or inverted on {target_obj.name} ({name})")


def join_objects(objs, name, col, default_mat):
    bm_all = bmesh.new()
    mat_list = []
    mat_index_map = {}

    for obj in objs:
        obj_mat = obj.data.materials[0] if len(obj.data.materials) > 0 else default_mat
        if obj_mat.name not in mat_index_map:
            mat_index_map[obj_mat.name] = len(mat_list)
            mat_list.append(obj_mat)
        m_idx = mat_index_map[obj_mat.name]

        bm_tmp = bmesh.new()
        bm_tmp.from_mesh(obj.data)
        bm_tmp.transform(obj.matrix_world)
        mesh_tmp = bpy.data.meshes.new("_tmp")
        bm_tmp.to_mesh(mesh_tmp)
        bm_tmp.free()

        prev_n = len(bm_all.faces)
        bm_all.from_mesh(mesh_tmp)
        bm_all.faces.ensure_lookup_table()
        for f in bm_all.faces[prev_n:]:
            f.material_index = m_idx

        bpy.data.meshes.remove(mesh_tmp)
        old_data = obj.data
        bpy.data.objects.remove(obj, do_unlink=True)
        bpy.data.meshes.remove(old_data)

    res = create_mesh_obj(name, bm_all, col, mat=None)
    for m in mat_list:
        res.data.materials.append(m)
    shade_auto(res, 34.0)
    return res


# ---------------------------------------------------------------------------
# Baugruppen-Bau (8 Knochen-Meshes + Ammo_Patience)
# ---------------------------------------------------------------------------


def build_body(col, mats):
    """Patience_Body (root): Gehäuse, Zuführdeckel, Griffe, Innenlauf, Gasrohr, Siegel."""
    pieces = []

    # 1. Hauptgehäuse-Rohling (einzeln als sauberer Solid für Booleans!)
    bm_hull = bmesh.new()
    add_profile_extrude_y(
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
        bevel=0.28,
        segs=2,
    )
    hull = create_mesh_obj("Body_Hull", bm_hull, col, mats["steel"])

    # Einzelschnitte auf dem sauberen Grundkörper:
    # a) Rechtes Auswurffenster (Eject bei X=8, Y=-7.16, Z=8.05)
    c_ej = bmesh.new()
    add_chamfer_box(c_ej, 3.8, 13.6, -6.5, -3.4, 5.45, 9.55, bevel=0.14)
    bool_cut_one(hull, c_ej, "Cut_Eject")

    # b) Linker Gurt-Zuführschacht (hohl für einlaufende Patronen, sauber innerhalb des Rahmens)
    c_feed = bmesh.new()
    add_chamfer_box(c_feed, 7.9, 14.0, 3.2, 6.8, 2.0, 5.45, bevel=0.12)
    bool_cut_one(hull, c_feed, "Cut_FeedPort")
    pieces.append(hull)

    # 2. Seitliche Panzer-/Verstärkungsplatten, Deckel, Schiene, Schacht & Schrauben (ohne Boolean-Konflikt)
    bm_det = bmesh.new()
    # Gestufte Gehäuseflanken (links ausgespart um den Gurt-Einlauf, rechts um Auswurf)
    add_profile_extrude_y(
        bm_det,
        [(-9.4, 2.4), (5.4, 2.4), (7.1, 5.8), (13.4, 5.8), (13.4, 10.3), (-8.2, 10.3), (-9.4, 8.8)],
        5.15,
        5.78,
        bevel=0.14,
    )
    add_profile_extrude_y(
        bm_det,
        [(-9.4, 2.4), (13.4, 2.4), (13.4, 5.2), (3.4, 5.2), (3.4, 10.3), (-8.2, 10.3), (-9.4, 8.8)],
        -5.78,
        -5.15,
        bevel=0.14,
    )
    # Linker Zuführ-Rahmen (schließt oben & hinten bündig ohne Spalt an Cut_FeedPort)
    add_chamfer_box(bm_det, 6.6, 14.6, 4.7, 6.2, 5.35, 6.55, bevel=0.14)
    add_chamfer_box(bm_det, 6.6, 8.05, 4.7, 6.2, 1.75, 6.45, bevel=0.12)
    # Schrauben/Nieten beidseitig
    for side in (-1, 1):
        for bx, bz in [(-8.6, 3.4), (-8.6, 9.0), (4.4, 3.5), (12.4, 9.4), (-0.8, 11.1)]:
            add_bolthead_y(bm_det, bx, 5.78 * side, bz, side=side, r=0.35, h=0.20)
    # Oberer Zuführdeckel mit Scharnier & Riegel
    add_chamfer_box(bm_det, -9.2, 13.4, -3.7, 3.7, 11.75, 13.25, bevel=0.22, segs=2)
    add_cyl_y(bm_det, 12.8, -4.2, 4.2, 12.4, 0.72, segs=16)
    add_chamfer_box(bm_det, -9.7, -7.9, -4.3, 4.3, 11.5, 12.95, bevel=0.14)
    # Picatinny-Schiene oben (exakt Z_max = 13.89 cm für Sight & payload!)
    add_chamfer_box(bm_det, -6.2, 10.4, -2.25, 2.25, 13.05, 13.64, bevel=0.08)
    for i in range(11):
        rx = -5.9 + i * 1.48
        add_chamfer_box(bm_det, rx, rx + 0.92, -2.32, 2.32, 13.55, 13.89, bevel=0.06)
    # Unterer Magazin-Aufnahmeschacht (endet bei X=24.4 für freie linke Hand bei Foregrip_L - 10 cm)
    add_chamfer_box(bm_det, 12.6, 24.4, -4.4, 4.4, -2.6, 2.2, bevel=0.24)
    pieces.append(create_mesh_obj("Body_Detail", bm_det, col, mats["steel"]))

    # 3. Pistolengriff + Abzugsbügel (Grip_R = 0,0,0)
    bm_grip = bmesh.new()
    add_profile_extrude_y(
        bm_grip,
        [
            (-5.4, 1.6),
            (0.85, 1.6),
            (0.85, -1.4),
            (-0.15, -2.6),
            (-1.55, -8.1),
            (-1.75, -10.7),
            (-7.35, -10.7),
            (-7.1, -8.4),
            (-5.15, -2.3),
            (-6.2, -0.6),
        ],
        -1.65,
        1.65,
        bevel=0.42,
        segs=2,
    )
    for side in (-1, 1):
        y0, y1 = (1.42, 1.92) if side > 0 else (-1.92, -1.42)
        add_profile_extrude_y(
            bm_grip,
            [(-4.6, -1.2), (-0.8, -1.6), (-2.1, -9.6), (-6.3, -9.6), (-6.1, -8.2)],
            y0,
            y1,
            bevel=0.14,
        )
        for i in range(8):
            gx = -4.2 - i * 0.21
            gz = -2.6 - i * 0.78
            add_chamfer_box(
                bm_grip,
                gx - 0.1,
                gx + 2.25,
                1.82 * side - (0.0 if side > 0 else 0.16),
                1.82 * side + (0.16 if side > 0 else 0.0),
                gz - 0.14,
                gz + 0.14,
                bevel=0.04,
            )
    add_chamfer_box(bm_grip, -7.7, -1.45, -1.9, 1.9, -11.2, -10.25, bevel=0.14)
    pieces.append(create_mesh_obj("Body_Grip", bm_grip, col, mats["rubber"]))

    bm_guard = bmesh.new()
    add_profile_extrude_y(
        bm_guard,
        [(-1.2, 1.2), (8.2, 1.2), (7.6, -2.9), (6.2, -4.3), (0.0, -4.3), (-1.4, -3.1)],
        -0.95,
        0.95,
        bevel=0.16,
    )
    guard_obj = create_mesh_obj("Body_Guard", bm_guard, col, mats["steel"])
    c_g = bmesh.new()
    add_profile_extrude_y(
        c_g,
        [(0.55, 1.5), (7.2, 1.5), (6.8, -2.4), (5.75, -3.45), (0.6, -3.45), (-0.15, -2.7)],
        -2.2,
        2.2,
        bevel=0.08,
    )
    bool_cut_one(guard_obj, c_g, "Cut_Guard")
    pieces.append(guard_obj)

    # 4. Gerippter Vorderschaft / Foregrip-Bett (Foregrip_L = 39.47 bis -10 cm = 29.47, weiche Kanten!)
    bm_fg = bmesh.new()
    add_chamfer_box(bm_fg, 24.8, 51.8, -4.6, 4.6, 0.85, 3.8, bevel=0.38, segs=2)
    add_cyl_x(bm_fg, 25.4, 50.2, 0.0, 0.05, 2.22, segs=24)
    for i in range(11):
        rx = 26.2 + i * 2.15
        add_cyl_x(bm_fg, rx, rx + 1.15, 0.0, 0.05, 2.64, segs=24)
    # Abgerundeter hinterer Übergangsstopp (keine scharfe Kante für Hand bei -10 cm)
    add_cyl_x(bm_fg, 24.8, 25.6, 0.0, 0.05, 1.85, 2.22, segs=20)
    # Vorderer Handschutz-Stopper
    add_chamfer_box(bm_fg, 49.4, 52.6, -3.1, 3.1, -3.0, 2.6, bevel=0.30, segs=2)
    pieces.append(create_mesh_obj("Body_Foregrip", bm_fg, col, mats["rubber"]))

    # 5. Schwerer Innenlauf + unteres Gas-/Rücklaufrohr (sichtbar vor Mantel wie relikt.webp)
    bm_brl = bmesh.new()
    add_cyl_x(bm_brl, 14.0, 66.2, 0.0, 6.84, 2.28, 2.18, segs=28)
    for rx in (38.0, 41.5, 45.0, 48.5, 55.2, 57.6, 60.0):
        add_cyl_x(bm_brl, rx, rx + 1.05, 0.0, 6.84, 2.52, segs=28)
    add_cyl_x(bm_brl, 16.0, 65.8, 0.0, 3.15, 1.48, 1.42, segs=24)
    add_cyl_x(bm_brl, 55.0, 56.8, 0.0, 3.15, 1.82, segs=24)
    add_cyl_x(bm_brl, 62.6, 64.2, 0.0, 3.15, 1.82, segs=24)
    for side in (-1, 1):
        add_cyl_x(bm_brl, 52.5, 65.8, 2.55 * side, 5.15, 0.92, segs=18)
        add_cyl_x(bm_brl, 56.0, 57.3, 2.55 * side, 5.15, 1.15, segs=18)
    add_cyl_x(bm_brl, 53.2, 55.4, 0.0, 5.7, 4.45, segs=8)
    pieces.append(create_mesh_obj("Body_Barrel", bm_brl, col, mats["steel_bright"]))

    # 6. Goldenes Reliquien-Siegel links am hinteren Gehäuse (wie relikt.webp!)
    bm_bezel = bmesh.new()
    sx, sz = -2.2, 6.25
    add_cyl_y(bm_bezel, sx, 5.55, 6.20, sz, 2.78, 2.64, segs=32)
    for ang in (45, 135, 225, 315):
        rad = math.radians(ang)
        add_bolthead_y(
            bm_bezel,
            sx + 2.95 * math.cos(rad),
            5.74,
            sz + 2.95 * math.sin(rad),
            side=1,
            r=0.22,
            h=0.18,
        )
    pieces.append(create_mesh_obj("Body_SealBezel", bm_bezel, col, mats["steel_bright"]))

    bm_seal = bmesh.new()
    add_cyl_y(bm_seal, sx, 6.12, 6.46, sz, 2.34, 2.28, segs=32)
    add_cyl_y(bm_seal, sx, 6.36, 6.56, sz, 2.15, 2.08, segs=32)
    add_chamfer_box(bm_seal, sx - 0.36, sx + 0.36, 6.42, 6.72, sz - 1.45, sz + 1.45, bevel=0.08)
    add_chamfer_box(bm_seal, sx - 1.35, sx + 1.35, 6.42, 6.68, sz - 0.34, sz + 0.34, bevel=0.08)
    add_cyl_y(bm_seal, sx, 6.46, 6.78, sz, 0.65, 0.52, segs=16)
    pieces.append(create_mesh_obj("Body_SealGold", bm_seal, col, mats["gold"]))

    # 7. Eigener root-Trägerrahmen für Ammo_Patience
    bm_ammo_fr = bmesh.new()
    for side in (-1, 1):
        y0, y1 = (5.45, 6.26) if side > 0 else (-6.26, -5.45)
        add_chamfer_box(bm_ammo_fr, 17.35, 30.65, y0, y1, 5.88, 7.34, bevel=0.12)
    pieces.append(create_mesh_obj("Body_AmmoFrame", bm_ammo_fr, col, mats["steel"]))

    return join_objects(pieces, "Patience_Body", col, mats["steel"])


def build_jacket(col, mats):
    """Patience_Jacket (jacket): Heller Laufmantel, 3 Kühlfenster, rotes Inlay, Kintsugi-Bruchstelle."""
    # 1. Äußere helle Verbundpanzer-Oberschale (ein sauberer geschlossener Solid!)
    bm_shroud = bmesh.new()
    stations = [
        (13.2, 5.65, 3.3, 12.25, 3.3),
        (18.0, 5.85, 3.1, 12.40, 3.4),
        (46.0, 5.75, 3.3, 12.15, 3.2),
        (54.2, 5.15, 4.1, 11.15, 2.75),
    ]
    rings = []
    for x, hw, z_bot, z_top, top_hw in stations:
        pts = [
            (x, -hw * 0.82, z_bot),
            (x, hw * 0.82, z_bot),
            (x, hw, z_bot + 1.15),
            (x, hw, z_top - 2.35),
            (x, top_hw, z_top),
            (x, -top_hw, z_top),
            (x, -hw, z_top - 2.35),
            (x, -hw, z_bot + 1.15),
        ]
        rings.append([bm_shroud.verts.new(p) for p in pts])

    for i in range(len(rings) - 1):
        r0, r1 = rings[i], rings[i + 1]
        for k in range(8):
            kn = (k + 1) % 8
            bm_shroud.faces.new([r0[k], r0[kn], r1[kn], r1[k]])
    bm_shroud.faces.new(list(reversed(rings[0])))
    bm_shroud.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm_shroud, faces=bm_shroud.faces)
    bmesh.ops.bevel(
        bm_shroud,
        geom=list(bm_shroud.edges),
        offset=0.22,
        segments=2,
        affect="EDGES",
        clamp_overlap=True,
    )
    shroud_obj = create_mesh_obj("Jacket_Shroud", bm_shroud, col, mats["cream"])

    # Einzelschnitte auf der sauberen Oberschale:
    # a) Innerer Laufkanal (zeigt echte Wandstärke an den Kühlfenstern!)
    c_bore = bmesh.new()
    add_cyl_x(c_bore, 12.2, 55.2, 0.0, 6.84, 3.45, segs=24)
    bool_cut_one(shroud_obj, c_bore, "Cut_ShroudBore")

    # b) 3 schräge trapezförmige Kühlöffnungen (einzeln geschnitten!)
    for i in range(3):
        vx = 37.8 + i * 4.55
        c_v = bmesh.new()
        pts = [(vx, 8.65), (vx + 2.95, 8.65), (vx + 1.95, 11.40), (vx - 0.95, 11.40)]
        add_profile_extrude_y(c_v, pts, -7.2, 7.2, bevel=0.12)
        bool_cut_one(shroud_obj, c_v, f"Cut_Vent_{i}")

    # c) Saubere Aussparungen links & rechts für Ammo_Patience (root-Träger)
    for idx, side in enumerate((-1, 1)):
        c_a = bmesh.new()
        y0, y1 = (5.15, 6.6) if side > 0 else (-6.6, -5.15)
        add_chamfer_box(c_a, 17.15, 30.85, y0, y1, 5.75, 7.45, bevel=0.05)
        bool_cut_one(shroud_obj, c_a, f"Cut_AmmoSlot_{idx}")

    # d) PHYSISCHE KINTSUGI-BRUCHFUGE links (+Y) – frei zwischen Ammo_Patience (<=30.8) und Vent_0 (>=36.85),
    #    schräg durch rotes Inlay und helle Oberschale bis in die obere Fase!
    kintsugi_main = [
        (30.95, 4.35),
        (31.95, 5.65),
        (32.80, 6.85),
        (33.90, 8.20),
        (34.70, 9.55),
        (35.55, 11.10),
        (36.10, 11.90),
    ]
    kintsugi_branch = [
        (33.90, 8.20),
        (32.75, 9.75),
        (33.55, 11.40),
    ]

    def cut_crack_path(target, path, half_w, prefix):
        for idx, (a, b) in enumerate(zip(path[:-1], path[1:])):
            dx, dz = b[0] - a[0], b[1] - a[1]
            ln = math.hypot(dx, dz)
            nx, nz = -dz / ln * half_w, dx / ln * half_w
            ex, ez = dx / ln * 0.14, dz / ln * 0.14
            poly = [
                (a[0] - ex + nx, a[1] - ez + nz),
                (b[0] + ex + nx, b[1] + ez + nz),
                (b[0] + ex - nx, b[1] + ez - nz),
                (a[0] - ex - nx, a[1] - ez - nz),
            ]
            cb = bmesh.new()
            add_profile_extrude_y(cb, poly, 2.6, 6.8, bevel=0.0)
            bool_cut_one(target, cb, f"{prefix}_{idx}")

    cut_crack_path(shroud_obj, kintsugi_main, 0.22, "Cut_ShroudKintsugi")
    cut_crack_path(shroud_obj, kintsugi_branch, 0.14, "Cut_ShroudBranch")

    # 2. Obere gepanzerte Deckschiene, Klemmen, bündiger Seal-Sitz & Schrauben
    bm_top = bmesh.new()
    add_chamfer_box(bm_top, 13.8, 52.2, -2.55, 2.55, 11.85, 12.92, bevel=0.16)
    for cx in (15.2, 30.8, 49.6):
        add_chamfer_box(bm_top, cx, cx + 1.4, -3.1, 3.1, 12.1, 13.12, bevel=0.12)
    # Bündige ebene Aufnahme exakt am Seal-Socket (45.32, +5.89, 5.13)
    add_chamfer_box(bm_top, 42.6, 48.0, 5.25, 5.89, 3.9, 6.36, bevel=0.14)
    for side in (-1, 1):
        for bx, bz in [(15.2, 10.6), (31.8, 10.6), (51.5, 9.4), (50.8, 5.1)]:
            add_bolthead_y(bm_top, bx, 5.65 * side, bz, side=side, r=0.32, h=0.20)
    top_obj = create_mesh_obj("Jacket_Hardware", bm_top, col, mats["steel"])

    # 3. Tiefrote Panzer-Einlage (links und rechts einzeln für saubere Booleans!)
    red_objs = []
    for side in (-1, 1):
        bm_r = bmesh.new()
        y0, y1 = (5.45, 5.98) if side > 0 else (-5.98, -5.45)
        add_profile_extrude_y(
            bm_r,
            [(14.8, 4.35), (38.4, 4.35), (35.8, 7.85), (32.4, 9.65), (16.2, 9.65)],
            y0,
            y1,
            bevel=0.10,
        )
        r_obj = create_mesh_obj(f"Jacket_Red_{side}", bm_r, col, mats["red"])
        c_ra = bmesh.new()
        add_chamfer_box(c_ra, 17.2, 30.8, y0 - 0.5, y1 + 0.5, 5.8, 7.4, bevel=0.04)
        bool_cut_one(r_obj, c_ra, f"Cut_RedAmmo_{side}")
        if side > 0:
            cut_crack_path(r_obj, kintsugi_main[:5], 0.24, "Cut_RedKintsugi")
            cut_crack_path(r_obj, kintsugi_branch[:2], 0.14, "Cut_RedBranch")
        red_objs.append(r_obj)

    # 4. Kintsugi-Gold-Reparaturnaht (folgt exakt der 45°-Mantelkontur je Knotenpunkt – kein Überstand!)
    bm_gold = bmesh.new()

    def y_surface_at(x, z):
        t = max(0.0, min(1.0, (x - 18.0) / 36.2))
        hw = 5.85 * (1.0 - t) + 5.15 * t
        top_hw = 3.4 * (1.0 - t) + 2.75 * t
        z_top = 12.40 * (1.0 - t) + 11.15 * t
        z_knee = z_top - 2.35
        if z <= z_knee:
            return hw + (0.16 if (15.0 <= x <= 37.5 and 4.4 <= z <= 9.6) else 0.04)
        u = max(0.0, min(1.0, (z - z_knee) / 2.35))
        return hw * (1.0 - u) + top_hw * u + 0.06

    def add_gold_seam(path, widths):
        for idx in range(len(path) - 1):
            a, b = path[idx], path[idx + 1]
            w = widths[idx]
            dx, dz = b[0] - a[0], b[1] - a[1]
            ln = math.hypot(dx, dz)
            nx, nz = -dz / ln * w, dx / ln * w
            ex, ez = dx / ln * 0.10, dz / ln * 0.10
            p0 = (a[0] - ex + nx, a[1] - ez + nz)
            p1 = (b[0] + ex + nx, b[1] + ez + nz)
            p2 = (b[0] + ex - nx, b[1] + ez - nz)
            p3 = (a[0] - ex - nx, a[1] - ez - nz)
            # Jeder der 4 Eckpunkte erhält seine exakte Y-Oberflächenhöhe (konform auf der 45°-Fase!)
            v_in = [bm_gold.verts.new((px, y_surface_at(px, pz) - 0.55, pz)) for (px, pz) in (p0, p1, p2, p3)]
            v_out = [bm_gold.verts.new((px, y_surface_at(px, pz) + 0.12, pz)) for (px, pz) in (p0, p1, p2, p3)]
            faces = [
                bm_gold.faces.new(v_in),
                bm_gold.faces.new(list(reversed(v_out))),
            ]
            for k in range(4):
                kn = (k + 1) % 4
                faces.append(bm_gold.faces.new([v_in[k], v_in[kn], v_out[kn], v_out[k]]))
            bmesh.ops.recalc_face_normals(bm_gold, faces=faces)
            edges = list({e for f in faces for e in f.edges})
            bmesh.ops.bevel(bm_gold, geom=edges, offset=0.04, segments=1, affect="EDGES", clamp_overlap=True)

    add_gold_seam(kintsugi_main, [0.24, 0.30, 0.35, 0.28, 0.26, 0.22])
    add_gold_seam(kintsugi_branch, [0.18, 0.14])
    tri_pts = [(33.2, 7.85), (34.65, 8.10), (33.70, 9.10)]
    v_in = [bm_gold.verts.new((px, y_surface_at(px, pz) - 0.50, pz)) for (px, pz) in tri_pts]
    v_out = [bm_gold.verts.new((px, y_surface_at(px, pz) + 0.14, pz)) for (px, pz) in tri_pts]
    faces = [bm_gold.faces.new(v_in), bm_gold.faces.new(list(reversed(v_out)))]
    for k in range(3):
        kn = (k + 1) % 3
        faces.append(bm_gold.faces.new([v_in[k], v_in[kn], v_out[kn], v_out[k]]))
    bmesh.ops.recalc_face_normals(bm_gold, faces=faces)
    gold_obj = create_mesh_obj("Jacket_KintsugiGold", bm_gold, col, mats["gold"])

    return join_objects([shroud_obj, top_obj, *red_objs, gold_obj], "Patience_Jacket", col, mats["cream"])


def build_brake(col, mats):
    """Patience_Brake (brake): Breite 8-fach gefaste Mündungsbremse bis exakt X=77.24."""
    cz = 6.84
    hw, hh, ch = 4.7, 4.45, 1.42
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
    r0 = [bm_blk.verts.new((66.2, y, z)) for (y, z) in ring_pts]
    r1 = [bm_blk.verts.new((77.24, y, z)) for (y, z) in ring_pts]
    for k in range(8):
        kn = (k + 1) % 8
        bm_blk.faces.new([r0[k], r0[kn], r1[kn], r1[k]])
    bm_blk.faces.new(list(reversed(r0)))
    bm_blk.faces.new(r1)
    bmesh.ops.recalc_face_normals(bm_blk, faces=bm_blk.faces)
    bmesh.ops.bevel(
        bm_blk,
        geom=list(bm_blk.edges),
        offset=0.20,
        segments=2,
        affect="EDGES",
        clamp_overlap=True,
    )
    blk_obj = create_mesh_obj("Brake_Block", bm_blk, col, mats["steel_bright"])

    # Einzelschnitte auf dem sauberen Bremsenblock (garantiert kein Invertieren!)
    c_bore = bmesh.new()
    add_cyl_x(c_bore, 65.0, 78.2, 0.0, cz, 1.75, segs=24)
    bool_cut_one(blk_obj, c_bore, "Cut_BrakeBore")

    c_crown = bmesh.new()
    add_cyl_x(c_crown, 76.1, 78.2, 0.0, cz, 1.70, 2.55, segs=24)
    bool_cut_one(blk_obj, c_crown, "Cut_BrakeCrown")

    for i in range(3):
        sx = 67.4 + i * 2.95
        c_slot = bmesh.new()
        add_chamfer_box(c_slot, sx, sx + 1.85, -6.0, 6.0, cz - 2.65, cz + 2.65, bevel=0.18)
        bool_cut_one(blk_obj, c_slot, f"Cut_BrakeSlot_{i}")

    # Hinterer Gewinde-/Spannkragen separat ergänzt
    bm_col = bmesh.new()
    add_cyl_x(bm_col, 64.9, 66.5, 0.0, cz, 4.30, 4.60, segs=8)
    col_obj = create_mesh_obj("Brake_Collar", bm_col, col, mats["steel"])

    return join_objects([blk_obj, col_obj], "Patience_Brake", col, mats["steel_bright"])


def build_magazine(col, mats):
    """Patience_Magazine (magazine): Kompakter gepanzerter Kasten (frei für Foregrip_L - 10 cm) + Gurt."""
    pieces = []

    # Verriegelungskragen um Magazine-Socket (19.42, 0, -3.22), endet bei X=24.1 für Handfreiheit
    bm_collar = bmesh.new()
    add_chamfer_box(bm_collar, 13.0, 24.1, -4.1, 4.1, -4.5, -1.7, bevel=0.24)
    add_chamfer_box(bm_collar, 14.0, 23.4, -4.5, 4.5, -3.4, -2.2, bevel=0.14)
    add_chamfer_box(bm_collar, 11.8, 19.6, 3.8, 6.55, -5.2, -2.4, bevel=0.18)
    pieces.append(create_mesh_obj("Mag_Collar", bm_collar, col, mats["steel"]))

    # Gepanzerter Kasten: X = 8.4..25.4 mit stark abgeschrägter oberer Frontkante (X <= 24.3 oben),
    # damit linke Hand bei Foregrip_L - 10 cm (X = 29.47) kollisionsfrei bleibt!
    bm_box = bmesh.new()
    add_profile_extrude_y(
        bm_box,
        [
            (8.8, -17.35),
            (25.2, -17.35),
            (25.2, -6.9),
            (23.8, -4.1),
            (8.8, -4.1),
        ],
        -5.65,
        5.65,
        bevel=0.34,
        segs=2,
    )
    # Schwerer oberer Deckelrahmen (endet bei X = 24.35!)
    add_chamfer_box(bm_box, 8.4, 24.35, -6.20, 6.20, -5.35, -3.75, bevel=0.24)
    # Bodenkufen exakt bis Z = -18.14 cm (11.86 cm Watchbill-Bodenfreiheit, trägt MagTarget bei X=19.42!)
    add_chamfer_box(bm_box, 8.6, 25.4, -6.15, 6.15, -18.14, -16.85, bevel=0.22)
    # Verstärkte Stahlecken hinten & vorn (vorn unterhalb der Handzone abgeschrägt)
    add_chamfer_box(bm_box, 8.6, 11.2, -6.30, 6.30, -17.65, -4.4, bevel=0.18)
    add_chamfer_box(bm_box, 23.0, 25.4, -6.30, 6.30, -17.65, -7.0, bevel=0.20)
    for side in (-1, 1):
        add_bolthead_y(bm_box, 9.9, 6.30 * side, -6.4, side=side, r=0.34, h=0.20)
        add_bolthead_y(bm_box, 9.9, 6.30 * side, -15.3, side=side, r=0.34, h=0.20)
        add_bolthead_y(bm_box, 24.2, 6.30 * side, -8.5, side=side, r=0.32, h=0.20)
        add_bolthead_y(bm_box, 24.2, 6.30 * side, -15.3, side=side, r=0.32, h=0.20)
        y0, y1 = (5.85, 6.58) if side > 0 else (-6.58, -5.85)
        add_chamfer_box(bm_box, 16.0, 18.6, y0, y1, -7.2, -3.6, bevel=0.12)
    pieces.append(create_mesh_obj("Mag_Frame", bm_box, col, mats["steel"]))

    bm_cheek = bmesh.new()
    for side in (-1, 1):
        y0, y1 = (5.45, 6.08) if side > 0 else (-6.08, -5.45)
        add_profile_extrude_y(
            bm_cheek,
            [(11.4, -16.6), (22.9, -16.6), (22.9, -7.2), (21.8, -5.55), (11.4, -5.55)],
            y0,
            y1,
            bevel=0.16,
        )
    add_chamfer_box(bm_cheek, 25.0, 25.55, -5.0, 5.0, -16.5, -7.4, bevel=0.15)
    pieces.append(create_mesh_obj("Mag_Cheeks", bm_cheek, col, mats["cream"]))

    bm_red = bmesh.new()
    for side in (-1, 1):
        y0, y1 = (5.92, 6.26) if side > 0 else (-6.26, -5.92)
        add_chamfer_box(bm_red, 14.8, 19.8, y0, y1, -16.4, -7.4, bevel=0.08)
    add_chamfer_box(bm_red, 25.35, 25.68, -1.75, 1.75, -16.3, -7.6, bevel=0.06)
    pieces.append(create_mesh_obj("Mag_RedStripe", bm_red, col, mats["red"]))

    # Sichtbarer Munitionsgurt (10 starre Patronen, Y_max <= 8.18 < 8.46366 cm!)
    bm_brass = bmesh.new()
    bm_links = bmesh.new()
    num_rounds = 10
    for j in range(num_rounds):
        t = j / (num_rounds - 1)
        x_base = 8.4 + 4.3 * (t ** 1.35)
        y_ctr = 5.15 + 2.25 * math.sin(math.pi * (0.14 + 0.74 * t))
        z_ctr = 4.25 - 8.35 * t
        add_cyl_x(bm_brass, x_base - 0.18, x_base + 0.12, y_ctr, z_ctr, 0.66, segs=16)
        add_cyl_x(bm_brass, x_base + 0.12, x_base + 3.45, y_ctr, z_ctr, 0.62, 0.58, segs=16)
        add_cyl_x(bm_brass, x_base + 3.45, x_base + 3.95, y_ctr, z_ctr, 0.58, 0.42, segs=16)
        add_cyl_x(bm_brass, x_base + 3.95, x_base + 4.42, y_ctr, z_ctr, 0.42, 0.41, segs=16)
        add_cyl_x(bm_brass, x_base + 4.42, x_base + 5.65, y_ctr, z_ctr, 0.40, 0.08, segs=16)

        add_cyl_x(bm_links, x_base + 0.75, x_base + 1.55, y_ctr, z_ctr, 0.70, segs=16)
        add_cyl_x(bm_links, x_base + 2.35, x_base + 3.10, y_ctr, z_ctr, 0.68, segs=16)
        if j < num_rounds - 1:
            t_n = (j + 1) / (num_rounds - 1)
            xn = 8.4 + 4.3 * (t_n ** 1.35)
            yn = 5.15 + 2.25 * math.sin(math.pi * (0.14 + 0.74 * t_n))
            zn = 4.25 - 8.35 * t_n
            xm, ym, zm = 0.5 * (x_base + xn) + 1.9, 0.5 * (y_ctr + yn) + 0.48, 0.5 * (z_ctr + zn)
            add_chamfer_box(bm_links, xm - 0.85, xm + 0.85, ym - 0.14, ym + 0.16, zm - 0.55, zm + 0.55, bevel=0.04)

    pieces.append(create_mesh_obj("Mag_BeltBrass", bm_brass, col, mats["gold"]))
    pieces.append(create_mesh_obj("Mag_BeltLinks", bm_links, col, mats["steel"]))

    return join_objects(pieces, "Patience_Magazine", col, mats["steel"])


def build_stock(col, mats):
    """Patience_Stock (stock): Schwerer Kolben bis exakt X=-22.44, Story-Kerben (7+8), Charm-Öse."""
    pieces = []
    bm = bmesh.new()
    add_profile_extrude_y(
        bm,
        [(-20.8, 1.3), (-16.0, 1.3), (-11.2, 4.6), (-10.5, 11.2), (-18.6, 10.7), (-20.8, 8.6)],
        -4.25,
        4.25,
        bevel=0.35,
        segs=2,
    )
    add_chamfer_box(bm, -18.8, -10.8, -3.55, 3.55, 10.2, 11.65, bevel=0.25, segs=2)
    add_cyl_y(bm, -18.78, 4.2, 4.87, 3.8, 0.72, 0.62, segs=16)
    pieces.append(create_mesh_obj("Stock_Main", bm, col, mats["steel"]))

    # Linke Erinnerungsplatte separat für saubere Einzel-Kerbschnitte (story_marks = [7, 8])
    bm_mem = bmesh.new()
    add_chamfer_box(bm_mem, -19.55, -11.75, 4.15, 4.78, 4.75, 9.25, bevel=0.14)
    mem_obj = create_mesh_obj("Stock_Memory", bm_mem, col, mats["steel_bright"])
    for row, count in enumerate(STORY_MARKS):
        for j in range(count):
            kx = -18.85 + j * 0.86 + (0.34 if row == 0 else 0.04)
            kz = 7.35 - 1.85 * row
            ck = bmesh.new()
            add_chamfer_box(ck, kx, kx + 0.24, 4.58, 4.95, kz, kz + 1.15, bevel=0.0)
            bool_cut_one(mem_obj, ck, f"Cut_Mark_{row}_{j}")
    pieces.append(mem_obj)

    bm_pad = bmesh.new()
    add_chamfer_box(bm_pad, -22.44, -20.4, -3.85, 3.85, 1.45, 8.65, bevel=0.26, segs=2)
    for i in range(6):
        rz = 2.15 + i * 1.05
        add_chamfer_box(bm_pad, -22.44, -21.95, -3.55, 3.55, rz, rz + 0.35, bevel=0.05)
    pieces.append(create_mesh_obj("Stock_Pad", bm_pad, col, mats["rubber"]))

    return join_objects(pieces, "Patience_Stock", col, mats["steel"])


def build_sight(col, mats):
    """Patience_Sight (sight): Kompaktes Reflex-/Prismenvisier, strikt Z <= 15.42 cm (< Watchbill 15.64 cm)."""
    pieces = []
    bm_hood = bmesh.new()
    add_profile_extrude_y(
        bm_hood,
        [(-3.2, 14.08), (4.15, 14.08), (4.55, 15.32), (3.75, 15.42), (-2.65, 15.42), (-3.35, 15.10)],
        -1.78,
        1.78,
        bevel=0.12,
    )
    hood = create_mesh_obj("Sight_Hood", bm_hood, col, mats["steel"])
    for idx, (x0, x1) in enumerate(((2.9, 5.2), (-4.0, -2.1))):
        cl = bmesh.new()
        add_chamfer_box(cl, x0, x1, -1.28, 1.28, 14.32, 15.12, bevel=0.10)
        bool_cut_one(hood, cl, f"Cut_SightLens_{idx}")
    pieces.append(hood)

    bm_base = bmesh.new()
    add_chamfer_box(bm_base, -3.45, 4.45, -2.25, 2.25, 13.55, 14.12, bevel=0.10)
    for sx in (-1.8, 2.6):
        add_cyl_y(bm_base, sx, 2.15, 2.62, 13.84, 0.32, segs=12)
    add_cyl_y(bm_base, 1.35, -2.18, -1.72, 14.78, 0.42, segs=14)
    pieces.append(create_mesh_obj("Sight_Base", bm_base, col, mats["steel_bright"]))

    return join_objects(pieces, "Patience_Sight", col, mats["steel"])


def build_bolt(col, mats):
    """Patience_Bolt (bolt): Verschlussträger im rechten Auswurffenster + Ladegriff."""
    bm = bmesh.new()
    add_chamfer_box(bm, 4.7, 13.1, -5.85, -3.9, 5.85, 9.15, bevel=0.14)
    add_chamfer_box(bm, 9.6, 12.6, -6.95, -5.7, 6.7, 8.15, bevel=0.12)
    for i in range(4):
        rx = 10.05 + i * 0.62
        add_chamfer_box(bm, rx, rx + 0.24, -7.08, -6.82, 6.85, 8.0, bevel=0.03)
    obj = create_mesh_obj("Patience_Bolt", bm, col, mats["steel_bright"])
    shade_auto(obj, 34.0)
    return obj


def build_trigger(col, mats):
    """Patience_Trigger (trigger): Gebogener schwerer Abzug am Pivot (3.1, 0, 0.8)."""
    bm = bmesh.new()
    add_profile_extrude_y(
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
        bevel=0.10,
    )
    obj = create_mesh_obj("Patience_Trigger", bm, col, mats["steel_bright"])
    shade_auto(obj, 34.0)
    return obj


def build_ammo_display(col, mats):
    """Ammo_Patience (root): 4 Dreiecke (2 Quads, UV0.x = Fill) beidseitig im root-Rahmen."""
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
    return create_mesh_obj("Ammo_Patience", bm, col, mats["ammo"])


# ---------------------------------------------------------------------------
# Skelett, Sockets & Prüfkonturen (Watchbill + Spare-Hände)
# ---------------------------------------------------------------------------


def build_armature_and_sockets(weapon_col, socket_col, part_map):
    arm_data = bpy.data.armatures.new("Armature_Patience")
    arm_obj = bpy.data.objects.new("Armature_Patience", arm_data)
    weapon_col.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm_data.edit_bones
    created = {}
    for bname, pos in BONE_HEADS.items():
        b = eb.new(bname)
        b.head = Vector(pos)
        b.tail = Vector((pos[0] + 3.0, pos[1], pos[2]))
        created[bname] = b
    for bname, b in created.items():
        if bname != "root":
            b.parent = created["root"]
    bpy.ops.object.mode_set(mode="OBJECT")

    for obj, bname in part_map:
        obj.parent = arm_obj
        mod = obj.modifiers.new("Armature", "ARMATURE")
        mod.object = arm_obj
        vg = obj.vertex_groups.new(name=bname)
        vg.add(list(range(len(obj.data.vertices))), 1.0, "REPLACE")

    for sname, (_parent_bone, pos, rot_deg) in SOCKETS_BLENDER.items():
        emp = bpy.data.objects.new(f"Socket_{sname}", None)
        emp.empty_display_type = "PLAIN_AXES"
        emp.empty_display_size = 2.2
        emp.location = Vector(pos)
        emp.rotation_euler = Euler([math.radians(a) for a in rot_deg], "XYZ")
        socket_col.objects.link(emp)

    return arm_obj


def build_check_contours(check_col, mats):
    """Prüfkonturen für Watchbill-Schuh, Bodenfreiheit und Spare-Hände/-Schulter."""
    objs = []

    bm_wb = bmesh.new()
    cx, cy, cz = WATCHBILL_PLATE_CENTER
    sx, sy, sz = WATCHBILL_PLATE_SIZE
    add_chamfer_box(bm_wb, cx - sx / 2, cx + sx / 2, cy - sy / 2, cy + sy / 2, cz - sz / 2, cz + sz / 2, bevel=0.18)
    add_chamfer_box(bm_wb, -3.5, 7.5, -4.0, 4.0, 19.74, 24.5, bevel=0.25)
    objs.append(create_mesh_obj("Check_Watchbill_Shoe", bm_wb, check_col, mats["check_wb"]))

    bm_gnd = bmesh.new()
    add_chamfer_box(bm_gnd, -30.0, 82.0, -14.0, 14.0, WATCHBILL_GROUND_Z - 0.6, WATCHBILL_GROUND_Z, bevel=0.0)
    add_chamfer_box(bm_gnd, 17.8, 21.0, -1.6, 1.6, WATCHBILL_GROUND_Z, -18.14, bevel=0.05)
    objs.append(create_mesh_obj("Check_Watchbill_Ground", bm_gnd, check_col, mats["check_wb"]))

    bm_hr = bmesh.new()
    add_chamfer_box(bm_hr, -7.2, -1.8, -3.8, 3.8, -8.8, -1.4, bevel=0.45, segs=2)
    add_chamfer_box(bm_hr, -2.0, 1.4, -3.4, 3.4, -8.4, -3.2, bevel=0.35)
    add_chamfer_box(bm_hr, -0.5, 3.4, -2.8, -0.6, -2.6, -0.8, bevel=0.22)
    objs.append(create_mesh_obj("Check_Spare_Hand_R", bm_hr, check_col, mats["check_hand"]))

    bm_hl = bmesh.new()
    add_chamfer_box(bm_hl, -4.2, 4.2, -4.0, 4.0, -3.4, 1.2, bevel=0.45, segs=2)
    add_chamfer_box(bm_hl, -8.8, -3.4, 0.8, 6.0, -5.4, -0.8, bevel=0.45)
    hl_obj = create_mesh_obj("Check_Spare_Hand_L", bm_hl, check_col, mats["check_hand"])
    hl_obj.location = Vector((39.47, 1.3, -2.276))
    hl_obj.rotation_euler = Euler((math.radians(32.0), 0.0, 0.0), "XYZ")
    objs.append(hl_obj)

    # Zweite linke Hand-Prüfkontur: Foregrip_L - 10 cm (X = 29.47, Vorgabe auftrag-zielhaltung.md!)
    bm_hl2 = bmesh.new()
    add_chamfer_box(bm_hl2, -4.2, 4.2, -4.0, 4.0, -3.4, 1.2, bevel=0.45, segs=2)
    hl2_obj = create_mesh_obj("Check_Spare_Hand_L_Back10", bm_hl2, check_col, mats["check_hand_alt"])
    hl2_obj.location = Vector((29.47, 1.3, -2.276))
    hl2_obj.rotation_euler = Euler((math.radians(32.0), 0.0, 0.0), "XYZ")
    objs.append(hl2_obj)

    bm_sh = bmesh.new()
    add_chamfer_box(bm_sh, -6.0, 0.0, -5.5, 5.5, -6.5, 6.5, bevel=0.55, segs=2)
    sh_obj = create_mesh_obj("Check_Spare_Shoulder_R", bm_sh, check_col, mats["check_hand"])
    sh_obj.location = Vector((-22.44, 3.38, 3.5))
    sh_obj.rotation_euler = Euler((0.0, 0.0, math.radians(-6.0)), "XYZ")
    objs.append(sh_obj)

    return objs


def measure_bounds(objs):
    mins, maxs = [1e9, 1e9, 1e9], [-1e9, -1e9, -1e9]
    tris = {}
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        tris[obj.name] = len(mesh.loop_triangles)
        mw = obj.matrix_world
        for v in mesh.vertices:
            p = mw @ v.co
            for i in range(3):
                mins[i] = min(mins[i], p[i])
                maxs[i] = max(maxs[i], p[i])
    ue_min = [round(mins[0], 4), round(-maxs[1], 4), round(mins[2], 4)]
    ue_max = [round(maxs[0], 4), round(-mins[1], 4), round(maxs[2], 4)]
    ue_size = [round(ue_max[i] - ue_min[i], 4) for i in range(3)]
    return {
        "triangles_by_part": tris,
        "triangles_total": sum(tris.values()),
        "ue_bounds_cm": {"min": ue_min, "max": ue_max, "size": ue_size},
    }


# ---------------------------------------------------------------------------
# Beleuchtung, Kamera & Rendering (Cycles CPU, 1920x1080, korrekte cm-Skala!)
# ---------------------------------------------------------------------------


def setup_render(scene):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.render.resolution_x = 1920
    scene.render.resolution_y = 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass
    scene.view_settings.exposure = 0.2

    # Klares Studio-Umgebungslicht (weicher Himmelsverlauf, dunkler Schiefer-Hintergrund für Kamera)
    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    lp = nt.nodes.new("ShaderNodeLightPath")
    bg_cam = nt.nodes.new("ShaderNodeBackground")
    bg_cam.inputs["Color"].default_value = (0.09, 0.10, 0.115, 1.0)
    bg_cam.inputs["Strength"].default_value = 0.65
    bg_env = nt.nodes.new("ShaderNodeBackground")
    bg_env.inputs["Color"].default_value = (0.55, 0.59, 0.66, 1.0)
    bg_env.inputs["Strength"].default_value = 0.55
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lp.outputs["Is Camera Ray"], mix.inputs["Fac"])
    nt.links.new(bg_env.outputs["Background"], mix.inputs[1])
    nt.links.new(bg_cam.outputs["Background"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])

    # Distanzunabhängige gerichtete Studio-Lichter (SUN) + cm-skalierte Area-Streiflichter!
    light_col = make_collection("StudioLights")

    def add_sun(name, loc, target, energy, angle_deg, color):
        ldata = bpy.data.lights.new(name, type="SUN")
        ldata.energy = energy
        ldata.angle = math.radians(angle_deg)
        ldata.color = color
        lobj = bpy.data.objects.new(name, ldata)
        lobj.location = Vector(loc)
        lobj.rotation_euler = (Vector(target) - lobj.location).to_track_quat("-Z", "Y").to_euler()
        light_col.objects.link(lobj)
        return lobj

    # Streifendes Hauptlicht von oben-vorn-links (betont Fasen, Kühlfenster, Kintsugi-Tiefe & Siegelrelief)
    add_sun("KeySunLeft", (58.0, 90.0, 82.0), (26.0, 0.0, 2.0), 3.2, 16.0, (1.0, 0.96, 0.91))
    # Weiches Fülllicht von unten-hinten-links (hält Munitionskasten & Gurt sauber durchzeichnet)
    add_sun("FillSunLeft", (-40.0, 85.0, -20.0), (24.0, 0.0, -4.0), 0.9, 38.0, (0.80, 0.88, 1.0))
    # Gegen-/Kantenlicht von oben-vorn-rechts (trennt Silhouette vom Hintergrund & beleuchtet rechte Ansicht)
    add_sun("KeySunRight", (52.0, -95.0, 78.0), (26.0, 0.0, 2.0), 2.4, 18.0, (0.95, 0.97, 1.0))

    cam_data = bpy.data.cameras.new("StudioCam")
    cam_obj = bpy.data.objects.new("StudioCam", cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj
    return cam_obj


def aim_camera(cam_obj, loc, target, lens=50.0, ortho_scale=None):
    cam_obj.location = Vector(loc)
    cam_obj.rotation_euler = (Vector(target) - cam_obj.location).to_track_quat("-Z", "Y").to_euler()
    if ortho_scale is not None:
        cam_obj.data.type = "ORTHO"
        cam_obj.data.ortho_scale = ortho_scale
    else:
        cam_obj.data.type = "PERSP"
        cam_obj.data.lens = lens
    cam_obj.data.clip_start = 1.0
    cam_obj.data.clip_end = 2500.0


def set_collection_visible(col, visible):
    for obj in col.objects:
        obj.hide_render = not visible
        obj.hide_viewport = not visible


def apply_material_override(objs, mat_override=None, saved=None):
    if saved is None:
        saved = {}
        for obj in objs:
            saved[obj.name] = list(obj.data.materials)
            for idx in range(len(obj.data.materials)):
                obj.data.materials[idx] = mat_override
            if len(obj.data.materials) == 0:
                obj.data.materials.append(mat_override)
        return saved
    for obj in objs:
        obj.data.materials.clear()
        for m in saved[obj.name]:
            obj.data.materials.append(m)
    return None


def convert_png_to_webp(png_path, webp_path, quality=90):
    try:
        from PIL import Image

        with Image.open(png_path) as im:
            im.save(webp_path, format="WEBP", quality=quality, method=6)
    except ImportError:
        import subprocess

        subprocess.run(
            [
                "python3",
                "-c",
                "import sys; from PIL import Image; "
                "Image.open(sys.argv[1]).save(sys.argv[2], format='WEBP', quality=int(sys.argv[3]), method=6)",
                str(png_path),
                str(webp_path),
                str(quality),
            ],
            check=True,
        )


# ---------------------------------------------------------------------------
# Hauptablauf
# ---------------------------------------------------------------------------


def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--webp-dir", default="_bmad-output/3d-patience/bilder")
    parser.add_argument(
        "--orig-dir",
        default=str(Path.home() / ".local/share/down-comes-heaven/patience-block"),
    )
    args = parser.parse_args(argv)

    webp_dir = Path(args.webp_dir)
    orig_dir = Path(args.orig_dir)
    webp_dir.mkdir(parents=True, exist_ok=True)
    orig_dir.mkdir(parents=True, exist_ok=True)

    scene = clear_scene()
    weapon_col = make_collection("Patience_Block")
    socket_col = make_collection("Sockets")
    check_col = make_collection("Pruefkonturen")

    # Neutrale Graubild-Materialien (klare Tonwertstufen, KEINE Normalenkarten/Texturen!)
    mats = {
        "steel": make_clay_mat("Clay_Steel", 0.14, roughness=0.50),
        "steel_bright": make_clay_mat("Clay_SteelBright", 0.28, roughness=0.40),
        "cream": make_clay_mat("Clay_Cream", 0.62, roughness=0.62),
        "red": make_clay_mat("Clay_RedInlay", 0.24, roughness=0.58),
        "gold": make_clay_mat("Clay_Gold", 0.74, roughness=0.32),
        "rubber": make_clay_mat("Clay_Rubber", 0.09, roughness=0.82),
        "ammo": make_clay_mat("Clay_Ammo", 0.85, roughness=0.35),
        "pure_clay": make_clay_mat("Pure_Clay", 0.42, roughness=0.54),
        "wire_clay": make_clay_mat("Wire_Clay", 0.68, roughness=0.62, wire=True),
        "check_wb": make_clay_mat("Check_Watchbill", (0.20, 0.50, 0.82), roughness=0.65, alpha=0.38),
        "check_hand": make_clay_mat("Check_SpareHand", (0.82, 0.45, 0.20), roughness=0.72, alpha=0.40),
        "check_hand_alt": make_clay_mat("Check_SpareHandBack10", (0.28, 0.72, 0.48), roughness=0.72, alpha=0.42),
    }

    body = build_body(weapon_col, mats)
    jacket = build_jacket(weapon_col, mats)
    brake = build_brake(weapon_col, mats)
    magazine = build_magazine(weapon_col, mats)
    stock = build_stock(weapon_col, mats)
    sight = build_sight(weapon_col, mats)
    bolt = build_bolt(weapon_col, mats)
    trigger = build_trigger(weapon_col, mats)
    ammo = build_ammo_display(weapon_col, mats)

    weapon_parts = [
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
    weapon_objs = [o for o, _ in weapon_parts]

    build_armature_and_sockets(weapon_col, socket_col, weapon_parts)
    check_objs = build_check_contours(check_col, mats)
    bpy.context.view_layer.update()

    # Maß- und Grenzwertprüfung
    stats = measure_bounds(weapon_objs)
    sight_z_max = max((sight.matrix_world @ v.co).z for v in sight.data.vertices)
    mag_z_min = min((magazine.matrix_world @ v.co).z for v in magazine.data.vertices)
    wb_plate_bottom = WATCHBILL_PLATE_CENTER[2] - WATCHBILL_PLATE_SIZE[2] / 2.0
    hand_b10 = next(o for o in check_objs if o.name == "Check_Spare_Hand_L_Back10")
    hand_b10_pts = [hand_b10.matrix_world @ v.co for v in hand_b10.data.vertices]
    hand_b10_x_min = min(p.x for p in hand_b10_pts)
    hand_b10_z_min = min(p.z for p in hand_b10_pts)
    mag_upper_x_max = max(
        (magazine.matrix_world @ v.co).x
        for v in magazine.data.vertices
        if (magazine.matrix_world @ v.co).z >= hand_b10_z_min
    )
    stats["watchbill_sight_gap_cm"] = round(wb_plate_bottom - sight_z_max, 4)
    stats["watchbill_ground_clearance_cm"] = round(mag_z_min - WATCHBILL_GROUND_Z, 4)
    stats["sight_z_max_cm"] = round(sight_z_max, 4)
    stats["magazine_z_min_cm"] = round(mag_z_min, 4)
    stats["foregrip_back10_hand_xmin_cm"] = round(hand_b10_x_min, 4)
    stats["mag_upper_xmax_cm"] = round(mag_upper_x_max, 4)
    stats["foregrip_back10_to_mag_gap_cm"] = round(hand_b10_x_min - mag_upper_x_max, 4)
    stats["within_ref_bounds"] = all(
        stats["ue_bounds_cm"]["min"][i] >= BOUNDS_REF_MIN[i] - 0.05
        and stats["ue_bounds_cm"]["max"][i] <= BOUNDS_REF_MAX[i] + 0.05
        for i in range(3)
    )
    print("BLOCKOUT_STATS", json.dumps(stats, indent=2))
    assert stats["within_ref_bounds"], f"Blockout überschreitet Referenz-Hülle: {stats['ue_bounds_cm']}"

    # .blend-Original lokal sichern (nicht ins Repo!)
    blend_path = orig_dir / "patience_blockmodell.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_path))
    (orig_dir / "stats.json").write_text(json.dumps(stats, indent=2) + "\n")

    cam = setup_render(scene)

    def render_shot(slug, loc, target, lens=50.0, ortho_scale=None, show_checks=False, override_mat=None):
        set_collection_visible(check_col, show_checks)
        saved = apply_material_override(weapon_objs, override_mat) if override_mat else None
        aim_camera(cam, loc, target, lens=lens, ortho_scale=ortho_scale)
        png_path = orig_dir / f"{slug}.png"
        webp_path = webp_dir / f"{slug}.webp"
        scene.render.filepath = str(png_path)
        bpy.ops.render.render(write_still=True)
        if saved is not None:
            apply_material_override(weapon_objs, saved=saved)
        convert_png_to_webp(png_path, webp_path)
        print(f"RENDERED {slug}: {webp_path} ({webp_path.stat().st_size} bytes)")

    # 1. Gesamt schräg links (reines einheitliches Graubild ohne Normalen/Texturen, ganze Waffe im Bild!)
    render_shot(
        "patience-block-hero",
        loc=(78.0, 152.0, 38.0),
        target=(27.5, 0.0, -1.0),
        lens=50.0,
        show_checks=False,
        override_mat=mats["pure_clay"],
    )

    # 2. Seitenansicht links orthografisch MIT Watchbill-Schuh-, Boden- & Spare-Hand-Prüfkonturen
    render_shot(
        "patience-block-seite",
        loc=(27.5, 190.0, -3.5),
        target=(27.5, 0.0, -3.5),
        ortho_scale=124.0,
        show_checks=True,
        override_mat=None,
    )

    # 3. 50 cm Detailaufnahme auf Kintsugi-Bruch, Gurt, Kasten, Zuführschacht & Siegel (Tonwert-Graustufen)
    render_shot(
        "patience-block-detail-50cm",
        loc=(24.0, 56.0, 7.5),
        target=(19.5, 5.5, 1.5),
        lens=44.0,
        show_checks=False,
        override_mat=None,
    )

    # 4. Gesamt schräg rechts (Auswurffenster, Verschluss, Ladegriff, ganze Waffe im Bild!)
    render_shot(
        "patience-block-rechts",
        loc=(74.0, -152.0, 36.0),
        target=(27.5, 0.0, -1.0),
        lens=50.0,
        show_checks=False,
        override_mat=mats["pure_clay"],
    )

    # 5. Gitternetz-Ansicht schräg links
    render_shot(
        "patience-block-draht",
        loc=(78.0, 152.0, 38.0),
        target=(27.5, 0.0, -1.0),
        lens=50.0,
        show_checks=False,
        override_mat=mats["wire_clay"],
    )


if __name__ == "__main__":
    main()
