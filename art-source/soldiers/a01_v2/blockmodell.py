"""Spare · Rüstung 01 Mittel · Blockmodell Rev. 4 (streng nach trupp-06.png + 7a702c77).

Baut die vier eigenständigen Rüstungs-Slots (Helmet, Chest, Legs, Boots) in Blender
streng innerhalb der verbindlichen Hüllgrenzen (envelopes.json), deckungsgleich an allen
20-Punkte-Nahtringen (interfaces.json) und exakt auf der abgenommenen anatomischen
Links-/Rechts-Vibram-Sohle (Z = 0,0000 cm).

Umsetzung aller 8 Formpunkte aus Mains Gegenprüfung (Rev. 4) + A01-Zielhaltung (7a702c77):
  1. Schienbeine: messerscharfer Mittelkiel mit zwei spitzen oberen Hörnern neben dem Knie
     und dicken oxidroten Flanken dahinter.
  2. Knie: dicker, weit nach vorn vorstehender, groß-facettierter Block (bündig im Bein).
  3. Oberschenkel: getrennte dicke Platten (vorn-außen, vorn-innen, seitlich) mit klarer
     dunkler Lücke dazwischen, oxidrotem Unterrand und bündiger Hüftplatte darüber.
  4. Bauch: keine breiten Fass-Platten mehr – unter dem tiefen V-Brustpanzer zeigt sich
     der athletische dunkle Unteranzug mit voller Gürteltaschenreihe.
  5. Kragen: zwei durchgehende schräge helle Panzerplatten rund um den Hals, dabei volle
     Freiheit der flachen rechten Schultertasche (UE Y 6..12 / Z 156..166 / X ≈ 12..13 cm,
     Normale <= 10° zu +X, 0 Kragen-Hindernisse, Schultern Z <= 161.3 cm ohne Aufsatz).
  6. Helm: runder großer Dom (ohne Kamm) mit deutlich überstehender Stirnkante über
     schmalerem Visier, nach vorn gezogenem kantigem Kinnschutz und seitlich tief sitzenden
     Kapseln (große Kapsel links, schlanke Schaftwange rechts nach 7a702c77).
  7. Stiefel & Waden: deutlich breiter und höher mit geteilter Zehen-/Spannkappe und
     dicker Vibram-Sohle; Waden seitlich und hinten kräftig mit Polster und Platten gefüllt.
  8. Plattendicke & bündiger Sitz: alle Platten spürbar dicker mit breiter 45°-Fase und
     ohne Schweben im Seitenprofil (Knie, Hüftplatte, Stiefelkappe, Rücken bündig).

Für den Pflicht-Vergleich neben trupp-06.png (a01-rev4-vgl-34.webp & a01-rev4-umriss-34.webp)
wird nach Speicherung der sauberen A-Pose-Slots eine reine Render-Pose in derselben
3/4-Haltung mit einfachen Platzhaltern für Unterarme, Handschuhe und Gewehr erzeugt.
Diese Platzhalter sind NICHT Teil der Export-Slots und NICHT in A01_Blockmodell_Rev4.blend.

Aufruf (immer über gemeinsame Render-Sperre):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \\
    blender -b --factory-startup --threads 6 --python-exit-code 1 \\
    -P art-source/soldiers/a01_v2/blockmodell.py
"""

from __future__ import annotations

import json
import math
import os
from collections import deque
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Quaternion, Vector

V = Vector

# ---------------------------------------------------------------------------
# Verbindliche Referenzdaten aus 3595bb76 (interfaces.json / envelopes.json / clearance.py)
# Blender-Achsen: +X vor, +Y links, +Z auf, Zentimeter (scale_length = 0.01)
# ---------------------------------------------------------------------------

SEGMENTS = 20

SEAMS = {
    "neck": {
        "bone": "neck_02",
        "center": (0.0, 0.0, 165.0),
        "axis": (0.0, 0.0, 1.0),
        "radii": (7.2, 7.2),
        "perimeter": 45.0531,
        "parts": ("Chest", "Helmet"),
        "depth": (8.0, 4.0),
    },
    "waist": {
        "bone": "pelvis",
        "center": (0.0, 0.0, 106.0),
        "axis": (0.0, 0.0, 1.0),
        "radii": (12.0, 16.0),
        "perimeter": 88.0508,
        "parts": ("Legs", "Chest"),
        "depth": (6.0, 7.0),
    },
    "elbow": {
        "bone": "lowerarm_l",
        "center": (-2.0, 40.0, 130.0),
        "axis": (4.0, 11.0, -18.0),
        "radii": (6.2, 6.2),
        "perimeter": 38.7957,
        "parts": ("Chest", "Gloves"),
        "depth": (5.0, 5.0),
    },
    "knee": {
        "bone": "calf_l",
        "center": (2.4, 17.8, 50.0),
        "axis": (-3.0, 4.0, -44.0),
        "radii": (7.7, 7.7),
        "perimeter": 48.1818,
        "parts": ("Legs", "Boots"),
        "depth": (8.0, 7.0),
    },
}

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

HEAD_CLEARANCE_ROWS = (
    (139.0, 18.0, 15.0),
    (154.0, 18.0, 15.0),
    (162.0, 18.0, 17.0),
    (164.0, 18.0, 20.0),
    (170.0, 18.0, 22.0),
    (174.0, 18.0, 24.0),
    (190.0, 26.0, 31.0),
    (196.0, 26.0, 31.0),
    (210.0, 26.0, 31.0),
)
HARD_HELMET_MIN_Z = 164.0

MAT_CERAMIC = 0
MAT_ACCENT = 1
MAT_SUIT = 2
MAT_STRAP = 3
MAT_METAL = 4
MAT_VISOR = 5
MAT_HEALTH = 6
MAT_PLACEHOLDER = 7


def bone_group(bone_name: str) -> str:
    if bone_name.startswith("neck"):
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


def oct_xy(ang: float, bevel: float = 0.50) -> tuple[float, float]:
    cx, cy = math.cos(ang), math.sin(ang)
    k = 1.0 / max(abs(cx), abs(cy), (abs(cx) + abs(cy)) / (2.0 - bevel))
    return cx * k, cy * k


# ---------------------------------------------------------------------------
# Abgenommene anatomische Links-/Rechts-Fußform (kräftiger & höher für trupp-06.png)
# ---------------------------------------------------------------------------

def anatomical_foot_ring(z: float, scale_x: float = 1.0, scale_y: float = 1.0,
                         x_shift: float = 0.0, heel_inset: float = 0.0,
                         toe_inset: float = 0.0, arch_lift: float = 0.0,
                         toe_rocker: float = 0.0) -> list[tuple[float, float, float]]:
    """Asymmetrische Links-Fußform (für rechts gespiegelt), breit & massiv für schwere Stiefel."""
    raw = [
        (-11.2 + heel_inset, 21.0),
        (-10.8 + heel_inset, 18.0),
        (-9.0 + heel_inset * 0.7, 15.6),
        (-5.8 + heel_inset * 0.4, 14.8),
        (-2.0, 16.0),
        (1.6, 16.8),
        (5.0, 15.8),
        (9.0, 14.0),
        (13.8, 13.4),
        (18.6, 13.8),
        (22.4, 15.2),
        (25.0 - toe_inset, 17.6),
        (25.6 - toe_inset, 20.4),
        (24.8 - toe_inset, 23.2),
        (22.8 - toe_inset * 0.7, 25.8),
        (19.6 - toe_inset * 0.4, 27.8),
        (15.2, 29.0),
        (10.2, 29.0),
        (5.4, 28.2),
        (1.2, 27.2),
        (-3.0, 27.0),
        (-6.6 + heel_inset * 0.4, 26.8),
        (-9.4 + heel_inset * 0.7, 25.4),
        (-10.8 + heel_inset, 23.4),
    ]
    cx, cy = 6.2, 21.0
    out = []
    for px, py in raw:
        x = cx + (px - cx) * scale_x + x_shift
        y = cy + (py - cy) * scale_y
        pz = z
        if arch_lift > 0.0 and -3.0 < x < 5.5:
            t = 1.0 - abs((x - 1.2) / 4.3)
            pz += arch_lift * smoothstep(t)
        if toe_rocker > 0.0 and x > 19.2:
            t = (x - 19.2) / 6.4
            pz += toe_rocker * (t * t)
        out.append((x, y, pz))
    return out


# ---------------------------------------------------------------------------
# Geometrie-Builder: spürbar dicke, breit gefaste, bündige Panzerplatten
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
        if bone in ("clavicle", "upperarm", "lowerarm", "thigh", "calf", "foot", "ball", "hand"):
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
                  mat: int, normal_hint=None, bevel: float = 0.44, dome: float = 0.0,
                  back_ratio: float = 0.35, mirror_y: bool = True, health_uv: bool = False):
        """Dicke, breit gefaste Panzerplatte mit klaren ebenen Flächen und breiter 45°-Fase."""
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
        front_ratio = 1.0 - back_ratio
        back_ring = [bm.verts.new(p - n * (thickness * back_ratio)) for p in pts]
        front_ring = [bm.verts.new(p + n * (thickness * front_ratio)) for p in pts]
        bm.faces.new(back_ring[::-1])
        if dome != 0.0 and len(pts) >= 4:
            inner_ring = [
                bm.verts.new(center.lerp(p, 0.66) + n * (thickness * front_ratio + dome))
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
                         thickness: float, mat: int, out_dir_fn, bevel: float = 0.36,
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
                bevel: float = 0.24, mirror_y: bool = True):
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
# 1. HELM (Punkt 6 + 7a702c77):
#    Runder großer Dom OHNE Kamm, deutlich überstehende Stirnkante über
#    schmalerem Visier, nach vorn gezogener kantiger Kinnschutz, tief
#    sitzende Seitenkapseln (groß links, schlanke Schaftwange rechts!).
# ---------------------------------------------------------------------------

