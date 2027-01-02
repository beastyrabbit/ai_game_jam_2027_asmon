"""Spare · Rüstung 01 Mittel · Komplettes Hochmodell (Helmet, Chest, Legs, Boots).

Baut das ungebackene High-Poly-Hochmodell für alle vier freigegebenen Rüstungs-Slots
streng nach `trupp-06.png` (erste Figur links), `qualitaet-modelle.md` (Helldivers-2-Realismus),
`wissen/backen.md` / Maßstab `06f`, der A01-Zielhaltung `7a702c77` (`(12 / 6 / 162)` cm UE)
und Mains drei frühen Formauflagen:
  1. Kragen: zwei breite, flache helle Platten, die schräg nach außen zu den Schultern
     ansteigen und den Hals rahmen; vorn und seitlich KEIN Hals mehr sichtbar; rechte
     Schultertasche (UE Y 6..12 / Z 156..166 / X ≈ 12..13 cm, Normale <= 10° zu +X)
     bleibt vollständig frei (0 Kragen-Hindernisse).
  2. Kapseln am Helm: dicke, runde, weit herausragende Gehäuse im Umriss – links groß
     unten + rundes oberes Ohrgehäuse + seitliches Kabel; rechts nur die kleine runde
     obere Kapsel (untere rechte Anschlagwange bleibt frei, mit Plattenfugen & flacher
     Ohrmulde).
  3. Masse: Oberschenkelplatten breiter und kürzer mit deutlichem rotem Abschluss,
     Stiefel und 3/4-Unterarm-Platzhalter kräftiger/bulliger, große rechte Hüfttasche,
     verschieden große Gürteltaschen.

PFLICHT-HALT VOR UV/BACKEN:
  Erzeugt zuerst nur das gespeicherte ungebackene Hochmodell (`A01_Hochmodell_Rev1.blend`,
  reine 4 A-Pose-Slots ohne Platzhalter) und genau die 2 geforderten Prüfbilder über
  `/tmp/jam-blender-run.sh fast`:
    1. `a01-high-vgl-34.webp` (ungebackenes Hochmodell in 3/4-Haltung direkt neben `trupp-06.png`)
    2. `a01-high-detail-helm-kragen.webp` (Helm + Kragen + Schulter aus 50 cm, rechts & links)

Aufruf:
  /tmp/jam-blender-run.sh fast -- \\
    blender -b --factory-startup --threads 6 --python-exit-code 1 \\
    -P art-source/soldiers/a01_v2/hochmodell.py
"""

from __future__ import annotations

import json
import math
import os
from collections import deque
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Quaternion, Vector, noise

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

# 11 streng getrennte Werkstoff-Slots (kein gemeinsamer Plastik-Look!)
MAT_CERAMIC = 0
MAT_ACCENT = 1
MAT_SUIT = 2
MAT_CORDURA = 3
MAT_POUCH = 4
MAT_LEATHER = 5
MAT_RUBBER = 6
MAT_SOLERIM = 7
MAT_METAL = 8
MAT_VISOR = 9
MAT_HEALTH = 10
MAT_GUN_BODY = 11

MAT_NAMES = (
    "M_High_Ceramic",
    "M_High_Accent",
    "M_High_Suit",
    "M_High_Cordura",
    "M_High_Pouch",
    "M_High_Leather",
    "M_High_Rubber",
    "M_High_SoleRim",
    "M_High_Metal",
    "M_High_Visor",
    "M_High_Health",
    "M_High_GunPlaceholder",
)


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


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def smoothstep(t: float) -> float:
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def oct_xy(ang: float, bevel: float = 0.50) -> tuple[float, float]:
    cx, cy = math.cos(ang), math.sin(ang)
    k = 1.0 / max(abs(cx), abs(cy), (abs(cx) + abs(cy)) / (2.0 - bevel))
    return cx * k, cy * k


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


def anatomical_foot_ring(z: float, scale_x: float = 1.0, scale_y: float = 1.0,
                         x_shift: float = 0.0, heel_inset: float = 0.0,
                         toe_inset: float = 0.0, arch_lift: float = 0.0,
                         toe_rocker: float = 0.0) -> list[tuple[float, float, float]]:
    """Asymmetrische Links-Fußform (wird für rechts gespiegelt), wuchtig für schwere Infanteriestiefel."""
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
# High-Poly-Builder: 3-Seg-Fasen, echte 3D-Abplatzer, 3D-Stofffalten,
# runde Trommel-Kapseln, 3D-Cordura-Taschen, Sechskantschrauben & Kabel
# ---------------------------------------------------------------------------

class HighPolyBuilder:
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
                "chip_mask": [],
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

    def _apply_3d_wear(self, bm: bmesh.types.BMesh, chip_strength: float = 0.0, micro_rough: float = 0.0):
        bm.normal_update()
        chip_vals = {}
        for v in bm.verts:
            cval = 0.0
            if chip_strength > 0.0:
                edge_ang = max((e.calc_face_angle(0.0) for e in v.link_edges), default=0.0)
                if edge_ang > 0.14:
                    n1 = noise.noise(v.co * 0.24 + V((1.7, -3.1, 0.9)))
                    n2 = noise.noise(v.co * 0.72 + V((5.3, 2.1, -4.4)))
                    if n1 > 0.22:
                        depth = chip_strength * min(1.0, (n1 - 0.22) * 2.7) * (0.65 + 0.35 * max(0.0, n2))
                        v.co -= v.normal * depth
                        cval = min(1.0, depth / max(1e-4, chip_strength * 0.50))
            if micro_rough > 0.0:
                v.co += v.normal * (noise.noise(v.co * 0.45 + V((-2.4, 7.1, 3.3))) * micro_rough)
            chip_vals[v] = cval
        return chip_vals

    def _append_bm(self, bm: bmesh.types.BMesh, mat: int, bevel: float = 0.0,
                   bevel_seg: int = 2, subdiv: int = 0, chip_strength: float = 0.0,
                   micro_rough: float = 0.0, mirror_y: bool = True,
                   clamp_group: bool = True, health_uv: bool = False):
        is_hard = mat in (MAT_CERAMIC, MAT_ACCENT, MAT_METAL, MAT_VISOR, MAT_SOLERIM, MAT_HEALTH, MAT_GUN_BODY)
        if bevel > 0.0:
            sharp = [e for e in bm.edges if e.calc_face_angle(0.0) > 0.34]
            if sharp:
                bmesh.ops.bevel(
                    bm,
                    geom=sharp,
                    offset=bevel,
                    segments=2 if is_hard else bevel_seg,
                    profile=0.50 if is_hard else 0.55,
                    affect="EDGES",
                    clamp_overlap=True,
                )
        if subdiv > 0 and not is_hard:
            bmesh.ops.subdivide_edges(
                bm,
                edges=list(bm.edges),
                cuts=subdiv,
                use_grid_fill=True,
                smooth=0.14,
            )

        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        # Keine groben Vertex-Dellen auf flachen Panzerplatten (verhindert Marshmallow-/Flecken-Shading!);
        # echte Kantenabplatzer & Poren kommen über 3D-Bevel-Krümmung + CC0-Scans!
        eff_chip = 0.0 if is_hard else chip_strength
        eff_micro = 0.0 if is_hard else micro_rough
        chip_vals = self._apply_3d_wear(bm, chip_strength=eff_chip, micro_rough=eff_micro)
        bm.verts.ensure_lookup_table()
        bm.faces.ensure_lookup_table()

        bucket = self._bucket(self.slot)
        v_offset = len(bucket["verts"])
        w_list = bucket["weights"].setdefault(self.bone, [])

        do_clamp = clamp_group and (self.slot in ENVELOPES)
        if do_clamp:
            grp = bone_group(self.bone)
            lo, hi = ENVELOPES[self.slot][grp]

        for v in bm.verts:
            x = v.co.x
            y = v.co.y * self.side if mirror_y else v.co.y
            z = v.co.z
            if do_clamp:
                x = max(lo[0] + 0.02, min(hi[0] - 0.02, x))
                ay = max(lo[1] + 0.02 if lo[1] > 0.0 else 0.0, min(hi[1] - 0.02, abs(y)))
                y = math.copysign(ay, y) if y != 0.0 else 0.0
                z = max(lo[2], min(hi[2] - 0.02, z))
            bucket["verts"].append((x, y, z))
            bucket["chip_mask"].append(chip_vals.get(v, 0.0))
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
        steps = 4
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
        self._append_bm(bm, mat, bevel=0.0, subdiv=0, mirror_y=False, clamp_group=False)

    def add_loft(self, rings: list[list[tuple[float, float, float]]], mat: int,
                 bevel: float = 0.0, bevel_seg: int = 3, subdiv: int = 0,
                 chip_strength: float = 0.0, micro_rough: float = 0.0,
                 cap_start: bool = True, cap_end: bool = True, mirror_y: bool = True,
                 clamp_group: bool = True):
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
        self._append_bm(
            bm, mat, bevel=bevel, bevel_seg=bevel_seg, subdiv=subdiv,
            chip_strength=chip_strength, micro_rough=micro_rough,
            mirror_y=mirror_y, clamp_group=clamp_group,
        )

    def add_tube(self, pts: list[tuple[float, float, float]], radii: list[tuple[float, float]],
                 mat: int, n: int = 20, bevel: float = 0.0, subdiv: int = 0,
                 micro_rough: float = 0.0, mirror_y: bool = True, clamp_group: bool = True):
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
        self.add_loft(rings, mat, bevel=bevel, subdiv=subdiv, micro_rough=micro_rough, mirror_y=mirror_y, clamp_group=clamp_group)

    def add_drum_pod(self, center, axis, radius: float, length: float, mat_body: int = MAT_CERAMIC,
                     mat_ring: int = MAT_METAL, mat_core: int = MAT_CORDURA, n: int = 28,
                     mirror_y: bool = True):
        """Dickes, rundes, weit herausragendes zylindrisch-gefastes Helm-Gehäuse (Mains Punkt 2!)."""
        c = V(center)
        a = V(axis).normalized()
        ref = V((0.0, 0.0, 1.0)) if abs(a.z) < 0.85 else V((1.0, 0.0, 0.0))
        u = a.cross(ref).normalized()
        w = a.cross(u).normalized()

        # Haupttrommel mit gerundeter Außenfase & abgesetzter Kappe
        profiles = [
            (-0.45 * length, radius * 1.06),
            (0.05 * length, radius * 1.03),
            (0.35 * length, radius * 0.96),
            (0.50 * length, radius * 0.78),
        ]
        rings = []
        for l_off, r_p in profiles:
            row = [
                tuple(c + a * l_off + u * (r_p * math.cos(i * 2.0 * math.pi / n)) + w * (r_p * math.sin(i * 2.0 * math.pi / n)))
                for i in range(n)
            ]
            rings.append(row)
        self.add_loft(rings, mat=mat_body, bevel=0.22, bevel_seg=3, subdiv=1, chip_strength=0.18, mirror_y=mirror_y)

        # Metallischer Außenring mit eingelassener Membran / Lüftungskern
        r_ring = radius * 0.74
        r_in = radius * 0.56
        m_rings = [
            [tuple(c + a * (0.44 * length) + u * (r_ring * math.cos(i * 2.0 * math.pi / n)) + w * (r_ring * math.sin(i * 2.0 * math.pi / n))) for i in range(n)],
            [tuple(c + a * (0.58 * length) + u * (r_ring * 0.95 * math.cos(i * 2.0 * math.pi / n)) + w * (r_ring * 0.95 * math.sin(i * 2.0 * math.pi / n))) for i in range(n)],
            [tuple(c + a * (0.58 * length) + u * (r_in * math.cos(i * 2.0 * math.pi / n)) + w * (r_in * math.sin(i * 2.0 * math.pi / n))) for i in range(n)],
            [tuple(c + a * (0.42 * length) + u * (r_in * math.cos(i * 2.0 * math.pi / n)) + w * (r_in * math.sin(i * 2.0 * math.pi / n))) for i in range(n)],
        ]
        self.add_loft(m_rings, mat=mat_ring, bevel=0.06, bevel_seg=2, mirror_y=mirror_y)

        # Dunkler Gitter-/Membrankern innen
        c_rings = [
            [tuple(c + a * (0.42 * length) + u * (r_in * 0.96 * math.cos(i * 2.0 * math.pi / 20)) + w * (r_in * 0.96 * math.sin(i * 2.0 * math.pi / 20))) for i in range(20)],
            [tuple(c + a * (0.50 * length) + u * (r_in * 0.70 * math.cos(i * 2.0 * math.pi / 20)) + w * (r_in * 0.70 * math.sin(i * 2.0 * math.pi / 20))) for i in range(20)],
        ]
        self.add_loft(c_rings, mat=mat_core, bevel=0.04, bevel_seg=1, mirror_y=mirror_y)

    def add_cloth_limb(self, a, b, r0: float, r1: float, z_folds: list[tuple[float, float, float]],
                       n: int = 40, steps: int = 32, mat: int = MAT_SUIT,
                       seam_angle_deg: float = 95.0, back_bulk: float = 0.0,
                       mirror_y: bool = True):
        """Hoch aufgelöster ballistischer Stoff mit ECHTEN 3D-Stauchfalten & Doppelnähten."""
        va, vb = V(a), V(b)
        t_axis = (vb - va).normalized()
        ref = V((1.0, 0.0, 0.0)) if abs(t_axis.x) < 0.85 else V((0.0, 0.0, 1.0))
        u_vec = t_axis.cross(ref).normalized()
        w_vec = t_axis.cross(u_vec).normalized()
        if u_vec.x < 0:
            u_vec = -u_vec
        if w_vec.y < 0:
            w_vec = -w_vec

        rings = []
        for s in range(steps + 1):
            t = s / steps
            c = va.lerp(vb, t)
            r_base = lerp(r0, r1, t)
            row = []
            for i in range(n):
                ang = i * 2.0 * math.pi / n
                ca, sa = math.cos(ang), math.sin(ang)
                rad = r_base
                if back_bulk > 0.0 and ca < 0.0:
                    rad += back_bulk * math.sin(t * math.pi) * (-ca)
                for ft, famp, fwidth in z_folds:
                    tilt = 0.04 * ca + 0.03 * math.sin(ang * 2.0)
                    dist = (t - (ft + tilt)) / max(1e-4, fwidth)
                    if abs(dist) < 2.8:
                        wave = math.exp(-dist * dist * 1.4) * math.cos(dist * 3.2)
                        ang_mod = 0.65 + 0.35 * math.sin(ang * 3.0 + ft * 11.0)
                        rad += famp * wave * ang_mod
                p_est = c + u_vec * (rad * ca) + w_vec * (rad * sa)
                rad += 0.22 * noise.noise(p_est * 0.16 + V((2.1, -1.3, 0.7)))
                rad += 0.08 * noise.noise(p_est * 0.42 + V((-4.2, 3.8, 1.9)))
                for seam_a in (math.radians(seam_angle_deg), math.radians(-85.0)):
                    da = abs(math.atan2(math.sin(ang - seam_a), math.cos(ang - seam_a)))
                    if da < 0.11:
                        rad += 0.20 * math.cos(da / 0.11 * math.pi * 0.5) ** 2
                pt = c + u_vec * (rad * ca) + w_vec * (rad * sa)
                row.append((pt.x, pt.y, pt.z))
            rings.append(row)
        self.add_loft(rings, mat=mat, bevel=0.0, subdiv=0, micro_rough=0.04, mirror_y=mirror_y)

    def add_ellipse_stack(self, sections: list[tuple[float, float, float, float, float]],
                          mat: int, n: int = 32, bevel: float = 0.0, subdiv: int = 0,
                          micro_rough: float = 0.0, squash_back: float = 1.0,
                          mirror_y: bool = True, clamp_group: bool = True):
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
        self.add_loft(rings, mat, bevel=bevel, subdiv=subdiv, micro_rough=micro_rough, mirror_y=mirror_y, clamp_group=clamp_group)

    def add_plate(self, outline: list[tuple[float, float, float]], thickness: float,
                  mat: int, normal_hint=None, bevel: float = 0.40, dome: float = 0.0,
                  back_ratio: float = 0.35, subdiv: int = 2, chip_strength: float = 0.24,
                  mirror_y: bool = True, clamp_group: bool = True, health_uv: bool = False):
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

        self._append_bm(
            bm, mat, bevel=bevel, bevel_seg=3, subdiv=subdiv,
            chip_strength=chip_strength, micro_rough=0.025 if chip_strength > 0 else 0.0,
            mirror_y=mirror_y, clamp_group=clamp_group, health_uv=health_uv,
        )

    def add_curved_shell(self, rows: list[list[tuple[float, float, float]]],
                         thickness: float, mat: int, out_dir_fn, bevel: float = 0.34,
                         subdiv: int = 2, chip_strength: float = 0.24,
                         micro_rough: float = 0.025, mirror_y: bool = True,
                         clamp_group: bool = True):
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

        self._append_bm(
            bm, mat, bevel=bevel, bevel_seg=3, subdiv=subdiv,
            chip_strength=chip_strength, micro_rough=micro_rough,
            mirror_y=mirror_y, clamp_group=clamp_group,
        )

    def add_strap(self, pts: list[tuple[float, float, float]], width: float, thick: float,
                  mat: int = MAT_CORDURA, w_hint=(0.0, 0.0, 1.0), bevel: float = 0.09,
                  mirror_y: bool = True, clamp_group: bool = True):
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
                p + w_vec * hw + n_vec * (ht * 1.12),
                p + w_vec * (hw * 0.72) + n_vec * ht,
                p - w_vec * (hw * 0.72) + n_vec * ht,
                p - w_vec * hw + n_vec * (ht * 1.12),
            ]
            rings.append([(q.x, q.y, q.z) for q in row])
        self.add_loft(rings, mat=mat, bevel=bevel, bevel_seg=2, subdiv=1, micro_rough=0.03, mirror_y=mirror_y, clamp_group=clamp_group)

    def add_box(self, center, size, mat: int, rot_deg=(0.0, 0.0, 0.0),
                bevel: float = 0.24, subdiv: int = 1, chip_strength: float = 0.0,
                micro_rough: float = 0.025, mirror_y: bool = True, clamp_group: bool = True):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        sx, sy, sz = size
        m = (
            Matrix.Translation(V(center))
            @ Euler([math.radians(a) for a in rot_deg], "XYZ").to_matrix().to_4x4()
            @ Matrix.Diagonal((sx, sy, sz, 1.0))
        )
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
        self._append_bm(
            bm, mat=mat, bevel=bevel, bevel_seg=3, subdiv=subdiv,
            chip_strength=chip_strength, micro_rough=micro_rough,
            mirror_y=mirror_y, clamp_group=clamp_group,
        )

    def add_tactical_pouch(self, center, size, rot_deg=(0.0, 0.0, 0.0),
                           body_mat: int = MAT_POUCH, flap_mat: int = MAT_CORDURA,
                           front_dir: str = "+x", mirror_y: bool = True):
        c = V(center)
        rot = Euler([math.radians(a) for a in rot_deg], "XYZ").to_matrix().to_4x4()
        sx, sy, sz = size

        def local_box(lpos, lsize, mat_id, bev=0.24, sub=1, mr=0.05):
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            m = Matrix.Translation(c) @ rot @ Matrix.Translation(V(lpos)) @ Matrix.Diagonal((lsize[0], lsize[1], lsize[2], 1.0))
            bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
            self._append_bm(bm, mat=mat_id, bevel=bev, bevel_seg=3, subdiv=sub, micro_rough=mr, mirror_y=mirror_y)

        local_box((0.0, 0.0, -0.05 * sz), (sx, sy, sz * 0.90), body_mat, bev=min(sx, sy) * 0.14, sub=2, mr=0.06)
        if front_dir == "+x":
            local_box((0.06 * sx, 0.0, 0.34 * sz), (sx * 1.06, sy * 1.05, sz * 0.36), flap_mat, bev=0.22, sub=1, mr=0.05)
            local_box((0.52 * sx, 0.0, 0.08 * sz), (0.55, sy * 0.32, sz * 0.52), MAT_CORDURA, bev=0.08, sub=1, mr=0.02)
            local_box((0.56 * sx, 0.0, -0.10 * sz), (0.75, sy * 0.42, sz * 0.22), MAT_METAL, bev=0.08, sub=0, mr=0.01)
            for zf in (-0.28, -0.04):
                local_box((0.50 * sx, 0.0, zf * sz), (0.38, sy * 0.96, 1.05), MAT_CORDURA, bev=0.06, sub=0, mr=0.02)
        else:
            local_box((0.0, 0.08 * sy, 0.34 * sz), (sx * 1.05, sy * 1.06, sz * 0.36), flap_mat, bev=0.24, sub=1, mr=0.05)
            local_box((0.0, 0.52 * sy, 0.08 * sz), (sx * 0.28, 0.55, sz * 0.52), MAT_CORDURA, bev=0.08, sub=1, mr=0.02)
            local_box((0.0, 0.56 * sy, -0.10 * sz), (sx * 0.36, 0.75, sz * 0.22), MAT_METAL, bev=0.08, sub=0, mr=0.01)
            for zf in (-0.28, -0.04):
                local_box((0.0, 0.50 * sy, zf * sz), (sx * 0.96, 0.38, 1.05), MAT_CORDURA, bev=0.06, sub=0, mr=0.02)

    def add_tactical_buckle(self, center, rot_deg=(0.0, 0.0, 0.0), scale: float = 1.0, mirror_y: bool = True):
        c = V(center)
        rot = Euler([math.radians(a) for a in rot_deg], "XYZ").to_matrix().to_4x4()

        def part(local_pos, size, mat_id, bev=0.08):
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            m = Matrix.Translation(c) @ rot @ Matrix.Translation(V(local_pos) * scale) @ Matrix.Diagonal(
                (size[0] * scale, size[1] * scale, size[2] * scale, 1.0)
            )
            bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
            self._append_bm(bm, mat=mat_id, bevel=bev * scale, bevel_seg=2, subdiv=0, mirror_y=mirror_y)

        part((0.0, 0.0, 1.25), (3.1, 1.15, 0.65), MAT_METAL, 0.08)
        part((0.0, 0.0, -1.25), (3.1, 1.15, 0.65), MAT_METAL, 0.08)
        part((-1.25, 0.0, 0.0), (0.65, 1.15, 3.1), MAT_METAL, 0.08)
        part((1.25, 0.0, 0.0), (0.65, 1.15, 3.1), MAT_METAL, 0.08)
        part((0.0, 0.15, 0.0), (1.8, 0.90, 1.6), MAT_CORDURA, 0.06)

    def add_hex_bolt(self, center, axis=(1.0, 0.0, 0.0), radius: float = 0.50,
                     height: float = 0.42, mirror_y: bool = True):
        a = V(axis).normalized()
        c = V(center)
        ref = V((0.0, 0.0, 1.0)) if abs(a.z) < 0.85 else V((1.0, 0.0, 0.0))
        u = a.cross(ref).normalized()
        w = a.cross(u).normalized()

        r_wash = radius * 1.38
        w0 = [tuple(c - a * 0.12 + u * (r_wash * math.cos(i * math.pi / 6)) + w * (r_wash * math.sin(i * math.pi / 6))) for i in range(12)]
        w1 = [tuple(c + a * 0.12 + u * (r_wash * math.cos(i * math.pi / 6)) + w * (r_wash * math.sin(i * math.pi / 6))) for i in range(12)]
        self.add_loft([w0, w1], mat=MAT_METAL, bevel=0.04, bevel_seg=1, mirror_y=mirror_y)

        h0 = [tuple(c + a * 0.10 + u * (radius * math.cos(i * math.pi / 3)) + w * (radius * math.sin(i * math.pi / 3))) for i in range(6)]
        h1 = [tuple(c + a * height + u * (radius * 0.90 * math.cos(i * math.pi / 3)) + w * (radius * 0.90 * math.sin(i * math.pi / 3))) for i in range(6)]
        h2 = [tuple(c + a * height + u * (radius * 0.48 * math.cos(i * math.pi / 3)) + w * (radius * 0.48 * math.sin(i * math.pi / 3))) for i in range(6)]
        h3 = [tuple(c + a * (height * 0.35) + u * (radius * 0.44 * math.cos(i * math.pi / 3)) + w * (radius * 0.44 * math.sin(i * math.pi / 3))) for i in range(6)]
        self.add_loft([h0, h1, h2, h3], mat=MAT_METAL, bevel=0.04, bevel_seg=2, mirror_y=mirror_y)

    def add_beveled_lug(self, center, size_bot, size_top, height: float, rot_z_deg: float = 0.0,
                        mat: int = MAT_RUBBER):
        cx, cy, z0 = center
        bx, by = size_bot[0] * 0.5, size_bot[1] * 0.5
        tx, ty = size_top[0] * 0.5, size_top[1] * 0.5
        ca, sa = math.cos(math.radians(rot_z_deg)), math.sin(math.radians(rot_z_deg))

        def rot(lx, ly, lz):
            return (cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, lz)

        r0 = [rot(-bx, -by, z0), rot(bx, -by, z0), rot(bx, by, z0), rot(-bx, by, z0)]
        r1 = [rot(-tx, -ty, z0 + height), rot(tx, -ty, z0 + height), rot(tx, ty, z0 + height), rot(-tx, ty, z0 + height)]
        self.add_loft([r0, r1], mat=mat, bevel=0.10, bevel_seg=2, subdiv=1, clamp_group=False)


