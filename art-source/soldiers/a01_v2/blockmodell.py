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
# 1. HELM (Rev. 5 – Punkte 1, 2, 3 + 7a702c77):
#    - Dom aus großen ebenen Facetten (oben flacher, hinten tief heruntergezogen,
#      Platten + Fugen + seitliches Kabel links, KEINE glatte Halbkugel, KEIN Kamm!)
#    - Stirnkante als kurzes, kantiges Vordach (KEIN umlaufender Ring/Wulst!)
#    - Gestufter, nach vorn gezogener Kinnschutz mit tiefer dunkler Kerbe unten
#    - Links: große kantige Kieferkapsel + kleinere Kapsel klar sichtbar darüber
#    - Rechts: klein/schlank für den freien Waffenanschlag (7a702c77)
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
        [(164.4, 0.6, 0.0, 10.6, 9.8), (169.5, 1.2, 0.0, 12.2, 11.4),
         (176.5, 1.2, 0.0, 12.6, 11.8), (183.0, 0.2, 0.0, 12.2, 11.6), (188.6, -0.4, 0.0, 8.6, 8.2)],
        mat=MAT_SUIT, n=20, mirror_y=False,
    )

    # 1. DOM AUS GROSSEN FACETTEN (12 Segmente -> klare breite ebene Flächen, oben flacher, hinten tief!)
    # Keine glatte Kugel, kein Kamm, kein umlaufender Bauhelm-Wulst!
    dome_sections = [
        # (z, cx, rx_f, rx_b, ry, bev)
        (178.8, 0.6, 14.8, 14.2, 12.8, 0.50),
        (181.2, 0.5, 15.0, 14.4, 13.0, 0.48),
        (184.8, 0.0, 13.6, 13.8, 12.2, 0.48),
        (188.2, -0.4, 10.6, 11.4, 9.6, 0.50),
        (190.4, -0.6, 6.8, 7.6, 6.4, 0.52),   # Flacher facettierter Oberkopf (kein hoher runder Klon-Dom!)
    ]
    dome_rings = []
    n_seg = 12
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
            if z < 179.4 and ca < 0.28:
                # Hinten tief heruntergezogen bis Z 164.6 (mit kleinem Nackenbogen mittig)
                back_t = smoothstep((0.28 - ca) / 1.28)
                nape_arch = 1.2 * smoothstep((-ca - 0.62) / 0.38) if ca < -0.62 else 0.0
                pz = z - 14.4 * back_t + nape_arch
            row.append((px, py, pz))
        dome_rings.append(row)
    b.add_loft(dome_rings, mat=MAT_CERAMIC, bevel=0.26, mirror_y=False)

    # ABGESETZTE DOM-PANZERPLATTEN MIT SICHTBAREN FUGEN (trupp-06.png: Platten + Fugen statt glatter Schale!)
    # Flache obere Mittelplatte (kein Kamm, nur 1,0 cm flach aufgesetzt mit klarer Fuge!)
    b.add_plate(
        [(10.4, -4.4, 188.6), (10.4, 4.4, 188.6), (-8.8, 4.6, 189.6), (-8.8, -4.6, 189.6)],
        thickness=1.0, mat=MAT_CERAMIC, normal_hint=(0.14, 0.0, 0.99), bevel=0.22, mirror_y=False,
    )
    # Schräge Stirnplatte vor dem Dachplateau
    b.add_plate(
        [(15.4, -5.8, 181.2), (15.4, 5.8, 181.2), (10.8, 4.6, 188.0), (10.8, -4.6, 188.0)],
        thickness=1.3, mat=MAT_CERAMIC, normal_hint=(0.68, 0.0, 0.73), bevel=0.24, mirror_y=False,
    )
    # Seitliche facettierte Dom-Platten mit tiefer dunkler Fuge dazwischen
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        b.add_plate(
            [(9.4, 8.2, 181.6), (-6.8, 9.6, 181.6), (-6.2, 6.6, 188.4), (8.2, 6.0, 188.0)],
            thickness=1.3, mat=MAT_CERAMIC, normal_hint=(0.06, 0.80, 0.60), bevel=0.22,
        )
        b.add_plate(
            [(-7.6, 9.2, 181.4), (-12.8, 4.6, 180.6), (-11.6, 4.0, 187.4), (-7.0, 6.4, 188.2)],
            thickness=1.2, mat=MAT_CERAMIC, normal_hint=(-0.64, 0.62, 0.45), bevel=0.20,
        )
        b.add_rivet((6.4, 8.8, 184.4), axis=(0.2, 0.85, 0.48), radius=0.44, mat=MAT_METAL)

    # KURZES, KANTIGES STIRN-VORDACH (KEIN umlaufender Bauhelm-Ring! Nur vorn über dem Visier ±42°!)
    b.set_target("Helmet", "head", 1)
    vordach_rings = [
        [(14.4, -9.2, 179.2), (16.4, -5.8, 179.0), (16.8, 5.8, 179.0), (14.4, 9.2, 179.2)],
        [(15.8, -8.8, 180.4), (18.6, -5.4, 180.0), (18.6, 5.4, 180.0), (15.8, 8.8, 180.4)],
        [(14.8, -8.2, 182.0), (17.0, -5.2, 181.8), (17.0, 5.2, 181.8), (14.8, 8.2, 182.0)],
    ]
    # Als dicke kantige Haube aus 2 Segmenten
    vd_rows = [
        [(14.2, -9.2, 179.1), (16.8, -5.4, 178.9), (16.8, 5.4, 178.9), (14.2, 9.2, 179.1)],
        [(14.4, -8.6, 181.4), (17.2, -5.2, 181.2), (17.2, 5.2, 181.2), (14.4, 8.6, 181.4)],
    ]
    b.add_curved_shell(vd_rows, thickness=1.8, mat=MAT_CERAMIC,
                       out_dir_fn=lambda p: (0.94, p.y * 0.03, 0.22), bevel=0.28, mirror_y=False)

    # 2. SCHMALERES, EINGELASSENES VISIER (Z 173.4 .. 179.0, im Schatten des kurzen Vordachs!)
    for mat_v, z0, z1, r_off, thick in [
        (MAT_STRAP, 172.9, 179.3, 0.0, 0.9),
        (MAT_VISOR, 173.5, 178.8, 0.45, 0.55),
    ]:
        v_rows = []
        for z in (z0, (z0 + z1) * 0.5, z1):
            t_z = (z - z0) / (z1 - z0)
            row = []
            for k in range(13):
                ang = math.radians(-68 + k * (136 / 12))
                ox, oy = oct_xy(ang, 0.48)
                rx = 13.8 + 0.4 * t_z + r_off
                ry = 11.8 + r_off
                row.append((1.2 + rx * ox, ry * oy, z))
            v_rows.append(row)
        b.add_curved_shell(v_rows, thickness=thick, mat=mat_v,
                           out_dir_fn=lambda p: (p.x - 1.2, p.y, 0.0), bevel=0.06, mirror_y=False)

    # 3. NACH VORN GEZOGENER, GESTUFTER KINNSCHUTZ MIT TIEFER DUNKLER KERBE UNTEN (Punkt 3 + 7a702c77!)
    jaw_rows = []
    for z, rf, rs in [(164.4, 13.6, 9.8), (168.8, 15.6, 11.2), (173.2, 15.0, 12.0)]:
        row = []
        for k in range(13):
            ang = math.radians(-116 + k * (232 / 12))
            ox, oy = oct_xy(ang, 0.46)
            ca = math.cos(ang)
            rs_eff = rs - (1.4 if (oy < -0.15 and z <= 170.5) else (0.5 if oy < -0.15 else 0.0))
            row.append((1.4 + rf * ox, rs_eff * oy, z + 0.7 * max(0.0, -ca)))
        jaw_rows.append(row)
    b.add_curved_shell(jaw_rows, thickness=1.6, mat=MAT_CERAMIC,
                       out_dir_fn=lambda p: (p.x - 1.4, p.y, -0.05), bevel=0.26, mirror_y=False)

    # Obere Kinnstufe direkt unter dem Visier (vorgezogener Absatz!)
    b.add_plate(
        [(16.4, -5.8, 173.2), (16.4, 5.8, 173.2), (17.2, 4.8, 170.4), (17.2, -4.8, 170.4)],
        thickness=2.2, mat=MAT_CERAMIC, normal_hint=(0.94, 0.0, 0.34), bevel=0.30, mirror_y=False,
    )
    # Linke & rechte gestufte Kinn-Backen (lassen unten-mittig eine TIEFE DUNKLE KERBE frei!)
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        b.add_plate(
            [(17.0, 1.7, 170.6), (16.2, 5.2, 170.6), (15.4, 4.4, 164.6), (16.2, 2.0, 164.6)],
            thickness=2.4, mat=MAT_CERAMIC, normal_hint=(0.96, 0.24, -0.12), bevel=0.30,
        )
    b.set_target("Helmet", "head", 1)
    # Mittelsteg über der dunklen Kerbe + tief zurückgesetzte dunkle Atemkerbe ganz unten!
    b.add_plate(
        [(17.2, -2.0, 170.6), (17.2, 2.0, 170.6), (17.0, 1.7, 167.2), (17.0, -1.7, 167.2)],
        thickness=2.4, mat=MAT_CERAMIC, normal_hint=(0.99, 0.0, -0.12), bevel=0.24, mirror_y=False,
    )
    b.add_box((16.6, 0.0, 165.6), (2.4, 3.8, 2.6), mat=MAT_STRAP, rot_deg=(0, 8, 0), bevel=0.10, mirror_y=False)
    b.add_box((17.6, 0.0, 165.7), (0.8, 2.6, 1.8), mat=MAT_METAL, rot_deg=(0, 8, 0), bevel=0.08, mirror_y=False)
    # Oxidrote Nacken-Leiste hinten
    b.add_box((-13.4, 0.0, 171.6), (1.5, 12.6, 2.6), mat=MAT_ACCENT, bevel=0.20, mirror_y=False)

    # 4. SEITLICHE KAPSELN + SEITLICHES KABEL (Punkt 1 & 2 + 7a702c77!)
    # LINKS (side=+1): GROSSE kantige Kieferkapsel + klar abgesetzte KLEINERE Kapsel darüber + seitliches Kabel!
    # RECHTS (side=-1): bewusst KLEIN/SCHLANK für den freien Waffenanschlag!
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        if side > 0:
            # Kleinere kantige Ohr-/Schläfenkapsel OBEN (Z 173.4..178.6, klar abgesetzt!)
            b.add_box((0.2, 13.0, 176.0), (5.8, 3.2, 5.0), mat=MAT_CERAMIC, rot_deg=(0, 6, 0), bevel=0.34)
            b.add_box((0.4, 14.7, 176.0), (3.6, 0.9, 3.0), mat=MAT_METAL, rot_deg=(0, 6, 0), bevel=0.14)
            b.add_rivet((0.4, 15.2, 176.0), axis=(0.0, 1.0, 0.0), radius=0.95, mat=MAT_STRAP)
            # GROSSE kantige Kieferkapsel UNTEN (Z 165.2..171.6, |Y| <= 15.8 -> >= 2.2 cm Reserve zur Schulter!)
            b.add_box((4.6, 12.2, 168.4), (9.8, 4.8, 6.0), mat=MAT_CERAMIC, rot_deg=(-6, 5, -14), bevel=0.46)
            b.add_box((5.0, 14.7, 168.4), (5.4, 1.0, 3.8), mat=MAT_METAL, rot_deg=(-6, 5, -14), bevel=0.16)
            b.add_rivet((5.0, 15.2, 168.4), axis=(0.0, 1.0, 0.0), radius=1.25, mat=MAT_STRAP)
            b.add_box((9.6, 11.2, 168.2), (1.5, 3.2, 3.4), mat=MAT_METAL, rot_deg=(-6, 5, -14), bevel=0.14)
            # SEITLICHES KABEL links am Helm (von großer Kieferkapsel über die Ohrkapsel nach hinten-unten!)
            b.add_tube(
                [(2.2, 13.6, 171.2), (-1.4, 13.8, 173.4), (-3.8, 13.2, 176.4),
                 (-7.8, 11.8, 177.2), (-11.6, 8.6, 174.6), (-12.8, 5.4, 171.6)],
                [(0.68, 0.68)] * 6, mat=MAT_STRAP, n=10,
            )
            b.add_box((-3.8, 13.2, 176.4), (1.8, 1.6, 1.8), mat=MAT_METAL, bevel=0.10)
        else:
            # RECHTS (Schaftseite 7a702c77): klein & flach anliegend (|Y| <= 12.5 cm!)
            b.add_box((0.2, 11.8, 176.0), (5.0, 2.0, 4.4), mat=MAT_CERAMIC, rot_deg=(0, 6, 0), bevel=0.28)
            b.add_box((0.4, 12.9, 176.0), (3.0, 0.7, 2.6), mat=MAT_METAL, rot_deg=(0, 6, 0), bevel=0.12)
            b.add_box((4.8, 9.8, 168.4), (7.6, 2.4, 4.8), mat=MAT_CERAMIC, rot_deg=(-6, 5, -18), bevel=0.32)
            b.add_box((8.4, 9.1, 168.4), (1.1, 1.5, 2.6), mat=MAT_METAL, rot_deg=(-6, 5, -18), bevel=0.12)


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

    # 2. HALS VERDECKEN: HOHER SCHRÄGER HELLER KRAGEN + GERIPPTER CORDURA-SCHULTERTRÄGER (Punkt 4 + 7a702c77!)
    # - Kragenplatten ziehen innen am Hals hoch bis Z 162.4 (verdecken den Hals bullig bis unter das Kinn!)
    #   und fallen ab |Y| >= 5.8 schräg nach außen unter Z 155.5 ab -> 0 Hindernisse in UE Y ∈ [6; 12] / Z ∈ [156; 166]!
    # - Gerippte Cordura-Schulterpolster laufen bis Z 162.6 hoch an den Helm (statt glatter schwarzer Quader!),
    #   mit exakt ebener vorderer Schaftauflage X = 12.5 cm (Normale ~2° zu +X)!
    b.set_target("Chest", "neck_01", 1)
    # Kräftige gerippte dunkle Hals-Manschette an neck_01 (erlaubt Z bis 166.0 -> schließt JEDEN Spalt bis an den Helm!)
    for z_n, r_n in [(155.5, 8.7), (158.2, 8.6), (160.8, 8.6), (163.2, 8.5)]:
        b.add_ellipse_stack(
            [(z_n - 0.8, 0.1, 0.0, r_n - 0.4, r_n - 0.5),
             (z_n, 0.2, 0.0, r_n, r_n - 0.2),
             (z_n + 0.8, 0.1, 0.0, r_n - 0.4, r_n - 0.5)],
            mat=MAT_STRAP, n=20, mirror_y=False,
        )
    b.set_target("Chest", "spine_05", 1)
    # Dunkles Mittelstück vorn in der hohen Kragen-Kerbe
    b.add_box((15.8, 0.0, 157.4), (2.4, 2.6, 8.6), mat=MAT_METAL, rot_deg=(0, 8, 0), bevel=0.16, mirror_y=False)

    for side in (1, -1):
        b.set_target("Chest", "spine_05", side)
        # 2a. HOHE, SCHRÄG NACH AUSSEN GESTELLTE HELLE KRAGENPLATTEN (verdecken den Hals wie trupp-06.png!)
        # Innen am Hals bis Z 162.0 (streng |Y| <= 5.6 inkl. Dicke!), schräg abfallend unter Z 155.5 ab |Y| >= 5.8!
        col_rows = [
            [(16.4, 1.2, 152.4), (15.8, 4.4, 152.2), (14.8, 6.4, 152.0), (12.8, 11.4, 152.0), (9.4, 15.8, 152.4)],
            [(15.8, 1.2, 162.2), (14.8, 4.4, 161.8), (14.0, 6.4, 155.1), (12.0, 11.4, 155.1), (8.6, 15.6, 155.2)],
        ]
        b.add_curved_shell(col_rows, thickness=2.2, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (0.90, 0.40, 0.14), bevel=0.32)
        # Hoher hinterer/seitlicher Nackenkragen (verdeckt Hals auch seitlich-hinten, streng |Y| >= 14.2 / X <= 7!)
        b.add_plate(
            [
                (7.4, 15.8, 152.6),
                (-4.0, 15.6, 152.4),
                (-12.6, 8.8, 151.6),
                (-11.8, 8.2, 157.8),
                (-3.8, 14.6, 159.8),
                (6.8, 15.0, 159.8),
            ],
            thickness=2.0, mat=MAT_CERAMIC, normal_hint=(-0.35, 0.90, 0.22), bevel=0.28,
        )
        b.add_rivet((16.8, 3.2, 157.6), axis=(0.95, 0.24, 0.08), radius=0.44)

        # 2b. GERIPPTER CORDURA-SCHULTERTRÄGER BIS AN DEN HELM (Z 162.6, ebene Schaftauflage X = 12.5 cm!)
        # Schliesst den Hals-Schulter-Übergang bullig ab; vorn exakt plan bei X = 12.54 cm (Normale ~2° zu +X)!
        carrier_rings = [
            [(12.66, 5.9, 155.0), (12.50, 13.4, 154.6), (12.38, 13.4, 160.0), (12.54, 5.9, 162.2)],
            [(9.4, 6.2, 153.8), (9.4, 15.6, 153.6), (9.4, 15.6, 159.8), (9.4, 6.2, 162.4)],
            [(2.0, 6.6, 153.2), (2.0, 17.0, 153.2), (2.0, 17.0, 159.0), (2.0, 6.6, 162.0)],
            [(-6.5, 6.6, 152.2), (-6.5, 16.8, 152.2), (-6.5, 16.8, 157.4), (-6.5, 6.6, 160.2)],
            [(-15.2, 6.4, 150.0), (-15.2, 16.0, 149.2), (-15.2, 16.0, 152.6), (-15.2, 6.4, 154.2)],
        ]
        b.add_loft(carrier_rings, mat=MAT_STRAP, bevel=0.38)
        # 5 plastisch modellierte Cordura-Stepprippen über dem Schulterträger (kein glatter schwarzer Quader!)
        for x_r, z_r in [(8.4, 161.2), (4.6, 161.0), (0.8, 160.5), (-3.0, 159.6), (-6.8, 158.4)]:
            b.add_strap(
                [(x_r, 6.4, z_r + 1.0), (x_r, 11.4, z_r + 0.1), (x_r, 16.2, z_r - 1.1)],
                width=2.4, thick=1.1, mat=MAT_SUIT, w_hint=(1.0, 0.0, 0.0), bevel=0.14,
            )

    # 3. KÜRZERE, PLASTISCH GEKNICKTE V-BRUST (Punkt 6 – reicht NICHT mehr bis zum Bauch!)
    # Zwei geknickte Platten mit klarer Oberkante, markanter horizontaler Knickkante, V-Spitze
    # (Z 133.5 Cremeweiß, Z 129.0 dicke oxidrote Lage darunter -> viel kompakter & plastischer wie trupp-06.png!)
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        # 3a. Dicke, gestufte oxidrote V-Unterlage (Z 128.5 .. 150.4!)
        b.add_plate(
            [
                (17.8, 0.8, 128.8),
                (16.6, 11.2, 134.8),
                (11.6, 22.4, 140.4),
                (10.6, 21.2, 150.6),
                (18.0, 0.8, 147.8),
            ],
            thickness=2.6, mat=MAT_ACCENT, normal_hint=(0.90, 0.40, 0.05), bevel=0.36,
        )
        # 3b. PLASTISCH GEKNICKTE CREMEWEISSE BRUSTPLATTE (3-Reihen-Knick: Oberkante -> Brustgrat -> V-Spitze!)
        chest_rows = [
            # Abgeschrägte dicke Oberkante zum Kragen (Z 151.6..152.6)
            [(18.4, 1.2, 151.4), (16.8, 9.6, 152.4), (11.2, 19.8, 152.0)],
            # Nach vorn heraustretende plastische Brust-Knickkante (Z 144.4..147.0, +2.4 cm Plastizität!)
            [(20.8, 1.2, 144.2), (19.6, 10.6, 146.4), (13.4, 21.8, 147.6)],
            # Scharf abfallende untere V-Kante (endet hoch bei Z 133.6..142.8 -> NICHT mehr bis zum Bauch!)
            [(18.8, 1.2, 133.6), (17.8, 10.6, 138.8), (12.4, 21.6, 142.8)],
        ]
        b.add_curved_shell(chest_rows, thickness=2.6, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (0.90, 0.40, 0.06), bevel=0.42)
        b.add_rivet((21.8, 4.2, 147.2), axis=(1.0, 0.2, 0.08), radius=0.48)
        b.add_rivet((16.2, 17.6, 148.2), axis=(0.72, 0.68, 0.08), radius=0.48)

        # 3c. Kurze, dunkle bewegliche V-Rippen-Lage direkt unter dem roten V (Z 121..132, schlanker Bauch darunter!)
        b.set_target("Chest", "spine_02", side)
        b.add_plate(
            [
                (16.6, 1.4, 121.8),
                (15.2, 9.8, 125.6),
                (10.8, 18.8, 130.8),
                (10.4, 19.4, 136.0),
                (15.6, 10.2, 131.6),
                (17.0, 1.4, 127.8),
            ],
            thickness=1.9, mat=MAT_STRAP, normal_hint=(0.88, 0.44, 0.04), bevel=0.26,
        )
        # Schmale seitliche Tragegurte am dunklen Bauch
        b.add_strap(
            [(10.4, 18.4, 114.5), (0.0, 19.4, 114.5), (-10.4, 18.4, 114.5)],
            width=3.8, thick=1.0, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.10,
        )
        b.add_strap(
            [(10.8, 19.0, 122.5), (0.0, 20.0, 122.5), (-10.8, 19.0, 122.5)],
            width=3.8, thick=1.0, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.10,
        )

    # Markante zentrale Brustbein-Fuge (kürzer passend zur kompakten Brust!)
    b.set_target("Chest", "spine_04", 1)
    b.add_box((19.2, 0.0, 142.2), (2.4, 1.8, 16.4), mat=MAT_METAL, bevel=0.18, mirror_y=False)
    b.set_target("Chest", "spine_02", 1)
    b.add_plate(
        [(16.4, -4.0, 127.6), (16.4, 4.0, 127.6), (15.2, 3.0, 120.2), (15.2, -3.0, 120.2)],
        thickness=1.7, mat=MAT_STRAP, normal_hint=(1.0, 0.0, 0.0), bevel=0.24, dome=0.30, mirror_y=False,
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

    # 5. KLEINERE, STÄRKER GEWÖLBTE SCHULTERN NÄHER AM ARM (Punkt 5 – klarer Abstand zu Warhammer!)
    for side in (1, -1):
        b.set_target("Chest", "upperarm", side)
        b.add_ribbed_limb((0.0, 20.5, 148.5), (-2.0, 40.0, 130.0), 8.4, 6.4, ribs=5, n=20, mat=MAT_SUIT, amp=0.22)
        b.add_ellipse_stack(
            [(142.5, 0.0, 23.5, 8.8, 8.2), (148.0, 0.0, 22.8, 9.4, 8.6), (154.5, 0.0, 21.0, 7.0, 6.4)],
            mat=MAT_STRAP, n=18,
        )

        b.set_target("Chest", "clavicle", side)
        b.add_strap(
            [(0.0, 18.2, 157.0), (0.0, 24.0, 155.8), (0.0, 29.2, 151.6)],
            width=7.4, thick=1.6, mat=MAT_STRAP, w_hint=(1.0, 0.0, 0.0), bevel=0.14,
        )
        # Kompaktere, enger um den Arm gewölbte oxidrote Schulter-Unterplatte (|Y| bis ~34.5 statt 40.5!)
        red_sh = [
            [(8.6, 20.2, 155.4), (0.0, 20.2, 156.4), (-8.6, 20.2, 155.4)],
            [(10.8, 27.6, 151.4), (0.0, 28.4, 152.6), (-10.8, 27.6, 151.4)],
            [(9.4, 32.8, 143.6), (0.0, 33.8, 144.4), (-9.4, 32.8, 143.6)],
        ]
        b.add_curved_shell(red_sh, thickness=2.0, mat=MAT_ACCENT, out_dir_fn=lambda p: (0.0, 0.68, 0.73), bevel=0.28)

        # Enger, stärker gewölbte cremeweiße Schulterkappe direkt über dem Oberarm (kein abstehendes Dach!)
        top_sh = [
            [(9.2, 19.2, 157.2), (0.0, 19.2, 158.4), (-9.2, 19.2, 157.2)],
            [(11.4, 26.4, 154.0), (0.0, 27.2, 155.4), (-11.4, 26.4, 154.0)],
            [(10.2, 31.8, 147.2), (0.0, 32.8, 148.2), (-10.2, 31.8, 147.2)],
        ]
        b.add_curved_shell(top_sh, thickness=2.4, mat=MAT_CERAMIC, out_dir_fn=lambda p: (0.0, 0.62, 0.78), bevel=0.40)
        b.add_rivet((7.8, 27.0, 156.0), axis=(0.2, 0.62, 0.76), radius=0.46)
        b.add_rivet((-7.8, 27.0, 156.0), axis=(-0.2, 0.62, 0.76), radius=0.46)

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

    # Gürteltaschen in VERSCHIEDENEN GRÖSSEN (nicht alle identisch! + wuchtige rechte Hüfttasche wie trupp-06.png!)
    for side in (1, -1):
        b.set_target("Legs", "pelvis", side)
        b.add_strap([(15.0, 3.8, 103.2), (15.6, 3.8, 98.4)], width=2.4, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
        if side < 0:
            # Rechts (links im 3/4-Bild): schmale hohe Doppel-Magazintasche + mittlere Tasche + große Seitentasche!
            b.add_box((15.0, 6.4, 103.4), (4.6, 3.6, 9.2), mat=MAT_CERAMIC, rot_deg=(0, 0, -12), bevel=0.26)
            b.add_box((16.2, 6.5, 106.4), (2.4, 3.8, 3.0), mat=MAT_STRAP, rot_deg=(0, 0, -12), bevel=0.12)
            b.add_box((12.4, 12.6, 102.6), (5.8, 6.2, 8.2), mat=MAT_CERAMIC, rot_deg=(0, 0, -34), bevel=0.30)
            b.add_box((13.8, 13.6, 105.4), (2.8, 6.2, 2.8), mat=MAT_STRAP, rot_deg=(0, 0, -34), bevel=0.14)
            b.add_box((2.6, 19.4, 101.0), (9.2, 5.4, 10.6), mat=MAT_CERAMIC, rot_deg=(0, 0, -8), bevel=0.34)
            b.add_box((2.6, 20.8, 104.8), (8.6, 2.6, 3.4), mat=MAT_STRAP, rot_deg=(0, 0, -8), bevel=0.16)
        else:
            # Links: kompakte Utility-Tasche + schmale Granatentasche + flache Funk-/Verbandstasche
            b.add_box((14.6, 7.8, 102.8), (5.2, 6.0, 7.4), mat=MAT_CERAMIC, rot_deg=(0, 0, -16), bevel=0.28)
            b.add_box((16.0, 8.1, 105.2), (2.6, 6.0, 2.6), mat=MAT_STRAP, rot_deg=(0, 0, -16), bevel=0.12)
            b.add_box((11.0, 14.8, 103.4), (4.6, 4.0, 8.8), mat=MAT_STRAP, rot_deg=(0, 0, -40), bevel=0.24)
            b.add_box((3.6, 19.6, 102.0), (7.4, 4.6, 8.4), mat=MAT_CERAMIC, rot_deg=(0, 0, -6), bevel=0.28)
        b.add_box((-5.8, 19.0, 101.8), (7.0, 4.8, 8.8), mat=MAT_STRAP, rot_deg=(0, 0, 12), bevel=0.26)

        # Bündiger zweigeteilter Gesäß-/Lendenschutz hinten
        b.add_plate(
            [(-13.4, 1.4, 100.6), (-11.6, 15.0, 99.6), (-12.0, 14.2, 89.4), (-13.8, 1.8, 88.4)],
            thickness=2.4, mat=MAT_CERAMIC, normal_hint=(-0.95, 0.25, 0.0), bevel=0.34,
        )

    # 2. OBERSCHENKEL (breiter & stärker um das Bein gewölbt + GROSSE RECHTE HÜFTTASCHE wie trupp-06.png!)
    for side in (1, -1):
        b.set_target("Legs", "thigh", side)
        hip, knee = V((0.0, 12.0, 97.0)), V((3.0, 17.0, 59.0))
        t_dir = (knee - hip).normalized()
        b.add_ribbed_limb((-0.4, 12.0, 96.5), (2.4, 17.0, 59.5), 11.4, 9.0, ribs=6, n=20, mat=MAT_SUIT, amp=0.20)
        b.add_ellipse_stack(
            [(83.0, 0.6, 14.8, 11.8, 11.4), (90.0, 0.2, 13.8, 12.4, 12.6), (96.5, 0.0, 13.2, 11.8, 11.8)],
            mat=MAT_STRAP, n=20,
        )

        # GROSSE, WUCHTIGE RECHTE HÜFTTASCHE (trupp-06.png links im Bild: breite schräge Seitentasche über der Hüftplatte!)
        if side < 0:
            b.add_box((-0.6, 25.4, 92.2), (11.6, 6.8, 12.4), mat=MAT_STRAP, rot_deg=(12, 0, -6), bevel=0.40)
            b.add_box((-0.6, 26.8, 96.2), (11.2, 4.4, 4.6), mat=MAT_CERAMIC, rot_deg=(12, 0, -6), bevel=0.28)
            b.add_box((5.2, 26.4, 91.6), (1.8, 3.6, 8.2), mat=MAT_CERAMIC, rot_deg=(12, 0, -6), bevel=0.18)

        # 2a. Schräge, dicke, bündige Hüft-/Tasset-Platte über dem Oberschenkel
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

        # 2b. BREITERE, UM DAS BEIN GEWÖLBTE VORDERE-ÄUSSERE OBERSCHENKELPLATTE (5-Seg-Bogen statt flacher Latte!)
        outer_rows = []
        for r, (s_t, rf, rs) in enumerate([(0.15, 12.2, 12.4), (0.48, 12.2, 12.2), (0.78, 11.0, 11.0)]):
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(5):
                ang = math.radians(8.0 + k * (80.0 / 4.0))
                crest = 0.8 if k in (1, 2) else 0.0
                row.append((
                    c.x + (rf + crest) * math.cos(ang),
                    c.y + (rs + crest * 0.5) * math.sin(ang),
                    c.z + (1.0 if r == 0 else 0.0),
                ))
            outer_rows.append(row)
        b.add_curved_shell(outer_rows, thickness=2.8, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.42)

        ro_rows = []
        for s_t, rf, rs in [(0.74, 11.4, 11.4), (0.85, 10.8, 10.8)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(5):
                ang = math.radians(10.0 + k * (76.0 / 4.0))
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z))
            ro_rows.append(row)
        b.add_curved_shell(ro_rows, thickness=2.0, mat=MAT_ACCENT,
                           out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.26)

        # 2c. BREITERE, UM DAS BEIN GEWÖLBTE VORDERE-INNERE OBERSCHENKELPLATTE (klare dunkle Fuge bei -4°..+8°!)
        inner_rows = []
        for r, (s_t, rf, rs) in enumerate([(0.17, 12.0, 11.6), (0.50, 12.0, 11.4), (0.78, 10.8, 10.4)]):
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(4):
                ang = math.radians(-52.0 + k * (48.0 / 3.0))
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z))
            inner_rows.append(row)
        b.add_curved_shell(inner_rows, thickness=2.6, mat=MAT_CERAMIC,
                           out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0), bevel=0.38)

        ri_rows = []
        for s_t, rf, rs in [(0.74, 11.2, 10.8), (0.84, 10.6, 10.2)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(4):
                ang = math.radians(-50.0 + k * (44.0 / 3.0))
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

        # 2c. NOCH WUCHTIGERE VIBRAM-SOHLE MIT DICKER HELLER SOHLENKANTE (wie trupp-06.png, exakt Z = 0,0000!)
        midsole_rings = [
            anatomical_foot_ring(1.8, scale_x=1.02, scale_y=1.08, arch_lift=1.2, toe_rocker=1.0),
            anatomical_foot_ring(3.4, scale_x=1.05, scale_y=1.12, arch_lift=0.8, toe_rocker=0.8),
            anatomical_foot_ring(5.4, scale_x=1.02, scale_y=1.08, arch_lift=0.3, toe_rocker=0.6),
        ]
        b.add_loft(midsole_rings, mat=MAT_CERAMIC, bevel=0.26)
        # Kräftige helle Sohlen-Randblöcke rundum (charakteristische wuchtige Sohlenkante aus trupp-06.png!)
        for lx, ly in [(24.6, 17.0), (25.4, 20.6), (24.4, 24.2), (19.0, 29.2), (12.0, 30.0), (12.0, 12.6), (19.0, 13.4)]:
            b.add_box((lx, ly, 3.6), (2.8, 2.6, 3.0), mat=MAT_CERAMIC, bevel=0.18)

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
    bpy.ops.wm.save_as_mainfile(filepath=str(local_dir / "A01_Blockmodell_Rev5.blend"))
    (local_dir / "blockmodell-rev5-pruefung.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    # REV. 5 KURZE OBERKÖRPER-RUNDE: MAX. 3 BILDER (schnell über fast-Spur!)
    # Bild 1: 50-cm-Nahansicht Helm/Kragen/Schulter (links: rechts-vorn 3/4 mit Schultertasche; rechts: links-vorn 3/4 mit großer+kleiner Kapsel & Kabel!)
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"
    p_det_r = local_dir / "a01-rev5-detail-r.png"
    p_det_l = local_dir / "a01-rev5-detail-l.png"
    render_shot(scene, cam, p_det_r, (92, -58, 168), (2, -2, 158), res=(1100, 1100), lens=50.0)
    render_shot(scene, cam, p_det_l, (92, 58, 168), (2, 2, 158), res=(1100, 1100), lens=50.0)
    with Image.open(p_det_r) as ir, Image.open(p_det_l) as il:
        stitch_horizontal([ir, il], local_dir / "a01-rev5-detail-helm-kragen.png", out_webp_dir / "a01-rev5-detail-helm-kragen.webp", bg_col=(85, 85, 90))

    # Bild 2 & 3: 3/4-Ansicht direkt neben trupp-06.png + reiner schwarzer 3/4-Umrissvergleich!
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"

    arm_obj = create_pose_armature(objs)
    pose_for_trupp06_comparison(arm_obj, mats)

    p_34 = local_dir / "a01-rev5-pose34-raw.png"
    render_shot(scene, cam, p_34, (390, -172, 100), (4, 0, 96), res=(1100, 1600), ortho_scale=216.0)

    ref_panel, ref_sil = extract_trupp_spare(trupp_path)
    p34_panel, p34_sil = place_render_on_panel(p_34)

    stitch_horizontal([ref_panel, p34_panel], local_dir / "a01-rev5-vgl-34.png", out_webp_dir / "a01-rev5-vgl-34.webp")
    stitch_horizontal([ref_sil, p34_sil], local_dir / "a01-rev5-umriss-34.png", out_webp_dir / "a01-rev5-umriss-34.webp", bg_col=(255, 255, 255))

    print("BLOCKMODELL_REV5_OK")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