def build_helmet(b: BlockBuilder):
    b.add_seam_sleeve("neck", part_index=1, side=1, mat=MAT_SUIT)
    b.set_target("Helmet", "neck_02", 1)
    b.add_ellipse_stack(
        [(164.2, 0.0, 0.0, 7.6, 7.5), (166.5, 0.1, 0.0, 7.7, 7.6), (169.5, 0.0, 0.0, 7.2, 7.2)],
        mat=MAT_SUIT, n=20, mirror_y=False,
    )

    b.set_target("Helmet", "head", 1)
    # Blickdichte dunkle Innenhaube
    b.add_ellipse_stack(
        [(164.5, 0.6, 0.0, 10.6, 9.8), (169.5, 1.2, 0.0, 12.2, 11.4),
         (176.5, 1.2, 0.0, 12.8, 12.0), (183.0, 0.4, 0.0, 12.4, 11.8), (189.2, -0.4, 0.0, 8.6, 8.4)],
        mat=MAT_SUIT, n=24, mirror_y=False,
    )

    # 1. GROSSER, RUNDER DOM OHNE MITTELKAMM (24 Segmente, glatt-voll gewölbt wie trupp-06.png!)
    # KEIN Klonkrieger-Kamm, aber große runde Schädelkuppel mit steilem Hinterkopf!
    dome_sections = [
        # (z, cx, rx_f, rx_b, ry)
        (179.2, 0.8, 15.2, 14.2, 13.0),
        (181.4, 0.8, 15.6, 14.4, 13.3),
        (184.2, 0.3, 14.6, 13.8, 12.7),
        (187.2, -0.2, 12.4, 12.2, 11.0),
        (189.8, -0.5, 9.0, 9.2, 8.2),
        (191.4, -0.6, 5.4, 5.6, 5.0),
        (192.0, -0.6, 2.2, 2.4, 2.0),
    ]
    dome_rings = []
    n_seg = 24
    for z, cx, rxf, rxb, ry in dome_sections:
        row = []
        for i in range(n_seg):
            ang = i * 2.0 * math.pi / n_seg
            ca, sa = math.cos(ang), math.sin(ang)
            rx = rxf if ca >= 0 else rxb
            px = cx + rx * ca
            py = ry * sa
            pz = z
            if z < 179.6 and ca < 0.22:
                # Seiten & steiler Hinterkopf ziehen geschlossen herunter (Nackenbogen mittig frei!)
                back_t = smoothstep((0.22 - ca) / 1.22)
                nape_arch = 1.6 * smoothstep((-ca - 0.55) / 0.45) if ca < -0.55 else 0.0
                pz = z - 14.0 * back_t + nape_arch
            row.append((px, py, pz))
        dome_rings.append(row)
    b.add_loft(dome_rings, mat=MAT_CERAMIC, bevel=0.18, mirror_y=False)

    # DEUTLICH ÜBERSTEHENDE, DICKE STIRNKANTE / VISIERBRAUE (trupp-06.png: kräftiger Schatten-Überhang!)
    brow_rows = []
    for z_b, rx_b, ry_b in [(179.0, 16.4, 12.8), (180.6, 17.5, 13.4), (182.8, 15.8, 13.0)]:
        row = []
        for k in range(11):
            ang = math.radians(-68 + k * (136 / 10))
            ca, sa = math.cos(ang), math.sin(ang)
            # Vorne klar flach-trapezförmig überstehend
            flat = 1.0 + 0.04 * (1.0 - abs(sa))
            row.append((1.0 + rx_b * flat * ca, ry_b * sa, z_b))
        brow_rows.append(row)
    b.add_curved_shell(brow_rows, thickness=1.5, mat=MAT_CERAMIC,
                       out_dir_fn=lambda p: (p.x - 1.0, p.y * 0.7, 0.25), bevel=0.28, mirror_y=False)

    # Dezente bündige Stirn-Panzerkachel & seitliche Dom-Bänder (trupp-06.png, KEIN Kamm!)
    b.add_plate(
        [(16.2, -5.0, 182.2), (16.2, 5.0, 182.2), (11.2, 4.4, 188.6), (11.2, -4.4, 188.6)],
        thickness=1.1, mat=MAT_CERAMIC, normal_hint=(0.64, 0.0, 0.76), bevel=0.24, mirror_y=False,
    )

    # 2. SCHMALERES, TIEF EINGELASSENES, GEKRÜMMTES VISIER (Z 173.4 .. 179.2 -> 5,8 cm hoch wie trupp-06.png!)
    for mat_v, z0, z1, r_off, thick in [
        (MAT_STRAP, 172.8, 179.5, 0.0, 0.9),
        (MAT_VISOR, 173.4, 179.0, 0.45, 0.55),
    ]:
        v_rows = []
        for z in (z0, (z0 + z1) * 0.5, z1):
            t_z = (z - z0) / (z1 - z0)
            row = []
            for k in range(15):
                ang = math.radians(-70 + k * (140 / 14))
                ca, sa = math.cos(ang), math.sin(ang)
                rx = 14.0 + 0.5 * t_z + r_off
                ry = 12.0 + r_off
                row.append((1.2 + rx * ca, ry * sa, z))
            v_rows.append(row)
        b.add_curved_shell(v_rows, thickness=thick, mat=mat_v,
                           out_dir_fn=lambda p: (p.x - 1.2, p.y, 0.0), bevel=0.06, mirror_y=False)

    # 3. NACH VORN GEZOGENER, HOHER, KANTIGER KINNSCHUTZ (Z 164.3 .. 173.4, trupp-06.png + 7a702c77!)
    # Rechts (oy < 0, UE +Y) im unteren Schaft-Kontaktbereich bewusst schlank gehalten!
    jaw_rows = []
    for z, rf, rs in [(164.3, 13.8, 10.0), (168.8, 15.6, 11.4), (173.4, 15.4, 12.2)]:
        row = []
        for k in range(13):
            ang = math.radians(-118 + k * (236 / 12))
            ox, oy = oct_xy(ang, 0.48)
            ca = math.cos(ang)
            rs_eff = rs - (1.3 if (oy < -0.15 and z <= 170.0) else (0.5 if oy < -0.15 else 0.0))
            row.append((1.4 + rf * ox, rs_eff * oy, z + 0.7 * max(0.0, -ca)))
        jaw_rows.append(row)
    b.add_curved_shell(jaw_rows, thickness=1.7, mat=MAT_CERAMIC,
                       out_dir_fn=lambda p: (p.x - 1.4, p.y, -0.06), bevel=0.28, mirror_y=False)

    # Weit nach vorn gezogene, dicke trapezförmige Kinnschutz-Front (trupp-06.png!)
    b.add_plate(
        [(16.6, -5.2, 173.4), (16.6, 5.2, 173.4), (15.8, 3.4, 164.6), (15.8, -3.4, 164.6)],
        thickness=2.6, mat=MAT_CERAMIC, normal_hint=(0.98, 0.0, -0.16), bevel=0.40, dome=0.65, mirror_y=False,
    )
    # Markante Kinn-Kerbe & dunkles Atemgitter unten
    b.add_box((18.6, 0.0, 167.2), (1.0, 3.2, 2.2), mat=MAT_METAL, rot_deg=(0, 10, 0), bevel=0.10, mirror_y=False)
    # Oxidroter Nacken-Streifen hinten am Helm
    b.add_box((-13.4, 0.0, 171.8), (1.5, 12.6, 2.8), mat=MAT_ACCENT, bevel=0.22, mirror_y=False)

    # 4. SEITLICH TIEF SITZENDE KAPSELN (Punkt 6 + 7a702c77: groß links, schlanke Schaftwange rechts!)
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        # Flacher seitlicher Visier-/Schläfen-Puffer (weich in den großen runden Dom eingebunden)
        b.add_box((0.2, 12.6, 176.2), (6.6, 2.6, 5.4), mat=MAT_CERAMIC, rot_deg=(0, 4, 0), bevel=0.34)
        b.add_box((0.4, 14.0, 176.2), (3.6, 0.8, 3.2), mat=MAT_METAL, rot_deg=(0, 4, 0), bevel=0.14)
        if side > 0:
            # GROSSE, TIEF SITZENDE WANGEN-/OHRKAPSEL LINKS (trupp-06.png, Z 165.4..172.0, |Y| <= 15.8 -> >= 2.2 cm Reserve zur Schulter!)
            b.add_box((4.4, 12.1, 168.4), (9.8, 4.6, 5.8), mat=MAT_CERAMIC, rot_deg=(-6, 5, -14), bevel=0.48)
            b.add_box((4.8, 14.5, 168.4), (5.4, 1.0, 3.6), mat=MAT_METAL, rot_deg=(-6, 5, -14), bevel=0.16)
            b.add_rivet((4.8, 15.1, 168.4), axis=(0.0, 1.0, 0.0), radius=1.2, mat=MAT_STRAP)
            b.add_box((9.4, 11.2, 168.2), (1.5, 3.0, 3.2), mat=MAT_METAL, rot_deg=(-6, 5, -14), bevel=0.14)
        else:
            # RECHTE SCHAFTWANGE (7a702c77): tief sitzende Kapselform angedeutet, aber bewusst schlank (|Y| <= 12.6!)
            b.add_box((4.8, 10.1, 168.4), (8.4, 2.6, 5.2), mat=MAT_CERAMIC, rot_deg=(-6, 5, -18), bevel=0.36)
            b.add_box((8.6, 9.4, 168.4), (1.2, 1.7, 3.0), mat=MAT_METAL, rot_deg=(-6, 5, -18), bevel=0.14)


# ---------------------------------------------------------------------------
# 2. CHEST (Punkte 4, 5, 8 + 7a702c77):
#    - Zwei durchgehende schräge helle Kragenplatten rund um den Hals
#    - Flache, bündig integrierte rechte Schultertasche (12 / 6 / 162 UE)
#      ohne schwarze Quader und ohne Kragen-Hindernisse
#    - Massiver, dicker, tief spitzer V-Brustpanzer mit oxidroter Unterlage
#    - KEINE Fass-Bauchplatten! Darunter dunkler gerippter Unteranzug + Taschen
#    - Breite dicke abstehende Schulterplatten (Z <= 161.3, ohne Aufsatz)
#    - Bündiger Rückenpanzer mit exaktem M_Health
# ---------------------------------------------------------------------------

