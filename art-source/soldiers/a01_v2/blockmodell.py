"""Spare A01 Mittel · Leichtes Blockmodell (Phase 1) für Helmet, Chest, Legs, Boots.

Blender-Koordinaten: Zentimeter (Scene Scale 0.01), +X vor, +Y links, +Z auf.
Einheitliche 20-Punkte-Nahtringe, Hüllgrenzen und Kopf-/Schulter-Freigangprofile
nach art-source/export/spare/modules/sizes.json (Stand 3595bb76).

Abgrenzung Phase 1:
- Kein Gesicht, keine bloßen Hände, keine Haut (kommen aus Ovids Grundlage).
- Keine Handschuhe (Gloves warten auf Ovids Hand).
- Keine Änderungen an art-source/export/spare/ oder Shoulder_R.
- Kein Hochmodell, kein 4K-Backen; sauberes Grau- und Draht-Blockmodell.
"""

from __future__ import annotations

import json
import math
import os
import sys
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
MAT_CERAMIC = 0   # Helles Grau (Cremeweiß-Platzhalter)
MAT_ACCENT = 1    # Mittelgrau (Oxidrot-Unterplatte)
MAT_SUIT = 2      # Dunkles Mattgrau (Unteranzug & Polster)
MAT_STRAP = 3     # Tiefes Mattgrau (Cordura-Gurte & Sohle)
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
                "uv_health": {},  # face_idx -> [(u, v), ...]
            }
        return self.slots[slot]

    def set_target(self, slot: str, bone: str, side: int = 1):
        self.slot = slot
        self.side = side
        if bone in ("clavicle", "upperarm", "lowerarm", "thigh", "calf", "foot", "ball"):
            self.bone = f"{bone}_{'l' if side > 0 else 'r'}"
        else:
            self.bone = bone

    def _mirror_pt(self, p) -> tuple[float, float, float]:
        return (float(p[0]), float(p[1]) * self.side, float(p[2]))

    def _append_bm(self, bm: bmesh.types.BMesh, mat: int, bevel: float = 0.0,
                   bevel_seg: int = 2, mirror_y: bool = True, health_uv: bool = False):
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
        """Exakter 20-Punkte-Nahtring + Überlappungs-Innenhülse entlang Achse."""
        bone, loop, axis, item = seam_loop(seam_name, side)
        self.slot = item["parts"][part_index]
        self.bone = bone
        self.side = 1  # loop ist bereits im Weltkoordinatensystem gespiegelt
        depth = item["depth"][part_index]
        direction = -1.0 if part_index == 0 else 1.0
        steps = 3
        rings = []
        for s in range(steps + 1):
            t = s / steps
            shrink = 1.0 - 0.05 * t  # Innenhülse leicht konisch unter Nachbarteil
            c = sum(loop, V((0.0, 0.0, 0.0))) / len(loop)
            row = [c + (p - c) * shrink + axis * (direction * depth * t) for p in loop]
            rings.append(row)

        bm = bmesh.new()
        bm_rings = [[bm.verts.new(p) for p in row] for row in rings]
        for a, b in zip(bm_rings, bm_rings[1:]):
            n = len(a)
            for i in range(n):
                bm.faces.new([a[i - 1], a[i], b[i], b[i - 1]])
        # Innenende schließen, Nahtring selbst offen/bündig halten
        bm.faces.new(bm_rings[-1][::-1] if direction > 0 else bm_rings[-1])
        self._append_bm(bm, mat, bevel=0.0, mirror_y=False)

    def add_loft(self, rings: list[list[tuple[float, float, float]]], mat: int,
                 bevel: float = 0.0, cap_start: bool = True, cap_end: bool = True,
                 mirror_y: bool = True):
        """Geschlossener oder offener Loft aus Profilringen."""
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
        self._append_bm(bm, mat, bevel=bevel, mirror_y=mirror_y)

    def add_ellipse_stack(self, sections: list[tuple[float, float, float, float, float]],
                          mat: int, n: int = 20, bevel: float = 0.0,
                          x_bias: float = 0.0, squash_back: float = 1.0,
                          mirror_y: bool = True):
        """Stapel elliptischer Z-Querschnitte: (z, cx, cy, rx, ry)."""
        rings = []
        for z, cx, cy, rx, ry in sections:
            row = []
            for i in range(n):
                ang = i * 2.0 * math.pi / n
                ca, sa = math.cos(ang), math.sin(ang)
                px = cx + rx * (ca if ca >= 0 else ca * squash_back) + x_bias * (1.0 - abs(sa))
                py = cy + ry * sa
                row.append((px, py, z))
            rings.append(row)
        self.add_loft(rings, mat, bevel=bevel, mirror_y=mirror_y)

    def add_tube(self, pts: list[tuple[float, float, float]], radii: list[tuple[float, float]],
                 mat: int, n: int = 16, bevel: float = 0.0, mirror_y: bool = True):
        """Röhre entlang einer 3D-Polylinie mit elliptischem Querschnitt (rx, ry)."""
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

    def add_ribbed_limb(self, a, b, r0: float, r1: float, ribs: int = 5, n: int = 18,
                        mat: int = MAT_SUIT, amp: float = 0.28):
        """Gerippter Unteranzug-Abschnitt zwischen Punkt a und b (keine flache Röhre)."""
        va, vb = V(a), V(b)
        steps = ribs * 2 + 1
        pts = []
        radii = []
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
                  mat: int, normal_hint=None, bevel: float = 0.32, dome: float = 0.0,
                  mirror_y: bool = True, health_uv: bool = False):
        """Starre, massiv ausgeformte Panzerplatte aus einem 3D-Randpolygon mit Dicke und Fase."""
        pts = [V(p) for p in outline]
        center = sum(pts, V((0.0, 0.0, 0.0))) / len(pts)
        if normal_hint is not None:
            n = V(normal_hint).normalized()
        else:
            # Newell-Normale
            n = V((0.0, 0.0, 0.0))
            for i in range(len(pts)):
                p1, p2 = pts[i], pts[(i + 1) % len(pts)]
                n.x += (p1.y - p2.y) * (p1.z + p2.z)
                n.y += (p1.z - p2.z) * (p1.x + p2.x)
                n.z += (p1.x - p2.x) * (p1.y + p2.y)
            if n.length < 1e-6:
                n = V((1.0, 0.0, 0.0))
            else:
                n.normalize()

        bm = bmesh.new()
        back_ring = [bm.verts.new(p - n * (thickness * 0.35)) for p in pts]
        front_ring = []
        for p in pts:
            # Leichte Wölbung über Mittelpunkt, falls dome != 0
            front_ring.append(bm.verts.new(p + n * (thickness * 0.65)))

        bm.faces.new(back_ring[::-1])
        if dome != 0.0 and len(pts) >= 4:
            # Inset-Krone für echte Facettierung / Wölbung statt flacher Ebene
            inner_ring = [
                bm.verts.new(center.lerp(p, 0.62) + n * (thickness * 0.65 + dome))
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
                         thickness: float, mat: int, out_dir_fn, bevel: float = 0.25,
                         mirror_y: bool = True):
        """Gekrümmte, massiv geschlossene Hartschale aus einem 2D-Punktraster (u x v)."""
        nu, nv = len(rows), len(rows[0])
        bm = bmesh.new()
        inner = []
        outer = []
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

        # Vier Seitenränder schließen
        for c in range(nv - 1):
            bm.faces.new([inner[0][c], outer[0][c], outer[0][c + 1], inner[0][c + 1]])
            bm.faces.new([outer[-1][c], inner[-1][c], inner[-1][c + 1], outer[-1][c + 1]])
        for r in range(nu - 1):
            bm.faces.new([outer[r][0], inner[r][0], inner[r + 1][0], outer[r + 1][0]])
            bm.faces.new([inner[r][-1], outer[r][-1], outer[r + 1][-1], inner[r + 1][-1]])

        self._append_bm(bm, mat, bevel=bevel, mirror_y=mirror_y)

    def add_strap(self, pts: list[tuple[float, float, float]], width: float, thick: float,
                  mat: int = MAT_STRAP, w_hint=(0.0, 0.0, 1.0), bevel: float = 0.08,
                  mirror_y: bool = True):
        """Flacher Gurt mit rechteckigem Querschnitt; w_hint gibt die Breitenrichtung an."""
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
        """Ausgerichteter Quader (z. B. Schnalle, Tasche, Stollenblock, Beschlag)."""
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

    def add_rivet(self, center, axis=(1.0, 0.0, 0.0), radius: float = 0.45,
                  height: float = 0.45, mat: int = MAT_METAL, mirror_y: bool = True):
        """Kleine Niete / Bolzenkopf zur sichtbaren Befestigung."""
        a = V(axis).normalized()
        c = V(center)
        p0 = c - a * (height * 0.35)
        p1 = c + a * (height * 0.65)
        self.add_tube(
            [(p0.x, p0.y, p0.z), (p1.x, p1.y, p1.z)],
            [(radius, radius), (radius * 0.78, radius * 0.78)],
            mat=mat,
            n=8,
            bevel=0.08,
            mirror_y=mirror_y,
        )


