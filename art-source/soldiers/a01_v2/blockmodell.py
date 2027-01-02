"""Spare A01 Mittel · Blockmodell Rev. 2 (Phase 1 Korrekturrunde) für Helmet, Chest, Legs, Boots.

Blender-Koordinaten: Zentimeter (Scene Scale 0.01), +X vor, +Y links, +Z auf.
Einheitliche 20-Punkte-Nahtringe, Hüllgrenzen und Kopf-/Schulter-Freigangprofile
nach art-source/export/spare/modules/sizes.json (Stand 3595bb76).

Korrekturpunkte Rev. 2 (nach Sichtprüfung 3D-Leitung):
1. Massiverer, geschlossener Rumpf: breitere gewölbte Brustkeile, geschichtete Bauch-/Flankenpanzerung
   bis zum Gürtel, eng über gepolsterte Deltoid-Träger angeschlossene Schulterkappen (freier Achselraum).
2. Anatomische Links-/Rechts-Stiefelsohle (gerundete Ferse, tailliertes Gewölbe, anatomische Spitze,
   abgeschrägte Vibram-Stollen auf Z = 0,0 cm) + durchblitzfreie Zehenkappe.
3. Massivere, geschwungene Knieschale, pinch-freier V-Schienbeinkeil und eng anliegende Oberschenkelplatten.
4. Geschlossene, zusammenhängende Helmschale (Kinn, Wangen, Hinterkopf fließend verbunden) und kompakter
   Hals-Kragen-Abschluss mit Nackenfreigang.
5. Rechter Kragenflügel ab |Y| = 6 cm sauber zurückgeschnitten -> freie, flache Schultertasche im Zielbereich
   UE Y = 6..20 cm / Z = 155..168 cm (Torsofläche bis Z = 162,4 cm innerhalb Chest.core Z <= 163 cm),
   plus weiches Shading mit scharfen Kanten (38° EdgeSplit) zur ehrlichen Formprüfung.

Abgrenzung Phase 1 bleibt verbindlich:
- Kein Gesicht, keine bloßen Hände, keine Haut, keine Gloves (warten auf Ovid).
- Keine Änderungen an art-source/export/spare/ oder Shoulder_R.
- Noch kein Hochmodell und kein 4K-Backen.
"""

from __future__ import annotations

import json
import math
import os
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

V = Vector

# ---------------------------------------------------------------------------
# Verbindliche Referenzdaten aus sizes.json / interfaces.json / envelopes.json
# ---------------------------------------------------------------------------

SEGMENTS = 20

SEAMS = {
    "neck": {
        "parts": ["Chest", "Helmet"],
        "bone": "neck_02",
        "perimeter": 45.0531,
        "center": (0.0, 0.0, 165.0),
        "axis": (0.0, 0.0, 1.0),
        "radii": (7.2, 7.2),
        "depth": (8.0, 4.0),
    },
    "waist": {
        "parts": ["Legs", "Chest"],
        "bone": "pelvis",
        "perimeter": 88.0508,
        "center": (0.0, 0.0, 106.0),
        "axis": (0.0, 0.0, 1.0),
        "radii": (12.0, 16.0),
        "depth": (6.0, 7.0),
    },
    "elbow": {
        "parts": ["Chest", "Gloves"],
        "bone": "lowerarm_l",
        "perimeter": 38.7957,
        "center": (-2.0, 40.0, 130.0),
        "axis": (4.0, 11.0, -18.0),
        "radii": (6.2, 6.2),
        "depth": (5.0, 5.0),
    },
    "knee": {
        "parts": ["Legs", "Boots"],
        "bone": "calf_l",
        "perimeter": 48.1818,
        "center": (2.4, 17.8, 50.0),
        "axis": (-3.0, 4.0, -44.0),
        "radii": (7.7, 7.7),
        "depth": (8.0, 7.0),
    },
}

HEAD_CLEARANCE_ROWS = [
    (139.0, 18.0, 15.0),
    (154.0, 18.0, 15.0),
    (162.0, 18.0, 17.0),
    (164.0, 18.0, 20.0),
    (170.0, 18.0, 22.0),
    (174.0, 18.0, 24.0),
    (190.0, 26.0, 31.0),
    (196.0, 26.0, 31.0),
    (210.0, 26.0, 31.0),
]
HARD_HELMET_MIN_Z = 164.0
SOFT_NECK_RADIUS = 8.5

ENVELOPES = {
    "Helmet": {
        "head": ((-16.0, 0.0, 161.0), (23.0, 26.0, 210.0)),
        "neck": ((-8.0, 0.0, 164.0), (8.0, 8.0, 170.0)),
    },
    "Chest": {
        "core": ((-28.0, 0.0, 101.0), (24.0, 27.0, 163.0)),
        "neck": ((-9.0, 0.0, 150.0), (9.0, 9.0, 166.0)),
        "clavicle": ((-20.0, 15.0, 139.0), (19.0, 62.0, 196.0)),
        "upperarm": ((-14.0, 12.0, 122.0), (14.0, 48.0, 159.0)),
        "lowerarm": ((-10.0, 31.0, 125.0), (5.0, 46.0, 139.0)),
    },
    "Legs": {
        "core": ((-17.0, 0.0, 83.0), (21.0, 23.0, 111.0)),
        "thigh": ((-15.0, 0.0, 55.0), (21.0, 32.0, 101.0)),
        "calf": ((-11.0, 5.0, 44.0), (19.0, 31.0, 69.0)),
    },
    "Boots": {
        "calf": ((-16.0, 4.0, 10.0), (19.0, 36.0, 59.0)),
        "foot": ((-14.0, 7.0, 0.0), (27.0, 35.0, 23.0)),
    },
}

# Material-Indizes für ehrliche Graustudie (keine Normalmaps, keine aufgemalten Linien)
MAT_CERAMIC = 0   # Helles Grau (Cremeweiß-Verbundpanzer)
MAT_ACCENT = 1    # Mittelgrau (Oxidrot-Unterplatte)
MAT_SUIT = 2      # Dunkles Mattgrau (Unteranzug & Polster)
MAT_STRAP = 3     # Tiefes Mattgrau (Cordura-Gurte, Gummisohle, Schultertasche)
MAT_METAL = 4     # Dunkles Metallgrau (Schnallen, Nieten, Gelenke)
MAT_VISOR = 5     # Dunkles Visier (leicht reflektierend)
MAT_HEALTH = 6    # M_Health Anzeigefläche (UV0.U = (Z - 127) / 16)


def bone_group(bone_name: str) -> str:
    if bone_name == "pelvis" or bone_name.startswith("spine_"):
        return "core"
    if bone_name.startswith("neck_"):
        return "neck"
    if bone_name == "head":
        return "head"
    if bone_name.startswith("clavicle"):
        return "clavicle"
    if bone_name.startswith("upperarm"):
        return "upperarm"
    if bone_name.startswith("lowerarm"):
        return "lowerarm"
    if bone_name.startswith("thigh"):
        return "thigh"
    if bone_name.startswith("calf"):
        return "calf"
    if bone_name.startswith("foot") or bone_name.startswith("ball"):
        return "foot"
    return "core"


def seam_loop(name: str, side: int = 1):
    item = SEAMS[name]
    center = V((item["center"][0], side * item["center"][1], item["center"][2]))
    axis = V((item["axis"][0], side * item["axis"][1], item["axis"][2])).normalized()
    a, b = item["radii"]
    y = axis.cross(V((1.0, 0.0, 0.0))).normalized()
    x = y.cross(axis)
    loop = [
        center + a * x * math.cos(i * 2.0 * math.pi / SEGMENTS)
        + b * y * math.sin(i * 2.0 * math.pi / SEGMENTS)
        for i in range(SEGMENTS)
    ]
    perim = sum((p - loop[i - 1]).length for i, p in enumerate(loop))
    assert abs(perim - item["perimeter"]) < 0.001, (name, perim, item["perimeter"])
    bone = item["bone"] if side > 0 else item["bone"].replace("_l", "_r")
    return bone, loop, axis, item


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def smoothstep(t: float) -> float:
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


# ---------------------------------------------------------------------------
# Anatomischer Links-/Rechts-Fußumriss (Linker Fuß um Y ≈ 21 cm, +X vorn)
# ---------------------------------------------------------------------------

def anatomical_foot_ring(z: float, scale_xy: float = 1.0, x_shift: float = 0.0,
                         heel_inset: float = 0.0, toe_inset: float = 0.0,
                         arch_lift: float = 0.0, toe_rocker: float = 0.0) -> list[tuple[float, float, float]]:
    """Erzeugt einen 24-Punkte-Ring einer echten asymmetrischen Links-Fußform (wird für rechts gespiegelt).

    Mediale Seite (Innenseite / Großzeh / Fußgewölbe): kleineres Y (~15..17.8 cm).
    Laterale Seite (Außenseite / Kleinzeh): größeres Y (~25.5..27.4 cm).
    """
    # 24 kontrollierte (x, y)-Stützpunkte im Uhrzeigersinn um den linken Fuß (Mittelachse Y = 21.0)
    raw = [
        # Gerundete Ferse hinten (X -10.4 .. -4.0)
        (-10.2 + heel_inset, 21.0),
        (-9.8 + heel_inset, 18.4),
        (-8.2 + heel_inset * 0.7, 16.4),
        (-5.6 + heel_inset * 0.4, 15.8),
        # Tailliertes mediales Fußgewölbe (zieht nach außen Richtung Y = 17.5 ein!)
        (-2.2, 16.8),
        (1.4, 17.5),
        (4.8, 16.6),
        # Breiter medialer Ballen & Großzeh-Seite (Y bis 14.8, Spitze weit vorn bei X 24.4)
        (8.8, 15.2),
        (13.2, 14.8),
        (17.6, 15.2),
        (21.4, 16.3),
        (23.8 - toe_inset, 18.2),
        (24.4 - toe_inset, 20.4),
        # Asymmetrisch zurückfallende laterale Zehen-Rundung (Kleinzeh-Seite)
        (23.6 - toe_inset, 22.8),
        (21.6 - toe_inset * 0.7, 24.9),
        (18.6 - toe_inset * 0.4, 26.5),
        # Breiter lateraler Ballen & sanfte Außenkante
        (14.4, 27.4),
        (9.8, 27.4),
        (5.4, 26.8),
        (1.2, 26.3),
        (-2.8, 26.2),
        (-6.2 + heel_inset * 0.4, 26.0),
        (-8.6 + heel_inset * 0.7, 24.8),
        (-9.9 + heel_inset, 23.2),
    ]
    cx, cy = 6.2, 21.0
    out = []
    for px, py in raw:
        x = cx + (px - cx) * scale_xy + x_shift
        y = cy + (py - cy) * scale_xy
        pz = z
        if arch_lift > 0.0 and -3.0 < x < 5.5:
            t = 1.0 - abs((x - 1.2) / 4.3)
            pz += arch_lift * smoothstep(t)
        if toe_rocker > 0.0 and x > 18.5:
            t = (x - 18.5) / 6.0
            pz += toe_rocker * (t * t)
        out.append((x, y, pz))
    return out


# ---------------------------------------------------------------------------
# Geometrie-Builder mit sauberer Quad-Topologie, Fasen & Gewichten
# ---------------------------------------------------------------------------