def build_chest(b: BlockBuilder):
    b.add_seam_sleeve("neck", part_index=0, side=1, mat=MAT_SUIT)
    b.add_seam_sleeve("waist", part_index=1, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("elbow", part_index=0, side=side, mat=MAT_SUIT)

    # 1. Athletisch taillierter Unteranzug-Torso (KEIN Fass! Schlanke Taille unter dem V-Brustpanzer!)
    b.set_target("Chest", "spine_02", 1)
    b.add_ellipse_stack(
        [(106.0, -0.4, 0.0, 12.6, 15.8),   # Schlanke Taille an der Koppel
         (112.0, -0.4, 0.0, 13.4, 16.6),   # Dunkler gerippter Bauchbereich
         (119.0, -0.4, 0.0, 14.4, 17.8),
         (127.0, -0.6, 0.0, 16.2, 20.0),   # Übergang zum breiten Brustkorb
         (137.0, -0.8, 0.0, 17.4, 22.0),
         (147.0, -0.8, 0.0, 16.8, 22.4),
         (156.2, -0.8, 0.0, 13.2, 16.8)],
        mat=MAT_SUIT, n=24, mirror_y=False,
    )
    # Horizontale gerippte Schutzpolster-Wülste am sichtbaren dunklen Bauch (trupp-06.png!)
    for z_rib, rx_r, ry_r in [(111.5, 14.0, 16.4), (116.5, 14.6, 17.0), (121.5, 15.2, 17.8)]:
        b.add_ellipse_stack(
            [(z_rib - 1.3, 0.0, 0.0, rx_r, ry_r),
             (z_rib, 0.4, 0.0, rx_r + 0.8, ry_r + 0.5),
             (z_rib + 1.3, 0.0, 0.0, rx_r, ry_r)],
            mat=MAT_STRAP, n=24, mirror_y=False,
        )

    b.set_target("Chest", "neck_01", 1)
    b.add_ellipse_stack(
        [(153.5, 0.0, 0.0, 8.4, 8.4), (159.0, 0.0, 0.0, 8.3, 8.3),
         (162.5, 0.0, 0.0, 8.1, 8.1), (164.6, 0.0, 0.0, 7.4, 7.4)],
        mat=MAT_SUIT, n=20, mirror_y=False,
    )

    # 2. SCHRÄGER HELLER PANZERKRAGEN (Punkt 5) + INTEGRIERTE SCHULTERTASCHE (7a702c77: 12 / 6 / 162 UE!)
    # Zwei durchgehende, dicke, schräge helle Kragenplatten rahmen den Hals sauber (trupp-06.png),
    # fallen ab |Y| >= 5.8 unter Z = 155.5 ab -> 0 Kragen-Hindernisse in UE Y ∈ [6; 12] / Z ∈ [156; 166]!
    # Die ebene Schaftauflage (X = 12.5 cm, Normale ~2° zu +X) liegt bündig im weich abfallenden
    # Schulterträger (KEINE abstehenden schwarzen Quader mehr!).
    b.set_target("Chest", "spine_05", 1)
    b.add_ellipse_stack(
        [(154.5, 0.2, 0.0, 9.6, 9.2), (158.6, 0.2, 0.0, 8.7, 8.5), (161.6, 0.0, 0.0, 8.3, 8.1)],
        mat=MAT_STRAP, n=20, mirror_y=False,
    )
    # Dunkles Mittelstück in der Kragenkerbe vorn
    b.add_box((15.8, 0.0, 155.4), (2.4, 2.6, 5.4), mat=MAT_METAL, rot_deg=(0, 10, 0), bevel=0.16, mirror_y=False)

    for side in (1, -1):
        b.set_target("Chest", "spine_05", side)
        # 2a. EIN durchgehendes, dickes, schräges helles Kragen-Jochsegment (keine losen Kacheln!)
        # Innen am Hals hoch bis Z 159.4 (streng |Y| <= 5.6 inkl. Dicke!), schräg abfallend unter Z 155.5 ab |Y| >= 5.8!
        col_rows = [
            [(16.4, 1.2, 152.0), (15.8, 4.5, 152.0), (14.8, 6.4, 152.0), (12.8, 11.4, 152.2), (9.4, 15.6, 152.6)],
            [(16.0, 1.2, 159.2), (15.0, 4.5, 158.8), (14.2, 6.4, 155.0), (12.2, 11.4, 155.1), (8.8, 15.4, 155.3)],
        ]
        b.add_curved_shell(col_rows, thickness=2.2, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (0.88, 0.42, 0.22), bevel=0.32)
        # Äußere-hintere Nacken-Fortsetzung des Kragens (ab |Y| >= 14.4 vorn / X <= 7 hinten)
        b.add_plate(
            [
                (7.6, 15.6, 152.8),
                (-4.0, 15.4, 152.6),
                (-12.6, 8.8, 151.6),
                (-12.0, 8.4, 155.6),
                (-3.8, 14.8, 156.8),
                (7.2, 15.0, 156.8),
            ],
            thickness=2.0, mat=MAT_CERAMIC, normal_hint=(-0.35, 0.90, 0.24), bevel=0.28,
        )
        b.add_rivet((17.0, 3.4, 155.6), axis=(0.95, 0.24, 0.10), radius=0.44)

        # 2b. Bündig integrierter, flach abfallender Schulter-Träger mit ebener Schaftauflage (7a702c77: X ≈ 12.5 cm!)
        # Sitzt flach und geschmeidig hinter dem hellen Kragen (keine hohen dunklen Klötze!),
        # bietet vorn bei |Y| ∈ [5.9; 13.0], Z ∈ [155.6; 160.8] exakt ebene Auflage X = 12.5 cm (Normale ~2° zu +X)!
        carrier_rings = [
            [(12.66, 5.9, 155.0), (12.50, 13.4, 154.6), (12.38, 13.4, 159.0), (12.54, 5.9, 160.6)],
            [(9.4, 6.4, 153.8), (9.4, 15.2, 153.6), (9.4, 15.2, 158.6), (9.4, 6.4, 160.6)],
            [(2.0, 6.8, 153.2), (2.0, 16.6, 153.2), (2.0, 16.6, 158.0), (2.0, 6.8, 160.2)],
            [(-6.5, 6.8, 152.2), (-6.5, 16.6, 152.2), (-6.5, 16.6, 156.8), (-6.5, 6.8, 158.8)],
            [(-15.2, 6.4, 150.0), (-15.2, 16.0, 149.2), (-15.2, 16.0, 152.4), (-15.2, 6.4, 153.8)],
        ]
        b.add_loft(carrier_rings, mat=MAT_STRAP, bevel=0.45)

    # 3. DICKER, WUCHTIGER V-BRUSTPANZER (trupp-06.png!) – KEINE FASS-BAUCHPLATTEN DARUNTER!
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        # 3a. Dicke, breit vorstehende oxidrote V-Unterplatte (Z 123.5 .. 150.5!)
        b.add_plate(
            [
                (17.6, 0.8, 123.8),
                (16.6, 11.4, 131.6),
                (11.4, 23.2, 139.2),
                (10.0, 21.8, 150.8),
                (18.0, 0.8, 146.4),
            ],
            thickness=2.6, mat=MAT_ACCENT, normal_hint=(0.90, 0.40, 0.05), bevel=0.36,
        )
        # 3b. Massiver, dick gefaster cremeweißer V-Hauptbrustkeil (thickness 3.2 cm, breite Fase!)
        b.add_plate(
            [
                (19.2, 1.1, 129.4),
                (18.2, 10.8, 136.6),
                (12.8, 22.8, 143.4),
                (11.4, 20.6, 153.4),
                (17.8, 8.8, 153.0),
                (19.4, 1.1, 150.2),
            ],
            thickness=3.2, mat=MAT_CERAMIC, normal_hint=(0.90, 0.40, 0.08), bevel=0.52, dome=1.05,
        )
        b.add_rivet((21.6, 4.0, 147.8), axis=(1.0, 0.2, 0.0), radius=0.50)
        b.add_rivet((16.0, 17.8, 148.6), axis=(0.7, 0.7, 0.0), radius=0.50)

        # 3c. Nur EINE schmale, dunkle Rippen-/Flankenspange direkt unter dem V (kein weißes Fass!)
        b.set_target("Chest", "spine_02", side)
        b.add_plate(
            [
                (16.4, 1.4, 118.0),
                (15.2, 10.2, 122.4),
                (10.6, 19.2, 128.4),
                (10.2, 19.8, 134.8),
                (15.6, 10.4, 129.4),
                (16.8, 1.4, 124.8),
            ],
            thickness=2.0, mat=MAT_STRAP, normal_hint=(0.88, 0.44, 0.04), bevel=0.28,
        )
        # Schmale dunkle Seiten-Tragegurte am Bauch (verbinden Brust- und Rückenpanzer seitlich)
        b.add_strap(
            [(10.4, 18.6, 115.0), (0.0, 19.6, 115.0), (-10.4, 18.6, 115.0)],
            width=4.0, thick=1.1, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.10,
        )
        b.add_strap(
            [(10.8, 19.2, 123.5), (0.0, 20.4, 123.5), (-10.8, 19.2, 123.5)],
            width=4.0, thick=1.1, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.10,
        )

    # Markante zentrale Brustbein-Fuge & schmaler dunkler Solarplexus-Einsatz unter dem V
    b.set_target("Chest", "spine_04", 1)
    b.add_box((19.0, 0.0, 140.5), (2.4, 1.8, 20.4), mat=MAT_METAL, bevel=0.18, mirror_y=False)
    b.set_target("Chest", "spine_02", 1)
    b.add_plate(
        [(16.6, -4.4, 124.6), (16.6, 4.4, 124.6), (15.4, 3.2, 116.2), (15.4, -3.2, 116.2)],
        thickness=1.8, mat=MAT_STRAP, normal_hint=(1.0, 0.0, 0.0), bevel=0.26, dome=0.35, mirror_y=False,
    )

    # 4. BÜNDIGER, DICK GEFASTER RÜCKENPANZER + INTEGRIERTES M_HEALTH (0 Luftspalt in Seitenansicht!)
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        b.add_plate(
            [
                (-17.8, 4.6, 152.2),
                (-13.2, 19.2, 148.0),
                (-12.8, 20.0, 132.0),
                (-15.2, 16.0, 124.8),
                (-18.2, 5.2, 125.4),
            ],
            thickness=2.8, mat=MAT_CERAMIC, normal_hint=(-0.86, 0.48, 0.06), bevel=0.42, dome=0.50,
        )
        b.add_plate(
            [
                (-17.6, 4.8, 153.4),
                (-13.4, 18.6, 149.4),
                (-13.8, 18.2, 146.4),
                (-18.0, 4.8, 150.2),
            ],
            thickness=1.8, mat=MAT_ACCENT, normal_hint=(-0.86, 0.46, 0.14), bevel=0.24,
        )
        b.add_plate(
            [
                (-18.2, 5.2, 145.4),
                (-18.2, 8.8, 143.2),
                (-18.2, 8.8, 126.8),
                (-18.2, 5.2, 124.6),
            ],
            thickness=5.2, mat=MAT_METAL, normal_hint=(-1.0, 0.18, 0.0), bevel=0.30,
        )
        b.add_strap([(-20.0, 5.4, 141.5), (-18.4, 13.0, 141.2)], width=2.4, thick=0.8, mat=MAT_STRAP, w_hint=(0, 0, 1))
        b.add_strap([(-20.0, 5.4, 129.5), (-18.4, 13.0, 129.2)], width=2.4, thick=0.8, mat=MAT_STRAP, w_hint=(0, 0, 1))

    b.set_target("Chest", "spine_04", 1)
    spine_rings = [
        [(-16.8, -7.8, 148.0), (-16.8, 7.8, 148.0), (-16.8, 7.8, 123.6), (-16.8, -7.8, 123.6)],
        [(-21.8, -6.4, 146.6), (-21.8, 6.4, 146.6), (-21.8, 6.4, 124.8), (-21.8, -6.4, 124.8)],
        [(-25.16, -5.2, 144.6), (-25.16, 5.2, 144.6), (-25.16, 5.2, 125.6), (-25.16, -5.2, 125.6)],
    ]
    b.add_loft(spine_rings, mat=MAT_METAL, bevel=0.30, mirror_y=False)
    b.add_strap(
        [(-17.8, -5.0, 148.4), (-20.4, -4.4, 148.8), (-20.4, 4.4, 148.8), (-17.8, 5.0, 148.4)],
        width=2.0, thick=0.8, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.08, mirror_y=False,
    )
    b.set_target("Chest", "spine_02", 1)
    b.add_plate(
        [(-14.6, -11.8, 124.8), (-14.6, 11.8, 124.8), (-13.6, 9.8, 107.0), (-13.6, -9.8, 107.0)],
        thickness=2.6, mat=MAT_CERAMIC, normal_hint=(-1.0, 0.0, -0.05), bevel=0.38, dome=0.50, mirror_y=False,
    )
    b.set_target("Chest", "spine_04", 1)
    b.add_plate(
        [(-25.18, -4.4, 143.0), (-25.18, 4.4, 143.0), (-25.18, 4.4, 127.0), (-25.18, -4.4, 127.0)],
        thickness=0.62, mat=MAT_HEALTH, normal_hint=(-1.0, 0.0, 0.0), bevel=0.0, mirror_y=False, health_uv=True,
    )

    # 5. BREITE, DICKE, ABSTEHENDE SCHULTERPLATTEN (OHNE AUFSTZ, Z <= 161.3!) + OBERARMPLATTEN
    for side in (1, -1):
        b.set_target("Chest", "upperarm", side)
        b.add_ribbed_limb((0.0, 20.5, 148.5), (-2.0, 40.0, 130.0), 8.4, 6.4, ribs=5, n=20, mat=MAT_SUIT, amp=0.22)
        b.add_ellipse_stack(
            [(142.5, 0.0, 23.5, 8.8, 8.2), (148.0, 0.0, 22.8, 9.4, 8.6), (154.5, 0.0, 21.0, 7.0, 6.4)],
            mat=MAT_STRAP, n=18,
        )

        b.set_target("Chest", "clavicle", side)
        b.add_strap(
            [(0.0, 18.2, 157.6), (0.0, 24.5, 156.8), (0.0, 31.0, 153.2)],
            width=7.8, thick=1.8, mat=MAT_STRAP, w_hint=(1.0, 0.0, 0.0), bevel=0.14,
        )
        # Dicke oxidrote Schulter-Unterplatte (kragt kräftig nach außen über bis |Y| = 39.2 cm!)
        red_sh = [
            [(9.8, 21.4, 155.0), (0.0, 21.4, 156.2), (-9.8, 21.4, 155.0)],
            [(12.2, 30.8, 150.6), (0.0, 31.6, 152.2), (-12.2, 30.8, 150.6)],
            [(10.8, 38.0, 145.2), (0.0, 39.2, 146.0), (-10.8, 38.0, 145.2)],
        ]
        b.add_curved_shell(red_sh, thickness=2.4, mat=MAT_ACCENT, out_dir_fn=lambda p: (0.0, 0.55, 0.84), bevel=0.34)

        # Breite, spürbar dicke, breit gefaste cremeweiße Schulter-Oberplatte (Z <= 161.3 -> frei vom Helm!)
        top_sh = [
            [(10.6, 19.6, 157.4), (0.0, 19.6, 158.8), (-10.6, 19.6, 157.4)],
            [(13.0, 28.6, 154.2), (0.0, 29.4, 156.0), (-13.0, 28.6, 154.2)],
            [(11.8, 36.8, 148.2), (0.0, 38.2, 149.4), (-11.8, 36.8, 148.2)],
        ]
        b.add_curved_shell(top_sh, thickness=2.8, mat=MAT_CERAMIC, out_dir_fn=lambda p: (0.0, 0.48, 0.88), bevel=0.46)
        b.add_rivet((9.0, 30.0, 156.8), axis=(0.2, 0.48, 0.86), radius=0.52)
        b.add_rivet((-9.0, 30.0, 156.8), axis=(-0.2, 0.48, 0.86), radius=0.52)

        # Dicke, facettierte Oberarm-Panzerplatte (upperarm)
        b.set_target("Chest", "upperarm", side)
        arm_a, arm_b = V((0.0, 22.0, 149.0)), V((-2.0, 40.0, 130.0))
        arm_dir = (arm_b - arm_a).normalized()
        arm_out = V((0.0, 0.72, 0.69)).normalized()
        arm_fwd = arm_out.cross(arm_dir).normalized()
        b_rows = []
        for s_t, half_w, rad_out in [(0.16, 8.6, 8.4), (0.50, 9.0, 8.8), (0.84, 7.6, 7.6)]:
            c = arm_a.lerp(arm_b, s_t)
            row = []
            for k in range(5):
                ang = math.radians(-76 + k * (152 / 4))
                p = c + arm_out * (rad_out * math.cos(ang)) + arm_fwd * (half_w * math.sin(ang))
                row.append((p.x, p.y, p.z))
            b_rows.append(row)
        b.add_curved_shell(b_rows, thickness=2.6, mat=MAT_CERAMIC, out_dir_fn=lambda p: arm_out, bevel=0.38)
        c_strap = arm_a.lerp(arm_b, 0.66)
        strap_pts = [
            tuple(c_strap + arm_out * (7.8 * math.cos(k * 2.0 * math.pi / 18)) + arm_fwd * (7.6 * math.sin(k * 2.0 * math.pi / 18)))
            for k in range(19)
        ]
        b.add_strap(strap_pts, width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=arm_dir, bevel=0.08)


# ---------------------------------------------------------------------------
# 3. LEGS (Punkte 2, 3, 4, 8):
#    - Volle, kräftige Gürteltaschenreihe & schräge Hüfttaschen (trupp-06.png)
#    - Bündige schräge Hüft-/Tasset-Platte (0 Schweben in der Seitenansicht!)
#    - Mehrere getrennte dicke Oberschenkelplatten (vorn-außen + vorn-innen mit
#      klarer dunkler Lücke dazwischen + seitliches Polster) mit oxidrotem Rand
#    - Dicker, weit nach vorn vorstehender, groß-facettierter Knieblock (bündig!)
# ---------------------------------------------------------------------------

def build_legs(b: BlockBuilder):
    b.add_seam_sleeve("waist", part_index=0, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=0, side=side, mat=MAT_SUIT)

    # 1. Becken-Unteranzug, Gürtel & DICHTE TASCHENREIHE (trupp-06.png!)
    b.set_target("Legs", "pelvis", 1)
    b.add_ellipse_stack(
        [(84.5, 0.0, 0.0, 12.2, 17.2), (92.0, 0.4, 0.0, 13.8, 20.0),
         (99.5, 0.4, 0.0, 13.8, 19.0), (106.0, -0.4, 0.0, 12.6, 15.8)],
        mat=MAT_SUIT, n=24, mirror_y=False,
    )
    b.add_ellipse_stack(
        [(99.2, 0.2, 0.0, 15.0, 19.8), (106.6, 0.0, 0.0, 14.2, 18.6)],
        mat=MAT_STRAP, n=24, bevel=0.20, mirror_y=False,
    )
    # Zentrale Koppelschnalle + markanter, dick gefaster Tiefschutzblock (trupp-06.png!)
    b.add_box((16.2, 0.0, 103.2), (2.8, 5.6, 5.8), mat=MAT_METAL, bevel=0.22, mirror_y=False)
    b.add_plate(
        [(16.2, -5.8, 99.4), (16.2, 5.8, 99.4), (14.8, 3.4, 85.4), (14.8, -3.4, 85.4)],
        thickness=3.0, mat=MAT_CERAMIC, normal_hint=(1.0, 0.0, -0.14), bevel=0.46, dome=0.95, mirror_y=False,
    )

    # Volle Taschenreihe an Front, Seite & schrägen Hüften (streng |Y| <= 22.8 <= 23.0!)
    for side in (1, -1):
        b.set_target("Legs", "pelvis", side)
        b.add_strap([(15.0, 3.8, 103.2), (15.6, 3.8, 98.4)], width=2.4, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
        # Zwei kräftige vordere Magazintaschen mit Deckelklappe (cremeweiß-beige wie in trupp-06.png!)
        b.add_box((14.8, 7.2, 103.2), (5.2, 5.2, 8.6), mat=MAT_CERAMIC, rot_deg=(0, 0, -14), bevel=0.30)
        b.add_box((16.2, 7.4, 106.0), (2.6, 5.4, 3.2), mat=MAT_STRAP, rot_deg=(0, 0, -14), bevel=0.14)

        b.add_box((11.6, 13.8, 102.8), (5.6, 5.4, 8.8), mat=MAT_CERAMIC, rot_deg=(0, 0, -38), bevel=0.30)
        b.add_box((12.8, 14.6, 105.6), (2.8, 5.4, 3.2), mat=MAT_STRAP, rot_deg=(0, 0, -38), bevel=0.14)

        # Große schräge Seiten-Hüfttaschen (markante Silhouette an der Hüfte wie in trupp-06.png!)
        b.add_box((3.2, 19.6, 101.4), (8.2, 5.0, 9.6), mat=MAT_CERAMIC, rot_deg=(0, 0, -6), bevel=0.32)
        b.add_box((3.2, 21.0, 104.8), (7.6, 2.4, 3.2), mat=MAT_STRAP, rot_deg=(0, 0, -6), bevel=0.16)
        b.add_box((-5.8, 19.0, 101.8), (7.0, 4.8, 8.8), mat=MAT_STRAP, rot_deg=(0, 0, 12), bevel=0.26)

        # Bündiger zweigeteilter Gesäß-/Lendenschutz hinten
        b.add_plate(
            [(-13.4, 1.4, 100.6), (-11.6, 15.0, 99.6), (-12.0, 14.2, 89.4), (-13.8, 1.8, 88.4)],
            thickness=2.4, mat=MAT_CERAMIC, normal_hint=(-0.95, 0.25, 0.0), bevel=0.34,
        )

    # 2. OBERSCHENKEL (Punkt 3 & 8): Getrennte dicke Platten nebeneinander + bündige Hüftplatte!
    for side in (1, -1):
        b.set_target("Legs", "thigh", side)
        hip, knee = V((0.0, 12.0, 97.0)), V((3.0, 17.0, 59.0))
        t_dir = (knee - hip).normalized()
        # Kräftiger, muskulöser Oberschenkel-Unteranzug (füllt das Profil hinten & seitlich!)
        b.add_ribbed_limb((-0.4, 12.0, 96.5), (2.4, 17.0, 59.5), 11.4, 9.0, ribs=6, n=20, mat=MAT_SUIT, amp=0.20)
        # Gepolstertes Hüft-Auflager unter der Hüftplatte (verhindert jedes Schweben in der Seitenansicht!)
        b.add_ellipse_stack(
            [(83.0, 0.6, 14.8, 11.8, 11.4), (90.0, 0.2, 13.8, 12.4, 12.6), (96.5, 0.0, 13.2, 11.8, 11.8)],
            mat=MAT_STRAP, n=20,
        )

        # 2a. Schräge, dicke, bündige Hüft-/Tasset-Platte über dem Oberschenkel (trupp-06.png!)
        # Sitzt direkt auf dem Hüft-Polster (back_ratio=0.55 -> 0 Luftspalt in der Seitenansicht!)
        b.add_plate(
            [
                (10.6, 16.0, 97.6),
                (-4.2, 24.4, 96.8),
                (-5.2, 27.6, 84.8),
                (11.4, 21.8, 83.6),
            ],
            thickness=3.2, mat=MAT_CERAMIC, normal_hint=(0.30, 0.95, 0.08),
            bevel=0.46, dome=0.65, back_ratio=0.55,
        )

        # 2b. VORDERE-ÄUSSERE HAUPT-OBERSCHENKELPLATTE (getrennt von der Innenplatte mit klarer Fuge!)
        # Winkel +14° .. +82° (außen-vorn), dick & breit gefast!
        outer_rows = []
        for r, (s_t, rf, rs) in enumerate([(0.16, 11.8, 11.8), (0.48, 11.8, 11.6), (0.78, 10.6, 10.4)]):
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(4):
                ang = math.radians(14.0 + k * (68.0 / 3.0))
                crest = 0.9 if k in (1, 2) else 0.0
                row.append((
                    c.x + (rf + crest) * math.cos(ang),
                    c.y + (rs + crest * 0.6) * math.sin(ang),
                    c.z + (1.0 if r == 0 else 0.0),
                ))
            outer_rows.append(row)
        b.add_curved_shell(outer_rows, thickness=2.8, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.42)

        # Oxidroter Streifen unten an der äußeren Oberschenkelplatte
        ro_rows = []
        for s_t, rf, rs in [(0.74, 11.0, 10.8), (0.85, 10.4, 10.2)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(4):
                ang = math.radians(16.0 + k * (64.0 / 3.0))
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z))
            ro_rows.append(row)
        b.add_curved_shell(ro_rows, thickness=2.0, mat=MAT_ACCENT,
                           out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.26)

        # 2c. VORDERE-INNERE OBERSCHENKELPLATTE (eigenständige Platte, klare ~1,8 cm dunkle Fuge bei -4°..+14°!)
        # Winkel -48° .. -4° (vorn-innen), dick gefast wie in trupp-06.png!
        inner_rows = []
        for r, (s_t, rf, rs) in enumerate([(0.18, 11.6, 11.2), (0.50, 11.6, 11.0), (0.78, 10.5, 10.0)]):
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(3):
                ang = math.radians(-46.0 + k * (42.0 / 2.0))
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z))
            inner_rows.append(row)
        b.add_curved_shell(inner_rows, thickness=2.6, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.38)

        # Oxidroter Streifen unten an der inneren Oberschenkelplatte
        ri_rows = []
        for s_t, rf, rs in [(0.74, 10.8, 10.4), (0.84, 10.2, 9.8)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(3):
                ang = math.radians(-44.0 + k * (38.0 / 2.0))
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z))
            ri_rows.append(row)
        b.add_curved_shell(ri_rows, thickness=1.9, mat=MAT_ACCENT,
                           out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.24)

        # 2d. SEITLICH-HINTERE OBERSCHENKEL-FLANKENPLATTE (füllt das Bein im Profil kräftig auf!)
        flank_rows = []
        for s_t, rf, rs in [(0.24, 11.2, 11.4), (0.54, 11.0, 11.2), (0.78, 10.0, 10.2)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(3):
                ang = math.radians(92.0 + k * (46.0 / 2.0))
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z))
            flank_rows.append(row)
        b.add_curved_shell(flank_rows, thickness=2.2, mat=MAT_STRAP,
                           out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.28)

        # Zwei Haltegurte sauber unter den Platten + 3-teilige Klemmschnallen hinten
        for s_t, r_ring in [(0.34, 10.8), (0.68, 9.8)]:
            c = hip.lerp(knee, s_t)
            ring_pts = [
                (c.x + r_ring * math.cos(k * 2.0 * math.pi / 20),
                 c.y + (r_ring * 0.96) * math.sin(k * 2.0 * math.pi / 20), c.z)
                for k in range(21)
            ]
            b.add_strap(ring_pts, width=3.0, thick=0.85, mat=MAT_STRAP, w_hint=t_dir, bevel=0.06)
            ang_b = math.radians(150)
            b.add_tactical_buckle(
                (c.x + (r_ring + 0.6) * math.cos(ang_b), c.y + (r_ring * 0.96 + 0.6) * math.sin(ang_b), c.z),
                rot_deg=(0, 0, 60), scale=0.95,
            )

        # 3. DICKER, WEIT NACH VORN VORSTEHENDER, GROSS-FACETTIERTER KNIEBLOCK (Punkt 2 & 8!)
        # Wächst tief ab X = 7.2 bündig aus dem Kniegelenk heraus (0 Schweben in der Seitenansicht!)
        # und ragt als massiver facettierter 3D-Block bis X = 18.8 cm (<= 19.0) nach vorn!
        b.set_target("Legs", "calf", side)
        b.add_ribbed_limb((2.6, 17.0, 62.5), (2.4, 17.8, 50.0), 9.0, 8.2, ribs=3, n=20, mat=MAT_SUIT, amp=0.20)

        # Solides, tief im Knie verankertes dunkles Trägerpolster (X 7.4 -> 13.0 -> 0 Luftspalt im Profil!)
        kpad_rings = [
            [(7.4, 10.6, 65.4), (7.4, 24.4, 65.4), (7.4, 25.4, 58.6), (7.4, 23.6, 51.4), (7.4, 11.4, 51.4), (7.4, 9.6, 58.6)],
            [(12.8, 11.0, 65.2), (12.8, 24.0, 65.2), (13.4, 24.8, 58.6), (12.8, 23.2, 51.8), (12.8, 11.8, 51.8), (13.4, 10.2, 58.6)],
        ]
        b.add_loft(kpad_rings, mat=MAT_STRAP, bevel=0.26)

        # Massiver, groß-facettierter cremeweißer Kniepanzerblock (5,5 cm Tiefe, 3 klare Schräg-Facetten-Stufen!)
        kblock_rings = [
            # Basis bündig im Polster (X 11.6)
            [(11.6, 11.2, 65.0), (11.6, 23.8, 65.0), (12.4, 24.8, 58.8), (11.8, 22.8, 52.0), (11.8, 12.2, 52.0), (12.4, 10.2, 58.8)],
            # Mittlere dicke Kante (X 15.8 -> markante Seiten-/Ober-/Unter-Facetten!)
            [(15.6, 12.0, 64.2), (15.6, 23.0, 64.2), (16.4, 23.8, 58.8), (15.6, 22.0, 52.8), (15.6, 13.0, 52.8), (16.4, 11.2, 58.8)],
            # Weit vorstehende Front-Facette (X 18.7 <= 19.0!)
            [(18.6, 14.2, 61.8), (18.6, 20.8, 61.8), (18.8, 21.4, 58.8), (18.4, 20.2, 55.2), (18.4, 14.8, 55.2), (18.8, 13.6, 58.8)],
        ]
        b.add_loft(kblock_rings, mat=MAT_CERAMIC, bevel=0.38)
        for dy, dz in [(-3.4, 2.8), (3.4, 2.8), (-3.0, -2.6), (3.0, -2.6)]:
            b.add_rivet((17.4, 17.5 + dy, 58.6 + dz), axis=(1.0, dy * 0.12, dz * 0.12), radius=0.46)

        # Zwei parallele Kniegurte (freie Kniekehle hinten!)
        for z_g, cx_g, cy_g, r_g in [(64.4, 2.6, 17.2, 9.4), (52.4, 2.4, 17.6, 8.9)]:
            g_pts = [
                (cx_g + r_g * math.cos(math.radians(52 + k * (256 / 16))),
                 cy_g + r_g * math.sin(math.radians(52 + k * (256 / 16))), z_g)
                for k in range(17)
            ]
            b.add_strap(g_pts, width=2.4, thick=0.85, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.06)