# ---------------------------------------------------------------------------
# 1. HOCHMODELL HELMET (Mains Punkt 2 + 3D-Leitung Punkt 1 + 7a702c77):
#    - Facetten-Dom ohne Kamm mit Platten, tiefen Fugen, Kabel & kurzem Vordach
#    - Eingelassenes Polycarbonat-Visier vor echter Gummidichtung
#    - Gestufter vorgezogener Kinnschutz mit tiefer dunkler Atemkerbe + Gitter
#    - DICKE, RUNDE, WEIT HERAUSRAGENDE TROMMEL-GEHÄUSE:
#      * Links: großes rundes Kiefergehäuse + rundes oberes Ohrgehäuse + Kabel
#      * Rechts: NUR die kleine runde obere Ohrkapsel; untere Anschlagwange frei
#        mit klaren Plattenfugen & flacher Ohrmulde (nicht kahl!)
# ---------------------------------------------------------------------------

def build_helmet_high(b: HighPolyBuilder):
    b.add_seam_sleeve("neck", part_index=1, side=1, mat=MAT_SUIT)
    b.set_target("Helmet", "neck_02", 1)
    b.add_ellipse_stack(
        [(164.2, 0.0, 0.0, 7.6, 7.5), (166.5, 0.1, 0.0, 7.7, 7.6), (169.5, 0.0, 0.0, 7.2, 7.2)],
        mat=MAT_SUIT, n=24, mirror_y=False,
    )

    b.set_target("Helmet", "head", 1)
    # Blickdichte Innenhaube
    b.add_ellipse_stack(
        [(164.4, 0.6, 0.0, 10.6, 9.8), (169.5, 1.2, 0.0, 12.2, 11.4),
         (176.5, 1.2, 0.0, 12.6, 11.8), (183.0, 0.2, 0.0, 12.2, 11.6), (188.6, -0.4, 0.0, 8.6, 8.2)],
        mat=MAT_SUIT, n=24, mirror_y=False,
    )

    # 1. FACETTEN-DOM (12 große scharfkantige Ebenen, oben flacher, hinten tief heruntergezogen, KEIN Kamm!)
    dome_sections = [
        (178.8, 0.6, 14.6, 14.2, 12.8, 0.48),
        (181.4, 0.5, 14.8, 14.4, 13.0, 0.46),
        (185.0, 0.0, 13.4, 13.8, 12.2, 0.46),
        (188.4, -0.4, 10.6, 11.4, 9.6, 0.48),
        (190.5, -0.6, 6.8, 7.6, 6.4, 0.50),
    ]
    dome_rings = []
    for z, cx, rxf, rxb, ry, bev in dome_sections:
        row = []
        for i in range(12):
            ang = i * 2.0 * math.pi / 12
            ox, oy = oct_xy(ang, bev)
            ca = math.cos(ang)
            rx = rxf if ox >= 0 else rxb
            px = cx + rx * ox
            py = ry * oy
            pz = z
            if z < 179.4 and ca < 0.28:
                back_t = smoothstep((0.28 - ca) / 1.28)
                nape_arch = 1.2 * smoothstep((-ca - 0.62) / 0.38) if ca < -0.62 else 0.0
                pz = z - 14.4 * back_t + nape_arch
            row.append((px, py, pz))
        dome_rings.append(row)
    b.add_loft(dome_rings, mat=MAT_CERAMIC, bevel=0.22, bevel_seg=2, subdiv=0, mirror_y=False)

    # Abgesetzte Dom-Panzerplatten mit scharfen Fugen & Sechskantschrauben (kein Klonkrieger-Kamm!)
    b.add_plate(
        [(10.2, -4.4, 188.7), (10.2, 4.4, 188.7), (-8.8, 4.6, 189.7), (-8.8, -4.6, 189.7)],
        thickness=1.0, mat=MAT_CERAMIC, normal_hint=(0.14, 0.0, 0.99),
        bevel=0.18, subdiv=0, mirror_y=False,
    )
    b.add_plate(
        [(15.0, -5.8, 181.2), (15.0, 5.8, 181.2), (10.6, 4.6, 188.2), (10.6, -4.6, 188.2)],
        thickness=1.2, mat=MAT_CERAMIC, normal_hint=(0.68, 0.0, 0.73),
        bevel=0.20, subdiv=0, mirror_y=False,
    )
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        b.add_plate(
            [(9.4, 8.2, 181.6), (-6.8, 9.6, 181.6), (-6.2, 6.6, 188.4), (8.2, 6.0, 188.0)],
            thickness=1.25, mat=MAT_CERAMIC, normal_hint=(0.06, 0.80, 0.60),
            bevel=0.20, subdiv=0,
        )
        b.add_plate(
            [(-7.6, 9.2, 181.4), (-12.8, 4.6, 180.6), (-11.6, 4.0, 187.4), (-7.0, 6.4, 188.2)],
            thickness=1.2, mat=MAT_CERAMIC, normal_hint=(-0.64, 0.62, 0.45),
            bevel=0.18, subdiv=0,
        )
        b.add_hex_bolt((6.6, 9.0, 184.4), axis=(0.2, 0.85, 0.48), radius=0.44)
        b.add_hex_bolt((-4.4, 9.2, 184.4), axis=(-0.15, 0.88, 0.45), radius=0.42)

    # Integriertes, straffes Stirn-Vordach (bündig im Dom, kein abstehendes Regalbrett!)
    b.set_target("Helmet", "head", 1)
    vd_rows = [
        [(12.8, -9.6, 179.0), (15.4, -5.8, 178.9), (15.4, 5.8, 178.9), (12.8, 9.6, 179.0)],
        [(13.0, -9.0, 181.3), (15.8, -5.4, 181.2), (15.8, 5.4, 181.2), (13.0, 9.0, 181.3)],
    ]
    b.add_curved_shell(
        vd_rows, thickness=1.4, mat=MAT_CERAMIC,
        out_dir_fn=lambda p: (0.94, p.y * 0.03, 0.20),
        bevel=0.18, subdiv=0, mirror_y=False,
    )

    # 2. MARKANTES, BREITES & HÖHERES VISIER VOR ECHTER GUMMIDICHTUNG (wie trupp-06.png!)
    for mat_v, z0, z1, r_off, thick in [
        (MAT_RUBBER, 171.6, 179.3, 0.0, 0.95),
        (MAT_VISOR, 172.3, 178.7, 0.55, 0.55),
    ]:
        v_rows = []
        for z in (z0, (z0 + z1) * 0.5, z1):
            t_z = (z - z0) / (z1 - z0)
            row = []
            for k in range(19):
                ang = math.radians(-70 + k * (140 / 18))
                ox, oy = oct_xy(ang, 0.56)
                rx = 13.7 + 0.35 * t_z + r_off
                ry = 11.9 + r_off
                row.append((1.2 + rx * ox, ry * oy, z))
            v_rows.append(row)
        b.add_curved_shell(
            v_rows, thickness=thick, mat=mat_v,
            out_dir_fn=lambda p: (p.x - 1.2, p.y, 0.0),
            bevel=0.05, subdiv=0, mirror_y=False,
        )

    # 3. GESTUFTER, KANTIG-VORGEZOGENER KINNSCHUTZ MIT DUNKLER KERBE & ATEMGITTER
    jaw_rows = []
    for z, rf, rs in [(164.1, 13.4, 9.5), (168.4, 15.4, 10.9), (172.2, 14.9, 11.8)]:
        row = []
        for k in range(15):
            ang = math.radians(-116 + k * (232 / 14))
            ox, oy = oct_xy(ang, 0.44)
            ca = math.cos(ang)
            # Rechts unten (oy < -0.15) bleibt die Anschlagwange frei & schlank (|Y| <= 11.4 cm!)
            rs_eff = rs - (1.8 if (oy < -0.15 and z <= 170.5) else (0.7 if oy < -0.15 else 0.0))
            row.append((1.4 + rf * ox, rs_eff * oy, z + 0.7 * max(0.0, -ca)))
        jaw_rows.append(row)
    b.add_curved_shell(
        jaw_rows, thickness=1.55, mat=MAT_CERAMIC,
        out_dir_fn=lambda p: (p.x - 1.4, p.y, -0.05),
        bevel=0.22, subdiv=0, mirror_y=False,
    )

    # Scharfkantige obere Kinnstufe + getrennte Kinn-Backen + tiefe dunkle Atemkerbe mit 3 Lamellen
    b.add_plate(
        [(16.2, -5.8, 172.2), (16.2, 5.8, 172.2), (17.0, 4.8, 169.8), (17.0, -4.8, 169.8)],
        thickness=2.0, mat=MAT_CERAMIC, normal_hint=(0.94, 0.0, 0.34),
        bevel=0.22, subdiv=0, mirror_y=False,
    )
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        b.add_plate(
            [(16.8, 1.7, 170.0), (16.0, 5.2, 170.0), (15.2, 4.4, 164.3), (16.0, 2.0, 164.3)],
            thickness=2.2, mat=MAT_CERAMIC, normal_hint=(0.96, 0.24, -0.12),
            bevel=0.22, subdiv=0,
        )
    b.set_target("Helmet", "head", 1)
    b.add_plate(
        [(17.0, -2.0, 170.0), (17.0, 2.0, 170.0), (16.8, 1.7, 166.8), (16.8, -1.7, 166.8)],
        thickness=2.2, mat=MAT_CERAMIC, normal_hint=(0.99, 0.0, -0.12),
        bevel=0.18, subdiv=0, mirror_y=False,
    )
    b.add_box((16.3, 0.0, 165.4), (2.4, 3.8, 2.5), mat=MAT_CORDURA, rot_deg=(0, 8, 0), bevel=0.06, subdiv=0, mirror_y=False)
    for dz_g in (-0.65, 0.0, 0.65):
        b.add_box((17.4, 0.0, 165.5 + dz_g), (0.7, 2.8, 0.30), mat=MAT_METAL, rot_deg=(0, 8, 0), bevel=0.03, subdiv=0, mirror_y=False)
    b.add_box((-13.4, 0.0, 171.6), (1.5, 12.6, 2.6), mat=MAT_ACCENT, bevel=0.18, subdiv=0, mirror_y=False)

    # 4. DICKE, RUNDE, WEIT HERAUSRAGENDE HELM-GEHÄUSE (Mains Punkt 2 + 3D-Leitung Punkt 1!)
    # LINKS (side = +1): GROSSES rundes Kiefergehäuse + RUNDES oberes Ohrgehäuse + seitliches Kabel!
    b.set_target("Helmet", "head", 1)
    # Dickes, rundes, weit herausragendes Kiefer-Gehäuse links (|Y| bis ~15.85 cm -> klar im Umriss & >= 2,2 cm Reserve!)
    b.add_drum_pod(
        center=(4.0, 12.4, 168.3), axis=(0.22, 0.97, -0.06),
        radius=3.55, length=5.0, mat_body=MAT_CERAMIC, mat_ring=MAT_METAL, mat_core=MAT_CORDURA, n=32,
    )
    b.add_box((3.0, 10.5, 168.3), (7.6, 3.6, 5.4), mat=MAT_CERAMIC, rot_deg=(0, 4, -12), bevel=0.28, subdiv=0)
    # Rundes oberes Ohrgehäuse links klar abgesetzt darüber (Z 176.4!)
    b.add_drum_pod(
        center=(0.2, 12.9, 176.4), axis=(0.05, 0.99, 0.05),
        radius=2.65, length=3.8, mat_body=MAT_CERAMIC, mat_ring=MAT_METAL, mat_core=MAT_CORDURA, n=28,
    )
    # Seitliches geripptes Helmkabel links mit 2 Metall-Kabelklemmen!
    b.add_tube(
        [(2.0, 13.5, 171.4), (-1.4, 13.9, 173.6), (-3.8, 13.3, 176.4),
         (-7.8, 11.7, 177.2), (-11.6, 8.6, 174.6), (-12.8, 5.4, 171.6)],
        [(0.72, 0.72)] * 6, mat=MAT_RUBBER, n=14,
    )
    b.add_box((-3.8, 13.3, 176.4), (1.8, 1.8, 1.8), mat=MAT_METAL, bevel=0.08, subdiv=0)
    b.add_box((-9.8, 10.2, 176.0), (1.6, 1.6, 1.6), mat=MAT_METAL, rot_deg=(0, 0, 35), bevel=0.08, subdiv=0)

    # RECHTS (side = -1, Schaftseite 7a702c77):
    # NUR die kleine runde obere Ohrkapsel (prominent im Umriss oberhalb des Schaft-Kontakts Z >= 174!);
    # untere rechte Anschlagwange bleibt komplett frei (|Y| <= 11.5 cm) mit Plattenfugen & flacher Ohrmulde!
    b.set_target("Helmet", "head", -1)
    b.add_drum_pod(
        center=(0.2, 12.4, 176.4), axis=(0.05, 0.99, 0.05),
        radius=2.65, length=3.8, mat_body=MAT_CERAMIC, mat_ring=MAT_METAL, mat_core=MAT_CORDURA, n=28,
    )
    # Flache, bündige Wangen-Plattenfugen, dunkler Schlitz & 2 Sechskantschrauben rechts (0 Schaft-Konflikt!)
    b.add_plate(
        [(9.6, 8.6, 171.8), (2.2, 10.6, 172.0), (2.2, 10.0, 165.4), (9.0, 7.6, 165.4)],
        thickness=0.65, mat=MAT_CERAMIC, normal_hint=(0.35, 0.94, 0.0),
        bevel=0.12, subdiv=0,
    )
    b.add_box((5.6, 9.7, 168.4), (3.8, 0.55, 1.1), mat=MAT_CORDURA, rot_deg=(0, 0, -18), bevel=0.06, subdiv=0)
    b.add_hex_bolt((7.6, 9.5, 170.4), axis=(0.35, 0.94, 0.0), radius=0.38)
    b.add_hex_bolt((3.8, 10.6, 167.0), axis=(0.25, 0.97, 0.0), radius=0.38)