# ---------------------------------------------------------------------------
# Aufbau der vier A01-Mittel-Slots (Helmet, Chest, Legs, Boots)
# ---------------------------------------------------------------------------

def build_helmet(b: BlockBuilder):
    """Helm A01 Mittel: geschlossenes breites Visier, Mittelkamm, Wangenfilter, Nackenfreigang."""
    # 1. Exakte 20-Punkte-Halsnaht + weicher dunkler Halseinsatz (neck_02, r <= 8.5)
    b.add_seam_sleeve("neck", part_index=1, side=1, mat=MAT_SUIT)
    b.set_target("Helmet", "neck_02", 1)
    b.add_ellipse_stack(
        [
            (164.5, 0.0, 0.0, 7.4, 7.4),
            (166.8, 0.2, 0.0, 7.8, 7.7),
            (169.5, 0.2, 0.0, 7.5, 7.4),
        ],
        mat=MAT_SUIT,
        n=20,
        mirror_y=False,
    )

    b.set_target("Helmet", "head", 1)
    # 2. Dunkle Innenhaube / Unterpolsterung (harte Schale bleibt strikt Z >= 164)
    b.add_ellipse_stack(
        [
            (164.6, 0.8, 0.0, 10.0, 9.2),
            (169.0, 1.2, 0.0, 11.4, 10.6),
            (175.5, 1.2, 0.0, 12.2, 11.3),
            (181.5, 0.6, 0.0, 11.8, 11.0),
            (187.5, -0.5, 0.0, 9.2, 8.8),
        ],
        mat=MAT_SUIT,
        n=20,
        mirror_y=False,
    )

    # 3. Haupt-Helmschale oben (Stirn, Dach, Hinterkopf, strikt |Y| <= 18 bis Z 174, Z >= 164)
    b.add_ellipse_stack(
        [
            (179.4, 2.2, 0.0, 14.4, 12.4),
            (182.2, 1.6, 0.0, 14.8, 12.6),
            (185.8, 0.6, 0.0, 13.4, 11.7),
            (189.2, -0.6, 0.0, 10.4, 9.2),
            (191.6, -1.2, 0.0, 6.2, 5.8),
        ],
        mat=MAT_CERAMIC,
        n=24,
        bevel=0.35,
        squash_back=0.92,
        mirror_y=False,
    )

    # 4. Charakteristischer Mittelscheitel-Kamm + Stirnschild (trupp-06.png)
    b.add_plate(
        [
            (16.8, -4.4, 181.0),
            (16.8, 4.4, 181.0),
            (11.6, 4.8, 188.6),
            (3.0, 4.2, 192.4),
            (-7.8, 4.0, 191.6),
            (-12.6, 4.8, 185.2),
            (-12.6, -4.8, 185.2),
            (-7.8, -4.0, 191.6),
            (3.0, -4.2, 192.4),
            (11.6, -4.8, 188.6),
        ],
        thickness=1.4,
        mat=MAT_CERAMIC,
        normal_hint=(0.1, 0.0, 1.0),
        bevel=0.32,
        mirror_y=False,
    )

    # Stirn-Überhang & NVG-Aufnahme (Mount_NightVision bei 19, 0, 184)
    b.add_box((15.4, 0.0, 181.2), (4.6, 13.8, 2.2), mat=MAT_CERAMIC, rot_deg=(0, 10, 0), bevel=0.3, mirror_y=False)
    b.add_box((17.8, 0.0, 184.0), (2.2, 4.2, 3.0), mat=MAT_METAL, rot_deg=(0, -12, 0), bevel=0.18, mirror_y=False)

    # 5. Hinterhelm mit Nackenbogen-Freigang (bündig an Oberschale, unter Z 165.4 ausgespart)
    rear_rows = []
    for z, x_off, w in [(165.4, -9.8, 7.8), (170.5, -11.2, 10.2), (176.5, -11.4, 11.4), (181.2, -10.6, 11.8)]:
        row = []
        for k in range(7):
            ang = math.radians(-62 + k * (124 / 6))
            py = w * math.sin(ang)
            px = x_off + 2.8 * (1.0 - math.cos(ang))
            row.append((px, py, z))
        rear_rows.append(row)
    b.add_curved_shell(
        rear_rows,
        thickness=1.6,
        mat=MAT_CERAMIC,
        out_dir_fn=lambda p: (-1.0, p.y * 0.06, 0.04),
        bevel=0.28,
        mirror_y=False,
    )
    # Oxidrote Nacken-Akzentkante am Hinterhelm
    b.add_box((-11.6, 0.0, 173.0), (1.4, 14.0, 2.0), mat=MAT_ACCENT, bevel=0.18, mirror_y=False)

    # 6. Umlaufende dunkle Gummidichtung & breites gekrümmtes Visier (Z 172.0 .. 179.8)
    for mat_v, z0, z1, r_off, thick in [
        (MAT_STRAP, 171.6, 180.3, 0.0, 0.8),   # Gummirahmen
        (MAT_VISOR, 172.4, 179.5, 0.55, 0.5),  # Polycarbonat-Visier
    ]:
        v_rows = []
        for z in (z0, (z0 + z1) * 0.5, z1):
            row = []
            for k in range(11):
                ang = math.radians(-68 + k * (136 / 10))
                rx = 14.3 + r_off - 0.5 * abs((z - 176.0) / 4.0)
                ry = 11.6 + r_off
                px = 1.6 + rx * math.cos(ang)
                py = ry * math.sin(ang)
                row.append((px, py, z))
            v_rows.append(row)
        b.add_curved_shell(
            v_rows,
            thickness=thick,
            mat=mat_v,
            out_dir_fn=lambda p: (p.x - 1.6, p.y, 0.0),
            bevel=0.10,
            mirror_y=False,
        )

    # 7. Markante trapezförmige Kinnschale vorn (Z 164.8 .. 172.0, X bis 17.8)
    b.add_plate(
        [
            (16.6, -5.8, 171.8),
            (16.6, 5.8, 171.8),
            (14.8, 4.6, 165.0),
            (14.8, -4.6, 165.0),
        ],
        thickness=2.2,
        mat=MAT_CERAMIC,
        normal_hint=(1.0, 0.0, -0.18),
        bevel=0.35,
        dome=0.65,
        mirror_y=False,
    )
    # Zurückgesetzte Atemgitter-Blende im Kinn
    b.add_box((17.4, 0.0, 167.8), (1.0, 5.4, 2.4), mat=MAT_METAL, rot_deg=(0, 12, 0), bevel=0.12, mirror_y=False)

    # 8. Symmetrische Seitenteile: Dachschienen, Visierscharniere (Pivot), Wangen-Filterpods
    for side in (1, -1):
        b.set_target("Helmet", "head", side)
        # Seitliche Dachkante / Rail
        b.add_strap(
            [(13.2, 6.2, 182.2), (8.6, 6.8, 187.8), (1.5, 6.2, 191.2), (-6.8, 6.0, 189.4), (-11.2, 6.2, 184.0)],
            width=1.6,
            thick=1.0,
            mat=MAT_METAL,
            w_hint=(0.0, 1.0, 0.0),
            bevel=0.12,
        )
        # Visierscharnier-Kapsel (Pivot_L/R bei ~1.74, ±11.6, 176.1)
        b.add_box((1.4, 11.8, 176.1), (6.4, 2.6, 6.2), mat=MAT_CERAMIC, rot_deg=(0, 8, 0), bevel=0.32)
        b.add_rivet((1.7, 13.2, 176.1), axis=(0.0, 1.0, 0.0), radius=1.55, height=0.8, mat=MAT_METAL)
        # Kompaktes Wangen-/Filtergehäuse (Filter_L/R ~6.65, ±12.2, 169.7, |Y| max ~14.8 <= 18!)
        b.add_box((7.2, 10.6, 169.2), (9.8, 4.4, 5.0), mat=MAT_CERAMIC, rot_deg=(0, 6, -16), bevel=0.35)
        b.add_box((12.0, 9.6, 169.0), (1.8, 3.0, 3.2), mat=MAT_METAL, rot_deg=(0, 6, -16), bevel=0.16)
        b.add_rivet((13.0, 9.4, 169.0), axis=(1.0, -0.25, 0.0), radius=1.1, height=0.5, mat=MAT_STRAP)
        # Wangen-Verbindungsbrücke zur Kinnschale
        b.add_plate(
            [(14.4, 5.6, 171.4), (11.0, 9.8, 171.8), (10.4, 9.4, 166.2), (13.8, 4.8, 165.4)],
            thickness=1.6,
            mat=MAT_CERAMIC,
            normal_hint=(0.65, 0.75, -0.1),
            bevel=0.22,
        )