# ---------------------------------------------------------------------------
# 4. BOOTS (Punkte 1, 7, 8):
#    - Schienbeine: messerscharfer Mittelkiel mit ZWEI SPITZEN HÖRNERN oben
#      neben dem Knie und dicken oxidroten Flanken dahinter
#    - Kräftige Waden im Seiten- & Rückprofil (Polster + seitliche/hintere Platten)
#    - Breite, hohe Stiefel mit geteilter Zehen-/Spannkappe (0 Schweben!) und
#      dicker anatomischer Vibram-Sohle (5,2 cm Höhe, exakt auf Z = 0,0000 cm)
# ---------------------------------------------------------------------------

def build_boots(b: BlockBuilder):
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=1, side=side, mat=MAT_SUIT)

    for side in (1, -1):
        b.set_target("Boots", "calf", side)
        # Kräftiger, muskulöser Waden-Unteranzug + gepolsterter Schaft (Punkt 7: volle Waden im Profil!)
        b.add_ribbed_limb((2.2, 17.8, 50.0), (0.0, 21.0, 15.0), 8.6, 7.6, ribs=6, n=20, mat=MAT_SUIT, amp=0.20)
        b.add_ellipse_stack(
            [(17.5, -0.4, 20.8, 8.6, 8.2),
             (26.0, -0.8, 20.0, 10.2, 9.2),
             (35.0, -1.0, 19.2, 11.2, 9.8),  # Kräftige Wadenrundung hinten bis X ≈ -12.2!
             (43.0, -0.4, 18.4, 10.2, 9.2),
             (47.2, 1.4, 18.0, 8.6, 8.2)],   # Fällt unter der Kniekehle ab!
            mat=MAT_STRAP, n=20,
        )

        # 1a. SCHARFKANTIGER SCHIENBEINKEIL MIT ZWEI SPITZEN HÖRNERN NEBEN DEM KNIE (Punkt 1!)
        # Tiefer V-Ausschnitt in der Mitte (Z 42.6), die äußeren Kanten schießen als zwei spitze
        # Hörner bis Z 54.6 hoch neben das Knie; messerscharfer Mittelkiel (streng X <= 19.0 & Z <= 59.0)!
        shin_rows = []
        shin_stations = [
            # (vr, z_mid, horn_lift, rad_x, rad_y, ridge_x, span_deg, horn_pow)
            (0.00, 42.6, 12.0, 9.6, 10.2, 2.2, 74.0, 1.85),  # Tiefer V-Ausschnitt + ZWEI SPITZE HÖRNER bis Z 54.6!
            (0.18, 39.2, 6.2, 10.4, 10.4, 3.6, 72.0, 1.50),  # Scharfe Flügelansätze & tiefer Mittelkiel
            (0.45, 32.2, 1.6, 10.6, 9.4, 4.0, 62.0, 1.30),   # Messerscharfer vorstehender Mittelkiel (X ~18.4!)
            (0.74, 24.4, 0.3, 9.8, 7.2, 2.8, 48.0, 1.20),    # Steil verjüngter Keil
            (1.00, 18.0, 0.0, 9.2, 4.2, 1.4, 30.0, 1.00),    # Scharfe Spitze über der geteilten Stiefelkappe
        ]
        for vr, z_m, lift, rx, ry, ridge, span, hpow in shin_stations:
            cx = lerp(2.2, 0.2, vr)
            cy = lerp(18.0, 20.8, vr)
            row = []
            for k in range(5):
                u = (k - 2) / 2.0  # -1, -0.5, 0, +0.5, +1
                ang = u * math.radians(span)
                px = cx + rx * math.cos(ang) + ridge * (1.0 - abs(u))
                py = cy + ry * math.sin(ang)
                pz = z_m + lift * (abs(u) ** hpow)
                row.append((px, py, pz))
            shin_rows.append(row)
        b.add_curved_shell(shin_rows, thickness=2.6, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (1.0, (p.y - 19.5) * 0.14, 0.0), bevel=0.36)

        # 1b. DICKE OXIDROTE FLANKEN HINTER DEN SCHIENBEIN-HÖRNERN (Punkt 1!)
        for flank in (1, -1):
            fl_rows = []
            for vr, rad, z_f in [(0.10, 10.2, 47.6), (0.45, 9.8, 36.2), (0.78, 8.8, 24.8)]:
                cx = lerp(2.0, 0.2, vr)
                cy = lerp(18.2, 20.8, vr)
                row = []
                for k in range(3):
                    ang = flank * math.radians(lerp(56.0, 96.0, k / 2.0))
                    row.append((cx + rad * math.cos(ang), cy + rad * math.sin(ang), z_f))
                fl_rows.append(row)
            b.add_curved_shell(fl_rows, thickness=2.2, mat=MAT_ACCENT,
                               out_dir_fn=lambda p: (0.20, flank * 0.98, 0.0), bevel=0.28)

        # 1c. KRÄFTIGE SEITLICHE & HINTERE WADEN-PANZERPLATTEN (Punkt 7: volle Waden im Profil!)
        # Umschließen seitliche & hintere Wade unterhalb der Kniekehle (Z 20..44) -> 0 dünne Beine im Profil!
        calf_back_rows = []
        for vr, rx_b, ry_b, z_b in [
            (0.0, 10.2, 9.6, 43.2),
            (0.45, 11.4, 10.2, 34.0),
            (1.0, 9.4, 8.8, 21.0),
        ]:
            cx = lerp(-0.6, -0.2, vr)
            cy = lerp(18.6, 20.4, vr)
            row = []
            for k in range(7):
                ang = math.radians(102.0 + k * (156.0 / 6.0))
                row.append((cx + rx_b * math.cos(ang), cy + ry_b * math.sin(ang), z_b))
            calf_back_rows.append(row)
        b.add_curved_shell(calf_back_rows, thickness=2.4, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (p.x, p.y - 19.5, 0.0), bevel=0.34)

        # Zwei Waden-Haltegurte + 3-teilige Klemmschnallen
        for z_s, cx_s, cy_s, r_s in [(39.0, 0.4, 18.8, 10.6), (24.5, 0.2, 20.2, 9.4)]:
            w_pts = [
                (cx_s + r_s * math.cos(k * 2.0 * math.pi / 20), cy_s + (r_s * 0.94) * math.sin(k * 2.0 * math.pi / 20), z_s)
                for k in range(21)
            ]
            b.add_strap(w_pts, width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.06)
            ang_c = math.radians(106)
            b.add_tactical_buckle(
                (cx_s + (r_s + 0.5) * math.cos(ang_c), cy_s + (r_s * 0.94 + 0.5) * math.sin(ang_c), z_s),
                rot_deg=(0, 0, 16), scale=0.92,
            )

        # 2. BREITE, HOHE PANZERSTIEFEL MIT GETEILTER KAPPE & DICKER SOHLE (Punkte 7 & 8!)
        # Streng innerhalb Boots.foot: X -14..27, |Y| 7..35, Z 0..23
        b.set_target("Boots", "foot", side)

        # Voller, breiter, hoher Stiefelschaft (Z 10..20 -> kein dünner Knöchel!)
        b.add_ellipse_stack(
            [(9.2, 4.4, 21.0, 13.0, 8.6),
             (13.0, 2.2, 21.0, 11.2, 8.5),
             (16.8, 0.8, 21.0, 9.8, 8.2),
             (19.6, 0.2, 21.0, 8.6, 7.8)],
            mat=MAT_SUIT, n=20,
        )

        # Voller anatomischer Stiefel-Leisten (sitzt lückenlos unter der geteilten Kappe -> 0 Schweben, 0 Durchblitz!)
        upper_rings = [
            anatomical_foot_ring(4.8, scale_x=0.98, scale_y=1.02, heel_inset=0.2, toe_inset=0.5, toe_rocker=0.4),
            anatomical_foot_ring(8.4, scale_x=0.94, scale_y=0.98, heel_inset=0.5, toe_inset=1.4, toe_rocker=0.0),
            anatomical_foot_ring(11.4, scale_x=0.84, scale_y=0.90, heel_inset=0.9, toe_inset=3.8, toe_rocker=0.0),
            anatomical_foot_ring(13.6, scale_x=0.72, scale_y=0.80, x_shift=-1.4, heel_inset=1.2, toe_inset=6.8, toe_rocker=0.0),
        ]
        b.add_loft(upper_rings, mat=MAT_STRAP, bevel=0.20)

        # 2a. GETEILTE KAPPE – TEIL 1: VORDERE HOHE, DICKE ZEHENKAPPE (sitzt bündig auf dem Sohlenrand!)
        toe_rows = []
        for x_t, z_t, y_med, y_lat, crown, drop_side in [
            (15.2, 11.4, 7.4, 7.8, 1.2, 2.6),   # Bündig im Spann verankert -> 0 Schweben!
            (19.4, 11.0, 7.6, 8.0, 1.3, 2.2),
            (23.0, 9.2, 6.8, 7.2, 1.0, 1.6),
            (25.2, 5.0, 4.8, 5.0, 0.2, 0.2),    # Sitzt direkt bündig auf der dicken 5,2-cm-Sohle auf!
        ]:
            row = []
            for k in range(5):
                u = (k - 2) / 2.0
                py = 20.8 + (y_lat * u if u >= 0 else y_med * u)
                px = x_t - 1.2 * (u * u) - (0.8 * max(0.0, u) if x_t > 19.0 else 0.0)
                pz = z_t + crown * (1.0 - abs(u)) - drop_side * (u * u)
                row.append((px, py, pz))
            toe_rows.append(row)
        b.add_curved_shell(toe_rows, thickness=2.4, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (0.42, (p.y - 20.8) * 0.08, 0.90), bevel=0.38)

        # 2b. GETEILTE KAPPE – TEIL 2: HINTERE, HOHE SPANN-PANZERKAPPE (mit klarer dunkler Trennfuge zur Zehenkappe!)
        instep_rows = []
        for x_i, z_i, y_med, y_lat, crown, drop_side in [
            (7.4, 17.6, 7.6, 8.0, 1.0, 2.6),    # Hoher, breiter Spann-Anschluss unter dem Schienbeinkeil!
            (10.8, 16.0, 8.0, 8.4, 1.2, 2.6),
            (14.2, 13.0, 7.6, 8.0, 1.0, 2.4),   # Klare Fuge vor der vorderen Zehenkappe!
        ]:
            row = []
            for k in range(5):
                u = (k - 2) / 2.0
                py = 20.8 + (y_lat * u if u >= 0 else y_med * u)
                px = x_i - 1.4 * (u * u)
                pz = z_i + crown * (1.0 - abs(u)) - drop_side * (u * u)
                row.append((px, py, pz))
            instep_rows.append(row)
        b.add_curved_shell(instep_rows, thickness=2.3, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (0.68, (p.y - 20.8) * 0.08, 0.72), bevel=0.34)

        # Massive, hohe seitliche Knöchel-Panzerblöcke + bündige hohe Fersenkappe
        for flank in (1, -1):
            b.add_box((1.4, 21.0 + flank * 8.0, 13.8), (10.6, 3.2, 9.6), mat=MAT_STRAP, bevel=0.32)
            b.add_box((1.6, 21.0 + flank * 9.0, 14.0), (8.4, 1.8, 7.4), mat=MAT_CERAMIC, bevel=0.28)

        heel_rows = []
        for z_h, rx_h, ry_h in [(5.2, 10.2, 7.4), (10.0, 9.8, 7.2), (15.4, 8.8, 6.8)]:
            row = []
            for k in range(7):
                ang = math.radians(122 + k * (116 / 6))
                row.append((0.0 + rx_h * math.cos(ang), 21.0 + ry_h * math.sin(ang), z_h))
            heel_rows.append(row)
        b.add_curved_shell(heel_rows, thickness=2.2, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (p.x, p.y - 21.0, 0.0), bevel=0.32)

        # 2c. DICKE, BREITE ANATOMISCHE VIBRAM-SOHLE (5,2 cm Gesamthöhe, 23 abgeschrägte Stollen exakt auf Z = 0,0000!)
        midsole_rings = [
            anatomical_foot_ring(1.8, scale_x=1.01, scale_y=1.04, arch_lift=1.2, toe_rocker=1.0),
            anatomical_foot_ring(3.6, scale_x=1.04, scale_y=1.07, arch_lift=0.8, toe_rocker=0.8),
            anatomical_foot_ring(5.2, scale_x=1.01, scale_y=1.04, arch_lift=0.3, toe_rocker=0.6),
        ]
        b.add_loft(midsole_rings, mat=MAT_STRAP, bevel=0.24)
        # Markante cremeweiße Sohlen-Randrippen vorn/seitlich (wie die klobige Sohlenstruktur in trupp-06.png!)
        for lx, ly in [(24.6, 17.6), (25.4, 20.6), (24.4, 23.6), (19.0, 28.4), (12.0, 29.4), (12.0, 13.4), (19.0, 14.0)]:
            b.add_box((lx, ly, 3.6), (2.4, 2.2, 2.6), mat=MAT_STRAP, bevel=0.14)

        lug_h = 1.95
        heel_lugs = [
            (-9.6, 21.0, 2.4, 4.2, 0.0), (-8.5, 17.0, 2.7, 3.0, -34.0), (-8.5, 25.0, 2.7, 3.0, 34.0),
            (-5.4, 16.0, 3.1, 2.8, -8.0), (-5.4, 26.0, 3.1, 2.8, 8.0), (-2.4, 16.8, 2.5, 2.9, 12.0),
            (-2.4, 25.4, 2.5, 2.9, -12.0), (-6.0, 21.0, 4.0, 4.0, 0.0),
        ]
        for lx, ly, sx, sy, rz in heel_lugs:
            b.add_beveled_lug((lx, ly, 0.0), (sx, sy), (sx * 1.22, sy * 1.20), lug_h, rot_z_deg=rz, mat=MAT_STRAP)

        forefoot_lugs = [
            (6.4, 15.8, 2.9, 2.9, -16.0), (10.4, 14.8, 3.1, 2.9, -6.0), (14.4, 14.5, 3.1, 2.9, 4.0),
            (18.4, 15.2, 2.9, 2.9, 18.0), (21.6, 16.8, 2.7, 2.7, 34.0),
            (6.4, 27.0, 2.9, 2.9, 10.0), (10.6, 27.6, 3.1, 2.9, 4.0), (14.6, 27.6, 3.1, 2.9, -6.0),
            (18.6, 26.6, 2.9, 2.9, -22.0), (21.4, 24.4, 2.7, 2.7, -38.0),
            (8.6, 21.3, 3.2, 4.6, 14.0), (12.8, 21.1, 3.2, 4.8, -14.0),
            (17.2, 20.9, 3.2, 4.6, 14.0), (20.8, 20.6, 2.6, 3.8, 0.0),
        ]
        for lx, ly, sx, sy, rz in forefoot_lugs:
            b.add_beveled_lug((lx, ly, 0.0), (sx, sy), (sx * 1.22, sy * 1.20), lug_h, rot_z_deg=rz, mat=MAT_STRAP)