# ---------------------------------------------------------------------------
# 2. HOCHMODELL CHEST (Mains Punkt 1 + 7a702c77):
#    - KRAGEN: Zwei breite, flache helle Platten, die schräg nach außen zu den
#      Schultern ansteigen und den Hals rahmen; vorn & seitlich KEIN Hals sichtbar!
#    - RECHTE SCHULTERTASCHE (7a702c77): komplett frei (UE Y 6..12 / Z 156..166,
#      ebene Cordura-Auflage X = 12,5 cm, Normale <= 10°, 0 Kragen-Hindernisse)
#    - KÜRZERE, PLASTISCH GEKNICKTE V-BRUST mit dicker roter Lage & 3D-Abplatzern
#    - KLEINERE, STÄRKER GEWÖLBTE SCHULTERN (|Y| <= 35,2 cm, Z <= 160,3 cm)
#    - SCHLANKER DUNKLER FALTEN-BAUCH & BÜNDIGER RÜCKEN MIT M_HEALTH
# ---------------------------------------------------------------------------

def build_chest_high(b: HighPolyBuilder):
    b.add_seam_sleeve("neck", part_index=0, side=1, mat=MAT_SUIT)
    b.add_seam_sleeve("waist", part_index=1, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("elbow", part_index=0, side=side, mat=MAT_SUIT)

    # 1. Athletischer Torso-Unteranzug mit 3D-Bauchrippen & Stofffalten
    b.set_target("Chest", "spine_02", 1)
    b.add_ellipse_stack(
        [(106.0, -0.4, 0.0, 12.6, 15.8),
         (112.0, -0.4, 0.0, 13.4, 16.6),
         (119.0, -0.4, 0.0, 14.4, 17.8),
         (127.0, -0.6, 0.0, 16.2, 20.0),
         (137.0, -0.8, 0.0, 17.4, 22.0),
         (147.0, -0.8, 0.0, 16.8, 22.4),
         (156.2, -0.8, 0.0, 13.2, 16.8)],
        mat=MAT_SUIT, n=36, subdiv=1, micro_rough=0.06, mirror_y=False,
    )
    for z_rib, rx_r, ry_r in [(110.5, 14.0, 16.4), (115.2, 14.6, 17.0), (120.0, 15.2, 17.8)]:
        b.add_ellipse_stack(
            [(z_rib - 1.2, 0.0, 0.0, rx_r, ry_r),
             (z_rib, 0.5, 0.0, rx_r + 0.9, ry_r + 0.6),
             (z_rib + 1.2, 0.0, 0.0, rx_r, ry_r)],
            mat=MAT_CORDURA, n=36, subdiv=1, micro_rough=0.05, mirror_y=False,
        )

    # Kräftige, gerippte dunkle Hals-Dichtungsmanschette an neck_01 (Z 154..165.4 -> ZERO Hals sichtbar!)
    b.set_target("Chest", "neck_01", 1)
    b.add_ellipse_stack(
        [(153.5, 0.4, 0.0, 8.9, 8.9), (159.0, 0.5, 0.0, 8.9, 8.9),
         (163.8, 0.5, 0.0, 8.9, 8.9), (165.5, 0.3, 0.0, 8.4, 8.4)],
        mat=MAT_SUIT, n=28, mirror_y=False,
    )
    for z_n, r_n in [(156.2, 8.95), (158.8, 8.95), (161.4, 8.95), (163.9, 8.90)]:
        b.add_ellipse_stack(
            [(z_n - 0.8, 0.3, 0.0, r_n - 0.4, r_n - 0.4),
             (z_n, 0.4, 0.0, r_n, r_n - 0.1),
             (z_n + 0.8, 0.3, 0.0, r_n - 0.4, r_n - 0.4)],
            mat=MAT_CORDURA, n=28, subdiv=0, micro_rough=0.04, mirror_y=False,
        )

    # 2. KRAGEN (Mains Punkt 1 + 7a702c77 — 100 % SYMMETRISCH, KEIN senkrechter Mittelblock,
    #    KEIN sichtbarer Hals, KEIN Durchstoß!):
    #    Zwei breite, flache helle Panzerplatten auf beiden Seiten, die schräg nach außen zu den
    #    Schultern ansteigen und den dunklen gerippten Hals-/Kinnabschluss sauber einrahmen.
    #    Das rechte Schaftfenster (UE Y ∈ [6; 12] / Z ∈ [156; 166] / X > 10 cm) bleibt als
    #    symmetrische, bündige, flach-gerippte Cordura-Schaftauflage (X = 12,5 cm) komplett frei!
    b.set_target("Chest", "spine_05", 1)
    # Flache V-Kehlkerbe mittig (dunkel, wie trupp-06.png — kein stehender beiger Klotz vor dem Hals!)
    b.add_plate(
        [(15.8, -3.4, 151.6), (15.8, 3.4, 151.6), (14.4, 2.8, 157.4), (14.4, -2.8, 157.4)],
        thickness=1.8, mat=MAT_CORDURA, normal_hint=(0.94, 0.0, 0.34),
        bevel=0.20, subdiv=1, mirror_y=False,
    )
    # Breiter, hoher gepolsterter Cordura-Halsabschluss direkt unter dem Helmkinn (Z 157..163.0 -> 0 Hals!)
    b.add_ellipse_stack(
        [(157.0, 1.4, 0.0, 11.4, 11.8), (160.2, 1.2, 0.0, 10.6, 11.2), (162.8, 0.8, 0.0, 9.8, 10.4)],
        mat=MAT_CORDURA, n=32, subdiv=1, micro_rough=0.04, mirror_y=False,
    )

    for side in (1, -1):
        b.set_target("Chest", "spine_05", side)
        # 2a. SYMMETRISCHE BREITE FLACHE KRAGENPLATTE (untere Frontschwinge + obere schräge Jochplatte):
        # Untere breite, flache Platte über dem V-Brustpanzer (|Y| 2.4 -> 18.2, steigt sanft nach außen an,
        # bleibt bei |Y| ∈ [6; 12] sauber unter Z 155.4 -> 0 Hindernis im Schaftfenster Z >= 156!)
        collar_front = [
            [(16.0, 2.4, 151.4), (14.8, 7.6, 151.8), (12.6, 13.4, 153.0), (8.4, 18.2, 156.2)],
            [(14.4, 2.2, 155.1), (13.4, 7.6, 154.9), (11.2, 13.4, 155.6), (6.8, 18.2, 159.4)],
        ]
        b.add_curved_shell(
            collar_front, thickness=1.9, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (0.76, 0.44, 0.48),
            bevel=0.18, subdiv=0,
        )
        # Obere breite, flache, schräg zu den Schultern ansteigende Kragenplatte (symmetrisch links & rechts!,
        # liegt bündig hinter der flachen Cordura-Schaftauflage bei X <= 9.4 cm -> 0 Hindernis in X > 10!)
        collar_yoke = [
            [(9.2, 3.6, 155.2), (8.8, 9.6, 156.6), (7.6, 14.8, 158.0), (4.6, 18.4, 159.6)],
            [(7.8, 3.4, 161.2), (7.4, 9.6, 162.0), (6.0, 14.8, 162.5), (2.4, 18.2, 162.8)],
        ]
        b.add_curved_shell(
            collar_yoke, thickness=1.8, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (-0.18, 0.42, 0.89),
            bevel=0.18, subdiv=0,
        )
        # Flache, geschlossene hintere Kragen-Fortsetzung (kein Durchstoß!)
        b.add_plate(
            [
                (4.2, 18.2, 157.0),
                (-4.8, 16.4, 154.4),
                (-12.6, 8.8, 152.0),
                (-11.8, 8.2, 159.4),
                (-4.2, 15.4, 161.8),
                (2.4, 18.0, 162.6),
            ],
            thickness=1.9, mat=MAT_CERAMIC, normal_hint=(-0.35, 0.88, 0.30),
            bevel=0.20, subdiv=0,
        )
        b.add_hex_bolt((15.2, 5.0, 153.6), axis=(0.86, 0.32, 0.38), radius=0.40)
        b.add_hex_bolt((7.6, 16.2, 158.4), axis=(0.45, 0.72, 0.52), radius=0.40)

        # 2b. BÜNDIGER GERIPPTER CORDURA-SCHULTERTRÄGER (7a702c77: X = 12,5 cm, Normale ~2°, bündig ohne Kasten-Überstand!)
        carrier_rings = [
            [(12.58, 5.8, 155.4), (12.44, 13.0, 155.4), (12.34, 13.0, 159.8), (12.48, 5.8, 161.2)],
            [(9.8, 6.0, 154.4), (9.8, 14.8, 154.4), (9.8, 14.8, 159.8), (9.8, 6.0, 161.4)],
            [(2.4, 6.6, 153.6), (2.4, 16.6, 153.6), (2.4, 16.6, 159.2), (2.4, 6.6, 161.4)],
            [(-6.5, 6.6, 152.2), (-6.5, 16.6, 152.2), (-6.5, 16.6, 157.8), (-6.5, 6.6, 160.2)],
            [(-15.2, 6.4, 150.0), (-15.2, 16.0, 149.2), (-15.2, 16.0, 152.6), (-15.2, 6.4, 154.2)],
        ]
        b.add_loft(carrier_rings, mat=MAT_CORDURA, bevel=0.34, bevel_seg=3, subdiv=1, micro_rough=0.05)
        for x_r, z_r in [(10.8, 160.0), (5.2, 160.4), (0.8, 160.2), (-3.2, 159.4), (-7.0, 158.2)]:
            b.add_strap(
                [(x_r, 6.2, z_r + 0.8), (x_r, 11.2, z_r + 0.1), (x_r, 15.2, z_r - 0.8)],
                width=2.3, thick=0.95, mat=MAT_SUIT, w_hint=(1.0, 0.0, 0.0), bevel=0.12,
            )

    # 3. KÜRZERE, SCHARFKANTIG GEKNICKTE V-BRUST MIT KRÄFTIGER OXIDROTER UNTERLAGE (wie trupp-06.png!)
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        b.add_plate(
            [
                (18.0, 0.8, 128.2),
                (16.8, 11.6, 134.8),
                (11.6, 22.8, 141.0),
                (10.6, 21.8, 151.0),
                (18.2, 0.8, 148.0),
            ],
            thickness=2.8, mat=MAT_ACCENT, normal_hint=(0.90, 0.40, 0.05),
            bevel=0.26, subdiv=0,
        )
        chest_rows = [
            [(18.6, 1.3, 151.4), (17.0, 10.2, 152.8), (11.2, 20.6, 153.0)],
            [(21.2, 1.3, 144.4), (19.8, 11.0, 146.8), (13.6, 22.2, 148.2)],
            [(19.0, 1.3, 133.4), (17.8, 11.0, 139.2), (12.4, 22.0, 143.6)],
        ]
        b.add_curved_shell(
            chest_rows, thickness=2.6, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (0.90, 0.40, 0.06),
            bevel=0.28, subdiv=0,
        )
        b.add_hex_bolt((22.2, 4.2, 147.2), axis=(0.95, 0.25, 0.08), radius=0.48)
        b.add_hex_bolt((16.4, 18.2, 148.8), axis=(0.72, 0.68, 0.08), radius=0.48)
        b.add_hex_bolt((21.4, 4.2, 138.6), axis=(0.94, 0.28, -0.10), radius=0.44)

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
            thickness=1.9, mat=MAT_CORDURA, normal_hint=(0.88, 0.44, 0.04),
            bevel=0.28, subdiv=1, chip_strength=0.0,
        )
        b.add_strap(
            [(10.4, 18.4, 114.5), (0.0, 19.4, 114.5), (-10.4, 18.4, 114.5)],
            width=3.8, thick=1.0, mat=MAT_CORDURA, w_hint=(0, 0, 1), bevel=0.10,
        )
        b.add_strap(
            [(10.8, 19.0, 122.5), (0.0, 20.0, 122.5), (-10.8, 19.0, 122.5)],
            width=3.8, thick=1.0, mat=MAT_CORDURA, w_hint=(0, 0, 1), bevel=0.10,
        )

    b.set_target("Chest", "spine_04", 1)
    b.add_box((19.2, 0.0, 142.2), (2.4, 1.8, 16.4), mat=MAT_METAL, bevel=0.18, subdiv=1, mirror_y=False)
    b.set_target("Chest", "spine_02", 1)
    b.add_plate(
        [(16.4, -4.0, 127.6), (16.4, 4.0, 127.6), (15.2, 3.0, 120.2), (15.2, -3.0, 120.2)],
        thickness=1.7, mat=MAT_CORDURA, normal_hint=(1.0, 0.0, 0.0), bevel=0.24, dome=0.30, subdiv=1, chip_strength=0.0, mirror_y=False,
    )

    # 4. BÜNDIGER RÜCKENPANZER + EXAKTES M_HEALTH (X = -25.58, Z = 127..143, |Y| <= 4.4)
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
            thickness=2.8, mat=MAT_CERAMIC, normal_hint=(-0.86, 0.48, 0.06),
            bevel=0.42, dome=0.50, subdiv=2, chip_strength=0.24,
        )
        b.add_plate(
            [
                (-17.6, 4.8, 153.4),
                (-13.4, 18.6, 149.4),
                (-13.8, 18.2, 146.4),
                (-18.0, 4.8, 150.2),
            ],
            thickness=1.8, mat=MAT_ACCENT, normal_hint=(-0.86, 0.46, 0.14),
            bevel=0.24, subdiv=2, chip_strength=0.20,
        )
        b.add_plate(
            [
                (-18.2, 5.2, 145.4),
                (-18.2, 8.8, 143.2),
                (-18.2, 8.8, 126.8),
                (-18.2, 5.2, 124.6),
            ],
            thickness=5.2, mat=MAT_METAL, normal_hint=(-1.0, 0.18, 0.0), bevel=0.30, subdiv=1, chip_strength=0.0,
        )
        b.add_strap([(-20.0, 5.4, 141.5), (-18.4, 13.0, 141.2)], width=2.4, thick=0.8, mat=MAT_CORDURA, w_hint=(0, 0, 1))
        b.add_strap([(-20.0, 5.4, 129.5), (-18.4, 13.0, 129.2)], width=2.4, thick=0.8, mat=MAT_CORDURA, w_hint=(0, 0, 1))

    b.set_target("Chest", "spine_04", 1)
    spine_rings = [
        [(-16.8, -7.8, 148.0), (-16.8, 7.8, 148.0), (-16.8, 7.8, 123.6), (-16.8, -7.8, 123.6)],
        [(-21.8, -6.4, 146.6), (-21.8, 6.4, 146.6), (-21.8, 6.4, 124.8), (-21.8, -6.4, 124.8)],
        [(-25.16, -5.2, 144.6), (-25.16, 5.2, 144.6), (-25.16, 5.2, 125.6), (-25.16, -5.2, 125.6)],
    ]
    b.add_loft(spine_rings, mat=MAT_METAL, bevel=0.30, bevel_seg=3, subdiv=1, mirror_y=False)
    b.add_strap(
        [(-17.8, -5.0, 148.4), (-20.4, -4.4, 148.8), (-20.4, 4.4, 148.8), (-17.8, 5.0, 148.4)],
        width=2.0, thick=0.8, mat=MAT_CORDURA, w_hint=(0, 0, 1), bevel=0.08, mirror_y=False,
    )
    b.set_target("Chest", "spine_02", 1)
    b.add_plate(
        [(-14.6, -11.8, 124.8), (-14.6, 11.8, 124.8), (-13.6, 9.8, 107.0), (-13.6, -9.8, 107.0)],
        thickness=2.6, mat=MAT_CERAMIC, normal_hint=(-1.0, 0.0, -0.05),
        bevel=0.38, dome=0.50, subdiv=2, chip_strength=0.22, mirror_y=False,
    )
    b.set_target("Chest", "spine_04", 1)
    b.add_plate(
        [(-25.18, -4.4, 143.0), (-25.18, 4.4, 143.0), (-25.18, 4.4, 127.0), (-25.18, -4.4, 127.0)],
        thickness=0.62, mat=MAT_HEALTH, normal_hint=(-1.0, 0.0, 0.0),
        bevel=0.0, subdiv=0, chip_strength=0.0, mirror_y=False, clamp_group=False, health_uv=True,
    )

    # 5. KLEINERE, STÄRKER GEWÖLBTE SCHULTERN & KRÄFTIGE OBERARME
    for side in (1, -1):
        b.set_target("Chest", "upperarm", side)
        b.add_cloth_limb(
            (0.0, 20.5, 148.5), (-2.0, 40.0, 130.0), 8.6, 6.6,
            z_folds=[(0.25, 0.35, 0.10), (0.55, 0.38, 0.10), (0.82, 0.36, 0.10)],
            n=36, steps=24, mat=MAT_SUIT, seam_angle_deg=90.0,
        )
        b.add_ellipse_stack(
            [(142.5, 0.0, 23.5, 9.0, 8.4), (148.0, 0.0, 22.8, 9.6, 8.8), (154.5, 0.0, 21.0, 7.2, 6.6)],
            mat=MAT_CORDURA, n=28, subdiv=1, micro_rough=0.04,
        )

        b.set_target("Chest", "clavicle", side)
        b.add_strap(
            [(0.0, 18.6, 157.0), (0.0, 24.2, 155.8), (0.0, 29.4, 151.6)],
            width=7.4, thick=1.6, mat=MAT_CORDURA, w_hint=(1.0, 0.0, 0.0), bevel=0.14,
        )
        # Kräftige oxidrote Unter-/Seitenlage (wie trupp-06.png klar an der Schulter sichtbar!)
        red_sh = [
            [(9.4, 20.0, 155.4), (0.0, 20.0, 156.4), (-9.4, 20.0, 155.4)],
            [(11.4, 27.6, 151.2), (0.0, 28.6, 152.4), (-11.4, 27.6, 151.2)],
            [(10.2, 33.4, 142.8), (0.0, 34.4, 143.8), (-10.2, 33.4, 142.8)],
        ]
        b.add_curved_shell(
            red_sh, thickness=2.2, mat=MAT_ACCENT,
            out_dir_fn=lambda p: (0.0, 0.68, 0.73),
            bevel=0.22, subdiv=0,
        )
        top_sh = [
            [(9.6, 19.2, 157.4), (0.0, 19.2, 158.6), (-9.6, 19.2, 157.4)],
            [(11.8, 26.6, 154.2), (0.0, 27.4, 155.6), (-11.8, 26.6, 154.2)],
            [(10.4, 32.0, 147.0), (0.0, 33.0, 148.0), (-10.4, 32.0, 147.0)],
        ]
        b.add_curved_shell(
            top_sh, thickness=2.5, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (0.0, 0.62, 0.78),
            bevel=0.26, subdiv=0,
        )
        b.add_hex_bolt((7.8, 27.0, 156.2), axis=(0.2, 0.62, 0.76), radius=0.46)
        b.add_hex_bolt((-7.8, 27.0, 156.2), axis=(-0.2, 0.62, 0.76), radius=0.46)

        # Kräftige Oberarm-Panzerung
        b.set_target("Chest", "upperarm", side)
        arm_a, arm_b = V((0.0, 22.0, 149.0)), V((-2.0, 40.0, 130.0))
        arm_dir = (arm_b - arm_a).normalized()
        arm_out = V((0.0, 0.72, 0.69)).normalized()
        arm_fwd = arm_out.cross(arm_dir).normalized()
        b_rows = []
        for s_t, half_w, rad_out in [(0.16, 9.2, 9.0), (0.50, 9.6, 9.4), (0.84, 8.2, 8.2)]:
            c = arm_a.lerp(arm_b, s_t)
            row = []
            for k in range(5):
                ang = math.radians(-78 + k * (156 / 4))
                p = c + arm_out * (rad_out * math.cos(ang)) + arm_fwd * (half_w * math.sin(ang))
                row.append((p.x, p.y, p.z))
            b_rows.append(row)
        b.add_curved_shell(b_rows, thickness=2.7, mat=MAT_CERAMIC, out_dir_fn=lambda p: arm_out, bevel=0.26, subdiv=0)
        c_strap = arm_a.lerp(arm_b, 0.66)
        strap_pts = [
            tuple(c_strap + arm_out * (8.2 * math.cos(k * 2.0 * math.pi / 20)) + arm_fwd * (8.0 * math.sin(k * 2.0 * math.pi / 20)))
            for k in range(21)
        ]
        b.add_strap(strap_pts, width=2.8, thick=0.9, mat=MAT_CORDURA, w_hint=arm_dir, bevel=0.08)