class BlockBuilder:
    def __init__(self):
        self.slots: dict[str, dict] = {}
        self.slot = "Chest"
        self.bone = "pelvis"
        self.side = 1

    def _bucket(self, slot: str) -> dict:
        if slot not in self.slots:
            self.slots[slot] = {
                "verts": [],
                "faces": [],
                "mats": [],
                "weights": {},
                "uv_health": {},
            }
        return self.slots[slot]

    def set_target(self, slot: str, bone: str, side: int = 1):
        self.slot = slot
        self.side = side
        if bone in ("clavicle", "upperarm", "lowerarm", "thigh", "calf", "foot", "ball"):
            self.bone = f"{bone}_{'l' if side > 0 else 'r'}"
        else:
            self.bone = bone

    def _append_bm(self, bm: bmesh.types.BMesh, mat: int, bevel: float = 0.0,
                   bevel_seg: int = 2, mirror_y: bool = True, health_uv: bool = False):
        if bevel > 0.0:
            sharp = [e for e in bm.edges if e.calc_face_angle(0.0) > 0.48]
            if sharp:
                bmesh.ops.bevel(
                    bm,
                    geom=sharp,
                    offset=bevel,
                    segments=bevel_seg,
                    affect="EDGES",
                    clamp_overlap=True,
                )
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.verts.ensure_lookup_table()
        bm.faces.ensure_lookup_table()

        bucket = self._bucket(self.slot)
        v_offset = len(bucket["verts"])
        w_list = bucket["weights"].setdefault(self.bone, [])

        for v in bm.verts:
            co = (v.co.x, v.co.y * self.side, v.co.z) if mirror_y else (v.co.x, v.co.y, v.co.z)
            bucket["verts"].append(co)
            w_list.append(v_offset + v.index)

        for f in bm.faces:
            idx = [v_offset + v.index for v in f.verts]
            if mirror_y and self.side < 0:
                idx = idx[::-1]
            f_idx = len(bucket["faces"])
            bucket["faces"].append(idx)
            bucket["mats"].append(mat)
            if health_uv:
                uvs = []
                for vi in idx:
                    _, py, pz = bucket["verts"][vi]
                    u = max(0.0, min(1.0, (pz - 127.0) / 16.0))
                    v_coord = max(0.0, min(1.0, (py + 6.4) / 12.8))
                    uvs.append((u, v_coord))
                bucket["uv_health"][f_idx] = uvs
        bm.free()

    def add_seam_sleeve(self, seam_name: str, part_index: int, side: int = 1, mat: int = MAT_SUIT):
        """Exakter 20-Punkte-Nahtring + Überlappungs-Innenhülse entlang Achse."""
        bone, loop, axis, item = seam_loop(seam_name, side)
        self.slot = item["parts"][part_index]
        self.bone = bone
        self.side = 1
        depth = item["depth"][part_index]
        direction = -1.0 if part_index == 0 else 1.0
        steps = 3
        rings = []
        for s in range(steps + 1):
            t = s / steps
            shrink = 1.0 - 0.05 * t
            c = sum(loop, V((0.0, 0.0, 0.0))) / len(loop)
            row = [c + (p - c) * shrink + axis * (direction * depth * t) for p in loop]
            rings.append(row)

        bm = bmesh.new()
        bm_rings = [[bm.verts.new(p) for p in row] for row in rings]
        for a, b in zip(bm_rings, bm_rings[1:]):
            n = len(a)
            for i in range(n):
                bm.faces.new([a[i - 1], a[i], b[i], b[i - 1]])
        bm.faces.new(bm_rings[-1][::-1] if direction > 0 else bm_rings[-1])
        self._append_bm(bm, mat, bevel=0.0, mirror_y=False)

    def add_loft(self, rings: list[list[tuple[float, float, float]]], mat: int,
                 bevel: float = 0.0, cap_start: bool = True, cap_end: bool = True,
                 mirror_y: bool = True, bevel_seg: int = 2):
        bm = bmesh.new()
        bm_rings = [[bm.verts.new(V(p)) for p in row] for row in rings]
        if cap_start:
            bm.faces.new(bm_rings[0][::-1])
        if cap_end:
            bm.faces.new(bm_rings[-1])
        for a, b in zip(bm_rings, bm_rings[1:]):
            n = len(a)
            for i in range(n):
                bm.faces.new([a[i - 1], a[i], b[i], b[i - 1]])
        self._append_bm(bm, mat, bevel=bevel, bevel_seg=bevel_seg, mirror_y=mirror_y)

    def add_ellipse_stack(self, sections: list[tuple[float, float, float, float, float]],
                          mat: int, n: int = 24, bevel: float = 0.0,
                          squash_back: float = 1.0, mirror_y: bool = True):
        rings = []
        for z, cx, cy, rx, ry in sections:
            row = []
            for i in range(n):
                ang = i * 2.0 * math.pi / n
                ca, sa = math.cos(ang), math.sin(ang)
                px = cx + rx * (ca if ca >= 0 else ca * squash_back)
                py = cy + ry * sa
                row.append((px, py, z))
            rings.append(row)
        self.add_loft(rings, mat, bevel=bevel, mirror_y=mirror_y)

    def add_tube(self, pts: list[tuple[float, float, float]], radii: list[tuple[float, float]],
                 mat: int, n: int = 20, bevel: float = 0.0, mirror_y: bool = True):
        vecs = [V(p) for p in pts]
        rings = []
        for idx, p in enumerate(vecs):
            if idx == 0:
                t = (vecs[1] - vecs[0]).normalized()
            elif idx == len(vecs) - 1:
                t = (vecs[-1] - vecs[-2]).normalized()
            else:
                t = (vecs[idx + 1] - vecs[idx - 1]).normalized()
            ref = V((1.0, 0.0, 0.0)) if abs(t.x) < 0.85 else V((0.0, 0.0, 1.0))
            u = t.cross(ref).normalized()
            w = t.cross(u).normalized()
            ra, rb = radii[idx]
            row = []
            for i in range(n):
                ang = i * 2.0 * math.pi / n
                pt = p + u * (ra * math.cos(ang)) + w * (rb * math.sin(ang))
                row.append((pt.x, pt.y, pt.z))
            rings.append(row)
        self.add_loft(rings, mat, bevel=bevel, mirror_y=mirror_y)

    def add_ribbed_limb(self, a, b, r0: float, r1: float, ribs: int = 5, n: int = 20,
                        mat: int = MAT_SUIT, amp: float = 0.22):
        va, vb = V(a), V(b)
        steps = ribs * 2 + 1
        pts, radii = [], []
        for i in range(steps):
            t = i / (steps - 1)
            p = va.lerp(vb, t)
            r = r0 + (r1 - r0) * t
            if 0 < i < steps - 1:
                r += amp if (i % 2 == 1) else -amp * 0.45
            pts.append((p.x, p.y, p.z))
            radii.append((r, r * 0.96))
        self.add_tube(pts, radii, mat=mat, n=n, bevel=0.0)

    def add_plate(self, outline: list[tuple[float, float, float]], thickness: float,
                  mat: int, normal_hint=None, bevel: float = 0.28, dome: float = 0.0,
                  mirror_y: bool = True, health_uv: bool = False):
        pts = [V(p) for p in outline]
        center = sum(pts, V((0.0, 0.0, 0.0))) / len(pts)
        if normal_hint is not None:
            n = V(normal_hint).normalized()
        else:
            n = V((0.0, 0.0, 0.0))
            for i in range(len(pts)):
                p1, p2 = pts[i], pts[(i + 1) % len(pts)]
                n.x += (p1.y - p2.y) * (p1.z + p2.z)
                n.y += (p1.z - p2.z) * (p1.x + p2.x)
                n.z += (p1.x - p2.x) * (p1.y + p2.y)
            n = n.normalized() if n.length > 1e-6 else V((1.0, 0.0, 0.0))

        bm = bmesh.new()
        back_ring = [bm.verts.new(p - n * (thickness * 0.35)) for p in pts]
        front_ring = [bm.verts.new(p + n * (thickness * 0.65)) for p in pts]
        bm.faces.new(back_ring[::-1])
        if dome != 0.0 and len(pts) >= 4:
            inner_ring = [
                bm.verts.new(center.lerp(p, 0.66) + n * (thickness * 0.65 + dome))
                for p in pts
            ]
            for i in range(len(pts)):
                j = (i + 1) % len(pts)
                bm.faces.new([front_ring[i], front_ring[j], inner_ring[j], inner_ring[i]])
            bm.faces.new(inner_ring)
        else:
            bm.faces.new(front_ring)

        for i in range(len(pts)):
            j = (i + 1) % len(pts)
            bm.faces.new([back_ring[i], back_ring[j], front_ring[j], front_ring[i]])

        self._append_bm(bm, mat, bevel=bevel, mirror_y=mirror_y, health_uv=health_uv)

    def add_curved_shell(self, rows: list[list[tuple[float, float, float]]],
                         thickness: float, mat: int, out_dir_fn, bevel: float = 0.22,
                         mirror_y: bool = True, bevel_seg: int = 2):
        nu, nv = len(rows), len(rows[0])
        bm = bmesh.new()
        inner, outer = [], []
        for r in range(nu):
            ri, ro = [], []
            for c in range(nv):
                p = V(rows[r][c])
                d = V(out_dir_fn(p)).normalized()
                ri.append(bm.verts.new(p))
                ro.append(bm.verts.new(p + d * thickness))
            inner.append(ri)
            outer.append(ro)

        for r in range(nu - 1):
            for c in range(nv - 1):
                bm.faces.new([outer[r][c], outer[r + 1][c], outer[r + 1][c + 1], outer[r][c + 1]])
                bm.faces.new([inner[r][c], inner[r][c + 1], inner[r + 1][c + 1], inner[r + 1][c]])

        for c in range(nv - 1):
            bm.faces.new([inner[0][c], outer[0][c], outer[0][c + 1], inner[0][c + 1]])
            bm.faces.new([outer[-1][c], inner[-1][c], inner[-1][c + 1], outer[-1][c + 1]])
        for r in range(nu - 1):
            bm.faces.new([outer[r][0], inner[r][0], inner[r + 1][0], outer[r + 1][0]])
            bm.faces.new([inner[r][-1], outer[r][-1], outer[r + 1][-1], inner[r + 1][-1]])

        self._append_bm(bm, mat, bevel=bevel, bevel_seg=bevel_seg, mirror_y=mirror_y)

    def add_strap(self, pts: list[tuple[float, float, float]], width: float, thick: float,
                  mat: int = MAT_STRAP, w_hint=(0.0, 0.0, 1.0), bevel: float = 0.08,
                  mirror_y: bool = True):
        vecs = [V(p) for p in pts]
        wh = V(w_hint).normalized()
        rings = []
        for idx, p in enumerate(vecs):
            if idx == 0:
                t = (vecs[1] - vecs[0]).normalized()
            elif idx == len(vecs) - 1:
                t = (vecs[-1] - vecs[-2]).normalized()
            else:
                t = (vecs[idx + 1] - vecs[idx - 1]).normalized()
            w_vec = wh - t * wh.dot(t)
            if w_vec.length < 1e-4:
                alt = V((0.0, 1.0, 0.0)) if abs(t.y) < 0.85 else V((1.0, 0.0, 0.0))
                w_vec = alt - t * alt.dot(t)
            w_vec.normalize()
            n_vec = t.cross(w_vec).normalized()
            hw, ht = width * 0.5, thick * 0.5
            row = [
                p - w_vec * hw - n_vec * ht,
                p + w_vec * hw - n_vec * ht,
                p + w_vec * hw + n_vec * ht,
                p - w_vec * hw + n_vec * ht,
            ]
            rings.append([(q.x, q.y, q.z) for q in row])
        self.add_loft(rings, mat=mat, bevel=bevel, mirror_y=mirror_y)

    def add_box(self, center, size, mat: int, rot_deg=(0.0, 0.0, 0.0),
                bevel: float = 0.16, mirror_y: bool = True):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        sx, sy, sz = size
        m = (
            Matrix.Translation(V(center))
            @ Euler([math.radians(a) for a in rot_deg], "XYZ").to_matrix().to_4x4()
            @ Matrix.Diagonal((sx, sy, sz, 1.0))
        )
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
        self._append_bm(bm, mat=mat, bevel=bevel, bevel_seg=1, mirror_y=mirror_y)

    def add_beveled_lug(self, center, size_bot, size_top, height: float, rot_z_deg: float = 0.0,
                        mat: int = MAT_STRAP):
        """Abgeschrägter Stollenblock (Trapezstumpf, keine 90°-LEGO-Klötzchen) auf Z = center[2]."""
        cx, cy, z0 = center
        bx, by = size_bot[0] * 0.5, size_bot[1] * 0.5
        tx, ty = size_top[0] * 0.5, size_top[1] * 0.5
        ca, sa = math.cos(math.radians(rot_z_deg)), math.sin(math.radians(rot_z_deg))

        def rot(lx, ly, lz):
            return (cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, lz)

        r0 = [rot(-bx, -by, z0), rot(bx, -by, z0), rot(bx, by, z0), rot(-bx, by, z0)]
        r1 = [rot(-tx, -ty, z0 + height), rot(tx, -ty, z0 + height), rot(tx, ty, z0 + height), rot(-tx, ty, z0 + height)]
        self.add_loft([r0, r1], mat=mat, bevel=0.10, bevel_seg=1)

    def add_rivet(self, center, axis=(1.0, 0.0, 0.0), radius: float = 0.45,
                  height: float = 0.45, mat: int = MAT_METAL, mirror_y: bool = True):
        a = V(axis).normalized()
        c = V(center)
        p0 = c - a * (height * 0.35)
        p1 = c + a * (height * 0.65)
        self.add_tube(
            [(p0.x, p0.y, p0.z), (p1.x, p1.y, p1.z)],
            [(radius, radius), (radius * 0.78, radius * 0.78)],
            mat=mat,
            n=10,
            bevel=0.06,
            mirror_y=mirror_y,
        )


# ---------------------------------------------------------------------------
# 1. HELM: Geschlossene, zusammenhängende taktische Schale (Fix #4)
# ---------------------------------------------------------------------------