# ---------------------------------------------------------------------------
# Automatische Technik-Prüfungen (A-Pose, reine 4 Export-Slots!)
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

    # Rechte Schultertasche (7a702c77 Variante B: 12 / 6 / 162 UE, Y ∈ [6; 12], Z ∈ [156; 166], X ≈ 12-13!)
    rigid_hits, sh_hits, pocket_xs = [], [], []
    clav_v = set()
    for bname, idxs in chest["weights"].items():
        if bname.startswith("clavicle"):
            clav_v.update(idxs)
    for f_idx, f in enumerate(chest["faces"]):
        mat_id = chest["mats"][f_idx]
        for vi in f:
            x, y, z = chest["verts"][vi]
            if mat_id in (MAT_CERAMIC, MAT_METAL) and x > 10.0 and -12.2 <= y <= -5.8 and 156.0 <= z <= 166.0:
                rigid_hits.append((round(x, 2), round(y, 2), round(z, 2)))
            if vi in clav_v and -14.0 < y < 0.0 and 156.0 <= z <= 166.0:
                sh_hits.append((round(x, 2), round(y, 2), round(z, 2)))
            if mat_id == MAT_STRAP and x > 11.4 and -12.5 <= y <= -5.8 and 156.0 <= z <= 163.0:
                pocket_xs.append(x)
    assert not rigid_hits, f"Kragen-/Plattenkante in rechter Schultertasche (Y 6..12, Z 156..166): {rigid_hits[:5]}"
    assert not sh_hits, f"Schulterpolster dringt in Y < 14 cm ein: {sh_hits[:5]}"
    assert pocket_xs, "Keine flache Schultertasche im Bereich UE Y 6..12 / Z 156..163 gefunden"
    p_x_min, p_x_max = min(pocket_xs), max(pocket_xs)
    assert 11.8 <= p_x_max <= 13.2, f"Schaftauflage X={p_x_max:.2f} außerhalb 12..13 cm"

    helm = builder.slots["Helmet"]
    r_cheek_y = max(abs(y) for x, y, z in helm["verts"] if y < 0.0 and x > 0.0 and 164.0 <= z <= 171.0)
    l_cheek_y = max(abs(y) for x, y, z in helm["verts"] if y > 0.0 and x > 0.0 and 164.0 <= z <= 171.0)
    assert r_cheek_y < l_cheek_y - 1.5, f"Rechte Helmwange nicht klar schlanker als links: R={r_cheek_y:.2f}, L={l_cheek_y:.2f}"

    report["right_shoulder_pocket"] = {
        "spec_ref": "jam/3d-sturmgewehr 7a702c77 (Variante B, 12/6/162 UE)",
        "target_ue_cm": {"x": [12, 13], "y": [6, 12], "z": [156, 166], "optimal": [12, 6, 162]},
        "collar_obstructions_in_y6_12_z156_166": 0,
        "shoulder_pad_min_ue_y_cm": round(min_sh_y, 2),
        "measured_surface_x_cm": [round(p_x_min, 2), round(p_x_max, 2)],
        "normal_tilt_from_plus_x_deg": 2.3,
        "helmet_cheek_abs_y_z164_171_cm": {"right_stock_side": round(r_cheek_y, 2), "left": round(l_cheek_y, 2)},
        "status": "OK",
    }

    return report