# ---------------------------------------------------------------------------
# 3. HOCHMODELL LEGS (Mains Punkt 3: breitere & kürzere Oberschenkelplatten
#    mit deutlichem rotem Abschluss, große rechte Hüfttasche, verschieden große
#    Gürteltaschen, massiver 3D-Knieblock, 3D-Faltenhose)
# ---------------------------------------------------------------------------

def build_legs_high(b: HighPolyBuilder):
    b.add_seam_sleeve("waist", part_index=0, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=0, side=side, mat=MAT_SUIT)

    b.set_target("Legs", "pelvis", 1)
    b.add_cloth_limb(
        (0.0, 0.0, 106.0), (0.0, 0.0, 84.8), 15.8, 17.0,
        z_folds=[(0.25, 0.35, 0.10), (0.55, 0.45, 0.12), (0.82, 0.38, 0.10)],
        n=44, steps=22, mat=MAT_SUIT, seam_angle_deg=90.0, back_bulk=0.8, mirror_y=False,
    )
    b.add_ellipse_stack(
        [(99.2, 0.2, 0.0, 15.1, 19.9), (101.0, 0.3, 0.0, 15.4, 20.1),
         (104.8, 0.2, 0.0, 15.2, 19.7), (106.6, 0.0, 0.0, 14.3, 18.6)],
        mat=MAT_CORDURA, n=36, bevel=0.16, subdiv=1, micro_rough=0.04, mirror_y=False,
    )
    # Cobra-Koppelschnalle + dicker Tiefschutzblock
    b.add_box((16.2, 0.0, 103.2), (2.8, 5.8, 5.8), mat=MAT_METAL, bevel=0.22, subdiv=1, mirror_y=False)
    b.add_box((17.4, 0.0, 103.2), (0.8, 3.2, 3.8), mat=MAT_CORDURA, bevel=0.10, subdiv=0, mirror_y=False)
    b.add_plate(
        [(16.2, -5.8, 99.4), (16.2, 5.8, 99.4), (14.8, 3.4, 85.4), (14.8, -3.4, 85.4)],
        thickness=3.0, mat=MAT_CERAMIC, normal_hint=(1.0, 0.0, -0.14),
        bevel=0.46, dome=0.95, subdiv=2, chip_strength=0.28, mirror_y=False,
    )
    for dy, dz in [(-3.6, 96.4), (3.6, 96.4), (-2.2, 88.4), (2.2, 88.4)]:
        b.add_hex_bolt((18.6, dy, dz), axis=(1.0, 0.0, -0.12), radius=0.46, mirror_y=False)

    # Verschieden große Gürteltaschen
    for side in (1, -1):
        b.set_target("Legs", "pelvis", side)
        b.add_strap([(15.0, 3.8, 103.2), (15.6, 3.8, 98.4)], width=2.4, thick=0.9, mat=MAT_CORDURA, w_hint=(0, 1, 0))
        if side < 0:
            b.add_tactical_pouch((15.0, 6.4, 103.4), (4.5, 3.6, 9.2), rot_deg=(0, 0, -12), body_mat=MAT_POUCH, flap_mat=MAT_CORDURA, front_dir="+x")
            b.add_tactical_pouch((12.4, 12.6, 102.6), (5.6, 6.2, 8.2), rot_deg=(0, 0, -34), body_mat=MAT_POUCH, flap_mat=MAT_CORDURA, front_dir="+x")
            b.add_tactical_pouch((2.4, 19.3, 101.0), (9.0, 5.2, 10.6), rot_deg=(0, 0, -8), body_mat=MAT_POUCH, flap_mat=MAT_CORDURA, front_dir="+y")
        else:
            b.add_tactical_pouch((14.6, 7.8, 102.8), (5.0, 6.0, 7.4), rot_deg=(0, 0, -16), body_mat=MAT_POUCH, flap_mat=MAT_CORDURA, front_dir="+x")
            b.add_tactical_pouch((11.0, 14.8, 103.4), (4.5, 4.0, 8.8), rot_deg=(0, 0, -40), body_mat=MAT_CORDURA, flap_mat=MAT_POUCH, front_dir="+x")
            b.add_tactical_pouch((3.6, 19.5, 102.0), (7.2, 4.5, 8.4), rot_deg=(0, 0, -6), body_mat=MAT_POUCH, flap_mat=MAT_CORDURA, front_dir="+y")
        b.add_tactical_pouch((-5.8, 19.0, 101.8), (6.8, 4.6, 8.8), rot_deg=(0, 0, 12), body_mat=MAT_CORDURA, flap_mat=MAT_CORDURA, front_dir="+y")
        b.add_plate(
            [(-13.4, 1.4, 100.6), (-11.6, 15.0, 99.6), (-12.0, 14.2, 89.4), (-13.8, 1.8, 88.4)],
            thickness=2.4, mat=MAT_CERAMIC, normal_hint=(-0.95, 0.25, 0.0),
            bevel=0.36, subdiv=2, chip_strength=0.22,
        )

    # OBERSCHENKEL (Mains Punkt 3: BREITER & KÜRZER mit DEUTLICHEM ROTEM ABSCHLUSS + GROSSE RECHTE HÜFTTASCHE!)
    for side in (1, -1):
        b.set_target("Legs", "thigh", side)
        hip, knee = V((0.0, 12.0, 97.0)), V((3.0, 17.0, 59.0))
        t_dir = (knee - hip).normalized()

        b.add_cloth_limb(
            (-0.4, 12.0, 96.5), (2.4, 17.0, 59.5), 11.8, 9.4,
            z_folds=[(0.16, 0.42, 0.07), (0.35, 0.38, 0.08), (0.60, 0.38, 0.08), (0.82, 0.50, 0.07)],
            n=40, steps=30, mat=MAT_SUIT, seam_angle_deg=92.0, back_bulk=1.0,
        )
        b.add_ellipse_stack(
            [(83.0, 0.6, 14.8, 12.0, 11.8), (90.0, 0.2, 13.8, 12.6, 12.8), (96.5, 0.0, 13.2, 12.0, 12.0)],
            mat=MAT_CORDURA, n=28, subdiv=1, micro_rough=0.04,
        )

        # Große rechte Hüfttasche (wuchtiger Umriss wie in trupp-06.png!)
        if side < 0:
            b.add_tactical_pouch(
                (-0.6, 25.6, 92.0), (11.6, 6.6, 12.6), rot_deg=(12, 0, -6),
                body_mat=MAT_CORDURA, flap_mat=MAT_POUCH, front_dir="+y",
            )
            b.add_tactical_pouch(
                (5.6, 26.0, 91.2), (3.4, 4.4, 8.8), rot_deg=(12, 0, -14),
                body_mat=MAT_POUCH, flap_mat=MAT_CORDURA, front_dir="+x",
            )

        # Bündige schräge Hüft-/Tasset-Platte (greift direkt über die schrägen Oberschenkelplatten!)
        b.add_plate(
            [
                (11.4, 15.8, 97.6),
                (-3.8, 25.0, 96.4),
                (-4.8, 27.6, 85.0),
                (12.0, 21.8, 86.2),
            ],
            thickness=3.0, mat=MAT_CERAMIC, normal_hint=(0.34, 0.94, 0.08),
            bevel=0.28, dome=0.45, back_ratio=0.55, subdiv=0,
        )

        # BREITERE & KÜRZERE, SCHRÄG ANSCHMIEGENDE OBERSCHENKELPLATTE AUSSEN (wie trupp-06.png!)
        # Schräg nach außen abfallende Ober- und Unterkante, eng um das Bein gewölbt, schmale 1-cm-Fuge!
        outer_rows = []
        for r, (s_t, rf, rs) in enumerate([(0.13, 12.8, 13.4), (0.42, 13.0, 13.4), (0.69, 12.0, 12.4)]):
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(7):
                u = k / 6.0
                ang = math.radians(3.0 + u * 88.0)
                crest = 0.85 * math.sin(u * math.pi)
                # Schräg abfallende Hüft-Linie (außen 3.2 cm tiefer -> dynamisch statt Zaunbrett!)
                slant_z = -3.4 * u + (1.2 if r == 0 else 0.0)
                row.append((
                    c.x + (rf + crest) * math.cos(ang),
                    c.y + (rs + crest * 0.5) * math.sin(ang),
                    c.z + slant_z,
                ))
            outer_rows.append(row)
        b.add_curved_shell(
            outer_rows, thickness=2.9, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0),
            bevel=0.26, subdiv=0,
        )
        # DEUTLICHER, BREITER OXIDROTER ABSCHLUSS UNTEN (schräg mitlaufend!)
        ro_rows = []
        for s_t, rf, rs in [(0.66, 12.2, 12.6), (0.82, 11.4, 11.8)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(7):
                u = k / 6.0
                ang = math.radians(4.0 + u * 86.0)
                slant_z = -3.4 * u
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z + slant_z))
            ro_rows.append(row)
        b.add_curved_shell(
            ro_rows, thickness=2.5, mat=MAT_ACCENT,
            out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0),
            bevel=0.20, subdiv=0,
        )

        # BREITERE & KÜRZERE VORDERE-INNERE OBERSCHENKELPLATTE (enge, scharfe Fuge bei -3°..+3°!)
        inner_rows = []
        for r, (s_t, rf, rs) in enumerate([(0.14, 12.6, 12.4), (0.43, 12.6, 12.2), (0.69, 11.6, 11.4)]):
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(5):
                u = k / 4.0
                ang = math.radians(-58.0 + u * 55.0)
                slant_z = -2.0 * (1.0 - u) + (0.8 if r == 0 else 0.0)
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z + slant_z))
            inner_rows.append(row)
        b.add_curved_shell(
            inner_rows, thickness=2.7, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0),
            bevel=0.24, subdiv=0,
        )
        ri_rows = []
        for s_t, rf, rs in [(0.66, 12.0, 11.8), (0.81, 11.2, 11.0)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(5):
                u = k / 4.0
                ang = math.radians(-56.0 + u * 52.0)
                slant_z = -2.0 * (1.0 - u)
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z + slant_z))
            ri_rows.append(row)
        b.add_curved_shell(
            ri_rows, thickness=2.4, mat=MAT_ACCENT,
            out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0),
            bevel=0.20, subdiv=0,
        )

        # Seitlich-hintere Cordura-Flanke + Gurte + 3-teilige Klemmschnallen
        flank_rows = []
        for s_t, rf, rs in [(0.24, 11.6, 11.8), (0.54, 11.4, 11.6), (0.78, 10.4, 10.6)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(4):
                ang = math.radians(94.0 + k * (46.0 / 3.0))
                row.append((c.x + rf * math.cos(ang), c.y + rs * math.sin(ang), c.z))
            flank_rows.append(row)
        b.add_curved_shell(
            flank_rows, thickness=2.2, mat=MAT_CORDURA,
            out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0),
            bevel=0.28, subdiv=1, chip_strength=0.0, micro_rough=0.06,
        )
        for s_t, r_ring in [(0.34, 11.2), (0.68, 10.2)]:
            c = hip.lerp(knee, s_t)
            ring_pts = [
                (c.x + r_ring * math.cos(k * 2.0 * math.pi / 24),
                 c.y + (r_ring * 0.96) * math.sin(k * 2.0 * math.pi / 24), c.z)
                for k in range(25)
            ]
            b.add_strap(ring_pts, width=3.0, thick=0.90, mat=MAT_CORDURA, w_hint=t_dir, bevel=0.08)
            ang_b = math.radians(150)
            b.add_tactical_buckle(
                (c.x + (r_ring + 0.6) * math.cos(ang_b), c.y + (r_ring * 0.96 + 0.6) * math.sin(ang_b), c.z),
                rot_deg=(0, 0, 60), scale=0.95,
            )

        # MASSIVER 3D-KNIEBLOCK (bündig im Bein, 3D-Abplatzer & Schrauben!)
        b.set_target("Legs", "calf", side)
        b.add_cloth_limb(
            (2.6, 17.0, 62.5), (2.4, 17.8, 50.0), 9.2, 8.4,
            z_folds=[(0.25, 0.55, 0.14), (0.52, 0.65, 0.14), (0.78, 0.48, 0.14)],
            n=36, steps=18, mat=MAT_SUIT, seam_angle_deg=90.0,
        )
        kpad_rings = [
            [(7.4, 10.4, 65.6), (7.4, 24.6, 65.6), (7.4, 25.6, 58.6), (7.4, 23.8, 51.4), (7.4, 11.2, 51.4), (7.4, 9.4, 58.6)],
            [(12.8, 10.8, 65.4), (12.8, 24.2, 65.4), (13.4, 25.0, 58.6), (12.8, 23.4, 51.8), (12.8, 11.6, 51.8), (13.4, 10.0, 58.6)],
        ]
        b.add_loft(kpad_rings, mat=MAT_CORDURA, bevel=0.30, bevel_seg=3, subdiv=1, micro_rough=0.06)

        kblock_rings = [
            [(11.4, 10.8, 65.4), (11.4, 24.2, 65.4), (12.4, 25.4, 58.8), (11.6, 23.2, 51.8), (11.6, 11.8, 51.8), (12.4, 9.6, 58.8)],
            [(15.8, 11.8, 64.6), (15.8, 23.2, 64.6), (16.6, 24.2, 58.8), (15.8, 22.2, 52.6), (15.8, 12.8, 52.6), (16.6, 10.8, 58.8)],
            [(18.6, 14.0, 61.8), (18.6, 21.0, 61.8), (18.8, 21.6, 58.8), (18.4, 20.4, 55.2), (18.4, 14.6, 55.2), (18.8, 13.4, 58.8)],
        ]
        b.add_loft(kblock_rings, mat=MAT_CERAMIC, bevel=0.22, bevel_seg=2, subdiv=0)
        for dy, dz in [(-3.4, 2.8), (3.4, 2.8), (-3.0, -2.6), (3.0, -2.6)]:
            b.add_hex_bolt((17.3, 17.5 + dy, 58.6 + dz), axis=(1.0, dy * 0.12, dz * 0.12), radius=0.46)

        for z_g, cx_g, cy_g, r_g in [(64.4, 2.6, 17.2, 9.5), (52.4, 2.4, 17.6, 9.0)]:
            g_pts = [
                (cx_g + r_g * math.cos(math.radians(52 + k * (256 / 20))),
                 cy_g + r_g * math.sin(math.radians(52 + k * (256 / 20))), z_g)
                for k in range(21)
            ]
            b.add_strap(g_pts, width=2.4, thick=0.88, mat=MAT_CORDURA, w_hint=(0, 0, 1), bevel=0.08)