def build_helmet(b: BlockBuilder):
    """Geschlossene, fließend verbundene Helmschale (trupp-06.png) mit Nackenfreigang & 20-Pkt-Halsring."""
    # Exakter 20-Punkte-Halsring + voller, gerippter dunkler Halseinsatz (neck_02, r <= 8.5, Z 164..170)
    b.add_seam_sleeve("neck", part_index=1, side=1, mat=MAT_SUIT)
    b.set_target("Helmet", "neck_02", 1)
    b.add_ellipse_stack(
        [
            (164.3, 0.0, 0.0, 7.5, 7.4),
            (166.2, 0.1, 0.0, 7.7, 7.6),
            (168.0, 0.1, 0.0, 7.5, 7.4),
            (169.8, 0.0, 0.0, 7.2, 7.2),
        ],
        mat=MAT_SUIT,
        n=24,
        mirror_y=False,
    )

    b.set_target("Helmet", "head", 1)
    # 1. Durchgehendes dunkles Innenpolster / Visier-Hinterbau (Z >= 164.4)
    b.add_ellipse_stack(
        [
            (164.4, 0.8, 0.0, 10.6, 9.6),
            (168.5, 1.4, 0.0, 12.2, 11.2),
            (175.0, 1.5, 0.0, 13.0, 11.8),
            (181.0, 1.0, 0.0, 12.8, 11.6),
            (187.5, -0.4, 0.0, 9.8, 9.2),
        ],
        mat=MAT_SUIT,
        n=28,
        mirror_y=False,
    )

    # 2. Geschlossene Haupt-Helmkuppel (oben + Hinterkopf + Seitenflanken als EIN fließender Körper!)
    # 32 Segmente ringsum, weich gewölbt, hinten tiefgezogen bis Z 166.5 (über Nackenfreigang), vorn Stirnrand Z 180
    dome_sections = [
        # (z, cx, rx_front, rx_back, ry, brow_extra_x, nape_lift_z)
        (179.4, 1.2, 15.8, 14.2, 13.2, 1.4, 0.0),
        (181.6, 1.0, 15.6, 14.4, 13.3, 1.0, 0.0),
        (184.4, 0.4, 14.4, 13.8, 12.6, 0.3, 0.0),
        (187.2, -0.2, 12.2, 12.2, 11.0, 0.0, 0.0),
        (189.8, -0.8, 9.2, 9.6, 8.6, 0.0, 0.0),
        (191.6, -1.2, 5.4, 6.0, 5.2, 0.0, 0.0),
    ]
    dome_rings = []
    n_seg = 32
    for z, cx, rxf, rxb, ry, brow, _ in dome_sections:
        row = []
        for i in range(n_seg):
            ang = i * 2.0 * math.pi / n_seg
            ca, sa = math.cos(ang), math.sin(ang)
            rx = rxf if ca >= 0 else rxb
            px = cx + rx * ca + (brow * (ca ** 3) if ca > 0 else 0.0)
            py = ry * sa
            # Seiten und Hinterkopf ziehen sauber unter den Stirnrand herunter (geschlossene Helmschale!)
            pz = z
            if z < 180.0 and ca < 0.25:
                # Seitlich und hinten bis Z 165.4 herunterziehen (im Nacken mittig auf 166.6 angehoben für Freigang!)
                back_t = smoothstep((0.25 - ca) / 1.25)
                nape_arch = 1.6 * smoothstep((-ca - 0.5) / 0.5) if ca < -0.5 else 0.0
                pz = z - 14.0 * back_t + nape_arch
            row.append((px, py, pz))
        dome_rings.append(row)
    b.add_loft(dome_rings, mat=MAT_CERAMIC, bevel=0.22, mirror_y=False)

    # 3. Integrierter, sauber gewölbter Mittelkamm (kein gezacktes Einzelbrett!)
    crest_rows = []
    crest_profile = [
        (17.2, 180.2, 4.8, 0.9),
        (14.8, 185.6, 4.6, 1.3),
        (9.2, 190.4, 4.2, 1.5),
        (1.6, 192.6, 4.0, 1.5),
        (-6.2, 191.6, 4.2, 1.3),
        (-12.2, 187.4, 4.6, 1.0),
        (-14.2, 181.4, 4.8, 0.7),
    ]
    for px, pz, hw, h_boost in crest_profile:
        row = []
        for k in range(5):
            u = (k - 2) / 2.0
            py = hw * u
            z_local = pz + h_boost * (1.0 - 0.55 * u * u)
            row.append((px, py, z_local))
        crest_rows.append(row)
    b.add_curved_shell(
        crest_rows,
        thickness=1.2,
        mat=MAT_CERAMIC,
        out_dir_fn=lambda p: (p.x * 0.12, 0.0, 1.0),
        bevel=0.22,
        mirror_y=False,
    )
    # Kompakte Stirn-NVG-Aufnahme (Mount_NightVision 19, 0, 184)
    b.add_box((16.6, 0.0, 182.6), (2.4, 4.6, 2.8), mat=MAT_METAL, rot_deg=(0, -14, 0), bevel=0.18, mirror_y=False)

    # 4. Durchgehende, geschlossene Unterkieferschale (Wangen + Kinn + Hinterkopf-Übergang als EIN Guss!)
    # Taktisch leicht facettiertes Kinn (trupp-06.png) + bündige Wangenflanken, keine dunklen Trennlücken!
    jaw_rows = []
    jaw_levels = [
        (164.6, 13.8, 12.1, 1.3),
        (167.2, 15.2, 13.1, 1.6),
        (170.0, 15.6, 13.3, 1.5),
        (172.4, 14.9, 13.0, 1.0),
    ]
    for z, rf, rs, ch in jaw_levels:
        row = []
        for k in range(21):
            ang = math.radians(-128 + k * (256 / 20))
            ca, sa = math.cos(ang), math.sin(ang)
            # Flache taktische Kinnfront (|ang| < 24°) statt runder Kugelform
            chin_flat = 0.94 if abs(math.degrees(ang)) < 22.0 else 1.0
            cheek_bulge = 1.0 * math.exp(-((abs(math.degrees(ang)) - 60.0) / 20.0) ** 2)
            px = 1.2 + (rf + ch * max(0.0, ca) ** 2) * ca * chin_flat
            py = (rs + cheek_bulge) * sa
            pz = z + (0.9 * max(0.0, -ca))
            row.append((px, py, pz))
        jaw_rows.append(row)
    b.add_curved_shell(
        jaw_rows,
        thickness=1.7,
        mat=MAT_CERAMIC,
        out_dir_fn=lambda p: (p.x - 1.2, p.y, -0.08),
        bevel=0.26,
        mirror_y=False,
    )

    # Markante, bündig in die Kieferschale integrierte Kinnplatte & Atemgitter (klar sichtbar, kein Durchblitz!)
    b.add_plate(
        [(16.8, -4.6, 171.6), (16.8, 4.6, 171.6), (15.8, 3.6, 165.4), (15.8, -3.6, 165.4)],
        thickness=1.6,
        mat=MAT_CERAMIC,
        normal_hint=(1.0, 0.0, -0.14),
        bevel=0.24,
        mirror_y=False,
    )
    b.add_box((18.1, 0.0, 168.0), (1.0, 4.8, 2.2), mat=MAT_METAL, rot_deg=(0, 8, 0), bevel=0.14, mirror_y=False)
    # Oxidrote Nacken-Akzentrippe bündig auf dem Hinterhelm
    nape_rows = []
    for z_a in (171.2, 173.4):
        row = []
        for k in range(9):
            ang = math.radians(145 + k * (70 / 8))
            row.append((1.0 + 14.3 * math.cos(ang), 13.0 * math.sin(ang), z_a))
        nape_rows.append(row)
    b.add_curved_shell(nape_rows, thickness=0.9, mat=MAT_ACCENT, out_dir_fn=lambda p: (-1.0, p.y * 0.08, 0.0), bevel=0.12, mirror_y=False)

    # 5. Eingelassenes, durchgehend gewölbtes Polycarbonat-Visier + umlaufende Gummidichtung (Z 171.8 .. 180.0)
    for mat_v, z0, z1, r_off, thick in [
        (MAT_STRAP, 171.8, 180.2, 0.0, 0.9),
        (MAT_VISOR, 172.5, 179.4, 0.45, 0.6),
    ]:
        v_rows = []
        for z in (z0, lerp(z0, z1, 0.35), lerp(z0, z1, 0.65), z1):
            row = []
            for k in range(17):
                ang = math.radians(-78 + k * (156 / 16))
                rx = 15.6 + r_off - 0.35 * abs((z - 176.0) / 4.0)
                ry = 12.6 + r_off
                row.append((1.4 + rx * math.cos(ang), ry * math.sin(ang), z))
            v_rows.append(row)
        b.add_curved_shell(
            v_rows,
            thickness=thick,
            mat=mat_v,
            out_dir_fn=lambda p: (p.x - 1.4, p.y, 0.0),
            bevel=0.08,
            mirror_y=False,
        )

    # 6. Integrierte Visier-Scharnierkapseln & bündige Wangen-Filterpods (streng |Y| <= 16.5 <= 18)
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        b.add_box((1.2, 12.8, 176.0), (5.8, 2.2, 5.6), mat=MAT_CERAMIC, rot_deg=(0, 6, 0), bevel=0.35)
        b.add_rivet((1.6, 14.0, 176.0), axis=(0.0, 1.0, 0.0), radius=1.45, height=0.7, mat=MAT_METAL)
        # Bündig an die Wange angesetzter taktischer Filter-Pod (sauber sichtbar ohne Durchblitz!)
        b.add_box((8.6, 11.4, 168.4), (7.4, 3.6, 4.2), mat=MAT_CERAMIC, rot_deg=(0, 6, -24), bevel=0.30)
        b.add_rivet((12.4, 10.6, 168.4), axis=(0.90, 0.42, 0.0), radius=1.45, height=0.9, mat=MAT_METAL)
        b.add_rivet((12.9, 10.9, 168.4), axis=(0.90, 0.42, 0.0), radius=0.95, height=0.5, mat=MAT_STRAP)


# ---------------------------------------------------------------------------
# 2. CHEST: Massiver Rumpf, geschichteter Bauch, enge Schulterkappen,
#           freie rechte Schultertasche (Fix #1 & #5)
# ---------------------------------------------------------------------------