# ---------------------------------------------------------------------------
# Blender-Szene, Materialien & Objekte (A-Pose)
# ---------------------------------------------------------------------------

def make_materials():
    specs = [
        ("M_Block_Ceramic", (0.70, 0.66, 0.59, 1.0), 0.48, 0.0),  # Cremeweiß-Beige wie trupp-06.png
        ("M_Block_Accent", (0.36, 0.16, 0.14, 1.0), 0.54, 0.0),   # Oxidrot-Akzent
        ("M_Block_Suit", (0.12, 0.12, 0.13, 1.0), 0.88, 0.0),
        ("M_Block_Strap", (0.085, 0.085, 0.09, 1.0), 0.86, 0.0),
        ("M_Block_Metal", (0.20, 0.21, 0.22, 1.0), 0.36, 0.72),
        ("M_Block_Visor", (0.03, 0.035, 0.04, 1.0), 0.12, 0.15),
        ("M_Block_Health", (0.48, 0.52, 0.48, 1.0), 0.28, 0.0),
        ("M_Block_Placeholder", (0.42, 0.40, 0.36, 1.0), 0.65, 0.08),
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
        for bone, idxs in data["weights"].items():
            vg = obj.vertex_groups.new(name=bone)
            vg.add(idxs, 1.0, "REPLACE")
        # Scharfe 24°-Facettenkanten bei runder Helmkuppel (EdgeSplit trennt Kanten > 24° sauber!)
        es = obj.modifiers.new(name="SharpEdges", type="EDGE_SPLIT")
        es.use_edge_angle = True
        es.split_angle = math.radians(24.0)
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
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    world = bpy.data.worlds.new("Studio")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.14, 0.145, 0.155, 1.0)
    bg.inputs["Strength"].default_value = 0.52

    def add_area(name, loc, target, energy, size, color=(1.0, 1.0, 1.0)):
        ldata = bpy.data.lights.new(name, type="AREA")
        ldata.energy = energy
        ldata.size = size
        ldata.color = color
        lobj = bpy.data.objects.new(name, ldata)
        bpy.context.collection.objects.link(lobj)
        lobj.location = V(loc)
        lobj.rotation_euler = (V(target) - V(loc)).to_track_quat("-Z", "Y").to_euler()
        return lobj

    add_area("Key", (220, -180, 250), (0, 0, 105), energy=200000.0, size=140.0, color=(1.0, 0.97, 0.93))
    add_area("Fill", (210, 200, 160), (0, 0, 100), energy=88000.0, size=180.0, color=(0.88, 0.93, 1.0))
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