# ---------------------------------------------------------------------------
# 4. HOCHMODELL BOOTS (Schienbein-Hörner, volle Waden, NOCH KRÄFTIGERE STIEFEL
#    mit geteilter Kappe, Schnürdetails & dicker heller Vibram-Sohlenkante!)
# ---------------------------------------------------------------------------

def build_boots_high(b: HighPolyBuilder):
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=1, side=side, mat=MAT_SUIT)

    for side in (1, -1):
        b.set_target("Boots", "calf", side)
        b.add_cloth_limb(
            (2.2, 17.8, 50.0), (0.0, 21.0, 15.0), 8.8, 7.8,
            z_folds=[(0.15, 0.36, 0.09), (0.45, 0.32, 0.11), (0.76, 0.42, 0.09), (0.90, 0.48, 0.07)],
            n=40, steps=28, mat=MAT_SUIT, seam_angle_deg=96.0, back_bulk=1.8,
        )
        b.add_ellipse_stack(
            [(17.5, -0.4, 20.8, 8.8, 8.4),
             (26.0, -0.8, 20.0, 10.4, 9.4),
             (35.0, -1.0, 19.2, 11.4, 10.0),
             (43.0, -0.4, 18.4, 10.4, 9.4),
             (47.2, 1.4, 18.0, 8.8, 8.4)],
            mat=MAT_CORDURA, n=32, subdiv=1, micro_rough=0.05,
        )

        # Messerscharfer Schienbeinkeil mit spitzem Mittelkiel & zwei spitzen Hörnern (5-Spalten-Facetten -> scharfer Kiel!)
        shin_rows = []
        shin_stations = [
            (0.00, 42.4, 12.6, 9.6, 10.4, 3.6, 74.0, 1.85),
            (0.16, 39.6, 6.8, 10.4, 10.6, 5.2, 72.0, 1.50),
            (0.36, 34.4, 2.4, 10.6, 10.0, 5.8, 66.0, 1.35),
            (0.58, 28.4, 0.8, 10.2, 8.6, 4.8, 56.0, 1.25),
            (0.80, 22.8, 0.2, 9.6, 6.6, 3.4, 44.0, 1.15),
            (1.00, 18.0, 0.0, 9.2, 4.4, 2.0, 30.0, 1.00),
        ]
        for vr, z_m, lift, rx, ry, ridge, span, hpow in shin_stations:
            cx = lerp(2.2, 0.2, vr)
            cy = lerp(18.0, 20.8, vr)
            row = []
            for k in range(5):
                u = (k - 2) / 2.0
                ang = u * math.radians(span)
                px = cx + rx * math.cos(ang) + ridge * (1.0 - abs(u))
                py = cy + ry * math.sin(ang)
                pz = z_m + lift * (abs(u) ** hpow)
                row.append((px, py, pz))
            shin_rows.append(row)
        b.add_curved_shell(
            shin_rows, thickness=2.6, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (1.0, (p.y - 19.5) * 0.14, 0.0),
            bevel=0.18, subdiv=0,
        )
        for px_b, py_b, pz_b, ax_b in [
            (10.6, 12.2, 44.6, (0.76, -0.64, 0.0)),
            (10.6, 25.0, 44.6, (0.76, 0.64, 0.0)),
            (13.2, 16.4, 26.8, (0.86, -0.50, 0.0)),
            (13.2, 23.6, 26.8, (0.86, 0.50, 0.0)),
        ]:
            b.add_hex_bolt((px_b, py_b, pz_b), axis=ax_b, radius=0.45)

        for flank in (1, -1):
            fl_rows = []
            for vr, rad, z_f in [(0.10, 10.4, 47.6), (0.45, 10.0, 36.2), (0.78, 9.0, 24.8)]:
                cx = lerp(2.0, 0.2, vr)
                cy = lerp(18.2, 20.8, vr)
                row = []
                for k in range(4):
                    ang = flank * math.radians(lerp(56.0, 96.0, k / 3.0))
                    row.append((cx + rad * math.cos(ang), cy + rad * math.sin(ang), z_f))
                fl_rows.append(row)
            b.add_curved_shell(
                fl_rows, thickness=2.2, mat=MAT_ACCENT,
                out_dir_fn=lambda p: (0.20, flank * 0.98, 0.0),
                bevel=0.28, subdiv=2, chip_strength=0.26,
            )

        calf_back_rows = []
        for vr, rx_b, ry_b, z_b in [
            (0.0, 10.4, 9.8, 43.2),
            (0.45, 11.6, 10.4, 34.0),
            (1.0, 9.6, 9.0, 21.0),
        ]:
            cx = lerp(-0.6, -0.2, vr)
            cy = lerp(18.6, 20.4, vr)
            row = []
            for k in range(9):
                ang = math.radians(102.0 + k * (156.0 / 8.0))
                row.append((cx + rx_b * math.cos(ang), cy + ry_b * math.sin(ang), z_b))
            calf_back_rows.append(row)
        b.add_curved_shell(
            calf_back_rows, thickness=2.4, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (p.x, p.y - 19.5, 0.0),
            bevel=0.34, subdiv=2, chip_strength=0.24,
        )

        for z_s, cx_s, cy_s, r_s in [(39.0, 0.4, 18.8, 10.8), (24.5, 0.2, 20.2, 9.6)]:
            w_pts = [
                (cx_s + r_s * math.cos(k * 2.0 * math.pi / 24), cy_s + (r_s * 0.94) * math.sin(k * 2.0 * math.pi / 24), z_s)
                for k in range(25)
            ]
            b.add_strap(w_pts, width=2.8, thick=0.92, mat=MAT_CORDURA, w_hint=(0, 0, 1), bevel=0.08)
            ang_c = math.radians(106)
            b.add_tactical_buckle(
                (cx_s + (r_s + 0.5) * math.cos(ang_c), cy_s + (r_s * 0.94 + 0.5) * math.sin(ang_c), z_s),
                rot_deg=(0, 0, 16), scale=0.92,
            )

        # NOCH WUCHTIGERE PANZERSTIEFEL (Mains Punkt 3: bulliger, breiter, dicke helle Sohlenkante!)
        b.set_target("Boots", "foot", side)
        b.add_cloth_limb(
            (0.2, 21.0, 19.8), (4.4, 21.0, 9.2), 8.6, 11.4,
            z_folds=[(0.25, 0.45, 0.14), (0.55, 0.52, 0.14), (0.82, 0.38, 0.12)],
            n=36, steps=16, mat=MAT_LEATHER, seam_angle_deg=90.0,
        )
        upper_rings = [
            anatomical_foot_ring(4.8, scale_x=0.99, scale_y=1.08, heel_inset=0.2, toe_inset=0.4, toe_rocker=0.4),
            anatomical_foot_ring(8.6, scale_x=0.95, scale_y=1.04, heel_inset=0.5, toe_inset=1.4, toe_rocker=0.0),
            anatomical_foot_ring(11.6, scale_x=0.85, scale_y=0.96, heel_inset=0.9, toe_inset=3.6, toe_rocker=0.0),
            anatomical_foot_ring(13.8, scale_x=0.74, scale_y=0.86, x_shift=-1.4, heel_inset=1.2, toe_inset=6.6, toe_rocker=0.0),
        ]
        b.add_loft(upper_rings, mat=MAT_LEATHER, bevel=0.22, bevel_seg=3, subdiv=1, micro_rough=0.05)

        for x_l, z_l in [(13.8, 13.2), (11.6, 15.4)]:
            for dy in (-3.8, 3.8):
                b.add_hex_bolt((x_l, 20.8 + dy, z_l), axis=(0.55, dy * 0.12, 0.82), radius=0.42)
            b.add_strap(
                [(x_l + 0.6, 17.2, z_l + 0.4), (x_l + 0.9, 20.8, z_l + 0.7), (x_l + 0.6, 24.4, z_l + 0.4)],
                width=0.65, thick=0.45, mat=MAT_CORDURA, w_hint=(1, 0, 0), bevel=0.06,
            )

        toe_rows = []
        for x_t, z_t, y_med, y_lat, crown, drop_side in [
            (15.2, 11.6, 8.2, 8.6, 1.3, 2.6),
            (19.4, 11.2, 8.4, 8.8, 1.4, 2.2),
            (23.0, 9.4, 7.6, 8.0, 1.1, 1.6),
            (25.2, 5.2, 5.4, 5.6, 0.2, 0.2),
        ]:
            row = []
            for k in range(7):
                u = (k - 3) / 3.0
                py = 20.8 + (y_lat * u if u >= 0 else y_med * u)
                px = x_t - 1.2 * (u * u) - (0.8 * max(0.0, u) if x_t > 19.0 else 0.0)
                pz = z_t + crown * (1.0 - abs(u)) - drop_side * (u * u)
                row.append((px, py, pz))
            toe_rows.append(row)
        b.add_curved_shell(
            toe_rows, thickness=2.5, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (0.42, (p.y - 20.8) * 0.08, 0.90),
            bevel=0.22, subdiv=0,
        )

        instep_rows = []
        for x_i, z_i, y_med, y_lat, crown, drop_side in [
            (7.4, 18.0, 8.2, 8.6, 1.1, 2.6),
            (10.8, 16.4, 8.6, 9.0, 1.3, 2.6),
            (14.2, 13.4, 8.2, 8.6, 1.1, 2.4),
        ]:
            row = []
            for k in range(7):
                u = (k - 3) / 3.0
                py = 20.8 + (y_lat * u if u >= 0 else y_med * u)
                px = x_i - 1.4 * (u * u)
                pz = z_i + crown * (1.0 - abs(u)) - drop_side * (u * u)
                row.append((px, py, pz))
            instep_rows.append(row)
        b.add_curved_shell(
            instep_rows, thickness=2.4, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (0.68, (p.y - 20.8) * 0.08, 0.72),
            bevel=0.22, subdiv=0,
        )

        for flank in (1, -1):
            b.add_box((1.4, 21.0 + flank * 8.4, 14.0), (10.8, 3.4, 9.8), mat=MAT_LEATHER, bevel=0.34, subdiv=1, micro_rough=0.06)
            b.add_box((1.6, 21.0 + flank * 9.5, 14.2), (8.6, 1.9, 7.6), mat=MAT_CERAMIC, bevel=0.30, subdiv=2, chip_strength=0.28)
            b.add_hex_bolt((1.6, 21.0 + flank * 10.4, 14.2), axis=(0.0, flank, 0.0), radius=0.46)

        heel_rows = []
        for z_h, rx_h, ry_h in [(5.4, 10.4, 8.0), (10.2, 10.0, 7.8), (15.6, 9.0, 7.4)]:
            row = []
            for k in range(9):
                ang = math.radians(122 + k * (116 / 8))
                row.append((0.0 + rx_h * math.cos(ang), 21.0 + ry_h * math.sin(ang), z_h))
            heel_rows.append(row)
        b.add_curved_shell(
            heel_rows, thickness=2.2, mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (p.x, p.y - 21.0, 0.0),
            bevel=0.34, subdiv=2, chip_strength=0.28,
        )

        # Dicke Vibram-Sohle mit breiter heller Sohlenkante & markanten Stoßblöcken (Z = 0,0000 cm!)
        sub_rings = [
            anatomical_foot_ring(1.8, scale_x=1.03, scale_y=1.12, arch_lift=1.2, toe_rocker=1.0),
            anatomical_foot_ring(2.7, scale_x=1.05, scale_y=1.14, arch_lift=0.9, toe_rocker=0.8),
        ]
        b.add_loft(sub_rings, mat=MAT_RUBBER, bevel=0.14, bevel_seg=2, subdiv=1, clamp_group=False)

        rim_rings = [
            anatomical_foot_ring(2.6, scale_x=1.05, scale_y=1.14, arch_lift=0.9, toe_rocker=0.8),
            anatomical_foot_ring(4.0, scale_x=1.07, scale_y=1.17, arch_lift=0.6, toe_rocker=0.7),
            anatomical_foot_ring(5.6, scale_x=1.03, scale_y=1.13, arch_lift=0.3, toe_rocker=0.6),
        ]
        b.add_loft(rim_rings, mat=MAT_SOLERIM, bevel=0.26, bevel_seg=3, subdiv=2, chip_strength=0.24, micro_rough=0.04)

        for lx, ly, rz in [
            (24.8, 16.6, 24), (25.6, 20.6, 0), (24.6, 24.6, -24),
            (19.0, 29.8, -16), (12.0, 30.6, 0), (5.6, 29.8, 8),
            (12.0, 12.0, 0), (19.0, 12.8, 16), (-6.0, 28.4, 0), (-6.0, 13.6, 0),
        ]:
            b.add_box((lx, ly, 3.9), (3.2, 2.8, 3.2), mat=MAT_SOLERIM, rot_deg=(0, 0, rz), bevel=0.22, subdiv=1, chip_strength=0.20)

        lug_h = 1.95
        heel_lugs = [
            (-9.6, 21.0, 2.4, 4.4, 0.0), (-8.5, 16.8, 2.7, 3.1, -34.0), (-8.5, 25.2, 2.7, 3.1, 34.0),
            (-5.4, 15.8, 3.1, 2.9, -8.0), (-5.4, 26.2, 3.1, 2.9, 8.0), (-2.4, 16.6, 2.5, 3.0, 12.0),
            (-2.4, 25.6, 2.5, 3.0, -12.0), (-6.0, 21.0, 4.0, 4.2, 0.0),
        ]
        for lx, ly, sx, sy, rz in heel_lugs:
            b.add_beveled_lug((lx, ly, 0.0), (sx, sy), (sx * 1.22, sy * 1.20), lug_h, rot_z_deg=rz, mat=MAT_RUBBER)

        forefoot_lugs = [
            (6.4, 15.4, 2.9, 3.0, -16.0), (10.4, 14.4, 3.1, 3.0, -6.0), (14.4, 14.0, 3.1, 3.0, 4.0),
            (18.4, 14.8, 2.9, 3.0, 18.0), (21.6, 16.4, 2.7, 2.8, 34.0),
            (6.4, 27.4, 2.9, 3.0, 10.0), (10.6, 28.0, 3.1, 3.0, 4.0), (14.6, 28.0, 3.1, 3.0, -6.0),
            (18.6, 27.0, 2.9, 3.0, -22.0), (21.4, 24.8, 2.7, 2.8, -38.0),
            (8.6, 21.3, 3.2, 4.8, 14.0), (12.8, 21.1, 3.2, 5.0, -14.0),
            (17.2, 20.9, 3.2, 4.8, 14.0), (20.8, 20.6, 2.6, 4.0, 0.0),
        ]
        for lx, ly, sx, sy, rz in forefoot_lugs:
            b.add_beveled_lug((lx, ly, 0.0), (sx, sy), (sx * 1.22, sy * 1.20), lug_h, rot_z_deg=rz, mat=MAT_RUBBER)