def build_chest(b: BlockBuilder):
    """Kraftvoller A01-Torso ohne Bauchloch, eng angeschlossene Schulterkappen, freie rechte Schultertasche."""
    # Exakte 20-Punkte-Nahtringe: neck (-8), waist (+7), elbow_l/r (-5)
    b.add_seam_sleeve("neck", part_index=0, side=1, mat=MAT_SUIT)
    b.add_seam_sleeve("waist", part_index=1, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("elbow", part_index=0, side=side, mat=MAT_SUIT)

    # 1. Athletischer, kraftvoller Unteranzug-Torso (core: X -28..24, |Y| 0..27, Z 101..163)
    b.set_target("Chest", "spine_02", 1)
    b.add_ellipse_stack(
        [
            (106.0, 0.0, 0.0, 12.2, 16.0),
            (112.0, 0.4, 0.0, 13.6, 16.8),
            (119.0, 0.8, 0.0, 14.8, 17.8),
            (128.0, 0.8, 0.0, 16.0, 19.6),
            (138.0, 0.6, 0.0, 16.8, 21.6),
            (147.0, 0.2, 0.0, 15.8, 21.4),
            (154.0, -0.4, 0.0, 13.2, 17.8),
            (158.0, -0.6, 0.0, 10.6, 12.8),
        ],
        mat=MAT_SUIT,
        n=28,
        mirror_y=False,
    )

    # Kompakter, gerippter Halskragen-Einsatz (neck_01, Chest.neck X -9..9, |Y| 0..9, Z 150..166)
    b.set_target("Chest", "neck_01", 1)
    b.add_ellipse_stack(
        [
            (153.5, 0.0, 0.0, 8.4, 8.4),
            (157.5, 0.0, 0.0, 8.3, 8.3),
            (161.2, 0.0, 0.0, 8.1, 8.1),
            (164.6, 0.0, 0.0, 7.5, 7.5),
        ],
        mat=MAT_SUIT,
        n=24,
        mirror_y=False,
    )

    # 2. Hufeisen-Schutzkragen mit Unterpolster & zurückgeschnittenem rechtem Flügel (Fix #5!)
    # Links (Y > 0): voller hoher Kragenschutz bis Y +15.2, Z 161.8.
    # Rechts (Y < 0, Schussseite): Kragen endet sauber abgeschrägt bei Y = -5.8 cm, damit UE Y = 6..20 / Z = 155..168
    # komplett frei für die flache Schultertasche bleibt!
    b.set_target("Chest", "spine_05", 1)
    # 2a. Umlaufender dunkler Kragen-Polsterwulst (vorn-rechts flach in Schultertasche auslaufend)
    collar_pad_rows = []
    for z_off, r_sc in [(0.0, 1.0), (1.8, 1.01)]:
        row = []
        for k in range(21):
            ang = math.radians(-165 + k * (330 / 20))
            ca, sa = math.cos(ang), math.sin(ang)
            # Rechts vorn (sa < -0.35 und ca > 0) flach halten, Nacken tiefer bei Z 154
            right_pocket = smoothstep((-sa - 0.30) / 0.35) * smoothstep((ca + 0.15) / 0.45)
            z_base = 157.4 - 2.8 * max(0.0, -ca) + 0.9 * max(0.0, sa) - 2.6 * right_pocket
            rx = 14.6 if ca >= 0 else 12.6
            ry = 15.0
            row.append((rx * ca * r_sc, ry * sa * r_sc, z_base + z_off))
        collar_pad_rows.append(row)
    b.add_curved_shell(
        collar_pad_rows,
        thickness=1.5,
        mat=MAT_STRAP,
        out_dir_fn=lambda p: (p.x, p.y, -0.25),
        bevel=0.14,
        mirror_y=False,
    )

    # 2b. Linkes (volles) & rechtes (sauber bei Y = -5.8 cm gekürztes) vorderes Kragensegment
    # Links (side = +1): volle Halsschale + seitliches Joch
    b.set_target("Chest", "spine_05", 1)
    l_collar_rows = []
    for z_lo, z_hi, r_s in [(154.2, 161.2, 1.0), (156.6, 161.6, 1.02), (160.2, 162.0, 0.98)]:
        row = []
        for k in range(9):
            ang = math.radians(4 + k * (86 / 8))  # +4° (Brustbein) bis +90° (linke Schulter)
            ca, sa = math.cos(ang), math.sin(ang)
            z_v = lerp(z_lo, z_hi, k / 8.0 * 0.15)
            row.append((15.8 * ca * r_s, 15.2 * sa * r_s, z_v))
        l_collar_rows.append(row)
    b.add_curved_shell(l_collar_rows, thickness=1.8, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x, p.y, 0.25), bevel=0.28, mirror_y=False)

    # Rechts (Y < 0): geschützter Kehl-Mittelteil NUR bis Y = -5.8 cm, sauber abgeschrägt -> Y = -6..-20 cm FREI!
    r_collar_rows = []
    for z_v, r_s in [(154.4, 1.0), (157.4, 1.02), (160.4, 0.98)]:
        row = []
        for k in range(5):
            # Nur -4° bis -21° (Y von -1.0 bis -5.6 cm!), äußere Kante sanft zurückgeführt
            ang = math.radians(-4 - k * (17 / 4))
            ca, sa = math.cos(ang), math.sin(ang)
            drop = 1.6 * smoothstep((k - 2) / 2.0) if z_v > 158.0 else 0.0
            row.append((15.6 * ca * r_s, 15.0 * sa * r_s, z_v - drop))
        r_collar_rows.append(row)
    b.add_curved_shell(r_collar_rows, thickness=1.7, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x, p.y, 0.20), bevel=0.26, mirror_y=False)

    # Hinteres Nackenjoch (beidseits tief im Nacken bei Z 154..157, links hoch zur Schulter, rechts hinter Schultertasche)
    for side in (1, -1):
        b.set_target("Chest", "spine_05", side)
        ang_start = 88 if side == 1 else 104  # Rechts erst hinter der Schultertasche (X < -3) hochziehen!
        yoke_rows = []
        for z_off in (0.0, 2.2, 4.4):
            row = []
            for k in range(7):
                ang = math.radians(ang_start + k * ((164 - ang_start) / 6))
                ca, sa = math.cos(ang), math.sin(ang)
                z_base = 155.4 - 2.6 * smoothstep((-ca - 0.1) / 0.85)
                row.append((13.4 * ca, 14.8 * sa, z_base + z_off))
            yoke_rows.append(row)
        b.add_curved_shell(yoke_rows, thickness=1.5, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x, p.y, 0.30), bevel=0.24)
        # Kragen-Unterseiten-Haltegurte & Nieten
        b.add_strap([(-12.2, 6.8, 154.0), (-14.2, 7.6, 147.0)], width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
        if side == 1:
            b.add_strap([(15.2, 6.2, 154.8), (15.8, 6.8, 148.5)], width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
            b.add_rivet((16.8, 4.0, 157.4), axis=(1.0, 0.25, 0.1), radius=0.48, mat=MAT_METAL)
        else:
            b.add_rivet((16.6, 3.2, 157.4), axis=(1.0, 0.2, 0.1), radius=0.48, mat=MAT_METAL)

    # 3. Massive, gekrümmte geteilte Brustkeile + oxidrote Keil-Unterplatte (trupp-06.png!)
    # Breiter, voller und über die gesamte obere Brust gewölbt (kein kleines flaches Dreieck!)
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)

        def chest_grid(z_top_in, z_top_out, z_bot_in, z_bot_out, y_max, x_boost, drop_right_corner=False):
            rows = []
            for r in range(5):
                vr = r / 4.0  # 0 = oben, 1 = unten
                row = []
                for c in range(7):
                    vc = c / 6.0  # 0 = Brustbein (Y 1.0), 1 = Außenflanke (Y y_max)
                    y = lerp(1.0, y_max, vc)
                    z_t = lerp(z_top_in, z_top_out, vc)
                    if drop_right_corner and side == -1 and vc > 0.35:
                        # Rechts oben sanft absenken für freie Schultertasche (UE Y 6..20 / Z 155..168)!
                        z_t -= 3.8 * smoothstep((vc - 0.35) / 0.65)
                    z_b = lerp(z_bot_in, z_bot_out, vc)
                    # Charakteristische V-Spitze am Brustbein unten + breite Brustwölbung
                    z = lerp(z_t, z_b, vr)
                    # Organische Brustkorb-Krümmung in X
                    ang = vc * math.radians(66)
                    x = 3.2 + (15.4 + x_boost - 1.2 * vr) * math.cos(ang) + 1.2 * math.sin(math.pi * vr) * (1.0 - 0.4 * vc)
                    row.append((x, y, z))
                rows.append(row)
            return rows

        # 3a. Dunkler ballistischer Brustträger darunter (schließt sauber bis zu den Rippen)
        base_rows = chest_grid(153.2, 151.8, 127.0, 134.5, 21.8, 0.2, drop_right_corner=True)
        b.add_curved_shell(base_rows, thickness=1.4, mat=MAT_STRAP, out_dir_fn=lambda p: (0.90, p.y * 0.025, 0.08), bevel=0.18)

        # 3b. Eigenständige oxidrote Keil-Unterplatte (sauber zurückgestuft ohne Koplanar-Berührung!)
        red_rows = chest_grid(147.8, 148.5, 125.6, 135.4, 22.0, 0.9, drop_right_corner=True)
        b.add_curved_shell(red_rows, thickness=1.4, mat=MAT_ACCENT, out_dir_fn=lambda p: (0.90, p.y * 0.026, 0.08), bevel=0.22)

        # 3c. Massiver cremeweißer Brustkeil (klar vor der roten Unterplatte abgesetzt, kräftig gefast!)
        main_rows = chest_grid(152.6, 153.4, 130.4, 140.4, 21.2, 2.6, drop_right_corner=True)
        b.add_curved_shell(main_rows, thickness=1.9, mat=MAT_CERAMIC, out_dir_fn=lambda p: (0.90, p.y * 0.026, 0.10), bevel=0.34)

        b.add_rivet((20.8, 3.6, 147.8), axis=(1.0, 0.2, 0.0), radius=0.46, mat=MAT_METAL)
        if side == 1:
            b.add_rivet((16.0, 16.5, 148.5), axis=(0.65, 0.75, 0.0), radius=0.46, mat=MAT_METAL)

        # 3d. Schulterbrücken-Gurte & FREIE FLACHE SCHULTERTASCHE rechts (UE Y = 6..20 / Z = 155..168!)
        b.set_target("Chest", "spine_05", side)
        b.add_strap(
            [
                (14.0, 13.6, 148.0),
                (12.2, 15.0, 156.2),
                (5.2, 15.8, 160.8),
                (-3.5, 15.8, 160.2),
                (-11.6, 14.6, 156.2),
                (-15.6, 13.6, 148.0),
            ],
            width=5.2,
            thick=1.6 if side == 1 else 1.0,
            mat=MAT_STRAP,
            w_hint=(0.0, 1.0, 0.0),
            bevel=0.14,
        )
        if side == 1:
            # Klemmschnalle nur links vorn
            b.add_box((13.8, 14.2, 153.2), (2.4, 5.6, 2.8), mat=MAT_METAL, rot_deg=(0, 22, -14), bevel=0.14)
        else:
            # RECHTE SCHULTERTASCHE (Schussseite, Fix #5):
            # Durchgehende, flache, rutschfeste Schaftauflage im Bereich |Y| = 6.2..19.5 cm, Z = 150.0..161.8 cm
            # (strictly <= 163 cm in Chest.core; darüber Z = 162..168 cm vollkommen frei ohne starre Stufen!).
            pocket_rows = []
            for r in range(4):
                z_p = lerp(150.0, 161.6, r / 3.0)
                row = []
                for c in range(5):
                    y_p = lerp(6.2, 19.2, c / 4.0)
                    # Ebene, leicht nach vorn-rechts ausgerichtete Auflagefläche (keine abdrängende Stufe!)
                    x_p = 14.8 - 0.34 * (y_p - 6.2) - 0.22 * (z_p - 150.0)
                    row.append((x_p, y_p, z_p))
                pocket_rows.append(row)
            b.add_curved_shell(
                pocket_rows,
                thickness=0.9,
                mat=MAT_STRAP,
                out_dir_fn=lambda p: (0.94, 0.32, 0.12),
                bevel=0.16,
            )
            # Dezente horizontale Griffrippen flach auf der Schultertasche
            for z_rib in (152.2, 154.6, 157.0, 159.4):
                x_r = 15.6 - 0.34 * (12.8 - 6.2) - 0.22 * (z_rib - 150.0)
                b.add_box((x_r, 12.8, z_rib), (0.6, 10.6, 0.65), mat=MAT_SUIT, rot_deg=(0, 8, -19), bevel=0.06)

    # Zentrale Brustbein-Schiene (Mount_Tags 21.6, 0, 151)
    b.set_target("Chest", "spine_04", 1)
    b.add_box((19.0, 0.0, 141.5), (2.2, 1.8, 19.0), mat=MAT_METAL, bevel=0.18, mirror_y=False)

    # 4. Geschlossene, geschichtete Bauch- und Rippenpanzerung bis zum Gürtel (Fix #1: KEIN leeres Bauchloch!)
    b.set_target("Chest", "spine_02", 1)
    # Zwei gestaffelte, gewölbte Bauch-Panzersegmente (Z 109 .. 129, schließen direkt unter Brustkeilen an!)
    for z_lo, z_hi, x_rad, mat_ab in [
        (120.2, 128.6, 17.6, MAT_CERAMIC),
        (110.8, 119.4, 16.6, MAT_CERAMIC),
    ]:
        ab_rows = []
        for z_a in (z_lo, (z_lo + z_hi) * 0.5, z_hi):
            row = []
            for k in range(9):
                ang = math.radians(-38 + k * (76 / 8))
                row.append((x_rad * math.cos(ang), 16.8 * math.sin(ang), z_a))
            ab_rows.append(row)
        b.add_curved_shell(ab_rows, thickness=1.8, mat=mat_ab, out_dir_fn=lambda p: (p.x, p.y, 0.0), bevel=0.28, mirror_y=False)

    # Dunkles Mittel-Schutzband & geschichtete schräge Rippen-/Flankenplatten + seitliche Taschen
    for side in (1, -1):
        b.set_target("Chest", "spine_02", side)
        # Obere schräge Rippen-Traumaplatte schließt die Lücke zwischen Brustkeil und Kummerbund (Z 121..136)!
        rib_rows = []
        for r in range(3):
            z_r = lerp(121.0, 134.8, r / 2.0)
            row = []
            for c in range(5):
                ang = math.radians(34 + c * (62 / 4))  # Von Bauchseite bis unter die freie Achsel
                rx = 16.2 + 0.8 * (r / 2.0)
                ry = 18.8 + 1.0 * (r / 2.0)
                row.append((rx * math.cos(ang), ry * math.sin(ang), z_r))
            rib_rows.append(row)
        b.add_curved_shell(rib_rows, thickness=1.5, mat=MAT_STRAP, out_dir_fn=lambda p: (p.x, p.y, 0.0), bevel=0.20)

        # Breiter taktischer Kummerbund (Z 109..121) bündig integriert + gewölbte Flankenplatte + Magazintasche
        b.add_strap(
            [
                (15.6, 8.6, 115.2),
                (14.0, 15.6, 115.2),
                (4.2, 19.6, 115.8),
                (-7.8, 18.8, 115.8),
                (-16.2, 12.6, 115.8),
            ],
            width=10.6,
            thick=1.6,
            mat=MAT_STRAP,
            w_hint=(0.0, 0.0, 1.0),
            bevel=0.14,
        )
        # Gewölbte cremeweiße Flankenplatte über dem Kummerbund (Z 111.0 .. 122.4)
        flank_rows = []
        for z_f in (111.0, 116.8, 122.4):
            row = []
            for k in range(6):
                ang = math.radians(40 + k * (76 / 5))
                row.append((15.4 * math.cos(ang), 19.4 * math.sin(ang), z_f))
            flank_rows.append(row)
        b.add_curved_shell(flank_rows, thickness=1.5, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x * 0.4, p.y, 0.0), bevel=0.24)
        # Zwei flache Koppeltaschen/Schnallen seitlich vorn am Bauch/Kummerbund (trupp-06.png!)
        b.add_box((14.4, 11.4, 115.8), (3.2, 5.0, 7.6), mat=MAT_STRAP, rot_deg=(0, 0, -28), bevel=0.20)
        b.add_box((15.8, 11.4, 118.2), (1.0, 4.4, 2.2), mat=MAT_METAL, rot_deg=(0, 0, -28), bevel=0.10)

    # 5. Rückenträger, Wirbelsäulen-Strebe (Virtus-DWD-Prinzip), Bergegriff & M_Health
    b.set_target("Chest", "spine_04", 1)
    b.add_plate(
        [(-18.4, -14.8, 152.0), (-18.4, 14.8, 152.0), (-17.4, 12.6, 111.0), (-17.4, -12.6, 111.0)],
        thickness=2.2,
        mat=MAT_STRAP,
        normal_hint=(-1.0, 0.0, 0.0),
        bevel=0.30,
        mirror_y=False,
    )
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        # Gewölbte Schulterblatt-Panzerplatten (sauber über dem Rückenträger ohne Durchblitz-Streifen!)
        scap_rows = []
        for r in range(4):
            z_s = lerp(127.0, 153.8, r / 3.0)
            row = []
            for c in range(5):
                y_s = lerp(5.2, 18.2, c / 4.0)
                x_s = -21.0 + 0.28 * (y_s - 5.2) + 0.3 * math.sin(math.pi * (r / 3.0))
                row.append((x_s, y_s, z_s))
            scap_rows.append(row)
        b.add_curved_shell(scap_rows, thickness=2.0, mat=MAT_CERAMIC, out_dir_fn=lambda p: (-0.92, p.y * 0.025, 0.06), bevel=0.32)
        b.add_plate(
            [(-20.4, 5.4, 154.6), (-16.8, 17.6, 151.6), (-17.2, 17.2, 148.6), (-20.6, 5.4, 151.5)],
            thickness=1.6,
            mat=MAT_ACCENT,
            normal_hint=(-0.92, 0.35, 0.15),
            bevel=0.20,
        )
        b.add_box((-23.2, 5.8, 135.0), (4.0, 1.8, 18.6), mat=MAT_METAL, bevel=0.18)

    b.set_target("Chest", "spine_04", 1)
    b.add_box((-21.8, 0.0, 135.0), (5.8, 10.6, 20.6), mat=MAT_METAL, bevel=0.26, mirror_y=False)
    b.add_strap(
        [(-21.2, -5.0, 148.5), (-23.8, -4.6, 149.2), (-23.8, 4.6, 149.2), (-21.2, 5.0, 148.5)],
        width=2.0,
        thick=0.9,
        mat=MAT_STRAP,
        w_hint=(0, 0, 1),
        bevel=0.10,
        mirror_y=False,
    )
    b.set_target("Chest", "spine_02", 1)
    b.add_box((-19.8, 0.0, 117.5), (4.4, 15.2, 12.6), mat=MAT_CERAMIC, bevel=0.32, mirror_y=False)
    b.add_box((-21.9, 0.0, 117.5), (1.4, 6.4, 9.2), mat=MAT_METAL, bevel=0.16, mirror_y=False)

    # Exakte M_Health-Anzeigefläche an spine_04: X = -25.58, Z = 127..143, |Y| <= 4.4
    b.set_target("Chest", "spine_04", 1)
    b.add_plate(
        [(-25.18, -4.4, 143.0), (-25.18, 4.4, 143.0), (-25.18, 4.4, 127.0), (-25.18, -4.4, 127.0)],
        thickness=0.62,
        mat=MAT_HEALTH,
        normal_hint=(-1.0, 0.0, 0.0),
        bevel=0.0,
        mirror_y=False,
        health_uv=True,
    )

    # 6. Kraftvolle, eng angeschlossene Schulterkappen + voller Deltoid-Ansatz (Fix #1: KEIN hohler Dreiecksspalt!)
    for side in (1, -1):
        # 6a. Oberarm-Deltoid & Unteranzug (upperarm: X -14..14, |Y| 12..48, Z 122..159)
        b.set_target("Chest", "upperarm", side)
        # Kraftvoller ballistischer Schulterkugel-/Deltoid-Übergang schließt den oberen Raum ohne Achselklemme!
        b.add_ribbed_limb((0.0, 20.5, 148.5), (-2.0, 40.0, 130.0), 8.2, 6.4, ribs=5, n=22, mat=MAT_SUIT, amp=0.20)
        # Obere Deltoid-Polsterkappe direkt auf dem Oberarm (Z 142..156, |Y| 18..31)
        b.add_ellipse_stack(
            [
                (142.5, 0.0, 23.5, 8.6, 8.0),
                (147.5, 0.0, 22.8, 9.2, 8.4),
                (152.0, 0.0, 21.8, 8.4, 7.6),
                (155.5, 0.0, 20.8, 6.2, 5.8),
            ],
            mat=MAT_STRAP,
            n=20,
        )

        # 6b. Massive, tiefgezogene Schulterkappe (clavicle: |Y| >= clearance-Profil, eng über dem Deltoid!)
        b.set_target("Chest", "clavicle", side)
        # Breiter Schulter-Aufhängegurt (|Y| >= 18.2 bei Z <= 159)
        b.add_strap(
            [(0.0, 18.2, 158.2), (0.0, 22.6, 157.4), (0.0, 26.8, 154.2)],
            width=6.2,
            thick=1.6,
            mat=MAT_STRAP,
            w_hint=(1.0, 0.0, 0.0),
            bevel=0.12,
        )
        # Dickes gepolstertes Deltoid-Innenfutter direkt unter der Schulterkappe
        pad_rows = []
        for z_c, y_c, r_x in [(156.8, 19.6, 8.6), (153.8, 24.4, 10.4), (148.0, 28.0, 10.6), (143.0, 29.2, 9.4)]:
            row = []
            for k in range(9):
                ang = math.radians(-78 + k * (156 / 8))
                row.append((r_x * math.sin(ang), y_c + 1.4 * math.cos(ang), z_c - 1.2 * (1.0 - math.cos(ang))))
            pad_rows.append(row)
        b.add_curved_shell(pad_rows, thickness=1.8, mat=MAT_STRAP, out_dir_fn=lambda p: (p.x * 0.14, 0.86, 0.44), bevel=0.16)

        # Massive cremeweiße Schulterkappe (breiter & kraftvoller wie in trupp-06.png, 5×9 Quad-Netz!)
        p_rows = []
        for t_v, (z_c, y_c, r_x) in enumerate([
            (158.2, 19.8, 9.2),
            (156.4, 24.2, 11.2),
            (152.6, 28.4, 12.0),
            (147.8, 30.2, 11.6),
            (143.6, 30.6, 10.4),
        ]):
            row = []
            for k in range(9):
                ang = math.radians(-82 + k * (164 / 8))
                px = r_x * math.sin(ang)
                py = y_c + (2.4 if t_v >= 2 else 1.4) * math.cos(ang)
                pz = z_c - 1.4 * (1.0 - math.cos(ang))
                row.append((px, py, pz))
            p_rows.append(row)
        b.add_curved_shell(p_rows, thickness=2.0, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x * 0.16, 0.86, 0.42), bevel=0.34)

        # Markante oxidrote Unterlippe an der Schulterkappe (trupp-06.png)
        red_rows = []
        for z_c, y_c, r_x in [(144.8, 30.0, 11.0), (141.4, 30.4, 10.0)]:
            row = []
            for k in range(9):
                ang = math.radians(-78 + k * (156 / 8))
                row.append((r_x * math.sin(ang), y_c + 2.0 * math.cos(ang), z_c - 0.9 * (1.0 - math.cos(ang))))
            red_rows.append(row)
        b.add_curved_shell(red_rows, thickness=1.5, mat=MAT_ACCENT, out_dir_fn=lambda p: (p.x * 0.16, 0.92, 0.22), bevel=0.20)
        b.add_rivet((8.6, 29.6, 151.8), axis=(0.45, 0.85, 0.2), radius=0.46, mat=MAT_METAL)
        b.add_rivet((-8.6, 29.6, 151.8), axis=(-0.45, 0.85, 0.2), radius=0.46, mat=MAT_METAL)

        # 6c. Kraftvolle Bizeps-Panzerplatte außen auf dem Oberarm + Haltegurt
        b.set_target("Chest", "upperarm", side)
        arm_a, arm_b = V((0.0, 22.0, 149.0)), V((-2.0, 40.0, 130.0))
        arm_dir = (arm_b - arm_a).normalized()
        arm_out = V((0.0, 0.72, 0.69)).normalized()
        arm_fwd = arm_out.cross(arm_dir).normalized()
        b_rows = []
        for s_t, half_w, rad_out in [(0.24, 7.6, 7.8), (0.50, 8.0, 7.9), (0.78, 6.8, 7.1)]:
            c = arm_a.lerp(arm_b, s_t)
            row = []
            for k in range(7):
                ang = math.radians(-74 + k * (148 / 6))
                p = c + arm_out * (rad_out * math.cos(ang)) + arm_fwd * (half_w * math.sin(ang))
                row.append((p.x, p.y, p.z))
            b_rows.append(row)
        b.add_curved_shell(b_rows, thickness=1.7, mat=MAT_CERAMIC, out_dir_fn=lambda p: arm_out, bevel=0.26)
        # Umlaufender dunkler Haltegurt um den Oberarm
        c_strap = arm_a.lerp(arm_b, 0.64)
        strap_pts = [
            tuple(c_strap + arm_out * (7.8 * math.cos(k * 2.0 * math.pi / 18)) + arm_fwd * (7.5 * math.sin(k * 2.0 * math.pi / 18)))
            for k in range(19)
        ]
        b.add_strap(strap_pts, width=2.6, thick=0.9, mat=MAT_STRAP, w_hint=arm_dir, bevel=0.08)