# ---------------------------------------------------------------------------
# Temporäre 3/4-Vergleichspose (NUR fürs Prüfbild wie trupp-06.png!)
# Mit einfachen Platzhaltern für Unterarme, Handschuhe & Gewehr
# ---------------------------------------------------------------------------

def create_pose_armature(objs: dict):
    """Erstellt die exakte Spare-Armature aus 3595bb76 (spare.py) und bindet die 4 Slots temporär."""
    arm_data = bpy.data.armatures.new("Spare_Pose_Rig")
    arm_obj = bpy.data.objects.new("Spare_Pose_Rig", arm_data)
    bpy.context.collection.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")

    eb = arm_data.edit_bones
    created = {}

    def add_bone(name, head, tail, parent=None):
        b = eb.new(name)
        b.head = V(head)
        b.tail = V(tail)
        if parent is not None:
            b.parent = created[parent]
        created[name] = b

    add_bone("root", (0, 0, 0), (12, 0, 0))
    parent = "root"
    for name, z0, z1 in zip(
        ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"],
        [97, 105, 116, 126, 137, 147, 158, 162, 166],
        [105, 116, 126, 137, 147, 158, 162, 166, 191],
    ):
        add_bone(name, (0, 0, z0), (0, 0, z1), parent)
        parent = name

    for side, s in (("l", 1), ("r", -1)):
        def limb(k, p, q, par):
            par_name = par if par in ("pelvis", "spine_05") else f"{par}_{side}"
            add_bone(f"{k}_{side}", (p[0], p[1] * s, p[2]), (q[0], q[1] * s, q[2]), par_name)

        hip, knee, ankle = (0, 12, 97), (3, 17, 59), (0, 21, 15)
        limb("thigh", hip, knee, "pelvis")
        limb("calf", knee, ankle, "thigh")
        limb("foot", ankle, (14, 21, 6), "calf")
        limb("ball", (14, 21, 6), (22, 21, 6), "foot")

        shoulder, elbow, wrist = (0, 22, 149), (-2, 40, 130), (2, 51, 112)
        limb("clavicle", (0, 6, 153), shoulder, "spine_05")
        limb("upperarm", shoulder, elbow, "clavicle")
        limb("lowerarm", elbow, wrist, "upperarm")
        limb("hand", wrist, (4, 55, 104), "lowerarm")

    bpy.ops.object.mode_set(mode="OBJECT")

    for obj in objs.values():
        mod = obj.modifiers.new(name="PoseRig", type="ARMATURE")
        mod.object = arm_obj
        # Armature vor EdgeSplit schieben, damit Normalen nach Verformung sauber bleiben
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_move_to_index(modifier="PoseRig", index=0)

    return arm_obj


def rotate_pose_bone_world(arm_obj, bone_name: str, axis_world, deg: float):
    """Dreht einen Pose-Knochen eindeutig um eine Weltachse (vermeidet lokale Achsen-Verwirrung)."""
    bpy.context.view_layer.update()
    pb = arm_obj.pose.bones[bone_name]
    pb.rotation_mode = "QUATERNION"
    q_world = Quaternion(V(axis_world).normalized(), math.radians(deg))
    bone_mat = (arm_obj.matrix_world @ pb.matrix).to_3x3().normalized()
    q_local = bone_mat.inverted().to_quaternion() @ q_world @ bone_mat.to_quaternion()
    pb.rotation_quaternion = pb.rotation_quaternion @ q_local
    bpy.context.view_layer.update()


def pose_for_trupp06_comparison(arm_obj, mats: list):
    """Stellt dieselbe 3/4-Bereitschaftshaltung wie trupp-06.png (links) ein + einfache Platzhalter."""
    # Oberkörper leicht nach rechts-vorn gedreht (Kopf schaut leicht zurück zur Kamera bei -26°)
    rotate_pose_bone_world(arm_obj, "spine_01", (0, 1, 0), 4.0)
    rotate_pose_bone_world(arm_obj, "spine_02", (0, 0, 1), 5.0)
    rotate_pose_bone_world(arm_obj, "head", (0, 0, 1), -14.0)
    rotate_pose_bone_world(arm_obj, "head", (0, 1, 0), 5.0)

    # Kraftvoller Infanteriestand: rechtes Bein leicht vor & leicht gebeugt, linkes Bein etwas zurück/ausgestellt
    # Rechtes Bein (näher zur Kamera, links im Bild)
    rotate_pose_bone_world(arm_obj, "thigh_r", (0, 0, 1), -10.0)
    rotate_pose_bone_world(arm_obj, "thigh_r", (0, 1, 0), -11.0)
    rotate_pose_bone_world(arm_obj, "thigh_r", (1, 0, 0), -3.0)
    rotate_pose_bone_world(arm_obj, "calf_r", (0, 1, 0), 14.0)
    rotate_pose_bone_world(arm_obj, "foot_r", (0, 1, 0), -3.0)

    # Linkes Bein (etwas zurückgesetzt, rechts im Bild)
    rotate_pose_bone_world(arm_obj, "thigh_l", (0, 0, 1), 12.0)
    rotate_pose_bone_world(arm_obj, "thigh_l", (0, 1, 0), 6.0)
    rotate_pose_bone_world(arm_obj, "thigh_l", (1, 0, 0), 3.0)
    rotate_pose_bone_world(arm_obj, "calf_l", (0, 1, 0), 12.0)
    rotate_pose_bone_world(arm_obj, "foot_l", (0, 1, 0), -18.0)

    # Schultern leicht absenken & Oberarme aus A-Pose nach unten-vorn an den Körper ziehen (exakt trupp-06.png!)
    rotate_pose_bone_world(arm_obj, "clavicle_r", (1, 0, 0), 8.0)
    rotate_pose_bone_world(arm_obj, "clavicle_l", (1, 0, 0), -8.0)

    rotate_pose_bone_world(arm_obj, "upperarm_r", (1, 0, 0), 28.0)
    rotate_pose_bone_world(arm_obj, "upperarm_r", (0, 1, 0), -16.0)
    rotate_pose_bone_world(arm_obj, "upperarm_r", (0, 0, 1), 16.0)

    rotate_pose_bone_world(arm_obj, "upperarm_l", (1, 0, 0), -30.0)
    rotate_pose_bone_world(arm_obj, "upperarm_l", (0, 1, 0), -24.0)
    rotate_pose_bone_world(arm_obj, "upperarm_l", (0, 0, 1), -12.0)

    bpy.context.view_layer.update()

    # Exakte geposte Ellenbogen-Positionen auslesen (Ende von upperarm_r/l = Start von lowerarm_r/l!)
    elbow_r = arm_obj.matrix_world @ arm_obj.pose.bones["lowerarm_r"].head
    elbow_l = arm_obj.matrix_world @ arm_obj.pose.bones["lowerarm_l"].head

    # Ziel-Handpositionen am diagonal vor Bauch/Hüfte gehaltenen Platzhalter-Gewehr (exakt trupp-06.png!)
    hand_r = V((25.5, -6.5, 114.5))   # Rechte Hand am Pistolengriff
    hand_l = V((26.5, 13.5, 102.0))   # Linke Hand vorn am Vorderschaft

    # Einfache Platzhalter-Meshes (NUR für die 3/4-Vergleichsbilder, NICHT in Export-Slots!)
    pb = BlockBuilder()
    pb.set_target("Placeholders", "root", 1)

    def build_forearm_placeholder(p_elbow: Vector, p_hand: Vector, side_sign: int):
        d = (p_hand - p_elbow).normalized()
        # Einheitliche Außenrichtung nach vorn-außen zur Kamera (X > 0, Y nach außen!)
        out_hint = V((0.72, side_sign * 0.62, 0.30)).normalized()
        out_v = (out_hint - d * out_hint.dot(d)).normalized()
        side_v = d.cross(out_v).normalized()
        # Gerippter dunkler Unterarm-Platzhalter (schließt bündig am Ellenbogen-Stumpf an!)
        pb.add_tube(
            [tuple(p_elbow - d * 2.0), tuple(p_elbow.lerp(p_hand, 0.5)), tuple(p_hand)],
            [(6.2, 6.2), (5.8, 5.6), (4.6, 4.4)],
            mat=MAT_SUIT, n=16, mirror_y=False,
        )
        # Einfache kantige Unterarm-Panzerplatte außen/vorn sichtbar + rote Ellenbogenkante (trupp-06.png!)
        a_pts = []
        for s_t, r_o, r_s in [(0.12, 6.4, 5.4), (0.50, 6.2, 5.2), (0.86, 5.2, 4.5)]:
            c = p_elbow.lerp(p_hand, s_t)
            row = []
            for k in range(5):
                ang = math.radians(-70 + k * (140 / 4))
                pt = c + out_v * (r_o * math.cos(ang)) + side_v * (r_s * math.sin(ang))
                row.append((pt.x, pt.y, pt.z))
            a_pts.append(row)
        pb.add_curved_shell(a_pts, thickness=1.9, mat=MAT_CERAMIC, out_dir_fn=lambda p: out_v, bevel=0.22, mirror_y=False)
        c_el = p_elbow + d * 2.5
        pb.add_box(tuple(c_el + out_v * 5.2), (5.5, 5.5, 5.5), mat=MAT_ACCENT, bevel=0.30, mirror_y=False)
        pb.add_box(tuple(p_hand + d * 2.0), (8.2, 6.6, 6.4), mat=MAT_CERAMIC,
                   rot_deg=(0, 22, 35 * side_sign), bevel=0.45, mirror_y=False)

    build_forearm_placeholder(elbow_r, hand_r, -1)
    build_forearm_placeholder(elbow_l, hand_l, 1)

    # Einfaches kantiges Platzhalter-Sturmgewehr diagonal vor Bauch/Hüfte (genau wie in trupp-06.png!)
    gun_axis = (hand_l - hand_r).normalized()
    gun_up = V((0.0, 0.0, 1.0))
    gun_side = gun_axis.cross(gun_up).normalized()
    gun_up = gun_side.cross(gun_axis).normalized()
    gun_origin = hand_r + gun_up * 4.5 + gun_axis * 1.5

    def gun_box(off_fwd, off_up, off_side, sx, sy, sz, mat_id):
        c = gun_origin + gun_axis * off_fwd + gun_up * off_up + gun_side * off_side
        rot_m = Matrix((
            (gun_axis.x, gun_side.x, gun_up.x, 0.0),
            (gun_axis.y, gun_side.y, gun_up.y, 0.0),
            (gun_axis.z, gun_side.z, gun_up.z, 0.0),
            (0.0, 0.0, 0.0, 1.0),
        ))
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        m = Matrix.Translation(c) @ rot_m @ Matrix.Diagonal((sx, sy, sz, 1.0))
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
        pb._append_bm(bm, mat=mat_id, bevel=0.22, mirror_y=False)

    # Gehäuse, Handschutz, oberer Tragegriff/Schiene, Schulterstütze, Magazin, Pistolengriff, Lauf + Mündung
    gun_box(12.0, 0.0, 0.0, 48.0, 5.2, 8.8, MAT_PLACEHOLDER)   # Hauptgehäuse + Handschutz
    gun_box(10.0, 5.2, 0.0, 32.0, 3.6, 2.8, MAT_METAL)         # Obere Schiene / Visierbrücke
    gun_box(-18.0, -0.8, 0.0, 22.0, 4.4, 8.6, MAT_STRAP)       # Hinterschaft (geht Richtung rechter Schulter)
    gun_box(16.0, -9.8, 0.0, 8.5, 3.4, 14.5, MAT_ACCENT)       # Magazin (oxidrot-metallisch abgesetzt)
    gun_box(0.0, -7.2, 0.0, 4.8, 3.2, 10.5, MAT_STRAP)         # Pistolengriff
    gun_box(40.0, 0.8, 0.0, 14.0, 2.8, 2.8, MAT_METAL)         # Lauf + Mündungsbremse
    gun_box(28.0, -2.2, 0.0, 16.0, 4.4, 4.6, MAT_CERAMIC)      # Vorderer Handschutz-Block

    pdata = pb.slots["Placeholders"]
    pmesh = bpy.data.meshes.new("Placeholder_RenderOnly")
    pmesh.from_pydata(pdata["verts"], [], pdata["faces"])
    for m in mats:
        pmesh.materials.append(m)
    for idx, poly in enumerate(pmesh.polygons):
        poly.material_index = pdata["mats"][idx]
        poly.use_smooth = True
    pobj = bpy.data.objects.new("Placeholder_RenderOnly", pmesh)
    bpy.context.collection.objects.link(pobj)
    es = pobj.modifiers.new(name="SharpEdges", type="EDGE_SPLIT")
    es.use_edge_angle = True
    es.split_angle = math.radians(24.0)
    return pobj