def build_chest(b: BlockBuilder):
    """Brust, Schutzkragen inkl. Unterseite, geteilte Brustkeile, Schultern, Oberarme, Rücken & M_Health."""
    # 1. Exakte 20-Punkte-Nahtringe: neck (-8), waist (+7), elbow_l/r (-5)
    b.add_seam_sleeve("neck", part_index=0, side=1, mat=MAT_SUIT)
    b.add_seam_sleeve("waist", part_index=1, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("elbow", part_index=0, side=side, mat=MAT_SUIT)

    # 2. Durchgehender dunkler ballistischer Unteranzug-Torso (core: X -28..24, |Y| 0..27, Z 101..163)
    b.set_target("Chest", "spine_02", 1)
    b.add_ellipse_stack(
        [
            (106.0, 0.0, 0.0, 12.1, 16.0),
            (113.0, 0.4, 0.0, 12.8, 15.8),
            (121.0, 0.6, 0.0, 13.8, 16.8),
            (130.0, 0.5, 0.0, 15.0, 18.6),
            (140.0, 0.2, 0.0, 15.8, 20.6),
            (149.0, -0.4, 0.0, 14.2, 19.8),
            (155.0, -0.6, 0.0, 10.8, 13.8),
        ],
        mat=MAT_SUIT,
        n=24,
        bevel=0.0,
        mirror_y=False,
    )

    # Weicher Halskragen-Einsatz (neck_01, strikt innerhalb Chest.neck X -9..9, |Y| 0..9, Z 150..166)
    b.set_target("Chest", "neck_01", 1)
    b.add_ellipse_stack(
        [
            (154.0, 0.0, 0.0, 8.2, 8.2),
            (159.0, 0.0, 0.0, 7.8, 7.8),
            (164.5, 0.0, 0.0, 7.3, 7.3),
        ],
        mat=MAT_SUIT,
        n=20,
        mirror_y=False,
    )

    # 3. Hufeisenförmiger Schutzkragen mit abgesenktem Nacken & realer Unterseite (Polster + Haltegurte)
    b.set_target("Chest", "spine_05", 1)
    # 3a. Dunkler Polsterwulst an der Kragen-Unterseite (verhindert jedes Schweben!)
    collar_pad_rows = []
    for z_off, r_scale in [(0.0, 1.0), (1.8, 1.02)]:
        row = []
        for k in range(19):
            ang = math.radians(-165 + k * (330 / 18))
            ca, sa = math.cos(ang), math.sin(ang)
            # Nacken (ca < 0) fällt deutlich tiefer auf Z 153.5 ab, vorn/seitlich Z 156..158
            z_base = 156.8 - 2.6 * max(0.0, -ca) + 0.8 * abs(sa)
            rx = 14.5 if ca >= 0 else 12.2
            ry = 14.8
            row.append((rx * ca * r_scale, ry * sa * r_scale, z_base + z_off))
        collar_pad_rows.append(row)
    b.add_curved_shell(
        collar_pad_rows,
        thickness=1.6,
        mat=MAT_STRAP,
        out_dir_fn=lambda p: (p.x, p.y, -0.35),
        bevel=0.14,
        mirror_y=False,
    )

    # 3b. Segmentierte cremeweiße Kragenschalen (vorn hoch, seitlich hoch, hinten tief)
    for side in (1, -1):
        b.set_target("Chest", "spine_05", side)
        # Vorderes Kragensegment (mit sichtbarem Mittelspalt)
        b.add_plate(
            [
                (16.4, 0.9, 154.0),
                (15.6, 8.8, 154.8),
                (9.2, 14.6, 156.4),
                (8.6, 14.0, 161.4),
                (15.0, 8.4, 160.2),
                (16.2, 0.9, 159.4),
            ],
            thickness=1.8,
            mat=MAT_CERAMIC,
            normal_hint=(0.8, 0.45, 0.35),
            bevel=0.34,
        )
        # Seitliches/hinteres Joch-Segment (fällt im Nacken auf Z 155.5 ab -> voller Nackenfreigang!)
        b.add_plate(
            [
                (8.6, 14.6, 155.6),
                (-1.0, 15.0, 155.2),
                (-10.2, 11.4, 153.2),
                (-12.2, 4.6, 152.2),
                (-11.8, 4.4, 155.8),
                (-9.6, 10.8, 157.0),
                (-0.8, 14.2, 160.2),
                (8.0, 13.8, 161.0),
            ],
            thickness=1.6,
            mat=MAT_CERAMIC,
            normal_hint=(-0.35, 0.85, 0.35),
            bevel=0.30,
        )
        # Kragen-Unterseiten-Haltegurte & Nieten zum Brust-/Rückenträger (Foto 101)
        b.add_strap([(15.0, 6.0, 154.6), (15.6, 6.6, 148.5)], width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
        b.add_strap([(-11.8, 7.0, 153.2), (-13.6, 7.8, 147.0)], width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
        b.add_rivet((16.8, 4.2, 156.8), axis=(1.0, 0.25, 0.1), radius=0.52, mat=MAT_METAL)
        b.add_rivet((12.4, 11.8, 158.6), axis=(0.6, 0.8, 0.1), radius=0.50, mat=MAT_METAL)

    # 4. Geteilte Brustkeile + oxidrote Keil-Unterplatte (Signaturform aus trupp-06 & vergleich-v3-1)
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        # Dunkle Träger-Grundplatte unter Brustkeil
        b.add_plate(
            [
                (16.6, 0.6, 128.0),
                (15.6, 10.2, 133.5),
                (11.6, 19.6, 139.5),
                (10.0, 18.2, 152.5),
                (16.8, 0.6, 149.0),
            ],
            thickness=1.6,
            mat=MAT_STRAP,
            normal_hint=(0.92, 0.35, 0.05),
            bevel=0.22,
        )
        # Eigenständige oxidrote Unterkeil-Platte (steht unten & seitlich plastisch hervor)
        b.add_plate(
            [
                (18.0, 0.8, 126.8),
                (16.8, 9.8, 133.0),
                (12.8, 20.6, 139.8),
                (11.2, 19.2, 148.8),
                (18.2, 0.8, 144.8),
            ],
            thickness=1.6,
            mat=MAT_ACCENT,
            normal_hint=(0.92, 0.36, 0.05),
            bevel=0.26,
        )
        # Cremeweißer Haupt-Brustkeil (kräftig gefast; rechts oben-außen leicht zurückgenommen für flache Schultertasche)
        if side == 1:
            wedge_pts = [
                (19.2, 1.0, 131.6),
                (18.2, 8.6, 137.4),
                (13.8, 19.8, 143.2),
                (12.4, 17.8, 153.2),
                (17.8, 7.2, 152.0),
                (19.4, 1.0, 148.8),
            ]
        else:
            # Rechts (Schussseite): obere Außenkante sanft abgeflacht, keine starre Kante gegen den Gewehrschaft
            wedge_pts = [
                (19.2, 1.0, 131.6),
                (18.2, 8.6, 137.4),
                (13.8, 19.0, 142.8),
                (12.0, 14.8, 151.6),
                (17.8, 7.2, 152.0),
                (19.4, 1.0, 148.8),
            ]
        b.add_plate(
            wedge_pts,
            thickness=2.2,
            mat=MAT_CERAMIC,
            normal_hint=(0.92, 0.36, 0.08),
            bevel=0.40,
            dome=0.85,
        )
        # Brust-Schrauben & Ziernut
        b.add_rivet((20.4, 3.6, 146.5), axis=(1.0, 0.2, 0.0), radius=0.48, mat=MAT_METAL)
        if side == 1:
            b.add_rivet((16.2, 16.0, 147.8), axis=(0.7, 0.7, 0.0), radius=0.48, mat=MAT_METAL)

        # Breite Schulterbrücken-Gurte (verbinden Front- und Rückenträger über das Schlüsselbein)
        b.set_target("Chest", "spine_05", side)
        b.add_strap(
            [
                (13.6, 13.8, 148.0),
                (12.2, 15.2, 156.2),
                (5.5, 16.2, 160.6),
                (-3.0, 16.2, 160.0),
                (-11.2, 14.8, 156.2),
                (-15.2, 13.6, 148.0),
            ],
            width=4.8,
            thick=1.6 if side == 1 else 1.1,
            mat=MAT_STRAP,
            w_hint=(0.0, 1.0, 0.0),
            bevel=0.14,
        )
        if side == 1:
            # Umlenk-Klemmschnalle nur links vorn; rechts bleibt die Schultertasche flach für den Schaft!
            b.add_box((13.2, 14.4, 152.8), (2.4, 5.4, 2.8), mat=MAT_METAL, rot_deg=(0, 22, -15), bevel=0.14)
        else:
            # Rechts (Schussseite): flache, rutschfeste Schultertasche / Schaftauflage (db652b6, ~UE 6/10/164)
            # bündig unterhalb des Kragens (Z <= 154.5), ohne Kanten-Überschneidung und ohne Außenanschlag.
            b.add_plate(
                [
                    (13.0, 9.8, 154.4),
                    (10.6, 17.4, 154.2),
                    (11.4, 17.8, 146.8),
                    (14.0, 10.6, 147.6),
                ],
                thickness=1.0,
                mat=MAT_STRAP,
                normal_hint=(0.94, 0.32, 0.08),
                bevel=0.18,
            )
            # Drei flache horizontale Gummirippen in der Schultertasche für realen Schaft-Halt
            for z_rib in (149.4, 151.2, 153.0):
                b.add_box((12.7, 13.8, z_rib), (0.7, 5.8, 0.8), mat=MAT_SUIT, rot_deg=(0, 0, -18), bevel=0.08)

    # Zentrale Brustbein-Schiene (Mount_Tags bei 21.6, 0, 151)
    b.set_target("Chest", "spine_04", 1)
    b.add_box((18.4, 0.0, 141.0), (2.2, 1.6, 18.0), mat=MAT_METAL, bevel=0.18, mirror_y=False)

    # 5. Bauchpanzer & seitlicher Kummerbund mit Flankenschutz und Schnallen
    b.set_target("Chest", "spine_02", 1)
    # Segmentierte mittlere Bauch-Traumaplatten
    b.add_plate(
        [(16.2, -5.8, 127.6), (16.2, 5.8, 127.6), (15.4, 4.6, 119.5), (15.4, -4.6, 119.5)],
        thickness=1.8,
        mat=MAT_CERAMIC,
        normal_hint=(1.0, 0.0, 0.0),
        bevel=0.30,
        dome=0.45,
        mirror_y=False,
    )
    b.add_plate(
        [(15.2, -5.4, 118.4), (15.2, 5.4, 118.4), (14.4, 4.2, 110.8), (14.4, -4.2, 110.8)],
        thickness=1.6,
        mat=MAT_STRAP,
        normal_hint=(1.0, 0.0, 0.0),
        bevel=0.24,
        mirror_y=False,
    )

    for side in (1, -1):
        b.set_target("Chest", "spine_02", side)
        # Seitlicher Kummerbund (greift von Front bis Rücken unter freier Achsel durch)
        b.add_strap(
            [
                (14.8, 5.8, 115.5),
                (13.6, 14.2, 115.5),
                (4.0, 18.4, 116.5),
                (-7.5, 17.8, 116.5),
                (-15.8, 12.2, 116.5),
            ],
            width=8.6,
            thick=1.6,
            mat=MAT_STRAP,
            w_hint=(0.0, 0.0, 1.0),
            bevel=0.14,
        )
        # Gekrümmte seitliche Rippen-Schutzplatte bündig im Kummerbund (kein kantiger Überstand nach oben)
        flank_rows = []
        for z_f in (112.2, 116.4, 120.4):
            row = []
            for k in range(5):
                ang = math.radians(52 + k * (76 / 4))
                row.append((13.8 * math.cos(ang), 17.8 * math.sin(ang), z_f))
            flank_rows.append(row)
        b.add_curved_shell(
            flank_rows,
            thickness=1.3,
            mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (p.x * 0.25, 1.0, 0.0),
            bevel=0.22,
        )
        b.add_box((12.4, 12.2, 118.5), (2.2, 3.6, 2.2), mat=MAT_METAL, rot_deg=(0, 0, -28), bevel=0.12)
        b.add_box((12.0, 12.2, 113.5), (2.2, 3.6, 2.2), mat=MAT_METAL, rot_deg=(0, 0, -28), bevel=0.12)

    # 6. Rückenträger, Wirbelsäulen-Strebe (Virtus-DWD-Prinzip), Bergegriff & M_Health
    b.set_target("Chest", "spine_04", 1)
    # Zentraler Rücken-Plattenträger-Kasten (X >= -25.5, strikt in Chest.core X >= -28)
    b.add_plate(
        [(-18.2, -13.5, 151.0), (-18.2, 13.5, 151.0), (-17.2, 11.5, 114.0), (-17.2, -11.5, 114.0)],
        thickness=2.2,
        mat=MAT_STRAP,
        normal_hint=(-1.0, 0.0, 0.0),
        bevel=0.30,
        mirror_y=False,
    )
    # Zwei symmetrische Schulterblatt-Panzerplatten + oxidrote Oberkante
    for side in (1, -1):
        b.set_target("Chest", "spine_04", side)
        b.add_plate(
            [
                (-19.6, 5.2, 153.5),
                (-16.2, 16.8, 150.2),
                (-16.8, 16.2, 132.0),
                (-20.2, 6.2, 127.5),
            ],
            thickness=2.2,
            mat=MAT_CERAMIC,
            normal_hint=(-0.92, 0.36, 0.08),
            bevel=0.36,
            dome=0.65,
        )
        b.add_plate(
            [
                (-19.4, 5.4, 154.6),
                (-16.0, 16.6, 151.6),
                (-16.4, 16.4, 148.6),
                (-19.6, 5.4, 151.5),
            ],
            thickness=1.6,
            mat=MAT_ACCENT,
            normal_hint=(-0.92, 0.35, 0.15),
            bevel=0.20,
        )
        # Seitlicher Schutzsteg neben M_Health-Anzeige
        b.add_box((-23.2, 5.8, 135.0), (4.0, 1.8, 18.6), mat=MAT_METAL, bevel=0.18)

    # Vertikale Wirbelsäulen-Trägerschiene + Bergegriff oben + Lendenblock unten
    b.set_target("Chest", "spine_04", 1)
    b.add_box((-21.8, 0.0, 135.0), (5.8, 10.6, 20.6), mat=MAT_METAL, bevel=0.26, mirror_y=False)
    # Bergegriff (Drag Handle) über M_Health zwischen den Schulterblättern
    b.add_strap(
        [(-21.2, -5.0, 148.5), (-23.8, -4.6, 149.2), (-23.8, 4.6, 149.2), (-21.2, 5.0, 148.5)],
        width=2.0,
        thick=0.9,
        mat=MAT_STRAP,
        w_hint=(0, 0, 1),
        bevel=0.10,
        mirror_y=False,
    )
    # Unterer Lendenblock / Wirbelsäulen-Koppler
    b.set_target("Chest", "spine_02", 1)
    b.add_box((-19.8, 0.0, 118.0), (4.2, 13.6, 11.0), mat=MAT_CERAMIC, bevel=0.32, mirror_y=False)
    b.add_box((-21.8, 0.0, 118.0), (1.4, 6.2, 8.8), mat=MAT_METAL, bevel=0.16, mirror_y=False)

    # Exakte M_Health-Anzeigefläche an spine_04: X = -25.58, Z = 127..143, |Y| <= 4.4 (<= 6.4)
    b.set_target("Chest", "spine_04", 1)
    b.add_plate(
        [
            (-25.18, -4.4, 143.0),
            (-25.18, 4.4, 143.0),
            (-25.18, 4.4, 127.0),
            (-25.18, -4.4, 127.0),
        ],
        thickness=0.62,  # Frontfläche landet exakt bei X = -25.58!
        mat=MAT_HEALTH,
        normal_hint=(-1.0, 0.0, 0.0),
        bevel=0.0,
        mirror_y=False,
        health_uv=True,
    )

    # 7. Schulterschalen (clavicle: |Y| >= clearance-Profil!) + Oberarmschalen (upperarm)
    for side in (1, -1):
        # 7a. Schulter-Polster & Obergurt + facettierte cremeweiße Schulterkappe + oxidrote Unterlippe
        b.set_target("Chest", "clavicle", side)
        # Haltegurt von Schulterbrücke zur Schulterkappe (|Y| strikt >= 18 bei Z <= 162!)
        b.add_strap(
            [(0.0, 18.2, 158.6), (0.0, 22.8, 157.6), (0.0, 26.8, 154.5)],
            width=4.6,
            thick=1.2,
            mat=MAT_STRAP,
            w_hint=(1.0, 0.0, 0.0),
            bevel=0.10,
        )
        # Dunkles Deltoid-Innenpolster unter der Schulterkappe (verhindert hohlen Luftspalt über dem Arm!)
        pad_rows = []
        for z_c, y_c, r_x in [(157.2, 20.6, 7.6), (154.6, 25.0, 9.2), (149.2, 28.4, 9.6), (144.6, 29.4, 8.6)]:
            row = []
            for k in range(7):
                ang = math.radians(-70 + k * (140 / 6))
                row.append((r_x * math.sin(ang), y_c + 1.4 * math.cos(ang), z_c - 1.0 * (1.0 - math.cos(ang))))
            pad_rows.append(row)
        b.add_curved_shell(
            pad_rows,
            thickness=1.5,
            mat=MAT_STRAP,
            out_dir_fn=lambda p: (p.x * 0.12, 0.85, 0.45),
            bevel=0.18,
        )
        # Gekrümmte, mehrflächige Schulterkappe (Deltamuskel-Haube, bündig über Innenpolster)
        p_rows = []
        for t_v, (z_c, y_c, r_x) in enumerate([
            (158.4, 21.2, 8.4),
            (156.2, 26.0, 10.4),
            (151.4, 30.0, 11.0),
            (145.4, 31.0, 9.6),
        ]):
            row = []
            for k in range(7):
                ang = math.radians(-78 + k * (156 / 6))
                px = r_x * math.sin(ang)
                py = y_c + (2.0 if t_v >= 2 else 1.2) * math.cos(ang)
                pz = z_c - 1.2 * (1.0 - math.cos(ang))
                row.append((px, py, pz))
            p_rows.append(row)
        b.add_curved_shell(
            p_rows,
            thickness=1.8,
            mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (p.x * 0.15, 0.85, 0.45),
            bevel=0.34,
        )
        # Oxidrote Unterlippe / Randplatte unter der Schulterkappe
        red_rows = []
        for z_c, y_c, r_x in [(146.6, 30.4, 10.2), (143.2, 30.6, 9.2)]:
            row = []
            for k in range(7):
                ang = math.radians(-74 + k * (148 / 6))
                row.append((r_x * math.sin(ang), y_c + 1.8 * math.cos(ang), z_c - 0.8 * (1.0 - math.cos(ang))))
            red_rows.append(row)
        b.add_curved_shell(
            red_rows,
            thickness=1.4,
            mat=MAT_ACCENT,
            out_dir_fn=lambda p: (p.x * 0.15, 0.92, 0.25),
            bevel=0.22,
        )
        # Nieten an Schulterkappe (kein starrer Außenanschlag mehr bei Y=26; Schaft liegt innen in der Schultertasche)
        b.add_rivet((7.8, 30.0, 152.6), axis=(0.45, 0.85, 0.2), radius=0.46, mat=MAT_METAL)
        b.add_rivet((-7.8, 30.0, 152.6), axis=(-0.45, 0.85, 0.2), radius=0.46, mat=MAT_METAL)

        # 7b. Oberarm-Unteranzug (freier Achselkeil!) + starre Bizepsschale mit Haltegurt
        b.set_target("Chest", "upperarm", side)
        b.add_ribbed_limb((0.0, 21.5, 148.0), (-2.0, 40.0, 130.0), 7.2, 6.2, ribs=5, n=18, mat=MAT_SUIT)
        # Bizeps-Panzerplatte außen auf Oberarm (Z 131..145, |Y| 27..41)
        arm_dir = (V((-2.0, 40.0, 130.0)) - V((0.0, 22.0, 149.0))).normalized()
        arm_out = V((0.0, 0.72, 0.69)).normalized()
        arm_fwd = arm_out.cross(arm_dir).normalized()
        b_rows = []
        for s_t, half_w in [(0.26, 6.4), (0.50, 7.2), (0.76, 5.8)]:
            c = V((0.0, 22.0, 149.0)).lerp(V((-2.0, 40.0, 130.0)), s_t)
            row = []
            for k in range(5):
                ang = math.radians(-64 + k * (128 / 4))
                p = c + arm_out * (7.2 * math.cos(ang)) + arm_fwd * (half_w * math.sin(ang))
                row.append((p.x, p.y, p.z))
            b_rows.append(row)
        b.add_curved_shell(
            b_rows,
            thickness=1.5,
            mat=MAT_CERAMIC,
            out_dir_fn=lambda p: arm_out,
            bevel=0.28,
        )
        # Umlaufender dunkler Haltegurt um den Oberarm unterhalb der Bizepsschale
        c_strap = V((0.0, 22.0, 149.0)).lerp(V((-2.0, 40.0, 130.0)), 0.62)
        strap_pts = []
        for k in range(17):
            ang = k * 2.0 * math.pi / 16
            p = c_strap + arm_out * (7.5 * math.cos(ang)) + arm_fwd * (7.3 * math.sin(ang))
            strap_pts.append((p.x, p.y, p.z))
        b.add_strap(strap_pts, width=2.4, thick=0.9, mat=MAT_STRAP, w_hint=arm_dir, bevel=0.08)


def build_legs(b: BlockBuilder):
    """Hüfte, Gürtel mit Taschen, Tiefschutz, Oberschenkelschalen mit Gurten, schwebende Knieschalen."""
    # 1. Exakte 20-Punkte-Nahtringe: waist (-6), knee_l/r (-8)
    b.add_seam_sleeve("waist", part_index=0, side=1, mat=MAT_SUIT)
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=0, side=side, mat=MAT_SUIT)

    # 2. Becken-Unteranzug & Einsatzgürtel (Legs.core: X -17..21, |Y| 0..23, Z 83..111)
    b.set_target("Legs", "pelvis", 1)
    b.add_ellipse_stack(
        [
            (85.5, 0.0, 0.0, 10.6, 15.8),
            (92.0, 0.4, 0.0, 12.2, 18.2),
            (99.0, 0.4, 0.0, 12.8, 18.0),
            (106.0, 0.0, 0.0, 12.1, 16.0),
        ],
        mat=MAT_SUIT,
        n=24,
        mirror_y=False,
    )
    # Schwerer Einsatzgürtel (Z 100.5 .. 106.0)
    b.add_ellipse_stack(
        [
            (100.5, 0.2, 0.0, 14.0, 18.6),
            (105.8, 0.2, 0.0, 13.8, 18.2),
        ],
        mat=MAT_STRAP,
        n=24,
        bevel=0.18,
        mirror_y=False,
    )
    # Zentrale Gürtelschnalle vorn
    b.add_box((15.0, 0.0, 103.2), (2.4, 6.4, 4.6), mat=MAT_METAL, bevel=0.18, mirror_y=False)

    # Trapezförmige Tiefschutz-/Leistenplatte vorn + zwei Aufhängegurte
    b.add_plate(
        [(15.6, -5.8, 99.6), (15.6, 5.8, 99.6), (14.4, 3.6, 86.2), (14.4, -3.6, 86.2)],
        thickness=2.0,
        mat=MAT_CERAMIC,
        normal_hint=(1.0, 0.0, -0.15),
        bevel=0.35,
        dome=0.6,
        mirror_y=False,
    )
    for side in (1, -1):
        b.set_target("Legs", "pelvis", side)
        b.add_strap([(14.6, 3.8, 102.5), (15.2, 3.8, 98.2)], width=2.2, thick=0.9, mat=MAT_STRAP, w_hint=(0, 1, 0))
        # Kompakte Gürteltaschen vorn/seitlich (Mount_Pouches hinten frei bei -17.5, 0, 105)
        b.add_box((12.4, 11.2, 102.4), (4.6, 5.4, 6.6), mat=MAT_CERAMIC, rot_deg=(0, 0, -24), bevel=0.22)
        b.add_box((4.4, 18.8, 102.0), (6.4, 4.0, 6.8), mat=MAT_STRAP, rot_deg=(0, 0, -8), bevel=0.22)
        # Zweigeteilter Gesäß-/Lendenschutz hinten (beweglicher Mittelspalt)
        b.add_plate(
            [(-13.8, 1.4, 100.8), (-12.0, 14.2, 99.8), (-12.4, 13.4, 90.2), (-14.2, 1.8, 89.2)],
            thickness=1.6,
            mat=MAT_CERAMIC,
            normal_hint=(-0.95, 0.25, 0.0),
            bevel=0.28,
        )

    # 3. Oberschenkel (Unteranzug, Hüft-Tasset, Front-/Außenplatte, oxidrote Kante, 2 Haltegurte)
    for side in (1, -1):
        b.set_target("Legs", "thigh", side)
        hip, knee = V((0.0, 12.0, 97.0)), V((3.0, 17.0, 59.0))
        t_dir = (knee - hip).normalized()
        b.add_ribbed_limb((0.0, 12.0, 96.0), (3.0, 17.0, 59.5), 10.2, 7.8, ribs=6, n=20, mat=MAT_SUIT)

        # Obere Hüft-/Tasset-Schale seitlich-vorn (Z 83..96)
        b.add_plate(
            [(9.2, 16.5, 96.0), (-3.8, 22.8, 95.4), (-4.4, 24.4, 84.5), (10.2, 19.6, 83.2)],
            thickness=1.8,
            mat=MAT_CERAMIC,
            normal_hint=(0.35, 0.92, 0.1),
            bevel=0.34,
            dome=0.5,
        )

        # Große, zweifach geknickte Oberschenkel-Frontplatte (Z 65..91, X bis 17.5)
        th_rows = []
        for s_t, r_f, r_s in [(0.16, 11.4, 10.8), (0.48, 11.0, 10.4), (0.80, 9.6, 9.2)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(7):
                ang = math.radians(-38 + k * (148 / 6))  # Fokus Front bis Außenseite
                px = c.x + r_f * math.cos(ang)
                py = c.y + r_s * math.sin(ang)
                pz = c.z + (1.2 if k == 3 else 0.0)
                row.append((px, py, pz))
            th_rows.append(row)
        b.add_curved_shell(
            th_rows,
            thickness=1.9,
            mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0),
            bevel=0.34,
        )
        # Oxidrote Unterkante an der Oberschenkelplatte (trupp-06.png & vergleich-v3-1.webp)
        tr_rows = []
        for s_t, r_f, r_s in [(0.74, 10.2, 9.8), (0.84, 9.6, 9.2)]:
            c = hip.lerp(knee, s_t)
            row = []
            for k in range(7):
                ang = math.radians(-34 + k * (140 / 6))
                row.append((c.x + r_f * math.cos(ang), c.y + r_s * math.sin(ang), c.z))
            tr_rows.append(row)
        b.add_curved_shell(
            tr_rows,
            thickness=1.4,
            mat=MAT_ACCENT,
            out_dir_fn=lambda p: (p.x - 1.5, p.y - 14.5, 0.0),
            bevel=0.18,
        )

        # Zwei umlaufende dunkle Oberschenkel-Haltegurte (hinter dem Bein sichtbar, kein starrer Rückenpanzer)
        for s_t, r_ring in [(0.34, 10.4), (0.68, 9.5)]:
            c = hip.lerp(knee, s_t)
            ring_pts = []
            for k in range(19):
                ang = k * 2.0 * math.pi / 18
                ring_pts.append((c.x + r_ring * math.cos(ang), c.y + (r_ring * 0.96) * math.sin(ang), c.z))
            b.add_strap(ring_pts, width=3.0, thick=0.9, mat=MAT_STRAP, w_hint=t_dir, bevel=0.08)
            # Seitliche Steckschnalle
            b.add_box((c.x - 1.5, c.y + r_ring + 0.5, c.z), (3.4, 1.8, 3.4), mat=MAT_METAL, bevel=0.12)

        # 4. Schwebende sechseckige Knieschale (calf: X -11..19, |Y| 5..31, Z 44..69)
        b.set_target("Legs", "calf", side)
        # Weiches Kniegelenk-Stück (Kniekehle hinten glatt/weich, keine starre Kante!)
        b.add_ribbed_limb((3.0, 17.0, 61.5), (2.4, 17.8, 50.0), 8.2, 7.7, ribs=3, n=20, mat=MAT_SUIT, amp=0.18)
        # Dunkles Cordura-Trägerpolster unter der Knieschale (Foto 97-99)
        b.add_plate(
            [
                (11.4, 12.6, 63.4),
                (11.4, 22.4, 63.4),
                (12.2, 23.4, 58.6),
                (11.4, 21.8, 53.6),
                (11.4, 13.2, 53.6),
                (12.2, 11.6, 58.6),
            ],
            thickness=1.6,
            mat=MAT_STRAP,
            normal_hint=(1.0, 0.05, 0.0),
            bevel=0.22,
        )
        # Facettierte sechseckige cremeweiße Knieschale (schwebend auf Polster, X bis ~16.2)
        b.add_plate(
            [
                (13.0, 13.8, 62.6),
                (13.0, 21.2, 62.6),
                (14.0, 22.2, 58.6),
                (13.2, 20.6, 54.4),
                (13.2, 14.4, 54.4),
                (14.0, 12.8, 58.6),
            ],
            thickness=2.0,
            mat=MAT_CERAMIC,
            normal_hint=(1.0, 0.05, 0.0),
            bevel=0.36,
            dome=1.1,
        )
        # Vier sichtbare Ecknieten (Foto 97)
        for dy, dz in [(-3.0, 2.8), (3.0, 2.8), (-2.6, -2.8), (2.6, -2.8)]:
            b.add_rivet((15.2, 17.5 + dy, 58.5 + dz), axis=(1.0, 0.0, 0.0), radius=0.42, mat=MAT_METAL)
        # Zwei parallele Kniegurte ober- und unterhalb der freien Kniekehle (Foto 98)
        for z_g, cx_g, cy_g, r_g in [(63.4, 2.6, 17.2, 8.6), (53.2, 2.5, 17.6, 8.3)]:
            g_pts = []
            for k in range(15):
                ang = math.radians(55 + k * (250 / 14))  # Von außen hinten nach innen, Kniekehle mittig frei
                g_pts.append((cx_g + r_g * math.cos(ang), cy_g + r_g * math.sin(ang), z_g))
            b.add_strap(g_pts, width=2.4, thick=0.85, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.06)


def build_boots(b: BlockBuilder):
    """Spitz zulaufende Schienbeinkeile, oxidrote Seitenkeile, Haltegurte, Stiefel & Vibram-Stollenprofil."""
    # 1. Exakte 20-Punkte-Knieringe (+7 entlang Achse nach unten)
    for side in (1, -1):
        b.add_seam_sleeve("knee", part_index=1, side=side, mat=MAT_SUIT)

    for side in (1, -1):
        # 2. Unterschenkel-Schaft & spitz zulaufender Schienbeinkeil (Boots.calf: X -16..19, |Y| 4..36, Z 10..59)
        b.set_target("Boots", "calf", side)
        b.add_ribbed_limb((2.4, 17.8, 50.0), (0.0, 21.0, 15.0), 7.8, 6.0, ribs=6, n=20, mat=MAT_SUIT, amp=0.20)

        # Dunkles Waden-Trägerpolster unter der Schienbeinschale (hinten tief abgeschrägt für Hocke!)
        b.add_ellipse_stack(
            [
                (17.5, 0.2, 20.8, 6.5, 6.3),
                (28.0, 1.0, 19.6, 7.2, 7.0),
                (39.0, 1.8, 18.6, 8.0, 7.8),
                (44.5, 2.6, 18.1, 8.0, 7.7),
            ],
            mat=MAT_STRAP,
            n=20,
            squash_back=0.88,
        )

        # Signaturform: spitz zulaufender cremeweißer Schienbeinkeil mit V-Kerbe oben & scharfem Mittelgrat
        # (Z 17.5 .. 49.5, endet klar oberhalb des Knöchelgelenks Z 15!)
        shin_rows = []
        # (z, cx, cy, front_x, half_w, mid_crest_boost)
        shin_profile = [
            (49.2, 2.4, 18.0, 10.6, 7.6, -2.4),  # Obere V-Kerbe (Mitte tiefer als Seitenflügel!)
            (43.0, 2.0, 18.5, 13.8, 8.4, 1.8),   # Breite Schultern des Keils
            (32.0, 1.2, 19.5, 13.4, 7.2, 2.4),   # Markanter Mittelgrat
            (22.5, 0.5, 20.4, 11.4, 4.4, 1.6),   # Schmaler Keilzulauf
            (17.4, 0.2, 20.8, 9.6, 1.8, 0.6),    # Spitze über dem Spann
        ]
        for z, cx, cy, fx, hw, boost in shin_profile:
            row = []
            for k in range(7):
                u = (k - 3) / 3.0  # -1 .. +1
                ang = u * math.radians(68)
                px = cx + (fx - cx) * math.cos(ang) + boost * (1.0 - abs(u))
                py = cy + hw * math.sin(ang)
                pz = z - (2.6 * (1.0 - abs(u)) if z > 48.0 else 0.0)
                row.append((px, py, pz))
            shin_rows.append(row)
        b.add_curved_shell(
            shin_rows,
            thickness=2.0,
            mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (1.0, (p.y - 19.5) * 0.08, 0.0),
            bevel=0.32,
        )

        # Beiderseits abgesetzte oxidrote Seitenkeile (trupp-06.png & vergleich-v3-1.webp)
        for flank in (1, -1):
            b.add_plate(
                [
                    (8.4, 19.4 + flank * 6.8, 41.5),
                    (2.8, 19.4 + flank * 8.4, 38.5),
                    (2.4, 20.2 + flank * 7.6, 22.8),
                    (7.4, 20.4 + flank * 5.0, 21.0),
                ],
                thickness=1.6,
                mat=MAT_ACCENT,
                normal_hint=(0.35, flank * 0.92, 0.0),
                bevel=0.22,
            )

        # Zwei horizontale Waden-Haltegurte mit äußeren Schnellverschlüssen (Fotos 95-96)
        for z_s, cx_s, cy_s, r_s in [(39.5, 1.6, 18.7, 8.4), (25.0, 0.8, 20.0, 7.2)]:
            w_pts = []
            for k in range(19):
                ang = k * 2.0 * math.pi / 18
                w_pts.append((cx_s + r_s * math.cos(ang), cy_s + r_s * math.sin(ang), z_s))
            b.add_strap(w_pts, width=2.8, thick=0.9, mat=MAT_STRAP, w_hint=(0, 0, 1), bevel=0.08)
            b.add_box((cx_s - 0.5, cy_s + r_s + 0.6, z_s), (3.4, 1.8, 3.2), mat=MAT_METAL, bevel=0.12)

        # 3. Stiefelkörper, flexible Spannfalte, Panzer-Zehenkappe & Vibram-Stollenprofil (Boots.foot: Z 0..23)
        b.set_target("Boots", "foot", side)

        # Flexible gerippte Spannfalte / Knöchelgelenk (Z 10..18)
        b.add_ellipse_stack(
            [
                (9.2, 4.5, 21.0, 10.6, 6.2),
                (12.2, 2.2, 21.0, 8.4, 5.8),
                (15.2, 0.6, 21.0, 6.8, 5.6),
                (17.8, 0.2, 21.0, 6.4, 5.6),
            ],
            mat=MAT_SUIT,
            n=20,
        )
        # Zwei bewegliche cremeweiße Spann-Überlappungs-Spangen (Riot-Stiefel-Prinzip)
        for z_b, x_b, tilt in [(14.6, 8.4, 34), (11.6, 11.4, 48)]:
            b.add_box((x_b, 21.0, z_b), (2.4, 9.8, 2.2), mat=MAT_CERAMIC, rot_deg=(0, tilt, 0), bevel=0.28)

        # Seitliche Knöchel-Schutzpolster + gebogene, eng anliegende Fersenkappe (Fotos 69-72, 85-88)
        for flank in (1, -1):
            b.add_box((0.8, 21.0 + flank * 5.8, 13.5), (6.4, 1.8, 5.4), mat=MAT_STRAP, bevel=0.24)
        heel_rows = []
        for z_h, rx_h, ry_h in [(4.0, 10.4, 6.8), (8.2, 9.8, 6.4), (12.2, 8.2, 5.8)]:
            row = []
            for k in range(7):
                ang = math.radians(122 + k * (116 / 6))  # Hinten um die Ferse herum
                row.append((1.0 + rx_h * math.cos(ang), 21.0 + ry_h * math.sin(ang), z_h))
            heel_rows.append(row)
        b.add_curved_shell(
            heel_rows,
            thickness=1.5,
            mat=MAT_CERAMIC,
            out_dir_fn=lambda p: (p.x - 1.0, p.y - 21.0, 0.0),
            bevel=0.28,
        )

        # Kräftiger Stiefel-Hauptkörper (Schuhleisten über Zwischensohle, Z 3.2 .. 10.6)
        b.add_ellipse_stack(
            [
                (3.2, 6.4, 21.0, 16.8, 7.2),
                (6.4, 6.8, 21.0, 16.4, 7.0),
                (9.6, 6.2, 21.0, 14.0, 6.4),
            ],
            mat=MAT_STRAP,
            n=20,
            bevel=0.24,
        )

        # Mehrflächige cremeweiße Zehen-Panzerkappe (X 12.5 .. 23.8, Z 4.2 .. 10.8)
        b.add_plate(
            [
                (12.2, 15.2, 10.6),
                (12.2, 26.8, 10.6),
                (22.2, 25.4, 7.8),
                (23.6, 23.0, 4.6),
                (23.6, 19.0, 4.6),
                (22.2, 16.6, 7.8),
            ],
            thickness=1.8,
            mat=MAT_CERAMIC,
            normal_hint=(0.55, 0.0, 0.84),
            bevel=0.38,
            dome=0.8,
        )
        # Hochgezogener Gummi-Zehenschutz (Foxing Bumper vorn)
        b.add_box((23.6, 21.0, 3.8), (2.4, 11.4, 3.2), mat=MAT_STRAP, rot_deg=(0, -14, 0), bevel=0.30)

        # Zwischensohle / Rahmen (Midsole) mit seitlichem Überstand & Gewölbe-Einzug
        b.add_box((-6.4, 21.0, 2.7), (10.2, 14.2, 2.4), mat=MAT_STRAP, bevel=0.24)  # Fersen-Zwischensohle
        b.add_box((1.5, 21.0, 2.9), (6.6, 11.6, 1.8), mat=MAT_STRAP, bevel=0.20)    # Eingezogener Mittelfuß-Shank
        b.add_box((13.4, 21.0, 2.6), (17.2, 15.2, 2.2), mat=MAT_STRAP, bevel=0.24)  # Vorfuß-Zwischensohle

        # Vibram-inspiriertes tiefes Stollenprofil exakt auf Z = 0.0 cm!
        # (Ferse X -11.2..-2.2, freier Mittelfuß-Einzug Z >= 1.8, Ballen X 5.4..21.2, Abrollspitze X 21.2..24.4)
        lug_h = 1.6  # Stollen-Unterkante bei Z = 0.000 cm!
        z_lug = lug_h * 0.5  # Center bei 0.8 -> Bottom exakt 0.0!

        # Fersen-Randstollen (6 Blöcke + zentraler Fersen-Kreuzblock)
        for lx, ly, sx, sy in [
            (-9.8, 15.8, 2.6, 3.4),
            (-9.8, 26.2, 2.6, 3.4),
            (-6.4, 15.2, 2.8, 3.2),
            (-6.4, 26.8, 2.8, 3.2),
            (-3.0, 15.6, 2.4, 3.4),
            (-3.0, 26.4, 2.4, 3.4),
            (-6.6, 21.0, 4.6, 4.4),   # Fersen-Mittelblock
            (-10.2, 21.0, 2.0, 4.2),  # Fersen-Abschlussblock hinten
        ]:
            b.add_box((lx, ly, z_lug), (sx, sy, lug_h), mat=MAT_STRAP, bevel=0.14)

        # Vorfuß-/Ballen-Stollen (8 Randstollen + 3 zentrale Profilblöcke mit Ablaufrillen)
        for lx, ly, sx, sy in [
            (6.8, 14.8, 2.8, 3.4),
            (6.8, 27.2, 2.8, 3.4),
            (10.8, 14.5, 2.8, 3.4),
            (10.8, 27.5, 2.8, 3.4),
            (14.8, 14.8, 2.8, 3.4),
            (14.8, 27.2, 2.8, 3.4),
            (18.6, 15.8, 2.8, 3.2),
            (18.6, 26.2, 2.8, 3.2),
            (8.6, 21.0, 3.2, 5.2),
            (13.2, 21.0, 3.2, 5.2),
            (17.8, 21.0, 3.2, 4.8),
        ]:
            b.add_box((lx, ly, z_lug), (sx, sy, lug_h), mat=MAT_STRAP, bevel=0.14)

        # Leicht angehobene Abroll-Zehenspitze vorn (Z 0.6 .. 2.2)
        b.add_box((22.0, 21.0, 1.4), (3.4, 10.6, 1.6), mat=MAT_STRAP, rot_deg=(0, -14, 0), bevel=0.18)


# ---------------------------------------------------------------------------
# Automatische Prüfung: Nahtringe, Hüllgrenzen, Freigangprofil, Bodenkontakt
# ---------------------------------------------------------------------------

def clearance_limits(z: float):
    tol = 0.003
    for (a, h0, s0), (b, h1, s1) in zip(HEAD_CLEARANCE_ROWS, HEAD_CLEARANCE_ROWS[1:]):
        if a - tol <= z <= b + tol:
            t = (z - a) / (b - a)
            return h0 + t * (h1 - h0), s0 + t * (s1 - s0)
    raise ValueError(f"Außerhalb des Kopf-/Schulter-Profils bei Z={z:.3f}")


def validate_all(builder: BlockBuilder) -> dict:
    report = {"slots": {}, "seams": {}, "clearance": {}, "ground_z": {}, "health_bar": {}}
    tol = 0.05  # 0.5 mm Sicherheitsmarge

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

        report["slots"][slot]["groups"] = {
            g: [round(v, 2) for v in vals] for g, vals in group_bounds.items()
        }

    # 2. Kopf-/Schulter-Freigangprofil (Punkt- und Kantenprüfung analog clearance.py)
    min_gap_found = 999.0
    max_helm_y = 0.0
    min_sh_y = 999.0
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
        # Kanten über Profilknicke prüfen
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
    min_gap_found = round(min_sh_y - max_helm_y, 2)
    report["clearance"] = {
        "helmet_max_abs_y_cm": round(max_helm_y, 2),
        "shoulder_min_abs_y_cm": round(min_sh_y, 2),
        "measured_lateral_gap_cm": min_gap_found,
        "status": "OK",
    }

    # 3. Exakte 20-Punkte-Nahtringe zwischen angrenzenden Slots prüfen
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

    # 4. Bodenkontakt der Stiefel (Ferse & Ballen links/rechts exakt auf Z = 0.0)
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

    # 5. M_Health Koordinaten prüfen
    chest = builder.slots["Chest"]
    h_faces = [f for idx, f in enumerate(chest["faces"]) if chest["mats"][idx] == MAT_HEALTH]
    h_pts = [chest["verts"][vi] for f in h_faces for vi in f]
    report["health_bar"] = {
        "min_x_cm": round(min(p[0] for p in h_pts), 2),
        "max_abs_y_cm": round(max(abs(p[1]) for p in h_pts), 2),
        "z_range_cm": [round(min(p[2] for p in h_pts), 2), round(max(p[2] for p in h_pts), 2)],
    }

    return report


# ---------------------------------------------------------------------------
# Blender-Szene, Materialien, Kamera-Setup und Rendern
# ---------------------------------------------------------------------------

def make_materials():
    specs = [
        ("M_Block_Ceramic", (0.64, 0.63, 0.60, 1.0), 0.42, 0.0),
        ("M_Block_Accent", (0.34, 0.33, 0.32, 1.0), 0.48, 0.0),
        ("M_Block_Suit", (0.14, 0.145, 0.15, 1.0), 0.85, 0.0),
        ("M_Block_Strap", (0.10, 0.10, 0.105, 1.0), 0.82, 0.0),
        ("M_Block_Metal", (0.22, 0.23, 0.24, 1.0), 0.35, 0.72),
        ("M_Block_Visor", (0.04, 0.045, 0.05, 1.0), 0.12, 0.15),
        ("M_Block_Health", (0.50, 0.50, 0.50, 1.0), 0.28, 0.0),
    ]
    mats = []
    for name, color, rough, metal in specs:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        bsdf.inputs["Base Color"].default_value = color
        bsdf.inputs["Roughness"].default_value = rough
        bsdf.inputs["Metallic"].default_value = metal
        mats.append(m)

    # Wireframe-Materialien
    m_clay = bpy.data.materials.new("M_Wire_Base")
    m_clay.use_nodes = True
    bsdf = m_clay.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (0.68, 0.68, 0.68, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.65

    m_wire = bpy.data.materials.new("M_Wire_Lines")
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
            poly.use_smooth = False  # Ehrliche Facetten- und Fasenprüfung ohne geglättete Normalen

        # UV0 für M_Health korrekt eintragen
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
        objs[slot] = obj
    return objs


def setup_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01  # 1 Blender-Einheit = 1 cm

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.cycles.transparent_max_bounces = 2
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 6
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    # Neutrales Studio-Weltlicht (keine flache Einheitsbeleuchtung)
    world = bpy.data.worlds.new("Studio")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.14, 0.145, 0.155, 1.0)
    bg.inputs["Strength"].default_value = 0.55

    # Bodenplatte exakt bei Z = 0.0
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=320.0)
    fm = bpy.data.meshes.new("StudioFloor")
    bm.to_mesh(fm)
    bm.free()
    floor = bpy.data.objects.new("StudioFloor", fm)
    bpy.context.collection.objects.link(floor)
    m_floor = bpy.data.materials.new("M_Floor")
    m_floor.use_nodes = True
    bsdf = m_floor.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (0.19, 0.195, 0.205, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.90
    fm.materials.append(m_floor)

    # 3-Punkt-Studio-Beleuchtung (Key, Fill, Rim) für plastische Graubild-Lesbarkeit
    def add_area(name, loc, target, energy, size, color=(1.0, 0.99, 0.97)):
        ldata = bpy.data.lights.new(name, type="AREA")
        ldata.energy = energy
        ldata.size = size
        ldata.color = color
        lobj = bpy.data.objects.new(name, ldata)
        bpy.context.collection.objects.link(lobj)
        lobj.location = V(loc)
        direction = V(target) - V(loc)
        lobj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        return lobj

    add_area("Key", (240, -170, 250), (0, 0, 105), energy=220000.0, size=140.0, color=(1.0, 0.98, 0.95))
    add_area("Fill", (210, 200, 160), (0, 0, 100), energy=80000.0, size=180.0, color=(0.88, 0.93, 1.0))
    add_area("Rim", (-240, 120, 240), (0, 0, 115), energy=150000.0, size=120.0, color=(0.94, 0.97, 1.0))
    add_area("RearFill", (-230, -150, 150), (0, 0, 105), energy=75000.0, size=160.0, color=(0.96, 0.96, 0.98))

    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    bpy.context.collection.objects.link(cam)
    scene.camera = cam
    return scene, cam, floor


def point_cam(cam, loc, target, lens=55.0, ortho_scale=None):
    cam.location = V(loc)
    direction = V(target) - V(loc)
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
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
    """Erstellt temporäre Drahtgitter-Kopien für ehrliche Quad-Topologie-Prüfbilder."""
    wire_objs = []
    saved_mats = {}
    for slot, obj in objs.items():
        saved_mats[slot] = list(obj.data.materials)
        obj.data.materials.clear()
        obj.data.materials.append(m_clay)
        for p in obj.data.polygons:
            p.material_index = 0

        w_obj = obj.copy()
        w_obj.data = obj.data.copy()
        w_obj.name = obj.name + "_Wire"
        w_obj.data.materials.clear()
        w_obj.data.materials.append(m_wire)
        mod = w_obj.modifiers.new("Wireframe", type="WIREFRAME")
        mod.thickness = 0.09
        mod.offset = 0.03
        mod.use_replace = True
        mod.use_even_offset = True
        bpy.context.collection.objects.link(w_obj)
        wire_objs.append(w_obj)
    return wire_objs, saved_mats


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

    # Lokale Arbeitsdatei & Prüfbericht sichern (nicht ins Repo)
    bpy.ops.wm.save_as_mainfile(filepath=str(local_dir / "A01_Blockmodell.blend"))
    (local_dir / "blockmodell-pruefung.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    # 1. Grau-Prüfbilder in voller Auflösung (Vorn, Seite, Hinten, Oben, 50 cm Details)
    shots = [
        ("a01-block-vorn", (358, -32, 100), (0, 0, 96), (1400, 1800), 58.0, None),
        ("a01-block-seite", (12, 362, 100), (2, 0, 96), (1400, 1800), 58.0, None),
        ("a01-block-hinten", (-358, 30, 100), (0, 0, 96), (1400, 1800), 58.0, None),
        ("a01-block-oben", (14, 0, 315), (0, 0, 125), (1400, 1400), 58.0, 125.0),
        # 50 cm Detail Kragen, Unterseite, Brustkeil, rechte Schultertasche & Achselraum
        ("a01-block-detail-kragen-schulter", (68, -44, 164), (4, -8, 154), (1600, 1400), 52.0, None),
        # 50 cm Detail Knie, Schienbeinkeil, Gurte & Stiefelsohle auf Boden (komplette Knieschale im Bild)
        ("a01-block-detail-knie-stiefel", (110, 68, 46), (4, 19, 36), (1600, 1400), 52.0, None),
    ]
    for name, loc, target, res, lens, ortho in shots:
        png = local_dir / f"{name}.png"
        render_shot(scene, cam, png, loc, target, res=res, lens=lens, ortho_scale=ortho)
        save_webp(png, out_webp_dir / f"{name}.webp")

    # Detail von schräg unten auf Profilsohle (Bodenplatte temporär ausblenden + Unterlicht für Profilkontrast)
    floor.hide_render = True
    under_data = bpy.data.lights.new("SoleFill", type="AREA")
    under_data.energy = 120000.0
    under_data.size = 110.0
    under_obj = bpy.data.objects.new("SoleFill", under_data)
    bpy.context.collection.objects.link(under_obj)
    under_obj.location = V((55, 70, -68))
    under_obj.rotation_euler = (V((6, 21, 2)) - under_obj.location).to_track_quat("-Z", "Y").to_euler()

    png_sole = local_dir / "a01-block-detail-sohle.png"
    render_shot(scene, cam, png_sole, (32, 46, -42), (6, 21, 5), res=(1400, 1400), lens=50.0)
    save_webp(png_sole, out_webp_dir / "a01-block-detail-sohle.webp")
    bpy.data.objects.remove(under_obj, do_unlink=True)
    floor.hide_render = False

    # 2. Drahtgitter-Prüfbilder (Vorn + 3/4-Rücken/Seite zusammengefügt zu einer scharfen Tafel)
    wire_objs, _ = make_wire_overlays(objs, m_clay, m_wire)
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

    print("BLOCKMODELL_OK")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