# ---------------------------------------------------------------------------
# 3. LEGS: Engere Oberschenkelplatten & massive, gewölbte Kniekappe (Fix #3)
# ---------------------------------------------------------------------------

def build_legs(b: BlockBuilder):
    """Hüfte, Gürtel/Taschen, eng anliegende Oberschenkelpanzerung und massive gewölbte Kniekappen."""
    b.add_seam_sleeve("waist", part_index=0, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=0, side=side, mat=MAT_SUIT)

    # 1. Becken-Unteranzug, Einsatzgürtel & Taschen (Legs.core: X -17..21, |Y| 0..23, Z 83..111)
    b.set_target("Legs", "pelvis", 1)
    b.add_ellipse_stack(
        [
            (85.0, 0.0, 0.0, 11.2, 16.4),
            (92.0, 0.5, 0.0, 13.0, 19.0),
            (99.0, 0.5, 0.0, 13.4, 18.8),
            (106.0, 0.0, 0.0, 12.2, 16.0),
        ],
        mat=MAT_SUIT,
        n=28,
        mirror_y=False,
    )
    b.add_ellipse_stack(
        [
            (100.2, 0.3, 0.0, 14.4, 19.2),
            (106.0, 0.2, 0.0, 14.0, 18.4),
        ],
        mat=MAT_STRAP,
        n=28,
        bevel=0.18,
        mirror_y=False,
    )
    b.add_box((15.4, 0.0, 103.2), (2.4, 6.6, 4.8), mat=MAT_METAL, bevel=0.18, mirror_y=False)

    # Gewölbte Tiefschutz-/Leistenplatte vorn
    groin_rows = []
    for z_g, hw, x_g in [(100.0, 6.2, 15.6), (93.5, 5.2, 16.2), (86.4, 3.6, 14.6)]:
        row = []
        for k in range(5):
            u = (k - 2) / 2.0
            row.append((x_g - 1.2 * u * u, hw * u, z_g))
        groin_rows.append(row)
    b.add_curved_shell(groin_rows, thickness=1.9, mat=MAT_CERAMIC, out_dir_fn=lambda p: (1.0, p.y * 0.05, -0.15), bevel=0.28, mirror_y=False)

    for side in (1, -1):
        b.set_target("Legs", "pelvis", side)
        b.add_strap([(15.0, 4.0, 103.0), (15.6, 4.0, 98.5)], width=2.2, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
        b.add_box((12.8, 11.4, 102.6), (4.6, 5.6, 6.8), mat=MAT_CERAMIC, rot_deg=(0, 0, -24), bevel=0.22)
        b.add_box((4.6, 19.2, 102.2), (6.6, 4.2, 7.0), mat=MAT_STRAP, rot_deg=(0, 0, -8), bevel=0.22)
        b.add_plate(
            [(-14.0, 1.4, 100.8), (-12.2, 14.6, 99.8), (-12.6, 13.8, 90.0), (-14.4, 1.8, 89.0)],
            thickness=1.7,
            mat=MAT_CERAMIC,
            normal_hint=(-0.95, 0.25, 0.0),
            bevel=0.28,
        )

    # 2. Muskulösere Oberschenkel + eng angeschmiegte Platten (Fix #3)
    for side in (1, -1):
        b.set_target("Legs", "thigh", side)
        hip, knee = V((0.0, 12.0, 97.0)), V((3.0, 17.0, 59.0))
        t_dir = (knee - hip).normalized()
        b.add_ribbed_limb((0.0, 12.0, 96.2), (3.0, 17.0, 59.5), 10.6, 8.2, ribs=6, n=22, mat=MAT_SUIT, amp=0.18)

        # Eng gekrümmte Hüft-/Tasset-Schale (schmiegt sich direkt über die obere Oberschenkelkante)
        tas_rows = []
        for s_t, r_o in [(0.04, 11.0), (0.20, 11.4), (0.36, 11.2)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(7):
                ang = math.radians(28 + k * (96 / 6))  # Front-Außen bis Seite
                row.append((c.x + r_o * math.cos(ang), c.y + (r_o * 0.96) * math.sin(ang), c.z))
            tas_rows.append(row)
        b.add_curved_shell(tas_rows, thickness=1.7, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x - 1.0, p.y - 13.0, 0.1), bevel=0.28)

        # Eng anliegende, kräftige Oberschenkel-Front-/Außenplatte (7×9 glattes Quad-Netz!)
        th_rows = []
        for r in range(6):
            s_t = lerp(0.16, 0.80, r / 5.0)
            c = hip.lerp(knee, s_t)
            rad = lerp(10.8, 9.0, r / 5.0)
            row = []
            for k in range(9):
                ang = math.radians(-42 + k * (152 / 8))
                # Leichtes Front-Profil wie trupp-06.png
                crest = 0.7 * math.exp(-((math.degrees(ang) - 18.0) / 30.0) ** 2)
                px = c.x + (rad + crest) * math.cos(ang)
                py = c.y + (rad * 0.96 + crest * 0.5) * math.sin(ang)
                pz = c.z + (0.9 * math.cos(ang) if r == 0 else 0.0)
                row.append((px, py, pz))
            th_rows.append(row)
        b.add_curved_shell(th_rows, thickness=1.8, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.30)

        # Oxidrote Unterkante bündig an der Oberschenkelplatte
        tr_rows = []
        for s_t, rad in [(0.74, 9.5), (0.84, 8.9)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(9):
                ang = math.radians(-38 + k * (144 / 8))
                row.append((c.x + rad * math.cos(ang), c.y + (rad * 0.96) * math.sin(ang), c.z))
            tr_rows.append(row)
        b.add_curved_shell(tr_rows, thickness=1.4, mat=MAT_ACCENT, out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.18)

        # Zwei umlaufende Oberschenkel-Haltegurte + seitliche Schnallen
        for s_t, r_ring in [(0.34, 10.6), (0.68, 9.4)]:
            c = hip.lerp(knee, s_t)
            ring_pts = [
                (c.x + r_ring * math.cos(k * 2.0 * math.pi / 20), c.y + (r_ring * 0.96) * math.sin(k * 2.0 * math.pi / 20), c.z)
                for k in range(21)
            ]
            b.add_strap(ring_pts, width=3.0, thick=0.9, mat=MAT_STRAP, w_hint=t_dir, bevel=0.08)
            b.add_box((c.x - 1.2, c.y + r_ring + 0.4, c.z), (3.4, 1.8, 3.4), mat=MAT_METAL, bevel=0.12)

        # 3. Massive, kraftvoll gewölbte Kniekappe (Fix #3: KEIN kleiner Knopf mehr!)
        # Legs.calf: X -11..19, |Y| 5..31, Z 44..69
        b.set_target("Legs", "calf", side)
        b.add_ribbed_limb((3.0, 17.0, 62.0), (2.4, 17.8, 50.0), 8.4, 7.7, ribs=3, n=22, mat=MAT_SUIT, amp=0.16)

        # Kräftiges dunkles Cordura-Kniepolster (umgreift das Knie ~116°, Z 51.8 .. 65.4)
        kpad_rows = []
        for r, (z_k, rad_k, span_deg) in enumerate([
            (65.4, 8.8, 54),
            (62.2, 9.6, 62),
            (58.4, 9.9, 64),
            (54.8, 9.5, 58),
            (52.0, 8.8, 48),
        ]):
            row = []
            for k in range(9):
                ang = math.radians(-span_deg + k * (2.0 * span_deg / 8))
                row.append((2.8 + rad_k * math.cos(ang), 17.4 + (rad_k * 0.94) * math.sin(ang), z_k))
            kpad_rows.append(row)
        b.add_curved_shell(kpad_rows, thickness=1.4, mat=MAT_STRAP, out_dir_fn=lambda p: (p.x - 2.8, p.y - 17.4, 0.0), bevel=0.18)

        # Massive, stark gewölbte cremeweiße Kniepanzerkappe (trupp-06.png: breit, wuchtig, unterer Keil!)
        kcap_rows = []
        for r, (z_k, rad_x, rad_y, span_deg, beak_drop) in enumerate([
            (64.8, 10.6, 9.8, 46, 0.0),
            (61.8, 11.8, 10.4, 54, 0.0),
            (58.4, 12.2, 10.6, 54, 0.0),
            (55.2, 11.4, 10.0, 46, 0.4),
            (52.8, 10.2, 9.0, 32, 1.4),  # Sanft nach unten gezogene Kniespitze über Schienbein-V!
        ]):
            row = []
            for k in range(9):
                u = (k - 4) / 4.0
                ang = u * math.radians(span_deg)
                crest = 0.9 * (1.0 - abs(u))
                px = 2.8 + (rad_x + crest) * math.cos(ang)
                py = 17.4 + rad_y * math.sin(ang)
                pz = z_k - beak_drop * (1.0 - u * u)
                row.append((px, py, pz))
            kcap_rows.append(row)
        b.add_curved_shell(kcap_rows, thickness=2.0, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x - 2.8, (p.y - 17.4) * 0.7, 0.0), bevel=0.32)

        # Vier bündige Ecknieten auf der Kniekappe
        for dy, dz in [(-4.2, 3.6), (4.2, 3.6), (-3.8, -3.2), (3.8, -3.2)]:
            b.add_rivet((15.2, 17.4 + dy, 58.6 + dz), axis=(0.92, dy * 0.08, 0.0), radius=0.44, mat=MAT_METAL)

        # Zwei parallele Kniegurte ober- und unterhalb der freien Kniekehle
        for z_g, cx_g, cy_g, r_g in [(64.4, 2.7, 17.2, 8.9), (52.4, 2.5, 17.6, 8.4)]:
            g_pts = [
                (cx_g + r_g * math.cos(math.radians(52 + k * (256 / 16))),
                 cy_g + r_g * math.sin(math.radians(52 + k * (256 / 16))), z_g)
                for k in range(17)
            ]
            b.add_strap(g_pts, width=2.4, thick=0.85, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.06)


# ---------------------------------------------------------------------------
# 4. BOOTS: Pinch-freier Schienbeinkeil, anatomische Links-/Rechts-Sohle,
#           durchblitzfreie Zehenkappe (Fix #2 & #3)
# ---------------------------------------------------------------------------

def build_boots(b: BlockBuilder):
    """Pinch-freier V-Schienbeinkeil, durchblitzfreie Zehenkappe & echte anatomische Vibram-Stollen-Sohle."""
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=1, side=side, mat=MAT_SUIT)

    for side in (1, -1):
        # 1. Unterschenkel & pinch-freier Schienbeinkeil (Boots.calf: X -16..19, |Y| 4..36, Z 10..59)
        b.set_target("Boots", "calf", side)
        b.add_ribbed_limb((2.4, 17.8, 50.0), (0.0, 21.0, 15.0), 7.8, 6.1, ribs=6, n=22, mat=MAT_SUIT, amp=0.18)

        b.add_ellipse_stack(
            [
                (17.5, 0.2, 20.8, 6.5, 6.3),
                (28.0, 1.0, 19.6, 7.3, 7.1),
                (39.0, 1.8, 18.6, 8.1, 7.9),
                (44.8, 2.5, 18.1, 8.1, 7.8),
            ],
            mat=MAT_STRAP,
            n=22,
            squash_back=0.88,
        )

        # Pinch-freier, geschwungener cremeweißer Schienbeinkeil (8×9 sauberes Quad-Netz!)
        # Durchgehender sanfter Mittelgrat ohne abrupten Vorzeichenwechsel an der oberen V-Kerbe!
        shin_rows = []
        n_rows = 8
        for r in range(n_rows):
            vr = r / (n_rows - 1)  # 0 = oben (Z ~49.5), 1 = Spitze unten (Z ~17.5)
            cx = lerp(2.4, 0.2, vr)
            cy = lerp(18.0, 20.8, vr)
            # Profilbreite und Vorbau folgen einer glatten Kurve (breit bei vr=0.2, spitz unten bei vr=1.0)
            taper = 1.0 - 0.78 * (vr ** 1.45)
            half_span_deg = lerp(74.0, 22.0, vr ** 1.4)
            rad_x = lerp(10.8, 8.6, vr) + 1.4 * math.sin(math.pi * (vr ** 0.75))
            rad_y = lerp(8.8, 4.2, vr ** 1.25)
            crest_h = lerp(0.9, 2.2, math.sin(math.pi * min(1.0, vr * 1.15))) * (0.4 + 0.6 * taper)
            z_center = lerp(47.2, 17.6, vr)
            # Sanfte V-Kerbe oben, die nach unten in eine gerade Kontur ausläuft (kein Pinch!)
            v_wing_lift = 3.2 * ((1.0 - vr) ** 2.2)

            row = []
            for k in range(9):
                u = (k - 4) / 4.0  # -1 .. +1
                ang = u * math.radians(half_span_deg)
                # Glatter, sauberer Mittelgrat (C1-stetig, kein scharfer Pinch an der Oberkante!)
                ridge = crest_h * ((1.0 - abs(u)) ** 1.35)
                px = cx + rad_x * math.cos(ang) + ridge
                py = cy + rad_y * math.sin(ang)
                pz = z_center + v_wing_lift * (u * u)
                row.append((px, py, pz))
            shin_rows.append(row)
        b.add_curved_shell(
            shin_rows,
            thickness=2.0,
            mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (1.0, (p.y - 19.5) * 0.12, 0.0),
            bevel=0.28,
        )

        # Eng anliegende, gekrümmte oxidrote Seitenkeile (sauber oberhalb des unteren Wadengurts bei Z=25!)
        for flank in (1, -1):
            fl_rows = []
            for vr in (0.18, 0.42, 0.66, 0.78):
                cx = lerp(2.4, 0.2, vr)
                cy = lerp(18.0, 20.8, vr)
                rad = lerp(8.5, 7.0, vr)
                z_f = lerp(44.2, 26.8, vr)
                row = []
                for k in range(4):
                    ang = flank * math.radians(lerp(48.0, 86.0, k / 3.0))
                    row.append((cx + rad * math.cos(ang), cy + rad * math.sin(ang), z_f))
                fl_rows.append(row)
            b.add_curved_shell(fl_rows, thickness=1.5, mat=MAT_ACCENT, out_dir_fn=lambda p: (0.28, flank * 0.96, 0.0), bevel=0.20)

        # Zwei horizontale Waden-Haltegurte mit äußeren Schnallen
        for z_s, cx_s, cy_s, r_s in [(39.5, 1.6, 18.7, 8.5), (25.0, 0.8, 20.0, 7.3)]:
            w_pts = [
                (cx_s + r_s * math.cos(k * 2.0 * math.pi / 20), cy_s + r_s * math.sin(k * 2.0 * math.pi / 20), z_s)
                for k in range(21)
            ]
            b.add_strap(w_pts, width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.08)
            b.add_box((cx_s - 0.5, cy_s + r_s + 0.5, z_s), (3.4, 1.8, 3.2), mat=MAT_METAL, bevel=0.12)

        # 2. Anatomischer Stiefelkörper, durchblitzfreie Zehenkappe & echte Vibram-Stollen-Sohle (Fix #2!)
        # Boots.foot: X -14..27, |Y| 7..35, Z 0..23
        b.set_target("Boots", "foot", side)

        # Flexible gerippte Spannfalte / Knöchelgelenk (Z 9.5 .. 17.8)
        b.add_ellipse_stack(
            [
                (9.2, 3.8, 21.0, 9.4, 5.8),
                (12.2, 2.0, 21.0, 7.8, 5.6),
                (15.2, 0.6, 21.0, 6.6, 5.5),
                (17.8, 0.2, 21.0, 6.3, 5.5),
            ],
            mat=MAT_SUIT,
            n=24,
        )
        # Zwei geschwungene cremeweiße Spann-Überlappungs-Spangen (sauber oberhalb der Zehenkappe, kein Clipping!)
        for z_b, x_b, rad_b in [(15.0, 6.2, 6.0), (12.6, 8.2, 6.4)]:
            sp_rows = []
            for dz in (-0.8, 0.8):
                row = []
                for k in range(7):
                    ang = math.radians(-48 + k * (96 / 6))
                    row.append((x_b + 2.6 * math.cos(ang), 21.0 + rad_b * math.sin(ang), z_b + dz - 0.6 * math.cos(ang)))
                sp_rows.append(row)
            b.add_curved_shell(sp_rows, thickness=1.2, mat=MAT_CERAMIC, out_dir_fn=lambda p: (0.78, 0.0, 0.62), bevel=0.18)

        # Seitliche Knöchel-Schutzpolster + eng anliegende gerundete Fersenkappe (bündig auf der Fersen-Midsole!)
        for flank in (1, -1):
            b.add_box((0.8, 21.0 + flank * 5.6, 13.4), (6.0, 1.6, 5.2), mat=MAT_STRAP, bevel=0.24)
        heel_rows = []
        for z_h, rx_h, ry_h in [(4.2, 8.8, 5.6), (8.0, 8.5, 5.5), (12.0, 7.4, 5.2)]:
            row = []
            for k in range(9):
                ang = math.radians(126 + k * (108 / 8))
                row.append((0.2 + rx_h * math.cos(ang), 21.0 + ry_h * math.sin(ang), z_h))
            heel_rows.append(row)
        b.add_curved_shell(heel_rows, thickness=1.4, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x - 0.2, p.y - 21.0, 0.0), bevel=0.24)

        # Anatomischer Stiefel-Leisten (aus echter Links-/Rechts-Fußform geloftet, im Zehenbereich bewusst
        # unterhalb der Panzer-Zehenkappe zurückgenommen -> ZERO Durchblitz!)
        upper_rings = [
            anatomical_foot_ring(3.6, scale_xy=0.95, heel_inset=0.2, toe_inset=0.4, toe_rocker=0.4),
            anatomical_foot_ring(6.2, scale_xy=0.90, heel_inset=0.5, toe_inset=1.4, toe_rocker=0.0),
            anatomical_foot_ring(8.4, scale_xy=0.80, heel_inset=1.0, toe_inset=3.6, toe_rocker=0.0),
            anatomical_foot_ring(10.0, scale_xy=0.68, x_shift=-1.2, heel_inset=1.2, toe_inset=5.8, toe_rocker=0.0),
        ]
        b.add_loft(upper_rings, mat=MAT_STRAP, bevel=0.18)

        # Durchblitzfreie, gewölbte anatomische Zehen-Panzerkappe (folgt exakt dem gerundeten Vorderfuß!)
        toe_rows = []
        toe_levels = [
            (11.8, 10.3, 5.0, 5.4, 0.7),
            (15.4, 9.9, 5.4, 5.8, 0.9),
            (18.8, 8.8, 5.2, 5.6, 0.8),
            (21.8, 6.8, 4.2, 4.4, 0.5),
            (23.7, 4.3, 2.7, 2.5, 0.2),
        ]
        for x_t, z_t, y_med, y_lat, crown in toe_levels:
            row = []
            for k in range(9):
                u = (k - 4) / 4.0  # -1 = medial (Großzeh), +1 = lateral (Kleinzeh)
                py = 20.6 + (y_lat * u if u >= 0 else y_med * u)
                # Asymmetrischer Rückschwung auf der Kleinzeh-Seite (+u)
                px = x_t - 1.5 * (u * u) - (1.0 * max(0.0, u) if x_t > 18.0 else 0.0)
                pz = z_t + crown * (1.0 - u * u) - 0.8 * (u * u)
                row.append((px, py, pz))
            toe_rows.append(row)
        b.add_curved_shell(
            toe_rows,
            thickness=1.6,
            mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (0.45, (p.y - 20.6) * 0.08, 0.88),
            bevel=0.26,
        )

        # Anatomischer Gummi-Zehenschutz (Foxing-Rand) + gerundete Zwischensohle (KEIN rechteckiger Klotz!)
        midsole_rings = [
            anatomical_foot_ring(1.5, scale_xy=1.00, arch_lift=1.1, toe_rocker=0.9),
            anatomical_foot_ring(2.7, scale_xy=1.03, arch_lift=0.8, toe_rocker=0.7),
            anatomical_foot_ring(3.8, scale_xy=0.99, arch_lift=0.3, toe_rocker=0.5),
        ]
        b.add_loft(midsole_rings, mat=MAT_STRAP, bevel=0.18)

        # Abgeschrägte Vibram-Stollen exakt entlang der anatomischen Kontur (Ferse & Ballen exakt auf Z = 0.0 cm!)
        # Alle Stollen sind angeschrägte Trapezblöcke, gedreht entlang der Sohlenkrümmung – keine LEGO-Klötzchen!
        lug_h = 1.65  # Z = 0.000 bis 1.65 -> greift sauber in Midsole (Z >= 1.5) ein!

        # Fersen-Stollenkranz (gerundet um die anatomische Ferse, freier Gewölbe-Einzug ab X > -2.5!)
        heel_lugs = [
            # (cx, cy, bot_x, bot_y, rot_z_deg)
            (-8.8, 21.0, 2.0, 3.6, 0.0),     # Gerundete Fersen-Hinterkante
            (-7.8, 17.6, 2.4, 2.6, -34.0),   # Medial hinten
            (-7.8, 24.4, 2.4, 2.6, 34.0),    # Lateral hinten
            (-5.0, 16.8, 2.8, 2.4, -8.0),    # Medial Ferse
            (-5.0, 25.2, 2.8, 2.4, 8.0),     # Lateral Ferse
            (-2.4, 17.4, 2.2, 2.6, 12.0),    # Fersen-Absatzkante (Heel Breast) medial
            (-2.4, 24.8, 2.2, 2.6, -12.0),   # Fersen-Absatzkante (Heel Breast) lateral
            (-5.6, 21.0, 3.6, 3.4, 0.0),     # Zentraler Fersen-Kernblock
        ]
        for lx, ly, sx, sy, rz in heel_lugs:
            b.add_beveled_lug((lx, ly, 0.0), (sx, sy), (sx * 1.20, sy * 1.18), lug_h, rot_z_deg=rz, mat=MAT_STRAP)

        # Vorfuß-/Ballen-Stollenkranz (folgt der asymmetrischen Ballenbreite & Großzeh-Spitze!)
        forefoot_lugs = [
            # Mediale Randstollen (Innenkante)
            (6.4, 16.8, 2.6, 2.6, -16.0),
            (10.0, 16.0, 2.8, 2.6, -6.0),
            (13.8, 15.8, 2.8, 2.6, 4.0),
            (17.4, 16.3, 2.6, 2.6, 18.0),
            (20.6, 17.6, 2.4, 2.4, 34.0),
            # Laterale Randstollen (Außenkante)
            (6.4, 25.8, 2.6, 2.6, 10.0),
            (10.2, 26.2, 2.8, 2.6, 4.0),
            (14.0, 26.2, 2.8, 2.6, -6.0),
            (17.6, 25.4, 2.6, 2.6, -22.0),
            (20.2, 23.6, 2.4, 2.4, -38.0),
            # Zentrale schräge Griff-Blöcke (Chevron-Anordnung mit Ablaufrillen)
            (8.2, 21.3, 2.8, 4.0, 14.0),
            (12.2, 21.1, 2.8, 4.2, -14.0),
            (16.2, 20.9, 2.8, 4.0, 14.0),
            (19.6, 20.6, 2.2, 3.2, 0.0),
        ]
        for lx, ly, sx, sy, rz in forefoot_lugs:
            b.add_beveled_lug((lx, ly, 0.0), (sx, sy), (sx * 1.18, sy * 1.16), lug_h, rot_z_deg=rz, mat=MAT_STRAP)

        # Hochgezogener, gerundeter Abroll-Zehenstollen vorn (Z = 0.5 .. 2.3)
        b.add_beveled_lug((22.6, 20.4, 0.55), (2.2, 4.8), (2.6, 5.4), 1.6, rot_z_deg=-6.0, mat=MAT_STRAP)


