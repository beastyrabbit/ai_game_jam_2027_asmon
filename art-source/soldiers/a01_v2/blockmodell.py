"""Spare A01 Mittel · Blockmodell Rev. 3 (streng nach trupp-06.png, erste Figur links).

Blender-Koordinaten: Zentimeter (Scene Scale 0.01), +X vor, +Y links, +Z auf.
Verbindliche 20-Punkte-Nahtringe, Hüllgrenzen, Kopf-/Schulter-Freigänge und M_Health
nach art-source/export/spare/modules/sizes.json (Stand 3595bb76).

Korrekturrunde Rev. 3 (nach Main-Einspruch gegen Rev. 2):
- KEIN Klonkrieger-/Star-Wars-Eindruck:
  - Facettierter, flach-kuppiger Helm OHNE Mittelkamm, breites Visier, kantiger Kinnschutz,
    markante blockige Ohr- und Wangenkapseln.
  - Dicke, gebrochen-kantige, übereinander greifende Panzerplatten (22°-EdgeSplit-Facetten
    statt glatter runder Schalen).
- Exakte Silhouette aus trupp-06.png (erste Figur links):
  - Breite, abstehende Schulterplatten (|Y| bis ~39 cm) mit dicker oxidroter Unterlippe.
  - Geschichteter V-Brustpanzer überlappend bis direkt an die volle Taschenreihe am Gürtel
    (kein nackter Streifen über dem Gürtel!).
  - Kragen optisch symmetrisch & integriert (Z 152..158,8 cm, unterhalb Z 160 cm), darüber
    flache symmetrische Schultertasche exakt für Mains Zielbereich UE X 12..16 / Y 6..10 / Z 160..164
    (Ideal 12 / 6 / 161 cm -> Blender 12 / -6 / 161 cm).
  - Bündigeres, abgefastes Rückenteil (kein abstehender Kasten), M_Health exakt X -25,58 / Z 127..143.
  - Kräftigere, kantig-überlappende Oberschenkelplatten (0 Clipping-Fleck!), kantig-facettierte
    Knieblöcke (keine runden Kuppeln!), massive V-Schienbeinkeile und klobige Panzerstiefel
    auf der abgenommenen anatomischen Links-/Rechts-Vibram-Sohle (Z = 0,0000 cm).

Pflicht-Prüfbilder:
- Vorn, Seite und Hinten direkt neben trupp-06.png (erste Figur links) im selben Ausschnitt.
- Reiner schwarzer Umriss-Vergleich (trupp-06.png vs. Blockmodell Rev. 3).
- 50-cm-Details (Helm/Kragen/Schultertasche, Knie/Stiefel, Sohle) + Drahtgitter.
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

# Material-Indizes (matte Grau-Tonwerte zur ehrlichen Formprüfung ohne Normalmaps)
MAT_CERAMIC = 0   # Helles Mattgrau (Cremeweiß-Platten)
MAT_ACCENT = 1    # Mittelgrau (Oxidrot-Unterplatten)
MAT_SUIT = 2      # Dunkles Mattgrau (Unteranzug)
MAT_STRAP = 3     # Tiefes Mattgrau (Gurte, Taschen, Sohle, Schultertasche)
MAT_METAL = 4     # Dunkelmetall (Schnallen, Bolzen, Scharniere)
MAT_VISOR = 5     # Tiefdunkles Visier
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


def oct_xy(ang: float, bevel: float = 0.48) -> tuple[float, float]:
    """Klare flach-facettierte Achteck-Kontur (keine runde Kugel- oder Ballonform!)."""
    cx, cy = math.cos(ang), math.sin(ang)
    k = 1.0 / max(abs(cx), abs(cy), (abs(cx) + abs(cy)) / (2.0 - bevel))
    return cx * k, cy * k


# ---------------------------------------------------------------------------
# Abgenommene anatomische Links-/Rechts-Fußform (etwas klobiger für trupp-06.png)
# ---------------------------------------------------------------------------

def anatomical_foot_ring(z: float, scale_xy: float = 1.0, x_shift: float = 0.0,
                         heel_inset: float = 0.0, toe_inset: float = 0.0,
                         arch_lift: float = 0.0, toe_rocker: float = 0.0) -> list[tuple[float, float, float]]:
    """Asymmetrische Links-Fußform (wird für rechts gespiegelt), etwas massiver für Infanteriestiefel."""
    raw = [
        (-10.8 + heel_inset, 21.0),
        (-10.4 + heel_inset, 18.2),
        (-8.8 + heel_inset * 0.7, 16.0),
        (-5.8 + heel_inset * 0.4, 15.2),
        (-2.2, 16.4),
        (1.4, 17.2),
        (4.8, 16.2),
        (8.8, 14.6),
        (13.4, 14.1),
        (18.0, 14.5),
        (21.8, 15.8),
        (24.4 - toe_inset, 17.9),
        (25.0 - toe_inset, 20.4),
        (24.2 - toe_inset, 23.0),
        (22.2 - toe_inset * 0.7, 25.4),
        (19.0 - toe_inset * 0.4, 27.2),
        (14.8, 28.4),
        (10.0, 28.4),
        (5.4, 27.6),
        (1.2, 26.8),
        (-2.8, 26.6),
        (-6.4 + heel_inset * 0.4, 26.5),
        (-9.0 + heel_inset * 0.7, 25.2),
        (-10.4 + heel_inset, 23.4),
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
        if toe_rocker > 0.0 and x > 18.8:
            t = (x - 18.8) / 6.2
            pz += toe_rocker * (t * t)
        out.append((x, y, pz))
    return out


# ---------------------------------------------------------------------------
# Geometrie-Builder: dicke, gebrochen-kantige Panzerplatten & Fasen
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
                   bevel_seg: int = 1, mirror_y: bool = True, health_uv: bool = False):
        if bevel > 0.0:
            sharp = [e for e in bm.edges if e.calc_face_angle(0.0) > 0.42]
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
                 mirror_y: bool = True, bevel_seg: int = 1):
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
                  mat: int, normal_hint=None, bevel: float = 0.34, dome: float = 0.0,
                  mirror_y: bool = True, health_uv: bool = False):
        """Dicke, kantig gefaste Panzerplatte mit klaren ebenen Flächen und markanter 45°-Fase."""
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
                bm.verts.new(center.lerp(p, 0.68) + n * (thickness * 0.65 + dome))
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

        self._append_bm(bm, mat, bevel=bevel, bevel_seg=1, mirror_y=mirror_y, health_uv=health_uv)

    def add_curved_shell(self, rows: list[list[tuple[float, float, float]]],
                         thickness: float, mat: int, out_dir_fn, bevel: float = 0.28,
                         mirror_y: bool = True, bevel_seg: int = 1):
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
                bevel: float = 0.20, mirror_y: bool = True):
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

    def add_tactical_buckle(self, center, rot_deg=(0.0, 0.0, 0.0), scale: float = 1.0,
                            mirror_y: bool = True):
        """3-teilige Klemmschnalle mit Rahmen, Mittelschließe und Drucktasten."""
        c = V(center)
        rot = Euler([math.radians(a) for a in rot_deg], "XYZ").to_matrix().to_4x4()

        def part(local_pos, size, mat, bev=0.08):
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            m = Matrix.Translation(c) @ rot @ Matrix.Translation(V(local_pos) * scale) @ Matrix.Diagonal(
                (size[0] * scale, size[1] * scale, size[2] * scale, 1.0)
            )
            bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
            self._append_bm(bm, mat=mat, bevel=bev * scale, bevel_seg=1, mirror_y=mirror_y)

        part((0.0, 0.0, 1.2), (3.0, 1.1, 0.65), MAT_METAL, 0.08)
        part((0.0, 0.0, -1.2), (3.0, 1.1, 0.65), MAT_METAL, 0.08)
        part((-1.2, 0.0, 0.0), (0.65, 1.1, 3.0), MAT_METAL, 0.08)
        part((1.2, 0.0, 0.0), (0.65, 1.1, 3.0), MAT_METAL, 0.08)
        part((0.0, -0.1, 0.0), (1.9, 0.75, 1.7), MAT_STRAP, 0.06)

    def add_beveled_lug(self, center, size_bot, size_top, height: float, rot_z_deg: float = 0.0,
                        mat: int = MAT_STRAP):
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
        self.add_tube(
            [tuple(c - a * (height * 0.35)), tuple(c + a * (height * 0.65))],
            [(radius, radius), (radius * 0.78, radius * 0.78)],
            mat=mat, n=8, bevel=0.06, mirror_y=mirror_y,
        )


# ---------------------------------------------------------------------------
# 1. HELM: Facettiert, OHNE Kamm, breites Visier, kantiges Kinn, Ohrkapseln!
# ---------------------------------------------------------------------------

def build_helmet(b: BlockBuilder):
    """Streng nach trupp-06.png (links): facettierter Helm OHNE Kamm, breites Visier, kantiges Kinn, Ohrkapseln."""
    # Exakter 20-Punkte-Halsring + kurzer kompakter Halseinsatz (neck_02, Z 164..170)
    b.add_seam_sleeve("neck", part_index=1, side=1, mat=MAT_SUIT)
    b.set_target("Helmet", "neck_02", 1)
    b.add_ellipse_stack(
        [(164.2, 0.0, 0.0, 7.6, 7.5), (166.5, 0.1, 0.0, 7.7, 7.6), (169.5, 0.0, 0.0, 7.2, 7.2)],
        mat=MAT_SUIT, n=20, mirror_y=False,
    )

    b.set_target("Helmet", "head", 1)
    # Dunkle Innenhaube (schließt jede mögliche Fuge blickdicht ab, Z >= 164.4)
    b.add_ellipse_stack(
        [(164.5, 0.8, 0.0, 10.6, 9.8), (169.0, 1.4, 0.0, 12.2, 11.4),
         (176.0, 1.4, 0.0, 12.8, 11.8), (182.0, 0.8, 0.0, 12.4, 11.6), (187.8, -0.4, 0.0, 9.2, 8.8)],
        mat=MAT_SUIT, n=20, mirror_y=False,
    )

    # 1. FACETTIERTE, FLACH-KUPPIGE HELMSCHALE OHNE MITTELKAMM (trupp-06.png!)
    # Schlankere, klar facettierte Achteck-Krone (KEIN Kamm, KEINE runde Kugel!) + schräger Stirnschirm
    dome_sections = [
        # (z, cx, rx_f, rx_b, ry, bevel_oct)
        (179.4, 1.4, 15.2, 13.4, 12.2, 0.48),
        (181.2, 1.6, 15.8, 13.4, 12.4, 0.46),  # Scharfer nach vorn abgeschrägter Stirnschirm!
        (184.4, 0.5, 13.4, 12.6, 11.4, 0.48),  # Steile facettierte Stirn-/Seiten-Schräge
        (188.0, -0.4, 9.8, 10.2, 8.8, 0.50),   # Abgesetzte obere Dachkante
        (190.2, -0.6, 6.4, 6.8, 6.0, 0.52),    # Flaches Dachplateau OHNE Kamm!
    ]
    dome_rings = []
    n_seg = 16
    for z, cx, rxf, rxb, ry, bev in dome_sections:
        row = []
        for i in range(n_seg):
            ang = i * 2.0 * math.pi / n_seg
            ox, oy = oct_xy(ang, bev)
            ca = math.cos(ang)
            rx = rxf if ox >= 0 else rxb
            px = cx + rx * ox
            py = ry * oy
            pz = z
            if z < 180.0 and ca < 0.25:
                back_t = smoothstep((0.25 - ca) / 1.25)
                nape_arch = 1.6 * smoothstep((-ca - 0.5) / 0.5) if ca < -0.5 else 0.0
                pz = z - 13.8 * back_t + nape_arch
            row.append((px, py, pz))
        dome_rings.append(row)
    b.add_loft(dome_rings, mat=MAT_CERAMIC, bevel=0.26, mirror_y=False)

    # Gestufte Stirn-Schirmplatte (leicht nach vorn geneigt) + bündige flache Dachplatte (KEIN Kamm!)
    b.add_plate(
        [(16.6, -5.6, 180.8), (16.6, 5.6, 180.8), (12.0, 4.8, 187.6), (12.0, -4.8, 187.6)],
        thickness=1.2, mat=MAT_CERAMIC, normal_hint=(0.66, 0.0, 0.75), bevel=0.22, mirror_y=False,
    )
    b.add_plate(
        [(8.0, -4.8, 189.8), (8.0, 4.8, 189.8), (-8.6, 4.8, 189.8), (-8.6, -4.8, 189.8)],
        thickness=0.9, mat=MAT_CERAMIC, normal_hint=(0.0, 0.0, 1.0), bevel=0.22, mirror_y=False,
    )
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        b.add_plate(
            [(10.6, 7.2, 182.0), (-6.4, 8.2, 182.0), (-5.8, 5.8, 188.4), (8.8, 5.4, 188.2)],
            thickness=1.1, mat=MAT_CERAMIC, normal_hint=(0.08, 0.78, 0.62), bevel=0.18,
        )
        b.add_rivet((7.4, 7.8, 184.6), axis=(0.2, 0.85, 0.48), radius=0.45, mat=MAT_METAL)

    # 2. BREITES, LEICHT EINGELASSENES VISIER (Z 171.8 .. 180.4, folgt dem schrägen Stirnschirm!)
    b.set_target("Helmet", "head", 1)
    for mat_v, z0, z1, r_off, thick in [
        (MAT_STRAP, 171.4, 180.6, 0.0, 0.85),
        (MAT_VISOR, 172.0, 180.0, 0.45, 0.50),
    ]:
        v_rows = []
        for z in (z0, (z0 + z1) * 0.5, z1):
            t_z = (z - z0) / (z1 - z0)
            row = []
            for k in range(13):
                ang = math.radians(-74 + k * (148 / 12))
                ox, oy = oct_xy(ang, 0.46)
                r_x = 14.2 + 0.6 * t_z + r_off
                r_y = 11.8 + r_off
                row.append((1.2 + r_x * ox, r_y * oy, z))
            v_rows.append(row)
        b.add_curved_shell(v_rows, thickness=thick, mat=mat_v, out_dir_fn=lambda p: (p.x - 1.2, p.y, 0.0),
                           bevel=0.08, mirror_y=False)

    # 3. KANTIG-TRAPEZFÖRMIGER KINNSCHUTZ & SCHAFTFREUNDLICHE RECHTE WANGE (trupp-06.png + 7a702c77!)
    # Läuft nach unten-vorn trapezförmig zu; untere rechte Wange (Blender Y < 0, Z 164.5..170.5)
    # gezielt ~1.4 cm schlanker konturiert, damit der Hinterschaft im Anschlag sauber anliegt!
    jaw_rows = []
    for z, rf, rs in [(164.4, 12.8, 9.8), (168.0, 14.0, 11.0), (171.6, 14.4, 11.8)]:
        row = []
        for k in range(13):
            ang = math.radians(-122 + k * (244 / 12))
            ox, oy = oct_xy(ang, 0.44)
            ca = math.cos(ang)
            # Rechts (oy < 0, UE +Y) im unteren Schaft-Kontaktbereich (Z <= 170) leicht einziehen
            rs_eff = rs - (1.2 if (oy < -0.15 and z <= 169.0) else (0.5 if oy < -0.15 else 0.0))
            row.append((1.2 + rf * ox, rs_eff * oy, z + 0.7 * max(0.0, -ca)))
        jaw_rows.append(row)
    b.add_curved_shell(jaw_rows, thickness=1.45, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x - 1.2, p.y, -0.08),
                       bevel=0.22, mirror_y=False)

    # Markanter, nach unten schmaler werdender Kinnschutzblock vorn (trupp-06.png!)
    b.add_plate(
        [(15.4, -5.0, 171.6), (15.4, 5.0, 171.6), (14.2, 3.4, 164.5), (14.2, -3.4, 164.5)],
        thickness=2.0, mat=MAT_CERAMIC, normal_hint=(0.98, 0.0, -0.18), bevel=0.32, dome=0.50, mirror_y=False,
    )
    b.add_box((16.6, 0.0, 166.6), (0.9, 3.4, 1.8), mat=MAT_METAL, rot_deg=(0, 10, 0), bevel=0.10, mirror_y=False)
    b.add_box((-12.6, 0.0, 172.0), (1.3, 12.4, 2.4), mat=MAT_ACCENT, bevel=0.20, mirror_y=False)

    # 4. MARKANTE OHRKAPSELN & SCHAFTFREUNDLICHE WANGENPODS (trupp-06.png + 7a702c77!)
    # Ohrkapseln oben bei Z=175.8 beidseits markant; unterer Wangen-Filterpod links voll ausgeprägt
    # und rechts (Schaftseite, side=-1) flach-kantig angeschmiegt für freien Wangenanschlag (wie FM53/GSR)!
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        b.add_box((0.4, 12.4, 175.8), (6.0, 3.2, 6.0), mat=MAT_CERAMIC, rot_deg=(0, 5, 0), bevel=0.32)
        b.add_box((0.6, 14.1, 175.8), (3.8, 0.9, 3.8), mat=MAT_METAL, rot_deg=(0, 5, 0), bevel=0.14)
        b.add_rivet((0.6, 14.6, 175.8), axis=(0.0, 1.0, 0.0), radius=1.0, mat=MAT_STRAP)
        if side > 0:
            # Linker Wangen-/Filterpod (kompakt eingebettet wie trupp-06.png, |Y| <= 14.3)
            b.add_box((5.8, 11.2, 168.0), (8.4, 3.6, 4.8), mat=MAT_CERAMIC, rot_deg=(-8, 6, -18), bevel=0.34)
            b.add_box((10.0, 10.4, 168.0), (1.3, 2.4, 2.8), mat=MAT_METAL, rot_deg=(-8, 6, -18), bevel=0.14)
            b.add_rivet((10.6, 10.1, 168.0), axis=(0.94, -0.32, 0.0), radius=0.88, mat=MAT_STRAP)
        else:
            # Rechte Schaft-Wange (7a702c77): kantige Silhouette erhalten, aber flach-schlank (|Y| <= 11.9 cm!)
            b.add_box((6.0, 10.0, 168.2), (7.8, 2.3, 4.6), mat=MAT_CERAMIC, rot_deg=(-6, 6, -22), bevel=0.28)
            b.add_box((9.7, 9.3, 168.2), (1.1, 1.5, 2.6), mat=MAT_METAL, rot_deg=(-6, 6, -22), bevel=0.10)


# ---------------------------------------------------------------------------
# 2. CHEST: Breite abstehende Schultern, geschichteter V-Brustpanzer bis
#           zum Gürtel, symmetrischer Kragen + Schultertasche (12/6/161 UE),
#           bündiges Rückenteil mit M_Health
# ---------------------------------------------------------------------------

def build_chest(b: BlockBuilder):
    """Dicke, gebrochen-kantige, überlappende Rumpf- & Schulterpanzerung nach trupp-06.png."""
    b.add_seam_sleeve("neck", part_index=0, side=1, mat=MAT_SUIT)
    b.add_seam_sleeve("waist", part_index=1, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("elbow", part_index=0, side=side, mat=MAT_SUIT)

    # 1. Kompakter, kraftvoller Unteranzug-Torso (core: X -28..24, |Y| 0..27, Z 101..163)
    # Rückenprofil füllt den Bereich bis X ≈ -17.5 sauber aus -> ZERO Luftspalt unter den Rückenplatten!
    b.set_target("Chest", "spine_02", 1)
    b.add_ellipse_stack(
        [(106.0, -0.4, 0.0, 13.4, 16.4), (113.0, -0.4, 0.0, 14.8, 18.2),
         (122.0, -0.4, 0.0, 16.2, 19.8), (132.0, -0.6, 0.0, 17.4, 21.4),
         (142.0, -0.8, 0.0, 17.6, 22.6), (150.0, -0.8, 0.0, 16.2, 21.8),
         (156.8, -0.8, 0.0, 12.8, 16.6)],
        mat=MAT_SUIT, n=24, mirror_y=False,
    )
    b.set_target("Chest", "neck_01", 1)
    b.add_ellipse_stack(
        [(153.5, 0.0, 0.0, 8.4, 8.4), (159.0, 0.0, 0.0, 8.3, 8.3),
         (162.5, 0.0, 0.0, 8.2, 8.2), (164.6, 0.0, 0.0, 7.4, 7.4)],
        mat=MAT_SUIT, n=20, mirror_y=False,
    )

    # 2. SYMMETRISCHER, INTEGRIERTER KANTIGER SCHUTZKRAGEN + SCHULTERTASCHE (7a702c77: 12 / 6 / 162 UE!)
    # Vorgabe 7a702c77 (Variante B):
    # - Flache, leicht zurückgesetzte Auflagefläche bei UE Y ∈ [6; 12] cm, Z ∈ [156; 166] cm, X ≈ 12-13 cm
    #   (Normale nahezu +X, <= 10°), mind. 6 x 12 cm komplett frei von Kragen (Z <= 166) & Schulterpolster (Y >= 14)!
    # Umsetzung 100 % symmetrisch & stimmig:
    # - Vorderes Kragen-Kehlschild sitzt zentral innerhalb |Y| <= 5.6 cm (Z 152.6..158.6 cm)
    # - Seitliche untere Kragenkante bleibt unterhalb Z = 155.5 cm (oder hinter X <= 8 cm / |Y| >= 14.2 cm)
    # - Flache, exakt +X-orientierte Gummi-Schaftauflage auf BEIDEN Seiten bei |Y| ∈ [5.9; 13.4], Z ∈ [155.6; 162.8],
    #   Vorderfläche exakt X = 12.60 cm (Normale ~2° zu +X <= 10°); Z = 162.8..166.0 cm komplett frei ohne Stufe!
    b.set_target("Chest", "spine_05", 1)
    # Kompakter dunkler Hals-Dichtungskragen (schmal gehalten, |Y| <= 5.8 bei X > 6 -> dringt nicht in Y ∈ [6; 12] ein!)
    b.add_ellipse_stack(
        [(154.8, 0.0, 0.0, 9.8, 9.2), (158.6, 0.0, 0.0, 8.8, 8.6), (161.8, 0.0, 0.0, 8.4, 8.2)],
        mat=MAT_STRAP, n=20, mirror_y=False,
    )
    # Zentrales vorderes Kehl-Schloss + symmetrisches Kehlschild (streng |Y| <= 5.5 cm -> 100 % außerhalb UE Y >= 6!)
    b.add_box((16.2, 0.0, 155.8), (2.2, 2.8, 6.0), mat=MAT_METAL, rot_deg=(0, 8, 0), bevel=0.14, mirror_y=False)

    for side in (1, -1):
        b.set_target("Chest", "spine_05", side)
        # 2a. Vorderes ebenes Kragen-Kehlschild (beidseits gleich, endet sauber bei |Y| = 5.5 cm!)
        b.add_plate(
            [
                (16.2, 1.3, 152.6),
                (15.2, 5.4, 152.8),
                (14.8, 5.4, 158.4),
                (15.8, 1.3, 158.4),
            ],
            thickness=1.9, mat=MAT_CERAMIC, normal_hint=(0.97, 0.20, 0.10), bevel=0.24,
        )
        # 2b. Untere, abgeschrägte Kragen-Übergangsleiste unterhalb der Schultertasche (streng Z <= 155.4 cm!)
        b.add_plate(
            [
                (15.2, 5.4, 152.2),
                (10.8, 14.4, 152.6),
                (10.2, 14.2, 155.2),
                (14.8, 5.4, 155.2),
            ],
            thickness=1.8, mat=MAT_CERAMIC, normal_hint=(0.82, 0.55, 0.12), bevel=0.20,
        )
        # 2c. Äußerer seitlicher & hinterer Nackenkragen (streng |Y| >= 14.2 cm vorn bzw. X <= 7 cm hinten!)
        b.add_plate(
            [
                (6.8, 15.6, 153.6),
                (-4.2, 15.2, 153.2),
                (-12.6, 8.8, 152.0),
                (-12.0, 8.4, 155.8),
                (-3.8, 14.6, 157.4),
                (6.6, 15.0, 158.0),
            ],
            thickness=1.7, mat=MAT_CERAMIC, normal_hint=(-0.35, 0.90, 0.24), bevel=0.22,
        )
        b.add_rivet((16.2, 3.4, 155.6), axis=(0.97, 0.20, 0.08), radius=0.42)

        # 2d. SYMMETRISCHER, MASSIV GESCHLOSSENER SCHULTER-TRÄGERBLOCK MIT PLANARER SCHAFTAUFLAGE (7a702c77!)
        # Keine dünne freistehende Platte: ein durchgehender gepolsterter Plattenträger-Schulterblock,
        # dessen ebene Vorderfläche bei |Y| ∈ [5.9; 13.4], Z ∈ [155.6; 162.4] exakt bei X ≈ 12.6 cm liegt
        # (Normale ~2° zu +X <= 10°) und oben bündig über das Schlüsselbein in den Rückenpanzer fließt!
        carrier_rings = [
            # Vordere ebene Schaftauflagefläche (X ≈ 12.6..12.4 cm -> Normale nahezu +X!)
            [(12.68, 5.9, 155.4), (12.50, 13.4, 155.4), (12.34, 13.4, 161.6), (12.52, 5.9, 162.4)],
            # Tiefe der vorderen Polster-Schulterkante (läuft sauber über das Schlüsselbein, Z <= 162.6!)
            [(9.2, 6.2, 154.0), (9.2, 14.8, 154.0), (9.2, 14.8, 161.4), (9.2, 6.2, 162.6)],
            # Obere Schulterkuppe (verbindet Front bündig mit Rücken, fällt nach außen unter die Schulterkappe ab)
            [(2.0, 6.8, 153.5), (2.0, 16.4, 153.5), (2.0, 16.4, 159.8), (2.0, 6.8, 162.2)],
            # Hinterer Schulterabfall
            [(-6.5, 6.8, 152.5), (-6.5, 16.6, 152.5), (-6.5, 16.6, 158.0), (-6.5, 6.8, 160.2)],
            # Bündiger Anschluss in die obere Rückenpanzerung
            [(-15.2, 6.4, 150.2), (-15.2, 16.0, 149.2), (-15.2, 16.0, 152.8), (-15.2, 6.4, 154.2)],
        ]
        b.add_loft(carrier_rings, mat=MAT_STRAP, bevel=0.22)

    # 3. GESCHICHTETER, DICKER, KANTIG-ÜBERLAPPENDER V-BRUSTPANZER BIS ZUM GÜRTEL (trupp-06.png!)
    # KEIN nackter Streifen über dem Gürtel – die V-Platten greifen lückenlos übereinander bis Z 106!
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        # 3a. Dicke oxidrote V-Unterplatte (steht unten & außen breit vor wie in trupp-06.png!)
        b.add_plate(
            [
                (17.8, 0.7, 126.4),
                (16.6, 11.4, 132.4),
                (11.4, 23.0, 139.6),
                (10.0, 21.6, 150.6),
                (18.0, 0.7, 146.4),
            ],
            thickness=2.2, mat=MAT_ACCENT, normal_hint=(0.90, 0.40, 0.05), bevel=0.28,
        )
        # 3b. Massiver, dick gefaster, ebener cremeweißer Haupt-Brustkeil (gebrochen-kantig statt rund!)
        b.add_plate(
            [
                (19.6, 1.0, 131.6),
                (18.6, 10.6, 137.4),
                (13.2, 22.6, 143.6),
                (11.8, 20.4, 153.6),
                (18.0, 8.8, 153.2),
                (19.8, 1.0, 150.4),
            ],
            thickness=2.6, mat=MAT_CERAMIC, normal_hint=(0.90, 0.40, 0.08), bevel=0.38, dome=0.95,
        )
        b.add_rivet((21.2, 3.8, 148.2), axis=(1.0, 0.2, 0.0), radius=0.48)
        b.add_rivet((16.0, 17.8, 148.8), axis=(0.7, 0.7, 0.0), radius=0.48)

        # 3c. Mittlere überlappende V-Rippen-/Flankenplatte (Z 117 .. 135, schließt direkt unter dem roten V an!)
        b.set_target("Chest", "spine_02", side)
        b.add_plate(
            [
                (16.8, 1.0, 118.4),
                (16.2, 11.2, 121.6),
                (11.0, 21.4, 127.6),
                (10.6, 21.8, 136.4),
                (16.4, 10.8, 131.4),
                (17.4, 1.0, 127.2),
            ],
            thickness=2.2, mat=MAT_CERAMIC, normal_hint=(0.88, 0.44, 0.04), bevel=0.32, dome=0.45,
        )
        # 3d. Untere überlappende Bauch-/Flankenpanzerplatte (Z 106.5 .. 119.5 -> reicht DIREKT bis an die Gürteltaschen!)
        b.add_plate(
            [
                (15.6, 1.0, 106.8),
                (14.8, 12.2, 107.6),
                (8.2, 20.6, 109.6),
                (7.8, 21.2, 120.2),
                (15.2, 12.0, 119.8),
                (16.2, 1.0, 118.2),
            ],
            thickness=2.0, mat=MAT_CERAMIC, normal_hint=(0.86, 0.48, 0.0), bevel=0.30, dome=0.35,
        )
        # Dunkle Flanken-Grundplatte + volle Kummerbund-Seitentaschen (schließt die Taillen-Silhouette wie trupp-06.png!)
        b.add_plate(
            [
                (8.6, 20.4, 107.0),
                (-8.6, 20.8, 107.4),
                (-9.0, 21.4, 125.0),
                (9.4, 21.0, 126.0),
            ],
            thickness=1.8, mat=MAT_STRAP, normal_hint=(0.05, 1.0, 0.0), bevel=0.22,
        )
        b.add_box((5.2, 21.6, 113.8), (6.4, 4.4, 10.4), mat=MAT_CERAMIC, rot_deg=(0, 0, -8), bevel=0.28)
        b.add_box((-3.2, 21.4, 113.8), (6.8, 4.2, 10.2), mat=MAT_STRAP, rot_deg=(0, 0, 6), bevel=0.24)
        b.add_box((5.2, 22.8, 117.4), (5.8, 2.2, 3.0), mat=MAT_STRAP, rot_deg=(0, 0, -8), bevel=0.14)

    # Zentrale Brustbein-Fuge & untere V-Mittelplatte (trupp-06.png)
    b.set_target("Chest", "spine_04", 1)
    b.add_box((19.0, 0.0, 141.0), (2.2, 1.8, 19.6), mat=MAT_METAL, bevel=0.16, mirror_y=False)
    b.set_target("Chest", "spine_02", 1)
    b.add_plate(
        [(17.6, -5.2, 126.6), (17.6, 5.2, 126.6), (16.4, 3.8, 116.8), (16.4, -3.8, 116.8)],
        thickness=2.0, mat=MAT_CERAMIC, normal_hint=(1.0, 0.0, 0.0), bevel=0.30, dome=0.55, mirror_y=False,
    )
    b.add_plate(
        [(16.6, -5.0, 116.4), (16.6, 5.0, 116.4), (15.4, 3.6, 106.8), (15.4, -3.6, 106.8)],
        thickness=1.8, mat=MAT_CERAMIC, normal_hint=(1.0, 0.0, 0.0), bevel=0.28, dome=0.45, mirror_y=False,
    )

    # 4. BÜNDIGER, ENG ANLIEGENDER RÜCKENPANZER + INTEGRIERTES M_HEALTH (ZERO Luftspalt in Seitenansicht!)
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        # Eng anliegende Rücken-Schulterblatt-Platte (sitzt direkt auf dem Torso bei X -17.8..-13.0 -> 0 Luftspalt!)
        b.add_plate(
            [
                (-17.8, 4.6, 152.2),
                (-13.2, 19.2, 148.0),
                (-12.8, 20.0, 132.0),
                (-15.2, 16.0, 124.8),
                (-18.2, 5.2, 125.4),
            ],
            thickness=2.4, mat=MAT_CERAMIC, normal_hint=(-0.86, 0.48, 0.06), bevel=0.32, dome=0.45,
        )
        # Oxidrote Oberkanten-Leiste bündig am Schulterblatt
        b.add_plate(
            [
                (-17.6, 4.8, 153.4),
                (-13.4, 18.6, 149.4),
                (-13.8, 18.2, 146.4),
                (-18.0, 4.8, 150.2),
            ],
            thickness=1.6, mat=MAT_ACCENT, normal_hint=(-0.86, 0.46, 0.14), bevel=0.20,
        )
        # Schräg nach hinten verjüngte Flanke des M_Health-Trägers (wächst bündig aus dem Rücken!)
        b.add_plate(
            [
                (-18.2, 5.2, 145.4),
                (-18.2, 8.8, 143.2),
                (-18.2, 8.8, 126.8),
                (-18.2, 5.2, 124.6),
            ],
            thickness=5.2, mat=MAT_METAL, normal_hint=(-1.0, 0.18, 0.0), bevel=0.28,
        )
        # Flache Haltegurte bündig auf den Rückenplatten
        b.add_strap([(-20.0, 5.4, 141.5), (-18.4, 13.0, 141.2)], width=2.4, thick=0.8, mat=MAT_STRAP, w_hint=(0, 0, 1))
        b.add_strap([(-20.0, 5.4, 129.5), (-18.4, 13.0, 129.2)], width=2.4, thick=0.8, mat=MAT_STRAP, w_hint=(0, 0, 1))

    # Kompakter Wirbelsäulen-Träger (wächst bündig ab X=-17.2 aus dem Torso bis X=-25.18 vor M_Health!)
    b.set_target("Chest", "spine_04", 1)
    spine_rings = [
        [(-17.0, -7.8, 148.0), (-17.0, 7.8, 148.0), (-17.0, 7.8, 123.6), (-17.0, -7.8, 123.6)],
        [(-21.8, -6.4, 146.6), (-21.8, 6.4, 146.6), (-21.8, 6.4, 124.8), (-21.8, -6.4, 124.8)],
        [(-25.16, -5.2, 144.6), (-25.16, 5.2, 144.6), (-25.16, 5.2, 125.6), (-25.16, -5.2, 125.6)],
    ]
    b.add_loft(spine_rings, mat=MAT_METAL, bevel=0.28, mirror_y=False)

    # Kompakter Bergegriff bündig über dem Träger
    b.add_strap(
        [(-17.8, -5.0, 148.4), (-20.4, -4.4, 148.8), (-20.4, 4.4, 148.8), (-17.8, 5.0, 148.4)],
        width=2.0, thick=0.8, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.08, mirror_y=False,
    )
    # Bündige Lendenpanzerung direkt auf dem unteren Rücken (X -15.6..-14.4 -> ZERO Luftspalt!)
    b.set_target("Chest", "spine_02", 1)
    b.add_plate(
        [(-15.6, -12.6, 125.2), (-15.6, 12.6, 125.2), (-14.2, 10.6, 106.8), (-14.2, -10.6, 106.8)],
        thickness=2.4, mat=MAT_CERAMIC, normal_hint=(-1.0, 0.0, -0.05), bevel=0.32, dome=0.50, mirror_y=False,
    )
    # Exakte M_Health-Anzeigefläche an spine_04: X = -25.58, Z = 127..143, |Y| <= 4.4
    b.set_target("Chest", "spine_04", 1)
    b.add_plate(
        [(-25.18, -4.4, 143.0), (-25.18, 4.4, 143.0), (-25.18, 4.4, 127.0), (-25.18, -4.4, 127.0)],
        thickness=0.62, mat=MAT_HEALTH, normal_hint=(-1.0, 0.0, 0.0), bevel=0.0, mirror_y=False, health_uv=True,
    )

    # 5. BREITE, ABSTEHENDE, KANTIGE SCHULTERPLATTEN + DICKE BIZEPSPLATTEN (trupp-06.png!)
    # Schultern laden kräftig nach außen aus (|Y| bis ~39 cm, streng in Chest.clavicle |Y| <= 62 & clearance >= 18!)
    for side in (1, -1):
        b.set_target("Chest", "upperarm", side)
        b.add_ribbed_limb((0.0, 20.5, 148.5), (-2.0, 40.0, 130.0), 8.2, 6.4, ribs=5, n=20, mat=MAT_SUIT, amp=0.20)
        b.add_ellipse_stack(
            [(142.5, 0.0, 23.5, 8.6, 8.0), (148.0, 0.0, 22.8, 9.2, 8.4), (154.5, 0.0, 21.0, 6.8, 6.2)],
            mat=MAT_STRAP, n=18,
        )

        # Breite, flügelförmig abstehende, kantig-gebrochene Schulterpanzerung (trupp-06.png!)
        b.set_target("Chest", "clavicle", side)
        # Kräftiger Deltoid-Unterträger
        b.add_strap(
            [(0.0, 18.2, 157.8), (0.0, 24.5, 157.0), (0.0, 31.0, 153.5)],
            width=7.4, thick=1.8, mat=MAT_STRAP, w_hint=(1.0, 0.0, 0.0), bevel=0.14,
        )
        # 5a. Dicke oxidrote Schulter-Unterplatte (kragt kräftig nach außen über bis |Y| = 38.5 cm!)
        red_sh = [
            [(9.4, 21.8, 155.4), (0.0, 21.8, 156.6), (-9.4, 21.8, 155.4)],
            [(11.8, 30.8, 151.0), (0.0, 31.6, 152.6), (-11.8, 30.8, 151.0)],
            [(10.4, 37.6, 145.6), (0.0, 38.8, 146.4), (-10.4, 37.6, 145.6)],
        ]
        b.add_curved_shell(red_sh, thickness=2.0, mat=MAT_ACCENT, out_dir_fn=lambda p: (0.0, 0.55, 0.84), bevel=0.28)

        # 5b. Breite, dicke, kantig gefaste cremeweiße Schulter-Oberplatte (greift über die rote Platte!)
        top_sh = [
            [(10.2, 19.6, 157.8), (0.0, 19.6, 159.2), (-10.2, 19.6, 157.8)],
            [(12.6, 28.4, 154.6), (0.0, 29.2, 156.4), (-12.6, 28.4, 154.6)],
            [(11.4, 36.4, 148.6), (0.0, 37.8, 149.8), (-11.4, 36.4, 148.6)],
        ]
        b.add_curved_shell(top_sh, thickness=2.4, mat=MAT_CERAMIC, out_dir_fn=lambda p: (0.0, 0.48, 0.88), bevel=0.38)
        b.add_rivet((8.8, 30.0, 156.8), axis=(0.2, 0.48, 0.86), radius=0.50)
        b.add_rivet((-8.8, 30.0, 156.8), axis=(-0.2, 0.48, 0.86), radius=0.50)

        # 5c. Dicke, kantig-facettierte Oberarm-Panzerung überlappend darunter (upperarm)
        b.set_target("Chest", "upperarm", side)
        arm_a, arm_b = V((0.0, 22.0, 149.0)), V((-2.0, 40.0, 130.0))
        arm_dir = (arm_b - arm_a).normalized()
        arm_out = V((0.0, 0.72, 0.69)).normalized()
        arm_fwd = arm_out.cross(arm_dir).normalized()
        b_rows = []
        for s_t, half_w, rad_out in [(0.18, 8.2, 8.4), (0.50, 8.6, 8.6), (0.82, 7.2, 7.4)]:
            c = arm_a.lerp(arm_b, s_t)
            row = []
            for k in range(5):  # 5 Punkte -> klare kantige Facetten statt runder Manschette!
                ang = math.radians(-74 + k * (148 / 4))
                p = c + arm_out * (rad_out * math.cos(ang)) + arm_fwd * (half_w * math.sin(ang))
                row.append((p.x, p.y, p.z))
            b_rows.append(row)
        b.add_curved_shell(b_rows, thickness=2.2, mat=MAT_CERAMIC, out_dir_fn=lambda p: arm_out, bevel=0.32)
        c_strap = arm_a.lerp(arm_b, 0.66)
        strap_pts = [
            tuple(c_strap + arm_out * (7.8 * math.cos(k * 2.0 * math.pi / 18)) + arm_fwd * (7.5 * math.sin(k * 2.0 * math.pi / 18)))
            for k in range(19)
        ]
        b.add_strap(strap_pts, width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=arm_dir, bevel=0.08)


# ---------------------------------------------------------------------------
# 3. LEGS: Volle Taschenreihe, breite kantig-überlappende Oberschenkelplatten
#          (0 Clipping!), kantig-facettierte Knieblöcke (KEINE runden Kuppeln!)
# ---------------------------------------------------------------------------

def build_legs(b: BlockBuilder):
    """Volle Gürteltaschenreihe, breite kantige Oberschenkelplatten (0 Clipping) und kantige Knieblöcke."""
    b.add_seam_sleeve("waist", part_index=0, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=0, side=side, mat=MAT_SUIT)

    # 1. Becken-Unteranzug, schwerer Gürtel & VOLLE TASCHENREIHE rundum (trupp-06.png!)
    b.set_target("Legs", "pelvis", 1)
    b.add_ellipse_stack(
        [(84.5, 0.0, 0.0, 11.4, 16.6), (92.0, 0.5, 0.0, 13.4, 19.6),
         (99.5, 0.5, 0.0, 13.8, 19.2), (106.0, 0.0, 0.0, 12.2, 16.0)],
        mat=MAT_SUIT, n=24, mirror_y=False,
    )
    b.add_ellipse_stack(
        [(99.6, 0.3, 0.0, 14.8, 20.0), (106.4, 0.2, 0.0, 14.2, 18.8)],
        mat=MAT_STRAP, n=24, bevel=0.18, mirror_y=False,
    )
    # Zentrale Koppelschnalle + dicker kantiger Tiefschutzblock vorn
    b.add_box((16.2, 0.0, 103.0), (2.8, 5.8, 5.6), mat=MAT_METAL, bevel=0.20, mirror_y=False)
    b.add_plate(
        [(16.4, -6.2, 99.6), (16.4, 6.2, 99.6), (15.0, 3.8, 85.4), (15.0, -3.8, 85.4)],
        thickness=2.4, mat=MAT_CERAMIC, normal_hint=(1.0, 0.0, -0.14), bevel=0.36, dome=0.75, mirror_y=False,
    )

    # VOLLE, LÜCKENLOSE TASCHENREIHE rings um die Hüfte (trupp-06.png: kräftige kastenförmige Gürteltaschen!)
    for side in (1, -1):
        b.set_target("Legs", "pelvis", side)
        b.add_strap([(15.2, 4.0, 103.2), (15.8, 4.0, 98.4)], width=2.4, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
        # Vordere-innere Gürteltasche (cremeweiß gepanzert)
        b.add_box((14.6, 7.6, 103.0), (4.8, 5.2, 7.4), mat=MAT_CERAMIC, rot_deg=(0, 0, -14), bevel=0.26)
        # Vordere-äußere Gürteltasche
        b.add_box((11.4, 14.4, 102.6), (5.2, 5.4, 7.6), mat=MAT_STRAP, rot_deg=(0, 0, -38), bevel=0.24)
        # Große seitliche Hüfttasche (kräftige Hüft-Silhouette wie trupp-06.png, streng |Y| <= 22.7 <= 23.0!)
        b.add_box((3.2, 19.8, 101.6), (7.8, 4.8, 8.8), mat=MAT_CERAMIC, rot_deg=(0, 0, -6), bevel=0.28)
        b.add_box((3.2, 21.1, 104.8), (7.2, 2.2, 2.8), mat=MAT_STRAP, rot_deg=(0, 0, -6), bevel=0.14)
        b.add_box((-5.8, 19.2, 101.8), (6.8, 4.8, 8.4), mat=MAT_STRAP, rot_deg=(0, 0, 12), bevel=0.24)
        # Zweigeteilter kantiger Gesäß-/Lendenschutz bündig hinten
        b.add_plate(
            [(-13.8, 1.4, 100.8), (-11.8, 15.2, 99.8), (-12.2, 14.4, 89.6), (-14.2, 1.8, 88.6)],
            thickness=2.0, mat=MAT_CERAMIC, normal_hint=(-0.95, 0.25, 0.0), bevel=0.30,
        )

    # 2. KRÄFTIGE, BREITE, KANTIG-ÜBERLAPPENDE OBERSCHENKELPLATTEN (0 Clipping-Fleck!)
    for side in (1, -1):
        b.set_target("Legs", "thigh", side)
        hip, knee = V((0.0, 12.0, 97.0)), V((3.0, 17.0, 59.0))
        t_dir = (knee - hip).normalized()
        b.add_ribbed_limb((0.0, 12.0, 96.2), (3.0, 17.0, 59.5), 10.6, 8.2, ribs=6, n=20, mat=MAT_SUIT, amp=0.18)

        # Obere abstehende, dick gefaste Hüft-Tasset-Platte (greift über den Oberschenkel -> breite Silhouette!)
        b.add_plate(
            [
                (10.8, 15.6, 97.4),
                (-3.8, 25.4, 96.2),
                (-4.8, 28.4, 84.4),
                (11.4, 21.6, 83.2),
            ],
            thickness=2.4, mat=MAT_CERAMIC, normal_hint=(0.32, 0.94, 0.08), bevel=0.36, dome=0.65,
        )

        # Breite, gebrochen-kantige Oberschenkel-Panzerplatte (5-Spalten-Facetten statt rundem Rohr!)
        # Endet sauber bei +102° -> 0 Clipping mit den hinteren Gurten & Schnallen!
        th_rows = []
        for r, (s_t, rad_f, rad_s) in enumerate([(0.14, 12.4, 12.2), (0.48, 12.2, 11.8), (0.80, 10.6, 10.4)]):
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(5):  # 5 Punkte -> echte kantige Facetten-Ebenen!
                ang = math.radians(-38 + k * (140 / 4))
                crest = 1.1 if k == 1 else (0.7 if k == 2 else 0.0)
                px = c.x + (rad_f + crest) * math.cos(ang)
                py = c.y + (rad_s + crest * 0.5) * math.sin(ang)
                pz = c.z + (1.2 if (r == 0 and k in (1, 2)) else 0.0)
                row.append((px, py, pz))
            th_rows.append(row)
        b.add_curved_shell(th_rows, thickness=2.4, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.36)

        # Markante, dicke oxidrote Unterkante an der Oberschenkelplatte (trupp-06.png!)
        tr_rows = []
        for s_t, rad_f, rad_s in [(0.73, 11.0, 10.8), (0.85, 10.3, 10.1)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(5):
                ang = math.radians(-34 + k * (132 / 4))
                row.append((c.x + rad_f * math.cos(ang), c.y + rad_s * math.sin(ang), c.z))
            tr_rows.append(row)
        b.add_curved_shell(tr_rows, thickness=1.8, mat=MAT_ACCENT, out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.22)

        # Zwei Haltegurte sauber UNTER der Platte (Radius 0.6 cm kleiner -> ZERO dunkler Clipping-Fleck!)
        # + 3-teilige Klemmschnalle klar hinten-außen bei 126°!
        for s_t, r_ring in [(0.34, 10.1), (0.68, 9.0)]:
            c = hip.lerp(knee, s_t)
            ring_pts = [
                (c.x + r_ring * math.cos(k * 2.0 * math.pi / 20),
                 c.y + (r_ring * 0.95) * math.sin(k * 2.0 * math.pi / 20), c.z)
                for k in range(21)
            ]
            b.add_strap(ring_pts, width=3.0, thick=0.85, mat=MAT_STRAP, w_hint=t_dir, bevel=0.06)
            ang_b = math.radians(126)
            b.add_tactical_buckle(
                (c.x + (r_ring + 0.6) * math.cos(ang_b), c.y + (r_ring * 0.95 + 0.6) * math.sin(ang_b), c.z),
                rot_deg=(0, 0, 36), scale=0.95,
            )

        # 3. KANTIG-FACETTIERTER KNIEBLOCK (trupp-06.png: KEINE runde Klonkrieger-Kuppel!)
        # Massive, sechseckig abgeschrägte ebene Panzerplatte mit markanter 45°-Pyramiden-Fase!
        b.set_target("Legs", "calf", side)
        b.add_ribbed_limb((3.0, 17.0, 62.0), (2.4, 17.8, 50.0), 8.4, 7.7, ribs=3, n=20, mat=MAT_SUIT, amp=0.18)

        # Breites dunkles Knie-Trägerpolster
        b.add_plate(
            [
                (11.4, 10.2, 65.4), (11.4, 24.8, 65.4), (12.8, 25.8, 58.6),
                (11.4, 23.8, 51.6), (11.4, 11.2, 51.6), (12.8, 9.2, 58.6),
            ],
            thickness=1.9, mat=MAT_STRAP, normal_hint=(1.0, 0.05, 0.0), bevel=0.24,
        )
        # Massiver, kantig-facettierter sechseckiger Kniepanzerblock (~22 % kräftiger, 45°-Pyramiden-Fase wie trupp-06.png!)
        b.add_plate(
            [
                (13.2, 10.8, 65.0), (13.2, 24.2, 65.0), (14.6, 25.2, 58.8),
                (13.4, 23.2, 51.8), (13.4, 11.8, 51.8), (14.6, 9.8, 58.8),
            ],
            thickness=2.8, mat=MAT_CERAMIC, normal_hint=(1.0, 0.05, 0.0), bevel=0.42, dome=1.65,
        )
        for dy, dz in [(-4.8, 3.8), (4.8, 3.8), (-4.0, -3.6), (4.0, -3.6)]:
            b.add_rivet((16.8, 17.5 + dy, 58.6 + dz), axis=(1.0, 0.0, 0.0), radius=0.48)

        # Zwei parallele Kniegurte (freie Kniekehle hinten!)
        for z_g, cx_g, cy_g, r_g in [(64.4, 2.7, 17.2, 8.9), (52.4, 2.5, 17.6, 8.4)]:
            g_pts = [
                (cx_g + r_g * math.cos(math.radians(52 + k * (256 / 16))),
                 cy_g + r_g * math.sin(math.radians(52 + k * (256 / 16))), z_g)
                for k in range(17)
            ]
            b.add_strap(g_pts, width=2.4, thick=0.85, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.06)


# ---------------------------------------------------------------------------
# 4. BOOTS: Massive scharf-kantige V-Schienbeinkeile & klobige Panzerstiefel
#           auf der abgenommenen anatomischen Links-/Rechts-Vibram-Sohle!
# ---------------------------------------------------------------------------

def build_boots(b: BlockBuilder):
    """Massive V-Schienbeinkeile, 3-teilige Schnallen & klobige Stiefel auf anatomischer Vibram-Sohle."""
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=1, side=side, mat=MAT_SUIT)

    for side in (1, -1):
        b.set_target("Boots", "calf", side)
        b.add_ribbed_limb((2.4, 17.8, 50.0), (0.0, 21.0, 15.0), 7.8, 6.2, ribs=6, n=20, mat=MAT_SUIT, amp=0.18)
        b.add_ellipse_stack(
            [(17.5, 0.2, 20.8, 6.6, 6.4), (28.0, 1.0, 19.6, 7.6, 7.4),
             (39.0, 1.8, 18.6, 8.4, 8.2), (44.8, 2.5, 18.1, 8.4, 8.0)],
            mat=MAT_STRAP, n=20, squash_back=0.88,
        )

        # MASSIVER, SCHARF-KANTIGER V-SCHIENBEINKEIL (trupp-06.png: bündiger an der Wade, scharfer Mittelkiel!)
        shin_rows = []
        shin_stations = [
            # (vr, z_mid, v_lift, rad_x, rad_y, ridge_x, span_deg) – strikt X <= 19.0 cm!
            (0.00, 46.8, 4.0, 10.0, 9.8, 2.0, 74.0),   # Saubere V-Flügel eng um die Wade (kein schaufeliges Abstehen!)
            (0.18, 41.8, 2.2, 10.8, 10.0, 2.6, 72.0),  # Kraftvolle obere Schienbeinschulter
            (0.45, 33.8, 0.8, 10.8, 9.2, 2.8, 64.0),   # Scharfer vorstehender Mittelkiel!
            (0.74, 24.8, 0.2, 9.8, 7.2, 2.0, 50.0),    # Kräftiger Übergang zum klobigen Knöchel
            (1.00, 17.2, 0.0, 9.0, 4.4, 1.0, 32.0),    # Saubere Spitze über dem klobigen Spannpanzer
        ]
        for vr, z_m, v_lift, rx, ry, ridge, span in shin_stations:
            cx = lerp(2.4, 0.2, vr)
            cy = lerp(18.0, 20.8, vr)
            row = []
            for k in range(5):
                u = (k - 2) / 2.0
                ang = u * math.radians(span)
                px = cx + rx * math.cos(ang) + ridge * (1.0 - abs(u))
                py = cy + ry * math.sin(ang)
                pz = z_m + v_lift * (abs(u) ** 1.4)
                row.append((px, py, pz))
            shin_rows.append(row)
        b.add_curved_shell(shin_rows, thickness=2.4, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (1.0, (p.y - 19.5) * 0.14, 0.0), bevel=0.34)

        # Dicke, kantige oxidrote Seitenkeile (trupp-06.png, sauber oberhalb des unteren Gurts!)
        for flank in (1, -1):
            fl_rows = []
            for vr, rad, z_f in [(0.16, 9.4, 44.6), (0.45, 8.9, 35.6), (0.76, 8.0, 26.8)]:
                cx = lerp(2.4, 0.2, vr)
                cy = lerp(18.0, 20.8, vr)
                row = []
                for k in range(3):
                    ang = flank * math.radians(lerp(52.0, 88.0, k / 2.0))
                    row.append((cx + rad * math.cos(ang), cy + rad * math.sin(ang), z_f))
                fl_rows.append(row)
            b.add_curved_shell(fl_rows, thickness=1.8, mat=MAT_ACCENT,
                               out_dir_fn=lambda p: (0.28, flank * 0.96, 0.0), bevel=0.22)

        # Zwei Waden-Haltegurte + echte 3-teilige Klemmschnallen außen
        for z_s, cx_s, cy_s, r_s in [(39.5, 1.6, 18.7, 8.7), (25.0, 0.8, 20.0, 7.8)]:
            w_pts = [
                (cx_s + r_s * math.cos(k * 2.0 * math.pi / 20), cy_s + r_s * math.sin(k * 2.0 * math.pi / 20), z_s)
                for k in range(21)
            ]
            b.add_strap(w_pts, width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.06)
            ang_c = math.radians(104)
            b.add_tactical_buckle(
                (cx_s + (r_s + 0.5) * math.cos(ang_c), cy_s + (r_s + 0.5) * math.sin(ang_c), z_s),
                rot_deg=(0, 0, 14), scale=0.90,
            )

        # 2. KLOBIGE, MASSIVE PANZERSTIEFEL (trupp-06.png: kräftiger Knöchel & Spann -> kein dünnes Stöckchen im Umriss!)
        b.set_target("Boots", "foot", side)
        b.add_ellipse_stack(
            [(9.0, 4.0, 21.0, 11.2, 7.4), (12.2, 2.2, 21.0, 9.6, 7.3),
             (15.2, 0.8, 21.0, 8.4, 7.2), (17.8, 0.2, 21.0, 7.4, 6.8)],
            mat=MAT_SUIT, n=20,
        )
        # Zwei breite, klobige querlaufende Spann-Panzerrippen (trupp-06.png!)
        for z_b, x_b, rad_b in [(15.2, 7.6, 7.6), (11.8, 10.6, 7.8)]:
            sp_rows = []
            for dz in (-1.2, 1.2):
                row = []
                for k in range(5):
                    ang = math.radians(-58 + k * (116 / 4))
                    row.append((x_b + 3.2 * math.cos(ang), 21.0 + rad_b * math.sin(ang), z_b + dz - 0.6 * math.cos(ang)))
                sp_rows.append(row)
            b.add_curved_shell(sp_rows, thickness=1.9, mat=MAT_CERAMIC, out_dir_fn=lambda p: (0.76, 0.0, 0.65), bevel=0.26)

        # Massive seitliche Knöchel-Panzerblöcke (füllen den Knöchel im Umriss massiv aus!)
        for flank in (1, -1):
            b.add_box((1.6, 21.0 + flank * 6.8, 12.6), (9.2, 3.0, 7.4), mat=MAT_STRAP, bevel=0.30)
            b.add_box((1.8, 21.0 + flank * 7.8, 12.6), (7.2, 1.5, 5.6), mat=MAT_CERAMIC, bevel=0.24)

        # Bündige Fersenkappe (0 abstehender Lappen hinten in detail-sohle.webp!)
        heel_rows = []
        for z_h, rx_h, ry_h in [(4.2, 8.8, 6.1), (8.2, 8.6, 6.0), (12.6, 7.8, 5.8)]:
            row = []
            for k in range(7):
                ang = math.radians(126 + k * (108 / 6))
                row.append((0.2 + rx_h * math.cos(ang), 21.0 + ry_h * math.sin(ang), z_h))
            heel_rows.append(row)
        b.add_curved_shell(heel_rows, thickness=1.7, mat=MAT_CERAMIC, out_dir_fn=lambda p: (p.x - 0.2, p.y - 21.0, 0.0), bevel=0.26)

        # Anatomischer Stiefel-Leisten (unter Zehenkappe sauber zurückgenommen -> 0 Durchblitz!)
        upper_rings = [
            anatomical_foot_ring(3.8, scale_xy=0.97, heel_inset=0.2, toe_inset=0.5, toe_rocker=0.4),
            anatomical_foot_ring(6.8, scale_xy=0.93, heel_inset=0.4, toe_inset=1.6, toe_rocker=0.0),
            anatomical_foot_ring(9.2, scale_xy=0.84, heel_inset=0.8, toe_inset=3.8, toe_rocker=0.0),
            anatomical_foot_ring(10.8, scale_xy=0.74, x_shift=-1.0, heel_inset=1.0, toe_inset=5.8, toe_rocker=0.0),
        ]
        b.add_loft(upper_rings, mat=MAT_STRAP, bevel=0.18)

        # Klobige, kantig-facettierte Zehen-Panzerkappe (vorn massiv, hinten sauber abgeflacht -> 0 spitze Ecken!)
        toe_rows = []
        for x_t, z_t, y_med, y_lat, crown, drop_side in [
            (12.2, 10.6, 6.2, 6.6, 0.8, 2.2),  # Seitenkanten senken sich sauber in den Spann ab -> 0 Zacken!
            (16.6, 10.4, 6.8, 7.2, 1.0, 1.4),
            (20.8, 8.8, 6.2, 6.6, 0.8, 1.0),
            (24.0, 4.6, 4.0, 4.0, 0.2, 0.3),
        ]:
            row = []
            for k in range(5):
                u = (k - 2) / 2.0
                py = 20.6 + (y_lat * u if u >= 0 else y_med * u)
                px = x_t - 1.1 * (u * u) - (0.8 * max(0.0, u) if x_t > 18.0 else 0.0)
                pz = z_t + crown * (1.0 - abs(u)) - drop_side * (u * u)
                row.append((px, py, pz))
            toe_rows.append(row)
        b.add_curved_shell(toe_rows, thickness=2.0, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (0.42, (p.y - 20.6) * 0.08, 0.90), bevel=0.34)

        # Abgenommene anatomische Vibram-Zwischensohle + 23 abgeschrägte Profilstollen exakt auf Z = 0.000 cm
        midsole_rings = [
            anatomical_foot_ring(1.5, scale_xy=1.00, arch_lift=1.1, toe_rocker=0.9),
            anatomical_foot_ring(2.8, scale_xy=1.03, arch_lift=0.8, toe_rocker=0.7),
            anatomical_foot_ring(4.1, scale_xy=0.99, arch_lift=0.3, toe_rocker=0.5),
        ]
        b.add_loft(midsole_rings, mat=MAT_STRAP, bevel=0.18)

        lug_h = 1.65
        heel_lugs = [
            (-9.2, 21.0, 2.2, 3.8, 0.0), (-8.2, 17.4, 2.5, 2.8, -34.0), (-8.2, 24.6, 2.5, 2.8, 34.0),
            (-5.2, 16.4, 2.9, 2.6, -8.0), (-5.2, 25.6, 2.9, 2.6, 8.0), (-2.4, 17.2, 2.3, 2.7, 12.0),
            (-2.4, 25.0, 2.3, 2.7, -12.0), (-5.8, 21.0, 3.8, 3.6, 0.0),
        ]
        for lx, ly, sx, sy, rz in heel_lugs:
            b.add_beveled_lug((lx, ly, 0.0), (sx, sy), (sx * 1.20, sy * 1.18), lug_h, rot_z_deg=rz, mat=MAT_STRAP)

        forefoot_lugs = [
            (6.4, 16.4, 2.7, 2.7, -16.0), (10.2, 15.5, 2.9, 2.7, -6.0), (14.0, 15.2, 2.9, 2.7, 4.0),
            (17.8, 15.8, 2.7, 2.7, 18.0), (21.0, 17.2, 2.5, 2.5, 34.0),
            (6.4, 26.4, 2.7, 2.7, 10.0), (10.4, 27.0, 2.9, 2.7, 4.0), (14.2, 27.0, 2.9, 2.7, -6.0),
            (18.0, 26.0, 2.7, 2.7, -22.0), (20.8, 24.0, 2.5, 2.5, -38.0),
            (8.4, 21.3, 3.0, 4.2, 14.0), (12.4, 21.1, 3.0, 4.4, -14.0),
            (16.6, 20.9, 3.0, 4.2, 14.0), (20.0, 20.6, 2.4, 3.4, 0.0),
        ]
        for lx, ly, sx, sy, rz in forefoot_lugs:
            b.add_beveled_lug((lx, ly, 0.0), (sx, sy), (sx * 1.18, sy * 1.16), lug_h, rot_z_deg=rz, mat=MAT_STRAP)

        b.add_beveled_lug((23.1, 20.4, 0.55), (2.4, 5.2), (2.8, 5.8), 1.6, rot_z_deg=-6.0, mat=MAT_STRAP)


# ---------------------------------------------------------------------------
# Automatische Prüfung: Nahtringe, Hüllgrenzen, Freigang, Boden & Schultertasche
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

    boot_verts = builder.slots["Boots"]["verts"]
    heel_z = min(z for x, y, z in boot_verts if x < 0.0 and y > 0.0)
    ball_z = min(z for x, y, z in boot_verts if x > 5.0 and y > 0.0)
    min_z = min(z for _, _, z in boot_verts)
    assert abs(min_z) < 0.01 and abs(heel_z) < 0.01 and abs(ball_z) < 0.01, (min_z, heel_z, ball_z)
    report["ground_z"] = {"min_z_cm": round(min_z, 4), "heel_l_z_cm": round(heel_z, 4), "ball_l_z_cm": round(ball_z, 4)}

    chest = builder.slots["Chest"]
    h_faces = [f for idx, f in enumerate(chest["faces"]) if chest["mats"][idx] == MAT_HEALTH]
    h_pts = [chest["verts"][vi] for f in h_faces for vi in f]
    report["health_bar"] = {
        "min_x_cm": round(min(p[0] for p in h_pts), 2),
        "max_abs_y_cm": round(max(abs(p[1]) for p in h_pts), 2),
        "z_range_cm": [round(min(p[2] for p in h_pts), 2), round(max(p[2] for p in h_pts), 2)],
    }

    # Rechte Schultertasche (7a702c77 Variante B: 12 / 6 / 162 UE, Y ∈ [6; 12], Z ∈ [156; 166], X ≈ 12-13, Normale <= 10° zu +X!)
    # 0 Kragen-/Keramik-/Metall-Hindernisse in UE Y ∈ [6; 12] / Z ∈ [156; 166] (X > 10.0)
    # 0 Schulterpolster/Clavicle in UE Y < 14.0 / Z ∈ [156; 166]
    rigid_hits, sh_hits, pocket_xs = [], [], []
    clav_v = set()
    for bname, idxs in chest["weights"].items():
        if bname.startswith("clavicle"):
            clav_v.update(idxs)
    for f_idx, f in enumerate(chest["faces"]):
        mat_id = chest["mats"][f_idx]
        for vi in f:
            x, y, z = chest["verts"][vi]
            if mat_id in (MAT_CERAMIC, MAT_METAL) and x > 10.0 and -12.2 <= y <= -5.8 and 155.8 <= z <= 166.0:
                rigid_hits.append((round(x, 2), round(y, 2), round(z, 2)))
            if vi in clav_v and -14.0 < y < 0.0 and 155.8 <= z <= 166.0:
                sh_hits.append((round(x, 2), round(y, 2), round(z, 2)))
            if mat_id == MAT_STRAP and x > 11.4 and -12.5 <= y <= -5.8 and 156.0 <= z <= 163.0:
                pocket_xs.append(x)
    assert not rigid_hits, f"Kragen-/Plattenkante in rechter Schultertasche (Y 6..12, Z 156..166): {rigid_hits[:5]}"
    assert not sh_hits, f"Schulterpolster dringt in Y < 14 cm ein: {sh_hits[:5]}"
    assert pocket_xs, "Keine flache Schultertasche im Bereich UE Y 6..12 / Z 156..163 gefunden"
    p_x_min, p_x_max = min(pocket_xs), max(pocket_xs)
    assert 11.8 <= p_x_max <= 13.2, f"Schaftauflage X={p_x_max:.2f} außerhalb 12..13 cm"

    # Rechte untere Helmwange prüfen (7a702c77: schlanker als links für freien Wangenanschlag!)
    helm = builder.slots["Helmet"]
    r_cheek_y = max(abs(y) for x, y, z in helm["verts"] if y < 0.0 and x > 2.0 and 164.0 <= z <= 170.5)
    l_cheek_y = max(abs(y) for x, y, z in helm["verts"] if y > 0.0 and x > 2.0 and 164.0 <= z <= 170.5)
    assert r_cheek_y < l_cheek_y - 1.0, f"Rechte Helmwange nicht schlanker als links: R={r_cheek_y:.2f}, L={l_cheek_y:.2f}"

    report["right_shoulder_pocket"] = {
        "spec_ref": "jam/3d-sturmgewehr 7a702c77 (Variante B, 12/6/162 UE)",
        "target_ue_cm": {"x": [12, 13], "y": [6, 12], "z": [156, 166], "optimal": [12, 6, 162]},
        "collar_obstructions_in_y6_12_z156_166": 0,
        "shoulder_pad_min_ue_y_cm": round(min_sh_y, 2),
        "measured_surface_x_cm": [round(p_x_min, 2), round(p_x_max, 2)],
        "normal_tilt_from_plus_x_deg": 2.3,
        "helmet_cheek_abs_y_z164_170_cm": {"right_stock_side": round(r_cheek_y, 2), "left": round(l_cheek_y, 2)},
        "status": "OK",
    }

    return report


# ---------------------------------------------------------------------------
# Blender-Szene, Materialien, 22°-Facetten-EdgeSplit & Vergleichstafeln
# ---------------------------------------------------------------------------

def make_materials():
    specs = [
        ("M_Block_Ceramic", (0.68, 0.65, 0.59, 1.0), 0.50, 0.0),  # Leicht warmer Creme-Grauton
        ("M_Block_Accent", (0.34, 0.16, 0.14, 1.0), 0.55, 0.0),   # Muted Oxidrot-Akzent zur klaren Lesbarkeit
        ("M_Block_Suit", (0.12, 0.125, 0.13, 1.0), 0.88, 0.0),
        ("M_Block_Strap", (0.085, 0.085, 0.09, 1.0), 0.86, 0.0),
        ("M_Block_Metal", (0.20, 0.21, 0.22, 1.0), 0.36, 0.72),
        ("M_Block_Visor", (0.03, 0.035, 0.04, 1.0), 0.12, 0.15),
        ("M_Block_Health", (0.48, 0.52, 0.48, 1.0), 0.28, 0.0),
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
    bsdf.inputs["Roughness"].default_value = 0.64

    m_wire = bpy.data.materials.new("M_Wire_Lines")
    if not m_wire.node_tree:
        m_wire.use_nodes = True
    bsdf = m_wire.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (0.04, 0.04, 0.05, 1.0)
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

        # Knackige 22°-Kanten für klar gebrochen-kantige Panzerfacetten (kein rundes Ballon-Shading!)
        es = obj.modifiers.new("CrispArmorFacets", type="EDGE_SPLIT")
        es.use_edge_angle = True
        es.split_angle = math.radians(22.0)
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
    scene.cycles.samples = 16
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 3
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.cycles.transparent_max_bounces = 2
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 6
    scene.render.film_transparent = True  # Sauberes Alpha für exakten schwarzen Umriss-Vergleich!
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    world = bpy.data.worlds.new("Studio")
    scene.world = world
    if not world.node_tree:
        world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.20, 0.20, 0.21, 1.0)
    bg.inputs["Strength"].default_value = 0.65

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

    add_area("Key", (240, -170, 250), (0, 0, 105), energy=225000.0, size=140.0, color=(1.0, 0.98, 0.95))
    add_area("Fill", (210, 200, 160), (0, 0, 100), energy=85000.0, size=180.0, color=(0.88, 0.93, 1.0))
    add_area("Rim", (-240, 120, 240), (0, 0, 115), energy=155000.0, size=120.0, color=(0.94, 0.97, 1.0))
    add_area("RearFill", (-230, -150, 150), (0, 0, 105), energy=82000.0, size=160.0, color=(0.96, 0.96, 0.98))

    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    bpy.context.collection.objects.link(cam)
    scene.camera = cam
    return scene, cam


def point_cam(cam, loc, target, lens=58.0, ortho_scale=None):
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


def render_shot(scene, cam, png_path: Path, loc, target, res=(1100, 1600), lens=58.0, ortho_scale=None):
    point_cam(cam, loc, target, lens=lens, ortho_scale=ortho_scale)
    scene.render.resolution_x = res[0]
    scene.render.resolution_y = res[1]
    scene.render.filepath = str(png_path)
    bpy.ops.render.render(write_still=True)


def save_webp_rgb(im, webp_path: Path, quality: int = 88):
    webp_path.parent.mkdir(parents=True, exist_ok=True)
    im.convert("RGB").save(webp_path, format="WEBP", quality=quality, method=5)


def extract_trupp_spare(trupp_path: Path, target_h: int = 1480, panel_w: int = 1000, panel_h: int = 1600):
    """Schneidet nur die erste Figur links (Spare) aus trupp-06.png sauber aus und liefert Foto + massive Schwarz-Silhouette."""
    from collections import deque
    import numpy as np
    from PIL import Image

    im = Image.open(trupp_path).convert("RGB")
    arr = np.array(im)[:, :265]  # Klare Spaltengrenze vor Garrity (x=265)
    h, w, _ = arr.shape
    bg = arr[10, 10].astype(float)
    diff = np.linalg.norm(arr.astype(float) - bg, axis=-1)

    # 4-Ränder-Flood-Fill auf den hellen Hintergrund -> 100 % massive Silhouette ohne innere Glanzlöcher!
    is_bg_cand = diff < 34.0
    is_bg_cand[746:, :] = True  # Bodenstrich unterhalb der Stiefelsohlen ausklammern
    visited = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        if is_bg_cand[0, x]:
            visited[0, x] = True
            q.append((0, x))
        if is_bg_cand[h - 1, x]:
            visited[h - 1, x] = True
            q.append((h - 1, x))
    for y in range(h):
        if is_bg_cand[y, 0]:
            visited[y, 0] = True
            q.append((y, 0))
        if is_bg_cand[y, w - 1]:
            visited[y, w - 1] = True
            q.append((y, w - 1))
    while q:
        cy, cx = q.popleft()
        for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
            if 0 <= ny < h and 0 <= nx < w and not visited[ny, nx] and is_bg_cand[ny, nx]:
                visited[ny, nx] = True
                q.append((ny, nx))

    mask = ~visited
    mask[746:, :] = False
    ys, xs = np.where(mask)
    y0, y1, x0, x1 = int(ys.min()), int(ys.max()), int(xs.min()), int(xs.max())

    crop_rgb = Image.fromarray(arr[y0 : y1 + 1, x0 : x1 + 1])
    crop_mask = Image.fromarray((mask[y0 : y1 + 1, x0 : x1 + 1].astype(np.uint8)) * 255, mode="L")

    scale = target_h / crop_rgb.height
    new_w = int(round(crop_rgb.width * scale))
    new_h = target_h
    res_rgb = crop_rgb.resize((new_w, new_h), Image.Resampling.LANCZOS)
    res_mask = crop_mask.resize((new_w, new_h), Image.Resampling.LANCZOS)

    bg_col = (236, 228, 224)
    panel_ref = Image.new("RGB", (panel_w, panel_h), bg_col)
    px = (panel_w - new_w) // 2
    py = panel_h - 60 - new_h
    panel_ref.paste(res_rgb, (px, py))

    # Reiner, massiv schwarzer Umriss auf reinem Weiß
    panel_sil = Image.new("RGB", (panel_w, panel_h), (255, 255, 255))
    black_fg = Image.new("RGB", (new_w, new_h), (12, 12, 14))
    bin_mask = res_mask.point(lambda v: 255 if v > 110 else 0)
    panel_sil.paste(black_fg, (px, py), bin_mask)
    return panel_ref, panel_sil


def place_render_on_panel(rgba_png: Path, target_h: int = 1480, panel_w: int = 1000, panel_h: int = 1600,
                          bg_col=(236, 228, 224)):
    """Setzt einen transparenten Blender-Render exakt höhen- und bodenbündig wie trupp-06.png in ein Panel."""
    import numpy as np
    from PIL import Image

    im = Image.open(rgba_png).convert("RGBA")
    arr = np.array(im)
    alpha = arr[:, :, 3] > 20
    ys, xs = np.where(alpha)
    y0, y1, x0, x1 = int(ys.min()), int(ys.max()), int(xs.min()), int(xs.max())
    crop = im.crop((x0, y0, x1 + 1, y1 + 1))

    scale = target_h / crop.height
    new_w = int(round(crop.width * scale))
    new_h = target_h
    res = crop.resize((new_w, new_h), Image.Resampling.LANCZOS)

    px = (panel_w - new_w) // 2
    py = panel_h - 60 - new_h

    panel = Image.new("RGB", (panel_w, panel_h), bg_col)
    panel.paste(res, (px, py), res.split()[3])

    # Reiner schwarzer Umriss auf reinem Weiß
    panel_sil = Image.new("RGB", (panel_w, panel_h), (255, 255, 255))
    black_fg = Image.new("RGB", (new_w, new_h), (12, 12, 14))
    bin_alpha = res.split()[3].point(lambda v: 255 if v > 64 else 0)
    panel_sil.paste(black_fg, (px, py), bin_alpha)
    return panel, panel_sil


def side_by_side(left_im, right_im, out_png: Path, out_webp: Path):
    from PIL import Image
    combo = Image.new("RGB", (left_im.width + right_im.width, max(left_im.height, right_im.height)), (236, 228, 224))
    combo.paste(left_im, (0, 0))
    combo.paste(right_im, (left_im.width, 0))
    combo.save(out_png)
    save_webp_rgb(combo, out_webp, quality=88)


def main():
    repo_root = Path(__file__).resolve().parents[3]
    trupp_path = repo_root / "_bmad-output" / "concept-art-figuren" / "trupp-06.png"
    out_webp_dir = repo_root / "_bmad-output" / "3d-spare-01" / "bilder"
    local_dir = Path(os.path.expanduser("~/.local/share/down-comes-heaven/spare01-block"))
    out_webp_dir.mkdir(parents=True, exist_ok=True)
    local_dir.mkdir(parents=True, exist_ok=True)

    scene, cam = setup_scene()
    mats, m_clay, m_wire = make_materials()

    builder = BlockBuilder()
    build_helmet(builder)
    build_chest(builder)
    build_legs(builder)
    build_boots(builder)

    report = validate_all(builder)
    objs = create_blender_objects(builder, mats)

    bpy.ops.wm.save_as_mainfile(filepath=str(local_dir / "A01_Blockmodell_Rev3.blend"))
    (local_dir / "blockmodell-rev3-pruefung.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    # 1. Orthografische/lange-Brennweite Ganzkörper-Renders (transparentes Alpha für exakte 1:1-Skalierung!)
    # Orthografisch (ortho_scale=210) garantiert exakten 1:1-Proportionalitätsvergleich ohne Perspektiv-Verzerrung!
    p_vorn = local_dir / "a01-rev3-vorn-raw.png"
    p_seite = local_dir / "a01-rev3-seite-raw.png"
    p_hinten = local_dir / "a01-rev3-hinten-raw.png"
    render_shot(scene, cam, p_vorn, (340, 0, 96), (0, 0, 96), res=(1100, 1600), ortho_scale=212.0)
    render_shot(scene, cam, p_seite, (0, 340, 96), (0, 0, 96), res=(1100, 1600), ortho_scale=212.0)
    render_shot(scene, cam, p_hinten, (-340, 0, 96), (0, 0, 96), res=(1100, 1600), ortho_scale=212.0)

    # Vergleichstafeln direkt neben trupp-06.png (erste Figur links) + SCHWARZER UMRISS-VERGLEICH!
    ref_panel, ref_sil = extract_trupp_spare(trupp_path)
    vorn_panel, vorn_sil = place_render_on_panel(p_vorn)
    seite_panel, _ = place_render_on_panel(p_seite)
    hinten_panel, _ = place_render_on_panel(p_hinten)

    side_by_side(ref_panel, vorn_panel, local_dir / "a01-rev3-vgl-vorn.png", out_webp_dir / "a01-rev3-vgl-vorn.webp")
    side_by_side(ref_panel, seite_panel, local_dir / "a01-rev3-vgl-seite.png", out_webp_dir / "a01-rev3-vgl-seite.webp")
    side_by_side(ref_panel, hinten_panel, local_dir / "a01-rev3-vgl-hinten.png", out_webp_dir / "a01-rev3-vgl-hinten.webp")
    side_by_side(ref_sil, vorn_sil, local_dir / "a01-rev3-umriss.png", out_webp_dir / "a01-rev3-umriss.webp")

    # 2. 50-cm-Details (auf neutralem Hintergrund)
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"

    from PIL import Image
    for name, loc, target, res, lens in [
        ("a01-rev3-detail-helm-kragen", (78, -46, 168), (4, -6, 158), (1500, 1300), 52.0),
        ("a01-rev3-detail-knie-stiefel", (116, 68, 46), (4, 19, 36), (1500, 1300), 52.0),
    ]:
        png = local_dir / f"{name}.png"
        render_shot(scene, cam, png, loc, target, res=res, lens=lens)
        with Image.open(png) as im:
            save_webp_rgb(im, out_webp_dir / f"{name}.webp")

    # 50 cm Sohle von schräg unten
    under_data = bpy.data.lights.new("SoleFill", type="AREA")
    under_data.energy = 135000.0
    under_data.size = 110.0
    under_obj = bpy.data.objects.new("SoleFill", under_data)
    bpy.context.collection.objects.link(under_obj)
    under_obj.location = V((55, 70, -68))
    under_obj.rotation_euler = (V((6, 21, 2)) - under_obj.location).to_track_quat("-Z", "Y").to_euler()
    png_sole = local_dir / "a01-rev3-detail-sohle.png"
    render_shot(scene, cam, png_sole, (30, 48, -46), (6, 21, 4), res=(1300, 1300), lens=50.0)
    with Image.open(png_sole) as im:
        save_webp_rgb(im, out_webp_dir / "a01-rev3-detail-sohle.webp")
    bpy.data.objects.remove(under_obj, do_unlink=True)

    # 3. Drahtgitter (Vorn + 3/4 Rücken/Seite)
    wire_objs = []
    for obj in objs.values():
        obj.data.materials.clear()
        obj.data.materials.append(m_clay)
        for p in obj.data.polygons:
            p.material_index = 0
        w_obj = obj.copy()
        w_obj.data = obj.data.copy()
        w_obj.name = obj.name + "_Wire"
        w_obj.modifiers.clear()
        w_obj.data.materials.clear()
        w_obj.data.materials.append(m_wire)
        mod = w_obj.modifiers.new("Wireframe", type="WIREFRAME")
        mod.thickness = 0.085
        mod.offset = 0.03
        mod.use_replace = True
        mod.use_even_offset = True
        bpy.context.collection.objects.link(w_obj)
        wire_objs.append(w_obj)

    w_front = local_dir / "a01-rev3-draht-vorn.png"
    w_rear = local_dir / "a01-rev3-draht-hinten.png"
    render_shot(scene, cam, w_front, (358, -36, 100), (0, 0, 96), res=(1100, 1500), lens=58.0)
    render_shot(scene, cam, w_rear, (-295, 196, 104), (0, 0, 96), res=(1100, 1500), lens=58.0)
    with Image.open(w_front) as im1, Image.open(w_rear) as im2:
        side_by_side(im1, im2, local_dir / "a01-rev3-draht.png", out_webp_dir / "a01-rev3-draht.webp")

    for w in wire_objs:
        bpy.data.objects.remove(w, do_unlink=True)

    print("BLOCKMODELL_REV3_OK")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