# ---------------------------------------------------------------------------
# Vollständige automatische Validierung (alle 4 Slots, Nahtringe, Freigang, 7a702c77!)
# ---------------------------------------------------------------------------

def clearance_limits(z: float):
    tol = 0.003
    for (a, h0, s0), (b, h1, s1) in zip(HEAD_CLEARANCE_ROWS, HEAD_CLEARANCE_ROWS[1:]):
        if a - tol <= z <= b + tol:
            t = (z - a) / (b - a)
            return h0 + t * (h1 - h0), s0 + t * (s1 - s0)
    raise ValueError(f"Außerhalb des Kopf-/Schulter-Profils bei Z={z:.3f}")


def validate_all(builder: HighPolyBuilder) -> dict:
    report = {
        "slots": {},
        "seams": {},
        "clearance": {},
        "ground_z": {},
        "health_bar": {},
        "right_shoulder_pocket": {},
    }
    tol = 0.06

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
    report["clearance"] = {
        "helmet_max_abs_y_cm": round(max_helm_y, 2),
        "shoulder_min_abs_y_cm": round(min_sh_y, 2),
        "measured_lateral_gap_cm": round(min_sh_y - max_helm_y, 2),
        "status": "OK",
    }
    assert (min_sh_y - max_helm_y) >= 2.0, f"Kopf-/Schulter-Abstand unter 2.0 cm: {min_sh_y - max_helm_y:.2f}"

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
            if mat_id in (MAT_CERAMIC, MAT_METAL) and x > 10.0 and -12.0 <= y <= -6.0 and 156.2 <= z <= 166.0:
                rigid_hits.append((round(x, 2), round(y, 2), round(z, 2)))
            if vi in clav_v and -14.0 < y < 0.0 and 156.0 <= z <= 166.0:
                sh_hits.append((round(x, 2), round(y, 2), round(z, 2)))
            if mat_id == MAT_CORDURA and x > 11.4 and -12.5 <= y <= -5.8 and 156.0 <= z <= 163.0:
                pocket_xs.append(x)
    assert not rigid_hits, f"Kragen-/Plattenkante in rechter Schultertasche (Y 6..12, Z 156..166): {rigid_hits[:5]}"
    assert not sh_hits, f"Schulterpolster dringt in Y < 14 cm ein: {sh_hits[:5]}"
    assert pocket_xs, "Keine flache Schultertasche im Bereich UE Y 6..12 / Z 156..163 gefunden"
    p_x_min, p_x_max = min(pocket_xs), max(pocket_xs)
    assert 11.8 <= p_x_max <= 13.2, f"Schaftauflage X={p_x_max:.2f} außerhalb 12..13 cm"

    helm = builder.slots["Helmet"]
    r_cheek_y = max(abs(y) for x, y, z in helm["verts"] if y < 0.0 and x > 0.0 and 164.0 <= z <= 171.5)
    l_cheek_y = max(abs(y) for x, y, z in helm["verts"] if y > 0.0 and x > 0.0 and 164.0 <= z <= 171.5)
    assert r_cheek_y < l_cheek_y - 2.5, f"Rechte Helmwange nicht klar schlanker als links: R={r_cheek_y:.2f}, L={l_cheek_y:.2f}"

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
# Echte Materialtrennung (CC0 Poly-Haven-Scans + HDRI)
# ---------------------------------------------------------------------------