# ---------------------------------------------------------------------------
# Automatische Prüfung: Nahtringe, Hüllgrenzen, Freigang, Boden, Schultertasche
# ---------------------------------------------------------------------------

def clearance_limits(z: float):
    tol = 0.003
    for (a, h0, s0), (b, h1, s1) in zip(HEAD_CLEARANCE_ROWS, HEAD_CLEARANCE_ROWS[1:]):
        if a - tol <= z <= b + tol:
            t = (z - a) / (b - a)
            return h0 + t * (h1 - h0), s0 + t * (s1 - s0)
    raise ValueError(f"Außerhalb des Kopf-/Schulter-Profils bei Z={z:.3f}")


def validate_all(builder: BlockBuilder) -> dict:
    report = {
        "slots": {},
        "seams": {},
        "clearance": {},
        "ground_z": {},
        "health_bar": {},
        "right_shoulder_pocket": {},
    }
    tol = 0.05

    # 1. Hüllgrenzen je Slot und Knochengruppe
    for slot, data in builder.slots.items():
        verts = data["verts"]
        faces = data["faces"]
        report["slots"][slot] = {
            "vertices": len(verts),
            "faces": len(faces),
            "triangles": sum(len(f) - 2 for f in faces),
            "groups": {},
        }
        v_to_bone = {}
        for bone, idxs in data["weights"].items():
            for vi in idxs:
                v_to_bone[vi] = bone

        group_bounds = {}
        for vi, (x, y, z) in enumerate(verts):
            grp = bone_group(v_to_bone[vi])
            lo, hi = ENVELOPES[slot][grp]
            ay = abs(y)
            if not (lo[0] - tol <= x <= hi[0] + tol and lo[1] - tol <= ay <= hi[1] + tol and lo[2] - tol <= z <= hi[2] + tol):
                raise AssertionError(
                    f"Hüllgrenze verletzt in {slot}.{grp} ({v_to_bone[vi]}): "
                    f"pt=({x:.2f}, {y:.2f}, {z:.2f}) außerhalb {lo}..{hi}"
                )
            gb = group_bounds.setdefault(grp, [x, x, ay, ay, z, z])
            gb[0], gb[1] = min(gb[0], x), max(gb[1], x)
            gb[2], gb[3] = min(gb[2], ay), max(gb[3], ay)
            gb[4], gb[5] = min(gb[4], z), max(gb[5], z)
        report["slots"][slot]["groups"] = {g: [round(v, 2) for v in vals] for g, vals in group_bounds.items()}

    # 2. Kopf-/Schulter-Freigangprofil (Punkt- und Kantenprüfung)
    max_helm_y, min_sh_y = 0.0, 999.0
    for slot, group_name, is_helm in [("Helmet", "head", True), ("Chest", "clavicle", False)]:
        data = builder.slots[slot]
        verts = data["verts"]
        pts = {}
        for bone, idxs in data["weights"].items():
            if bone_group(bone) == group_name:
                for vi in idxs:
                    _, y, z = verts[vi]
                    cap, inner = clearance_limits(z)
                    if is_helm:
                        if z < HARD_HELMET_MIN_Z - 0.003 or abs(y) > cap + 0.003:
                            raise AssertionError(f"Helm-Freigang verletzt: y={y:.2f}, z={z:.2f}, cap={cap:.2f}")
                        max_helm_y = max(max_helm_y, abs(y))
                    else:
                        if abs(y) < inner - 0.003:
                            raise AssertionError(f"Schulter-Freigang verletzt: y={y:.2f}, z={z:.2f}, min={inner:.2f}")
                        min_sh_y = min(min_sh_y, abs(y))
                    pts[vi] = (y, z)
        for f in data["faces"]:
            for i, j in zip(f, (*f[1:], f[0])):
                if i in pts and j in pts:
                    (y0, z0), (y1, z1) = pts[i], pts[j]
                    if not is_helm and y0 * y1 < 0:
                        raise AssertionError("Schulterkante kreuzt Mittellinie")
                    for z_k, _, _ in HEAD_CLEARANCE_ROWS:
                        if min(z0, z1) < z_k < max(z0, z1):
                            yk = y0 + (y1 - y0) * (z_k - z0) / (z1 - z0)
                            cap, inner = clearance_limits(z_k)
                            if is_helm and abs(yk) > cap + 0.003:
                                raise AssertionError(f"Helm-Kante verletzt Freigang bei Z={z_k}")
                            if (not is_helm) and abs(yk) < inner - 0.003:
                                raise AssertionError(f"Schulter-Kante verletzt Freigang bei Z={z_k}")
    report["clearance"] = {
        "helmet_max_abs_y_cm": round(max_helm_y, 2),
        "shoulder_min_abs_y_cm": round(min_sh_y, 2),
        "measured_lateral_gap_cm": round(min_sh_y - max_helm_y, 2),
        "status": "OK",
    }

    # 3. Exakte 20-Punkte-Nahtringe
    for sname in ("neck", "waist", "elbow", "knee"):
        sides = (1, -1) if SEAMS[sname]["bone"].endswith("_l") else (1,)
        for side in sides:
            bone, loop, _, item = seam_loop(sname, side)
            part_a, part_b = item["parts"]
            key = f"{sname}_{'l' if side > 0 else 'r'}" if len(sides) == 2 else sname
            max_err = {}
            for p_name in (part_a, part_b):
                if p_name not in builder.slots:
                    continue
                b_verts = [V(builder.slots[p_name]["verts"][i]) for i in builder.slots[p_name]["weights"].get(bone, [])]
                worst = max(min((v - p).length for v in b_verts) for p in loop)
                assert worst < 0.001, f"Nahtring {key} fehlt in {p_name}: err={worst}"
                max_err[p_name] = round(worst, 6)
            report["seams"][key] = max_err

    # 4. Bodenkontakt Ferse & Ballen exakt auf Z = 0.0
    boot_verts = builder.slots["Boots"]["verts"]
    heel_z = min(z for x, y, z in boot_verts if x < 0.0 and y > 0.0)
    ball_z = min(z for x, y, z in boot_verts if x > 5.0 and y > 0.0)
    min_z = min(z for _, _, z in boot_verts)
    assert abs(min_z) < 0.01 and abs(heel_z) < 0.01 and abs(ball_z) < 0.01, (min_z, heel_z, ball_z)
    report["ground_z"] = {
        "min_z_cm": round(min_z, 4),
        "heel_l_z_cm": round(heel_z, 4),
        "ball_l_z_cm": round(ball_z, 4),
    }

    # 5. M_Health Koordinaten
    chest = builder.slots["Chest"]
    h_faces = [f for idx, f in enumerate(chest["faces"]) if chest["mats"][idx] == MAT_HEALTH]
    h_pts = [chest["verts"][vi] for f in h_faces for vi in f]
    report["health_bar"] = {
        "min_x_cm": round(min(p[0] for p in h_pts), 2),
        "max_abs_y_cm": round(max(abs(p[1]) for p in h_pts), 2),
        "z_range_cm": [round(min(p[2] for p in h_pts), 2), round(max(p[2] for p in h_pts), 2)],
    }

    # 6. Rechte Schultertasche (Fix #5): keine starre Keramik-/Metall-Kante im vorderen Zielbereich
    # UE Y = 6.5..19.5 cm -> Blender Y = -19.5..-6.5 cm, Z = 154.5..168.0 cm, X > 6.0 cm!
    rigid_hits = []
    for f_idx, f in enumerate(chest["faces"]):
        if chest["mats"][f_idx] not in (MAT_CERAMIC, MAT_METAL):
            continue
        for vi in f:
            x, y, z = chest["verts"][vi]
            if x > 6.0 and -19.5 <= y <= -6.5 and 154.5 <= z <= 168.0:
                rigid_hits.append((round(x, 2), round(y, 2), round(z, 2)))
    assert not rigid_hits, f"Starre Kante in rechter Schultertasche: {rigid_hits[:5]}"
    report["right_shoulder_pocket"] = {
        "clear_ue_y_cm": [6.5, 19.5],
        "clear_z_cm": [154.5, 168.0],
        "rigid_obstructions": 0,
        "status": "OK",
    }

    return report