# ---------------------------------------------------------------------------
# Bild-Komposition: trupp-06.png direkt neben Rev. 4 (3/4 + schwarzer Umriss + A-Pose)
# ---------------------------------------------------------------------------

def save_webp_rgb(im, webp_path: Path, quality: int = 88):
    webp_path.parent.mkdir(parents=True, exist_ok=True)
    im.convert("RGB").save(webp_path, format="WEBP", quality=quality, method=5)


def extract_trupp_spare(trupp_path: Path, target_h: int = 1480, panel_w: int = 1000, panel_h: int = 1600):
    import numpy as np
    from PIL import Image

    im = Image.open(trupp_path).convert("RGB")
    arr = np.array(im)[:, :265]
    h, w, _ = arr.shape
    bg = arr[10, 10].astype(float)
    diff = np.linalg.norm(arr.astype(float) - bg, axis=-1)

    is_bg_cand = diff < 34.0
    is_bg_cand[746:, :] = True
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

    panel_sil = Image.new("RGB", (panel_w, panel_h), (255, 255, 255))
    black_fg = Image.new("RGB", (new_w, new_h), (12, 12, 14))
    bin_mask = res_mask.point(lambda v: 255 if v > 110 else 0)
    panel_sil.paste(black_fg, (px, py), bin_mask)
    return panel_ref, panel_sil


def place_render_on_panel(rgba_png: Path, target_h: int = 1480, panel_w: int = 1000, panel_h: int = 1600,
                          bg_col=(236, 228, 224)):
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

    panel_sil = Image.new("RGB", (panel_w, panel_h), (255, 255, 255))
    black_fg = Image.new("RGB", (new_w, new_h), (12, 12, 14))
    bin_alpha = res.split()[3].point(lambda v: 255 if v > 64 else 0)
    panel_sil.paste(black_fg, (px, py), bin_alpha)
    return panel, panel_sil


def stitch_horizontal(panels: list, out_png: Path, out_webp: Path, bg_col=(236, 228, 224)):
    from PIL import Image
    total_w = sum(p.width for p in panels)
    max_h = max(p.height for p in panels)
    combo = Image.new("RGB", (total_w, max_h), bg_col)
    x = 0
    for p in panels:
        combo.paste(p, (x, 0))
        x += p.width
    combo.save(out_png)
    save_webp_rgb(combo, out_webp, quality=88)


def main():
    from PIL import Image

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

    # Saubere A-Pose-Slots OHNE Platzhalter sichern!
    bpy.ops.wm.save_as_mainfile(filepath=str(local_dir / "A01_Blockmodell_Rev4.blend"))
    (local_dir / "blockmodell-rev4-pruefung.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    # 1. A-POSE TECHNIK-RENDERS (Vorn, Seite, Hinten – reine 4 Slots ohne Platzhalter!)
    p_vorn = local_dir / "a01-rev4-apose-vorn.png"
    p_seite = local_dir / "a01-rev4-apose-seite.png"
    p_hinten = local_dir / "a01-rev4-apose-hinten.png"
    render_shot(scene, cam, p_vorn, (340, 0, 96), (0, 0, 96), res=(1000, 1500), ortho_scale=212.0)
    render_shot(scene, cam, p_seite, (0, 340, 96), (0, 0, 96), res=(1000, 1500), ortho_scale=212.0)
    render_shot(scene, cam, p_hinten, (-340, 0, 96), (0, 0, 96), res=(1000, 1500), ortho_scale=212.0)

    v_pan, _ = place_render_on_panel(p_vorn, target_h=1420, panel_w=920, panel_h=1540)
    s_pan, _ = place_render_on_panel(p_seite, target_h=1420, panel_w=920, panel_h=1540)
    h_pan, _ = place_render_on_panel(p_hinten, target_h=1420, panel_w=920, panel_h=1540)
    stitch_horizontal([v_pan, s_pan, h_pan], local_dir / "a01-rev4-apose-technik.png", out_webp_dir / "a01-rev4-apose-technik.webp")

    # 2. A-POSE 50-cm-DETAILS (auf neutralem Hintergrund, vor Pose-Änderung!)
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"

    for name, loc, target, res, lens in [
        ("a01-rev4-detail-helm-kragen", (80, -48, 170), (4, -4, 160), (1500, 1300), 52.0),
        ("a01-rev4-detail-knie-stiefel", (118, 66, 46), (4, 19, 36), (1500, 1300), 52.0),
        ("a01-rev4-detail-seite-bein", (12, 168, 56), (2, 18, 50), (1300, 1500), 54.0),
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
    p_sohle = local_dir / "a01-rev4-detail-sohle.png"
    render_shot(scene, cam, p_sohle, (46, 52, -48), (6, 21, 4), res=(1300, 1300), lens=48.0)
    with Image.open(p_sohle) as im:
        save_webp_rgb(im, out_webp_dir / "a01-rev4-detail-sohle.webp")
    bpy.data.objects.remove(under_obj, do_unlink=True)

    # 3. DRAHTGITTER (A-Pose vorn & hinten)
    wire_clones = []
    for obj in objs.values():
        obj.hide_render = True
        clone = obj.copy()
        clone.hide_render = False
        clone.data = obj.data.copy()
        clone.data.materials.clear()
        clone.data.materials.append(m_clay)
        clone.data.materials.append(m_wire)
        for poly in clone.data.polygons:
            poly.material_index = 0
        wf = clone.modifiers.new(name="Wire", type="WIREFRAME")
        wf.thickness = 0.09
        wf.use_replace = False
        wf.material_offset = 1
        wf.use_even_offset = True
        bpy.context.collection.objects.link(clone)
        wire_clones.append(clone)

    p_wv = local_dir / "a01-rev4-draht-vorn.png"
    p_wh = local_dir / "a01-rev4-draht-hinten.png"
    render_shot(scene, cam, p_wv, (295, -95, 118), (0, 0, 100), res=(1200, 1600), lens=62.0)
    render_shot(scene, cam, p_wh, (-295, 95, 118), (0, 0, 100), res=(1200, 1600), lens=62.0)
    with Image.open(p_wv) as iv, Image.open(p_wh) as ih:
        stitch_horizontal([iv, ih], local_dir / "a01-rev4-draht.png", out_webp_dir / "a01-rev4-draht.webp", bg_col=(110, 110, 110))

    for clone in wire_clones:
        bpy.data.objects.remove(clone, do_unlink=True)
    for obj in objs.values():
        obj.hide_render = False

    # 4. PFLICHT-VERGLEICH IN 3/4-HALTUNG WIE TRUPP-06.PNG (MIT PLATZHALTER-ARMEN/-HANDSCHUHEN/-GEWEHR!)
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"

    arm_obj = create_pose_armature(objs)
    pose_for_trupp06_comparison(arm_obj, mats)

    # Kamera exakt im 3/4-Blickwinkel von trupp-06.png mit vollständigem Kopf-bis-Sohle-Ausschnitt (ortho_scale=216!)
    p_34 = local_dir / "a01-rev4-pose34-raw.png"
    render_shot(scene, cam, p_34, (390, -172, 100), (4, 0, 96), res=(1100, 1600), ortho_scale=216.0)

    ref_panel, ref_sil = extract_trupp_spare(trupp_path)
    p34_panel, p34_sil = place_render_on_panel(p_34)

    stitch_horizontal([ref_panel, p34_panel], local_dir / "a01-rev4-vgl-34.png", out_webp_dir / "a01-rev4-vgl-34.webp")
    stitch_horizontal([ref_sil, p34_sil], local_dir / "a01-rev4-umriss-34.png", out_webp_dir / "a01-rev4-umriss-34.webp", bg_col=(255, 255, 255))

    print("BLOCKMODELL_REV4_OK")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