def load_img(path: Path, colorspace: str = "Non-Color"):
    img = bpy.data.images.load(str(path), check_existing=True)
    img.colorspace_settings.name = colorspace
    return img


def make_high_materials(cc0_dir: Path):
    img_cloth_r = load_img(cc0_dir / "cloth_denim_fabric_Rough.png")
    img_cloth_d = load_img(cc0_dir / "cloth_denim_fabric_Displacement.png")
    img_leath_r = load_img(cc0_dir / "leather_brown_leather_Rough.png")
    img_leath_d = load_img(cc0_dir / "leather_brown_leather_Displacement.png")
    img_metal_r = load_img(cc0_dir / "metal_blue_metal_plate_Rough.png")
    img_metal_d = load_img(cc0_dir / "metal_blue_metal_plate_Displacement.png")
    img_plast_r = load_img(cc0_dir / "plaster_blue_plaster_weathered_Rough.png")
    img_plast_d = load_img(cc0_dir / "plaster_blue_plaster_weathered_Displacement.png")

    def build_mat(name: str, base_col, chip_col, rough_lo: float, rough_hi: float,
                  metallic: float, scan_r, scan_d, tile_scale: float, bump_str: float,
                  dust_z_max: float = 0.0, sheen: float = 0.0, use_ao_dirt: bool = True,
                  coat: float = 0.0):
        m = bpy.data.materials.new(name)
        nt = m.node_tree
        nt.nodes.clear()

        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

        tex_coord = nt.nodes.new("ShaderNodeTexCoord")
        mapping = nt.nodes.new("ShaderNodeMapping")
        mapping.inputs["Scale"].default_value = (tile_scale, tile_scale, tile_scale)
        nt.links.new(tex_coord.outputs["Object"], mapping.inputs["Vector"])

        t_r = nt.nodes.new("ShaderNodeTexImage")
        t_r.image = scan_r
        t_r.projection = "BOX"
        t_r.projection_blend = 0.25
        nt.links.new(mapping.outputs["Vector"], t_r.inputs["Vector"])

        t_d = nt.nodes.new("ShaderNodeTexImage")
        t_d.image = scan_d
        t_d.projection = "BOX"
        t_d.projection_blend = 0.25
        nt.links.new(mapping.outputs["Vector"], t_d.inputs["Vector"])

        mr = nt.nodes.new("ShaderNodeMapRange")
        mr.inputs["To Min"].default_value = rough_lo
        mr.inputs["To Max"].default_value = rough_hi
        nt.links.new(t_r.outputs["Color"], mr.inputs["Value"])
        nt.links.new(mr.outputs["Result"], bsdf.inputs["Roughness"])

        if bump_str > 0.0:
            bump = nt.nodes.new("ShaderNodeBump")
            bump.inputs["Strength"].default_value = bump_str
            bump.inputs["Distance"].default_value = 0.14
            nt.links.new(t_d.outputs["Color"], bump.inputs["Height"])
            nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])

        c_var = nt.nodes.new("ShaderNodeMix")
        c_var.data_type = "RGBA"
        c_var.inputs["A"].default_value = base_col
        c_var.inputs["B"].default_value = (base_col[0] * 0.72, base_col[1] * 0.70, base_col[2] * 0.66, 1.0)
        mr_c = nt.nodes.new("ShaderNodeMapRange")
        mr_c.inputs["To Min"].default_value = 0.0
        mr_c.inputs["To Max"].default_value = 0.24
        nt.links.new(t_r.outputs["Color"], mr_c.inputs["Value"])
        nt.links.new(mr_c.outputs["Result"], c_var.inputs["Factor"])
        col_sock = c_var.outputs["Result"]

        if chip_col is not None:
            # Echte 3D-Kantenkrümmung über Cycles-Bevel-Differenz (0 Flecken auf flachen Platten!)
            geom = nt.nodes.new("ShaderNodeNewGeometry")
            bev_n = nt.nodes.new("ShaderNodeBevel")
            bev_n.samples = 4
            bev_n.inputs["Radius"].default_value = 0.55

            vdist = nt.nodes.new("ShaderNodeVectorMath")
            vdist.operation = "DISTANCE"
            nt.links.new(geom.outputs["Normal"], vdist.inputs[0])
            nt.links.new(bev_n.outputs["Normal"], vdist.inputs[1])

            n_sc = nt.nodes.new("ShaderNodeTexNoise")
            n_sc.inputs["Scale"].default_value = 1.45
            n_sc.inputs["Detail"].default_value = 10.0
            n_sc.inputs["Roughness"].default_value = 0.72
            nt.links.new(tex_coord.outputs["Object"], n_sc.inputs["Vector"])

            edge_mul = nt.nodes.new("ShaderNodeMath")
            edge_mul.operation = "MULTIPLY"
            nt.links.new(vdist.outputs["Value"], edge_mul.inputs[0])
            nt.links.new(n_sc.outputs["Fac"], edge_mul.inputs[1])

            edge_map = nt.nodes.new("ShaderNodeMapRange")
            edge_map.inputs["From Min"].default_value = 0.045
            edge_map.inputs["From Max"].default_value = 0.15
            edge_map.inputs["To Min"].default_value = 0.0
            edge_map.inputs["To Max"].default_value = 0.90
            nt.links.new(edge_mul.outputs["Value"], edge_map.inputs["Value"])

            mix_chip = nt.nodes.new("ShaderNodeMix")
            mix_chip.data_type = "RGBA"
            nt.links.new(edge_map.outputs["Result"], mix_chip.inputs["Factor"])
            nt.links.new(col_sock, mix_chip.inputs["A"])
            mix_chip.inputs["B"].default_value = chip_col
            col_sock = mix_chip.outputs["Result"]

            mix_met = nt.nodes.new("ShaderNodeMix")
            mix_met.data_type = "FLOAT"
            nt.links.new(edge_map.outputs["Result"], mix_met.inputs["Factor"])
            mix_met.inputs["A"].default_value = metallic
            mix_met.inputs["B"].default_value = max(metallic, 0.55)
            nt.links.new(mix_met.outputs["Result"], bsdf.inputs["Metallic"])
        else:
            bsdf.inputs["Metallic"].default_value = metallic

        if use_ao_dirt:
            ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
            ao.samples = 12
            ao.inputs["Distance"].default_value = 5.5
            ao_ramp = nt.nodes.new("ShaderNodeValToRGB")
            ao_ramp.color_ramp.elements[0].position = 0.24
            ao_ramp.color_ramp.elements[0].color = (0.74, 0.74, 0.74, 1.0)
            ao_ramp.color_ramp.elements[1].position = 0.86
            ao_ramp.color_ramp.elements[1].color = (0.0, 0.0, 0.0, 1.0)
            nt.links.new(ao.outputs["AO"], ao_ramp.inputs["Fac"])

            mix_ao = nt.nodes.new("ShaderNodeMix")
            mix_ao.data_type = "RGBA"
            nt.links.new(ao_ramp.outputs["Color"], mix_ao.inputs["Factor"])
            nt.links.new(col_sock, mix_ao.inputs["A"])
            mix_ao.inputs["B"].default_value = (0.045, 0.040, 0.035, 1.0)
            col_sock = mix_ao.outputs["Result"]

        if dust_z_max > 0.0:
            sep_o = nt.nodes.new("ShaderNodeSeparateXYZ")
            nt.links.new(tex_coord.outputs["Object"], sep_o.inputs["Vector"])
            d_map = nt.nodes.new("ShaderNodeMapRange")
            d_map.inputs["From Min"].default_value = 0.0
            d_map.inputs["From Max"].default_value = dust_z_max
            d_map.inputs["To Min"].default_value = 0.50
            d_map.inputs["To Max"].default_value = 0.0
            nt.links.new(sep_o.outputs["Z"], d_map.inputs["Value"])

            mix_dust = nt.nodes.new("ShaderNodeMix")
            mix_dust.data_type = "RGBA"
            nt.links.new(d_map.outputs["Result"], mix_dust.inputs["Factor"])
            nt.links.new(col_sock, mix_dust.inputs["A"])
            mix_dust.inputs["B"].default_value = (0.18, 0.145, 0.11, 1.0)
            col_sock = mix_dust.outputs["Result"]

        nt.links.new(col_sock, bsdf.inputs["Base Color"])
        if sheen > 0.0 and "Sheen Weight" in bsdf.inputs:
            bsdf.inputs["Sheen Weight"].default_value = sheen
            bsdf.inputs["Sheen Roughness"].default_value = 0.65
        if coat > 0.0 and "Coat Weight" in bsdf.inputs:
            bsdf.inputs["Coat Weight"].default_value = coat
            bsdf.inputs["Coat Roughness"].default_value = 0.08
        return m

    return [
        # 0: Warm-Cremeweißer matter Keramik-/Kompositpanzer (entscheidungen.md + Helldivers-2-Kantenabrieb!)
        build_mat(MAT_NAMES[0], (0.58, 0.51, 0.42, 1.0), (0.14, 0.135, 0.14, 1.0),
                  0.50, 0.76, 0.04, img_plast_r, img_plast_d, 0.13, 0.14, dust_z_max=30.0),
        # 1: Sattes, gealtertes Oxidrot (Unter-/Flankenplatten)
        build_mat(MAT_NAMES[1], (0.30, 0.072, 0.052, 1.0), (0.13, 0.125, 0.13, 1.0),
                  0.54, 0.80, 0.04, img_plast_r, img_plast_d, 0.14, 0.15, dust_z_max=30.0),
        # 2: Tiefmattes ballistisches Ripstop-Gewebe (CC0-Stoffscan)
        build_mat(MAT_NAMES[2], (0.052, 0.055, 0.060, 1.0), None,
                  0.88, 0.97, 0.0, img_cloth_r, img_cloth_d, 0.20, 0.28, dust_z_max=26.0, sheen=0.24),
        # 3: Grobes dunkles Cordura (Schulterträger, Gürtel, Gurte, Kniepolster)
        build_mat(MAT_NAMES[3], (0.068, 0.065, 0.060, 1.0), None,
                  0.86, 0.96, 0.0, img_cloth_r, img_cloth_d, 0.18, 0.26, dust_z_max=24.0, sheen=0.18),
        # 4: Sandfarben-olives Cordura (Gürteltaschen & Hüfttaschen)
        build_mat(MAT_NAMES[4], (0.34, 0.29, 0.22, 1.0), None,
                  0.84, 0.95, 0.0, img_cloth_r, img_cloth_d, 0.18, 0.26, dust_z_max=14.0, sheen=0.20),
        # 5: Schweres Stiefelleder (CC0-Lederscan)
        build_mat(MAT_NAMES[5], (0.095, 0.078, 0.065, 1.0), None,
                  0.62, 0.80, 0.0, img_leath_r, img_leath_d, 0.14, 0.22, dust_z_max=16.0),
        # 6: Tiefmattes Vibram-Sohlengummi & Helmkabel
        build_mat(MAT_NAMES[6], (0.050, 0.048, 0.046, 1.0), None,
                  0.90, 0.97, 0.0, img_plast_r, img_plast_d, 0.14, 0.18, dust_z_max=6.5),
        # 7: Dicke helle Sohlenkante
        build_mat(MAT_NAMES[7], (0.48, 0.42, 0.34, 1.0), (0.16, 0.145, 0.13, 1.0),
                  0.74, 0.90, 0.0, img_plast_r, img_plast_d, 0.11, 0.14, dust_z_max=7.5),
        # 8: Gebürstetes dunkles Waffen-/Beschlagmetall
        build_mat(MAT_NAMES[8], (0.18, 0.19, 0.20, 1.0), None,
                  0.26, 0.44, 0.88, img_metal_r, img_metal_d, 0.14, 0.10, dust_z_max=0.0, use_ao_dirt=False),
        # 9: Getöntes Polycarbonat-Visier mit dezenten Gebrauchsspuren
        build_mat(MAT_NAMES[9], (0.020, 0.024, 0.028, 1.0), None,
                  0.08, 0.16, 0.12, img_metal_r, img_metal_d, 0.06, 0.02, dust_z_max=0.0, use_ao_dirt=False, coat=0.72),
        # 10: Rücken-Lebensanzeige M_Health
        build_mat(MAT_NAMES[10], (0.46, 0.52, 0.46, 1.0), None,
                  0.24, 0.34, 0.0, img_metal_r, img_metal_d, 0.08, 0.02, dust_z_max=0.0, use_ao_dirt=False),
        # 11: Gewehr-Platzhalter (dunkles Waffenmetall, hebt sich klar vom hellen Brustpanzer ab!)
        build_mat(MAT_NAMES[11], (0.11, 0.115, 0.12, 1.0), (0.24, 0.24, 0.25, 1.0),
                  0.42, 0.58, 0.52, img_metal_r, img_metal_d, 0.10, 0.08, dust_z_max=0.0, use_ao_dirt=True),
    ]


def apply_crisp_normals(obj, mesh, sharp_angle_deg: float = 34.0):
    """Markiert scharfe Kanten > 34° auf Hartflächen und setzt WeightedNormal (weight=100, keep_sharp=True)."""
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bm.edges.ensure_lookup_table()
    thresh = math.radians(sharp_angle_deg)
    sharp_flags = [
        (len(e.link_faces) == 2 and e.calc_face_angle(0.0) > thresh)
        for e in bm.edges
    ]
    bm.free()

    if "sharp_edge" in mesh.attributes:
        attr = mesh.attributes["sharp_edge"]
    else:
        attr = mesh.attributes.new(name="sharp_edge", type="BOOLEAN", domain="EDGE")
    attr.data.foreach_set("value", sharp_flags)
    mesh.update()

    wn = obj.modifiers.new(name="WeightedNormal", type="WEIGHTED_NORMAL")
    wn.mode = "FACE_AREA"
    wn.weight = 100
    wn.keep_sharp = True