# ---------------------------------------------------------------------------
# Blender-Szene, Materialien, Auto-Smooth (38° EdgeSplit) und Rendern
# ---------------------------------------------------------------------------

def make_materials():
    specs = [
        ("M_Block_Ceramic", (0.66, 0.65, 0.62, 1.0), 0.40, 0.0),
        ("M_Block_Accent", (0.34, 0.33, 0.32, 1.0), 0.46, 0.0),
        ("M_Block_Suit", (0.13, 0.135, 0.14, 1.0), 0.85, 0.0),
        ("M_Block_Strap", (0.095, 0.095, 0.10, 1.0), 0.82, 0.0),
        ("M_Block_Metal", (0.22, 0.23, 0.24, 1.0), 0.34, 0.72),
        ("M_Block_Visor", (0.035, 0.04, 0.045, 1.0), 0.10, 0.15),
        ("M_Block_Health", (0.52, 0.52, 0.52, 1.0), 0.26, 0.0),
    ]
    mats = []
    for name, color, rough, metal in specs:
        m = bpy.data.materials.new(name)
        if not m.node_tree:
            m.use_nodes = True
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        bsdf.inputs["Base Color"].default_value = color
        bsdf.inputs["Roughness"].default_value = rough
        bsdf.inputs["Metallic"].default_value = metal
        mats.append(m)

    m_clay = bpy.data.materials.new("M_Wire_Base")
    if not m_clay.node_tree:
        m_clay.use_nodes = True
    bsdf = m_clay.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (0.68, 0.68, 0.68, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.62

    m_wire = bpy.data.materials.new("M_Wire_Lines")
    if not m_wire.node_tree:
        m_wire.use_nodes = True
    bsdf = m_wire.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (0.05, 0.05, 0.06, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.9

    return mats, m_clay, m_wire


def create_blender_objects(builder: BlockBuilder, mats: list):
    objs = {}
    for slot, data in builder.slots.items():
        mesh = bpy.data.meshes.new(f"SK_Spare_A01_{slot}_Block")
        mesh.from_pydata(data["verts"], [], data["faces"])
        for m in mats:
            mesh.materials.append(m)
        for idx, poly in enumerate(mesh.polygons):
            poly.material_index = data["mats"][idx]
            # Fix #5: weiches Shading + EdgeSplit (38°), damit echte Formkanten klar von Polygonfacetten getrennt sind!
            poly.use_smooth = True

        uv_layer = mesh.uv_layers.new(name="UVMap")
        for f_idx, poly in enumerate(mesh.polygons):
            if f_idx in data["uv_health"]:
                for li, uv in zip(poly.loop_indices, data["uv_health"][f_idx]):
                    uv_layer.data[li].uv = uv
            else:
                for li in poly.loop_indices:
                    uv_layer.data[li].uv = (0.0, 0.0)
        mesh.update()

        obj = bpy.data.objects.new(f"SK_Spare_A01_{slot}_Block", mesh)
        bpy.context.collection.objects.link(obj)
        for bone, v_idxs in data["weights"].items():
            vg = obj.vertex_groups.new(name=bone)
            vg.add(list(set(v_idxs)), 1.0, "REPLACE")

        # Auto-Smooth-Äquivalent über EdgeSplit (38°): weiche Wölbungen, gestochen scharfe Fasen/Plattenkanten
        es = obj.modifiers.new("AutoSmoothSharp", type="EDGE_SPLIT")
        es.use_edge_angle = True
        es.split_angle = math.radians(38.0)
        es.use_edge_sharp = True

        objs[slot] = obj
    return objs


def setup_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 18
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 3
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.cycles.transparent_max_bounces = 2
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 6
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    world = bpy.data.worlds.new("Studio")
    scene.world = world
    if not world.node_tree:
        world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.14, 0.145, 0.155, 1.0)
    bg.inputs["Strength"].default_value = 0.58

    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=320.0)
    fm = bpy.data.meshes.new("StudioFloor")
    bm.to_mesh(fm)
    bm.free()
    floor = bpy.data.objects.new("StudioFloor", fm)
    bpy.context.collection.objects.link(floor)
    m_floor = bpy.data.materials.new("M_Floor")
    if not m_floor.node_tree:
        m_floor.use_nodes = True
    bsdf = m_floor.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (0.19, 0.195, 0.205, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.90
    fm.materials.append(m_floor)

    def add_area(name, loc, target, energy, size, color=(1.0, 0.99, 0.97)):
        ldata = bpy.data.lights.new(name, type="AREA")
        ldata.energy = energy
        ldata.size = size
        ldata.color = color
        lobj = bpy.data.objects.new(name, ldata)
        bpy.context.collection.objects.link(lobj)
        lobj.location = V(loc)
        lobj.rotation_euler = (V(target) - V(loc)).to_track_quat("-Z", "Y").to_euler()
        return lobj

    add_area("Key", (240, -170, 250), (0, 0, 105), energy=220000.0, size=140.0, color=(1.0, 0.98, 0.95))
    add_area("Fill", (210, 200, 160), (0, 0, 100), energy=82000.0, size=180.0, color=(0.88, 0.93, 1.0))
    add_area("Rim", (-240, 120, 240), (0, 0, 115), energy=150000.0, size=120.0, color=(0.94, 0.97, 1.0))
    add_area("RearFill", (-230, -150, 150), (0, 0, 105), energy=78000.0, size=160.0, color=(0.96, 0.96, 0.98))

    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    bpy.context.collection.objects.link(cam)
    scene.camera = cam
    return scene, cam, floor


def point_cam(cam, loc, target, lens=55.0, ortho_scale=None):
    cam.location = V(loc)
    cam.rotation_euler = (V(target) - V(loc)).to_track_quat("-Z", "Y").to_euler()
    if ortho_scale is not None:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = "PERSP"
        cam.data.lens = lens
    cam.data.clip_start = 1.0
    cam.data.clip_end = 2000.0


def render_shot(scene, cam, png_path: Path, loc, target, res=(1400, 1800), lens=58.0, ortho_scale=None):
    point_cam(cam, loc, target, lens=lens, ortho_scale=ortho_scale)
    scene.render.resolution_x = res[0]
    scene.render.resolution_y = res[1]
    scene.render.filepath = str(png_path)
    bpy.ops.render.render(write_still=True)


def save_webp(png_path: Path, webp_path: Path, quality: int = 86):
    from PIL import Image
    webp_path.parent.mkdir(parents=True, exist_ok=True)
    with Image.open(png_path) as im:
        im.save(webp_path, format="WEBP", quality=quality, method=5)


def make_wire_overlays(objs: dict, m_clay, m_wire):
    wire_objs = []
    for slot, obj in objs.items():
        obj.data.materials.clear()
        obj.data.materials.append(m_clay)
        for p in obj.data.polygons:
            p.material_index = 0

        w_obj = obj.copy()
        w_obj.data = obj.data.copy()
        w_obj.name = obj.name + "_Wire"
        w_obj.modifiers.clear()  # Keine doppelten EdgeSplit-Kanten im Drahtgitter!
        w_obj.data.materials.clear()
        w_obj.data.materials.append(m_wire)
        mod = w_obj.modifiers.new("Wireframe", type="WIREFRAME")
        mod.thickness = 0.085
        mod.offset = 0.03
        mod.use_replace = True
        mod.use_even_offset = True
        bpy.context.collection.objects.link(w_obj)
        wire_objs.append(w_obj)
    return wire_objs


def main():
    repo_root = Path(__file__).resolve().parents[3]
    out_webp_dir = repo_root / "_bmad-output" / "3d-spare-01" / "bilder"
    local_dir = Path(os.path.expanduser("~/.local/share/down-comes-heaven/spare01-block"))
    out_webp_dir.mkdir(parents=True, exist_ok=True)
    local_dir.mkdir(parents=True, exist_ok=True)

    scene, cam, floor = setup_scene()
    mats, m_clay, m_wire = make_materials()

    builder = BlockBuilder()
    build_helmet(builder)
    build_chest(builder)
    build_legs(builder)
    build_boots(builder)

    report = validate_all(builder)
    objs = create_blender_objects(builder, mats)

    bpy.ops.wm.save_as_mainfile(filepath=str(local_dir / "A01_Blockmodell.blend"))
    (local_dir / "blockmodell-pruefung.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    shots = [
        ("a01-block-vorn", (358, -32, 100), (0, 0, 96), (1400, 1800), 58.0, None),
        ("a01-block-seite", (12, 362, 100), (2, 0, 96), (1400, 1800), 58.0, None),
        ("a01-block-hinten", (-358, 30, 100), (0, 0, 96), (1400, 1800), 58.0, None),
        ("a01-block-oben", (14, 0, 315), (0, 0, 125), (1400, 1400), 58.0, 125.0),
        # 50 cm Detail Kragen, zurückgeschnittener rechter Flügel, flache Schultertasche & Deltoid-Anschluss
        ("a01-block-detail-kragen-schulter", (72, -46, 165), (4, -8, 155), (1600, 1400), 52.0, None),
        # 50 cm Detail massive Knieschale, pinch-freier Schienbeinkeil & durchblitzfreie Zehenkappe
        ("a01-block-detail-knie-stiefel", (112, 68, 46), (4, 19, 36), (1600, 1400), 52.0, None),
    ]
    for name, loc, target, res, lens, ortho in shots:
        png = local_dir / f"{name}.png"
        render_shot(scene, cam, png, loc, target, res=res, lens=lens, ortho_scale=ortho)
        save_webp(png, out_webp_dir / f"{name}.webp")

    # Detail anatomische Stollen-Profilsohle von schräg unten
    floor.hide_render = True
    under_data = bpy.data.lights.new("SoleFill", type="AREA")
    under_data.energy = 135000.0
    under_data.size = 110.0
    under_obj = bpy.data.objects.new("SoleFill", under_data)
    bpy.context.collection.objects.link(under_obj)
    under_obj.location = V((55, 70, -68))
    under_obj.rotation_euler = (V((6, 21, 2)) - under_obj.location).to_track_quat("-Z", "Y").to_euler()

    png_sole = local_dir / "a01-block-detail-sohle.png"
    render_shot(scene, cam, png_sole, (30, 48, -46), (6, 21, 4), res=(1400, 1400), lens=50.0)
    save_webp(png_sole, out_webp_dir / "a01-block-detail-sohle.webp")
    bpy.data.objects.remove(under_obj, do_unlink=True)
    floor.hide_render = False

    # Drahtgitter-Prüfbilder (Vorn + 3/4-Rücken/Seite)
    wire_objs = make_wire_overlays(objs, m_clay, m_wire)
    w_front = local_dir / "a01-block-draht-vorn.png"
    w_rear = local_dir / "a01-block-draht-hinten.png"
    render_shot(scene, cam, w_front, (358, -40, 100), (0, 0, 96), res=(1200, 1600), lens=58.0)
    render_shot(scene, cam, w_rear, (-295, 198, 104), (0, 0, 96), res=(1200, 1600), lens=58.0)

    from PIL import Image
    with Image.open(w_front) as im1, Image.open(w_rear) as im2:
        combo = Image.new("RGB", (im1.width + im2.width, im1.height))
        combo.paste(im1, (0, 0))
        combo.paste(im2, (im1.width, 0))
        combo_png = local_dir / "a01-block-draht.png"
        combo.save(combo_png)
        save_webp(combo_png, out_webp_dir / "a01-block-draht.webp", quality=88)

    for w in wire_objs:
        bpy.data.objects.remove(w, do_unlink=True)

    print("BLOCKMODELL_REV2_OK")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