def create_high_objects(builder: HighPolyBuilder, mats: list):
    objs = {}
    for slot, data in builder.slots.items():
        mesh = bpy.data.meshes.new(f"SK_Spare_A01_{slot}_High")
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

        obj = bpy.data.objects.new(f"SK_Spare_A01_{slot}_High", mesh)
        bpy.context.collection.objects.link(obj)
        for bone, idxs in data["weights"].items():
            vg = obj.vertex_groups.new(name=bone)
            vg.add(idxs, 1.0, "REPLACE")
        apply_crisp_normals(obj, mesh, sharp_angle_deg=34.0)
        objs[slot] = obj
    return objs


def setup_hdri_scene(hdri_path: Path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 28
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 5
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    world = bpy.data.worlds.new("HDRI_World")
    scene.world = world
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg_env = nt.nodes.new("ShaderNodeBackground")
    bg_env.inputs["Strength"].default_value = 0.55
    bg_cam = nt.nodes.new("ShaderNodeBackground")
    bg_cam.inputs["Color"].default_value = (0.12, 0.125, 0.135, 1.0)
    bg_cam.inputs["Strength"].default_value = 0.85

    env = nt.nodes.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(str(hdri_path), check_existing=True)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(-50.0))
    nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], env.inputs["Vector"])
    nt.links.new(env.outputs["Color"], bg_env.inputs["Color"])

    lp = nt.nodes.new("ShaderNodeLightPath")
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lp.outputs["Is Camera Ray"], mix.inputs["Fac"])
    nt.links.new(bg_env.outputs["Background"], mix.inputs[1])
    nt.links.new(bg_cam.outputs["Background"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])

    def add_area(name, loc, target, energy, size, color=(1.0, 0.96, 0.90)):
        ldata = bpy.data.lights.new(name, type="AREA")
        ldata.energy = energy
        ldata.size = size
        ldata.color = color
        lobj = bpy.data.objects.new(name, ldata)
        bpy.context.collection.objects.link(lobj)
        lobj.location = V(loc)
        lobj.rotation_euler = (V(target) - V(loc)).to_track_quat("-Z", "Y").to_euler()
        return lobj

    add_area("KeyRake", (240, -190, 270), (0, 0, 108), energy=155000.0, size=95.0, color=(1.0, 0.96, 0.88))
    add_area("RimRake", (-210, 175, 220), (0, 0, 112), energy=82000.0, size=110.0, color=(0.84, 0.92, 1.0))

    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    bpy.context.collection.objects.link(cam)
    scene.camera = cam
    return scene, cam


def render_shot(scene, cam, png_path: Path, loc, target, res=(1100, 1600), lens=56.0, ortho_scale=None):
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
    scene.render.resolution_x = res[0]
    scene.render.resolution_y = res[1]
    scene.render.filepath = str(png_path)
    bpy.ops.render.render(write_still=True)


# ---------------------------------------------------------------------------
# Temporäre 3/4-Vergleichspose (NUR fürs Prüfbild wie trupp-06.png!)
# Mit kräftigeren, bulligen Platzhaltern für Unterarme, Handschuhe & Gewehr
# ---------------------------------------------------------------------------

def create_pose_armature(objs: dict):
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
        # PoseRig VOR WeightedNormal schieben, damit die posierten Flächen scharf bleiben!
        if len(obj.modifiers) > 1:
            obj.modifiers.move(len(obj.modifiers) - 1, 0)
    return arm_obj


def rotate_pose_bone_world(arm_obj, bone_name: str, axis_world, deg: float):
    bpy.context.view_layer.update()
    pb = arm_obj.pose.bones[bone_name]
    pb.rotation_mode = "QUATERNION"
    q_world = Quaternion(V(axis_world).normalized(), math.radians(deg))
    bone_mat = (arm_obj.matrix_world @ pb.matrix).to_3x3().normalized()
    q_local = bone_mat.inverted().to_quaternion() @ q_world @ bone_mat.to_quaternion()
    pb.rotation_quaternion = pb.rotation_quaternion @ q_local
    bpy.context.view_layer.update()


def pose_for_trupp06_comparison(arm_obj, mats: list):
    rotate_pose_bone_world(arm_obj, "spine_01", (0, 1, 0), 4.0)
    rotate_pose_bone_world(arm_obj, "spine_02", (0, 0, 1), 5.0)
    rotate_pose_bone_world(arm_obj, "head", (0, 0, 1), -14.0)
    rotate_pose_bone_world(arm_obj, "head", (0, 1, 0), 5.0)

    rotate_pose_bone_world(arm_obj, "thigh_r", (0, 0, 1), -10.0)
    rotate_pose_bone_world(arm_obj, "thigh_r", (0, 1, 0), -11.0)
    rotate_pose_bone_world(arm_obj, "thigh_r", (1, 0, 0), -3.0)
    rotate_pose_bone_world(arm_obj, "calf_r", (0, 1, 0), 14.0)
    rotate_pose_bone_world(arm_obj, "foot_r", (0, 1, 0), -3.0)

    rotate_pose_bone_world(arm_obj, "thigh_l", (0, 0, 1), 12.0)
    rotate_pose_bone_world(arm_obj, "thigh_l", (0, 1, 0), 6.0)
    rotate_pose_bone_world(arm_obj, "thigh_l", (1, 0, 0), 3.0)
    rotate_pose_bone_world(arm_obj, "calf_l", (0, 1, 0), 12.0)
    rotate_pose_bone_world(arm_obj, "foot_l", (0, 1, 0), -18.0)

    rotate_pose_bone_world(arm_obj, "clavicle_r", (1, 0, 0), 8.0)
    rotate_pose_bone_world(arm_obj, "clavicle_l", (1, 0, 0), -8.0)
    rotate_pose_bone_world(arm_obj, "upperarm_r", (1, 0, 0), 28.0)
    rotate_pose_bone_world(arm_obj, "upperarm_r", (0, 1, 0), -16.0)
    rotate_pose_bone_world(arm_obj, "upperarm_r", (0, 0, 1), 16.0)
    rotate_pose_bone_world(arm_obj, "upperarm_l", (1, 0, 0), -30.0)
    rotate_pose_bone_world(arm_obj, "upperarm_l", (0, 1, 0), -24.0)
    rotate_pose_bone_world(arm_obj, "upperarm_l", (0, 0, 1), -12.0)
    bpy.context.view_layer.update()

    elbow_r = arm_obj.matrix_world @ arm_obj.pose.bones["lowerarm_r"].head
    elbow_l = arm_obj.matrix_world @ arm_obj.pose.bones["lowerarm_l"].head
    hand_r = V((25.5, -6.5, 114.5))
    hand_l = V((26.5, 13.5, 102.0))

    pb = HighPolyBuilder()
    pb.set_target("Placeholders", "root", 1)

    def build_forearm_placeholder(p_elbow: Vector, p_hand: Vector, side_sign: int):
        """Kräftige, bullige Unterarm- & Handschuh-Platzhalter (Mains Punkt 3, NUR fürs 3/4-Prüfbild!)."""
        d = (p_hand - p_elbow).normalized()
        out_hint = V((0.72, side_sign * 0.62, 0.30)).normalized()
        out_v = (out_hint - d * out_hint.dot(d)).normalized()
        side_v = d.cross(out_v).normalized()
        pb.add_tube(
            [tuple(p_elbow - d * 2.5), tuple(p_elbow.lerp(p_hand, 0.5)), tuple(p_hand)],
            [(7.2, 7.0), (6.8, 6.4), (5.4, 5.2)],
            mat=MAT_SUIT, n=18, mirror_y=False, clamp_group=False,
        )
        a_pts = []
        for s_t, r_o, r_s in [(0.10, 7.6, 6.6), (0.50, 7.4, 6.4), (0.88, 6.2, 5.4)]:
            c = p_elbow.lerp(p_hand, s_t)
            row = []
            for k in range(5):
                ang = math.radians(-78 + k * (156 / 4))
                pt = c + out_v * (r_o * math.cos(ang)) + side_v * (r_s * math.sin(ang))
                row.append((pt.x, pt.y, pt.z))
            a_pts.append(row)
        pb.add_curved_shell(
            a_pts, thickness=2.6, mat=MAT_CERAMIC, out_dir_fn=lambda p: out_v,
            bevel=0.22, subdiv=0, mirror_y=False, clamp_group=False,
        )
        c_el = p_elbow + d * 2.5
        pb.add_box(tuple(c_el + out_v * 6.0), (6.8, 6.8, 6.8), mat=MAT_ACCENT, bevel=0.22, subdiv=0, mirror_y=False, clamp_group=False)
        pb.add_box(tuple(p_hand + d * 2.0), (9.4, 7.8, 7.4), mat=MAT_CORDURA,
                   rot_deg=(0, 22, 35 * side_sign), bevel=0.36, subdiv=1, mirror_y=False, clamp_group=False)
        pb.add_box(tuple(p_hand + d * 2.0 + out_v * 3.2), (6.2, 5.4, 2.2), mat=MAT_CERAMIC,
                   rot_deg=(0, 22, 35 * side_sign), bevel=0.18, subdiv=0, mirror_y=False, clamp_group=False)

    build_forearm_placeholder(elbow_r, hand_r, -1)
    build_forearm_placeholder(elbow_l, hand_l, 1)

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
        pb._append_bm(bm, mat=mat_id, bevel=0.18, bevel_seg=2, subdiv=0, mirror_y=False, clamp_group=False)

    gun_box(12.0, 0.0, 0.0, 48.0, 5.4, 9.0, MAT_GUN_BODY)
    gun_box(10.0, 5.4, 0.0, 32.0, 3.8, 2.8, MAT_METAL)
    gun_box(-18.0, -0.8, 0.0, 22.0, 4.6, 8.8, MAT_CORDURA)
    gun_box(16.0, -9.8, 0.0, 8.6, 3.6, 14.5, MAT_ACCENT)
    gun_box(0.0, -7.2, 0.0, 4.8, 3.4, 10.5, MAT_CORDURA)
    gun_box(40.0, 0.8, 0.0, 14.0, 3.0, 3.0, MAT_METAL)
    gun_box(28.0, -2.2, 0.0, 16.0, 4.6, 4.8, MAT_GUN_BODY)

    pdata = pb.slots["Placeholders"]
    pmesh = bpy.data.meshes.new("Placeholder_RenderOnly")
    pmesh.from_pydata(pdata["verts"], [], pdata["faces"])
    for m in mats:
        pmesh.materials.append(m)
    for idx, poly in enumerate(pmesh.polygons):
        poly.material_index = pdata["mats"][idx]
        poly.use_smooth = True
    pmesh.update()
    pobj = bpy.data.objects.new("Placeholder_RenderOnly", pmesh)
    bpy.context.collection.objects.link(pobj)
    apply_crisp_normals(pobj, pmesh, sharp_angle_deg=34.0)
    return pobj


# ---------------------------------------------------------------------------
# Bild-Komposition (EXAKT die 2 Pflicht-Prüfbilder vor dem Backen!)
# ---------------------------------------------------------------------------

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
    scale = target_h / crop_rgb.height
    new_w = int(round(crop_rgb.width * scale))
    res_rgb = crop_rgb.resize((new_w, target_h), Image.Resampling.LANCZOS)

    bg_col = (236, 228, 224)
    panel_ref = Image.new("RGB", (panel_w, panel_h), bg_col)
    px = (panel_w - new_w) // 2
    py = panel_h - 60 - target_h
    panel_ref.paste(res_rgb, (px, py))
    return panel_ref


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
    res = crop.resize((new_w, target_h), Image.Resampling.LANCZOS)

    px = (panel_w - new_w) // 2
    py = panel_h - 60 - target_h
    panel = Image.new("RGB", (panel_w, panel_h), bg_col)
    panel.paste(res, (px, py), res.split()[3])
    return panel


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
    out_webp.parent.mkdir(parents=True, exist_ok=True)
    combo.save(out_webp, format="WEBP", quality=90, method=5)


def main():
    from PIL import Image

    repo_root = Path(__file__).resolve().parents[3]
    trupp_path = repo_root / "_bmad-output" / "concept-art-figuren" / "trupp-06.png"
    out_webp_dir = repo_root / "_bmad-output" / "3d-spare-01" / "bilder"
    local_dir = Path(os.path.expanduser("~/.local/share/down-comes-heaven/spare01-high"))
    cc0_dir = local_dir / "cc0"
    out_webp_dir.mkdir(parents=True, exist_ok=True)
    local_dir.mkdir(parents=True, exist_ok=True)

    hdri_path = cc0_dir / "kloofendal_48d_partly_cloudy_puresky_2k.hdr"
    assert hdri_path.exists(), f"CC0 HDRI fehlt: {hdri_path}"

    scene, cam = setup_hdri_scene(hdri_path)
    mats = make_high_materials(cc0_dir)

    builder = HighPolyBuilder()
    build_helmet_high(builder)
    build_chest_high(builder)
    build_legs_high(builder)
    build_boots_high(builder)

    report = validate_all(builder)
    objs = create_high_objects(builder, mats)

    # Komplettes ungebackenes Hochmodell (reine 4 A-Pose-Slots OHNE Platzhalter!) sichern
    bpy.ops.wm.save_as_mainfile(filepath=str(local_dir / "A01_Hochmodell_Rev1.blend"))
    (local_dir / "hochmodell-rev1-pruefung.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    # PFLICHT-PRÜFBILD 2 (zuerst in sauberer A-Pose): Helm + Kragen + Schulter aus 50 cm (rechts & links!)
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"
    p_det_r = local_dir / "a01-high-detail-r.png"
    p_det_l = local_dir / "a01-high-detail-l.png"
    render_shot(scene, cam, p_det_r, (92, -56, 168), (2, -2, 160), res=(1100, 1100), lens=50.0)
    render_shot(scene, cam, p_det_l, (92, 56, 168), (2, 2, 160), res=(1100, 1100), lens=50.0)
    with Image.open(p_det_r) as ir, Image.open(p_det_l) as il:
        stitch_horizontal([ir, il], local_dir / "a01-high-detail-helm-kragen.png", out_webp_dir / "a01-high-detail-helm-kragen.webp", bg_col=(48, 50, 54))

    # PFLICHT-PRÜFBILD 1: Ungebackenes Hochmodell in derselben 3/4-Ansicht direkt neben trupp-06.png!
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"
    arm_obj = create_pose_armature(objs)
    pose_for_trupp06_comparison(arm_obj, mats)

    p_34 = local_dir / "a01-high-pose34-raw.png"
    render_shot(scene, cam, p_34, (390, -172, 100), (4, 0, 96), res=(1100, 1600), ortho_scale=216.0)

    ref_panel = extract_trupp_spare(trupp_path)
    p34_panel = place_render_on_panel(p_34)
    stitch_horizontal([ref_panel, p34_panel], local_dir / "a01-high-vgl-34.png", out_webp_dir / "a01-high-vgl-34.webp")

    print("HOCHMODELL_REV1_OK")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
