"""Spare. Profiles in centimetres, +X forward. Mirrored limbs use independent bones."""

from math import sin, cos, pi
import bpy, bmesh
from mathutils import Vector
import hardkit as h
import sway
from finish import CLOTH as F, LEATHER as L
from hardkit import CREAM as C, STEEL as S, DARK as D, RED as R, EDGE as E, GLASS as G

V = Vector


def skeleton():
    b = {}

    def add(k, p, q, parent=None):
        d = (V(q) - V(p)).normalized()
        b[k] = (tuple(p), tuple(q), (0, 0, 1) if abs(d.z) < 0.88 else (1, 0, 0), parent)

    add("root", (0, 0, 0), (12, 0, 0))
    parent = "root"
    for name, z, end in zip(
        ["pelvis", *[f"spine_0{i}" for i in range(1, 6)], "neck_01", "neck_02", "head"],
        [97, 105, 116, 126, 137, 147, 158, 162, 166],
        [105, 116, 126, 137, 147, 158, 162, 166, 191],
    ):
        add(name, (0, 0, z), (0, 0, end), parent)
        parent = name
    for side, s in (("l", 1), ("r", -1)):

        def limb(k, p, q, parent):
            def mirror(a):
                return (a[0], a[1] * s, a[2])

            add(
                k + "_" + side,
                mirror(p),
                mirror(q),
                parent if parent in ("pelvis", "spine_05") else parent + "_" + side,
            )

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
        for j, (k, a, c) in enumerate(
            [
                ("thigh", hip, knee),
                ("calf", knee, ankle),
                ("upperarm", shoulder, elbow),
                ("lowerarm", elbow, wrist),
            ]
        ):
            limb(k + "_twist_01", V(a).lerp(V(c), 0.5), V(c), k)
        for j, k in enumerate(("index", "middle", "ring", "pinky", "thumb")):
            parent = "hand"
            a = V((7.1 - j * 2.52, 55, 104)) if j < 4 else V((7, 51, 109))
            for n in range(1, 4):
                v = (
                    V((0, 1.05 - 0.77 * n, -(4.3 - 0.56 * n) * [1, 1.06, 1, 0.84][j]))
                    if j < 4
                    else V((1.03, -1.34, -2.62))
                )
                name = k + f"_0{n}"
                limb(name, a, a + v, parent)
                a = a + v
                parent = name
    sway.extend(add)
    return b


class Suit:
    def __init__(self):
        self.bones = skeleton()
        self.parts = {}
        self.side = 1
        self.slot = "Suit"
        self.bone = "pelvis"

    def joint(self, k, slot="Suit"):
        self.slot = slot
        self.bone = (
            k + ("_l" if self.side > 0 else "_r")
            if k in ("upperarm", "lowerarm", "thigh", "calf", "foot", "ball", "hand", "clavicle")
            else k
        )

    def add(self, rings, m, bevel=0):
        """Close a stack of perimeter loops and bevel the exposed panel edges."""
        bm = bmesh.new()
        rr = [[bm.verts.new((x, y * self.side, z)) for x, y, z in row] for row in rings]
        bm.faces.new(rr[0])
        bm.faces.new(rr[-1][::-1])
        for a, b in zip(rr, rr[1:]):
            for i in range(len(a)):
                bm.faces.new([a[i - 1], a[i], b[i], b[i - 1]])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        if bevel:
            edges = [e for e in bm.edges if e.calc_face_angle(0) > 0.55]
            bmesh.ops.bevel(
                bm,
                geom=edges,
                offset=bevel,
                segments=2 if bevel >= 0.18 else 1,
                affect="EDGES",
                clamp_overlap=True,
            )
        if m in (C, R) and bevel >= 0.3:
            # Dent one exposed run of the rolled rim, including its parallel bevel loops.
            long = [e for e in bm.edges if e.calc_length() > 7.5]
            if long:
                guide = max(long, key=lambda e: e.calc_length())
                a, b = (v.co.copy() for v in guide.verts)
                tangent = (b - a).normalized()
                center = sum((v.co for v in bm.verts), V()) / len(bm.verts)
                t = 0.49 + 0.18 * sin(3.1 * center.x + center.y)
                hit = a.lerp(b, t)
                inward = center - hit
                inward = (inward - inward.project(tangent)).normalized()
                for e in long:
                    v, w = e.verts
                    direction = (w.co - v.co).normalized()
                    if abs(direction.dot(tangent)) < 0.998:
                        continue
                    p = v.co + (hit - v.co).project(direction)
                    if (p - hit).length > bevel * 2.35:
                        continue
                    d = (p - v.co).dot(direction)
                    if min(d, e.calc_length() - d) < 1.55:
                        continue
                    length = e.calc_length()
                    for offset, depth in reversed([(-1.18, 0), (-0.49, 0.57), (0.14, 1), (0.73, 0)]):
                        cut = d + offset
                        _, vnew = bmesh.utils.edge_split(e, v, cut / length)
                        vnew.co = p + direction * offset + inward * depth * min(0.42, bevel * 0.76)
                        e = bm.edges.get((v, vnew))
                        length = cut
        bm.verts.index_update()
        vs, fs, ms, weights = self.parts.setdefault(self.slot, ([], [], [], {}))
        base = len(vs)
        vs.extend(tuple(v.co) for v in bm.verts)
        for f in bm.faces:
            fs.append([base + v.index for v in f.verts])
            ms.append(m)
        weights.setdefault(self.bone, []).extend(range(base, len(vs)))
        bm.free()

    def shell(self, m, rows, n=12, bev=0.15, power=0.82):
        def a(t):
            return abs(t) ** power * (1 if t > 0 else -1)

        self.add(
            [
                [(x + rx * a(cos(i * 2 * pi / n)), y + ry * a(sin(i * 2 * pi / n)), z) for i in range(n)]
                for z, x, y, rx, ry in rows
            ],
            m,
            bev,
        )

    def bar(self, m, start, end, r, r2=None, n=10, bev=0.18):
        d = (V(end) - V(start)).normalized()
        v = d.cross(V((1, 0, 0)) if abs(d.x) < 0.9 else V((0, 0, 1))).normalized()
        w = d.cross(v)
        self.add(
            [
                [V(p) + radius * (cos(i * 2 * pi / n) * v + sin(i * 2 * pi / n) * w) for i in range(n)]
                for p, radius in ((start, r), (end, r2 or r))
            ],
            m,
            bev,
        )

    def panel(self, m, points, depth=2, peak=1, bev=0.27, axis=(1, 0, 0)):
        v = V(axis)
        pts = [V(a) for a in points]
        mid = sum(pts, V()) / len(pts)
        rows = [[a - v * depth for a in pts], pts]
        if peak:
            rows.append([mid.lerp(a, 0.53) + v * peak for a in pts])
        self.add(rows, m, bev)

    def pin(self, x, y, z, r=0.65, d=1):
        for m, q, height in ((S, 1, 0.31), (D, 0.53, 0.42)):
            self.bar(m, (x - d * (2 if m == S else 0.32), y, z), (x + d * height, y, z), q * r, n=8, bev=0.035)

    def folds(self, start, end, r, r2, count=4):
        """Alternating broad and tucked rings, with slanted creases across the joint."""
        a, b = V(start), V(end)
        axis = (b - a).normalized()
        v = axis.cross(V((1, 0, 0))).normalized()
        w = axis.cross(v)
        rows = []
        for j in range(count * 3 + 1):
            t = j / (count * 3)
            row = []
            for i in range(18):
                u = i * pi / 9
                h = sin(3 * u + 2.7 * t) + 0.56 * sin(7 * u - 2.7 * t)
                radius = r * (1 - t) + r2 * t + (0.24, 0.88, -0.28)[j % 3] + 0.28 * h
                shift = (0.65 * sin(u + 4 * t) + 0.32 * sin(3 * u + 6 * t)) * sin(t * pi)
                row.append(a.lerp(b, t) + axis * shift + radius * (v * cos(u) + w * sin(u)))
            rows.append(row)
        self.add(rows, F)

    def strap(self, m, path, width, thick=0.7, normal=(1, 0, 0)):
        rows = []
        normal = V(normal)
        pts = list(map(V, path))
        for i, p in enumerate(pts):
            span = normal.cross(pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized() * width / 2
            rows.append([p + span, p - span, p - span - normal * thick, p + span - normal * thick])
        self.add(rows, m, min(0.16, thick * 0.22))

    def torso(self):
        self.joint("pelvis")
        self.shell(
            F, [(86, 0, 0, 7.3, 10), (91, 0, 0, 11.4, 17), (101, 0, 0, 13, 20), (108, 0, 0, 13, 19)], 20, 0.3
        )
        self.shell(L, [(97, 0, 0, 14.4, 21.5), (106, 0, 0, 14.8, 21), (110, 0, 0, 14, 20)], 20, 0.44, 0.62)
        self.shell(S, [(105, 0, 0, 15, 21.6), (107, 0, 0, 15.2, 21.6)], 20, 0.28, 0.66)
        self.panel(S, [(14.8, -7, 103), (14.8, 7, 103), (14, 5, 90), (14, -5, 90)], 3, 1, 0.6)
        self.panel(C, [(16, -5.7, 101), (16, 5.7, 101), (15.6, 3.8, 92), (15.6, -3.8, 92)], 2, 0.45, 0.43)
        self.pin(16.34, 0, 97, 0.81)
        self.panel(E, [(16.7, -5, 108), (16.7, 5, 108), (16.7, 5, 101), (16.7, -5, 101)], 3, 0.4, 0.42)
        self.panel(
            D, [(17.1, -3.9, 106.9), (17.1, 3.9, 106.9), (17.1, 3.9, 102.2), (17.1, -3.9, 102.2)], 1, 0.14, 0.12
        )
        for i in range(5):
            self.joint("spine_0" + str(i + 1))
            z = 105 + 10 * i
            a = [18, 18.8, 20.2, 21.3, 22.4][i]
            self.shell(F, [(z - 2, 0, 0, 12, a - 0.72), (z + 6, 0, 0, 13.4, a), (z + 13, 0, 0, 12.7, a)], 18, 0.19)
            if i < 3:
                z = 107 + 8.1 * i
                # Three overlapping corslet leaves with a dark return at each lower edge.
                for mat, dx, dz in [(S, 0, -1.3), (C, 0.8, 0)]:
                    a = 15.1 + 0.63 * i + dx
                    self.panel(
                        mat,
                        [
                            (a, -10, z + dz + 9),
                            (a, 10, z + dz + 9),
                            (a + 1, 8.6, z + dz + 1.9),
                            (a + 1.4, 4, z + dz),
                            (a + 1.4, -4, z + dz),
                            (a + 1, -8.6, z + dz + 1.9),
                        ],
                        4,
                        0.54,
                        0.42,
                    )
                for side in (-1, 1):
                    self.pin(a + 0.86, side * 7.7, z + 5.9, 0.49)
        self.joint("neck_01")
        self.shell(D, [(151, 0, 0, 10, 11), (169, 0, 0, 10, 11)], 20)
        self.joint("spine_05")
        self.shell(S, [(146, -1, 0, 15, 19), (157, -2, 0, 16.9, 18.3), (163, -2, 0, 16.6, 17.4)], 24, 0.53)
        self.shell(L, [(161, -1, 0, 15.4, 16.6), (164, -1, 0, 15, 16.3)], 24, 0.29)
        self.shell(D, [(162, 0, 0, 13.9, 14.8), (165, 0, 0, 13.7, 14)], 24, 0.22)
        for self.side in (1, -1):
            self.joint("pelvis")
            self.panel(L, [(13, 7, 103), (8, 19, 104), (8, 20, 110), (14, 7, 110)], 4, 0.6)
            self.joint("spine_03")
            for j in range(3):
                z = 108 + 8.3 * j
                self.panel(S, [(14, 9, z + 1), (9, 18, z + 3), (5.4, 20, z + 11), (14, 9, z + 10)], 5, 0.8, 0.41)
                self.panel(
                    E,
                    [(14.6, 10, z + 1.6), (9.4, 18, z + 4), (9.3, 18, z + 5.5), (14.6, 10, z + 3.1)],
                    1,
                    0.2,
                    0.11,
                )
            self.strap(L, [(14.7, 12.8, 107), (15.9, 12.8, 118), (15.5, 15, 132), (12.8, 19, 143)], 4.6, 2.4)
            self.strap(S, [(16.36, 12.8, 114), (16.5, 13, 119)], 5, 0.88)
            self.strap(E, [(16.86, 12.9, 115), (16.95, 13, 116.6)], 5.4, 0.8)
            self.joint("spine_05")
            self.strap(
                L,
                [(12, 17, 144), (12.5, 16, 155), (7.5, 16, 161), (0, 16, 163), (-10, 16, 159), (-15, 14, 149)],
                5,
                2.4,
                (0, 1, 0),
            )
            self.panel(
                C,
                [(17.7, 0.9, 153), (16.8, 8, 154), (10, 16.3, 158), (9.2, 15.8, 164), (17.8, 0.9, 159.4)],
                5,
                0.74,
                0.43,
            )
            self.pin(18.17, 4, 156.4, 0.62)
            self.pin(13.45, 12.4, 159.2, 0.56)
            # Shoulder-to-sternum plates. Red underlay is visible below and at the sides.
            self.panel(
                S, [(18, 0.2, 126.5), (16, 9, 133), (10, 21, 140), (8, 18, 155), (18, 0.2, 147)], 8, 1.55, 0.64
            )
            self.panel(
                R,
                [(19, 0.7, 127.6), (17.7, 8.8, 134), (12.3, 21, 140.5), (10, 19, 150), (19, 0.7, 144)],
                6,
                1.47,
                0.54,
            )
            self.panel(
                C,
                [
                    (20, 0.75, 132.1),
                    (19.2, 7.3, 139),
                    (14.3, 20, 144.1),
                    (12.8, 17.4, 154.7),
                    (18.6, 6, 151.8),
                    (20.2, 0.75, 148),
                ],
                5,
                1.6,
                0.68,
            )
            self.strap(E, [(21.43, 2.1, 142.8), (20.54, 7.5, 145.5), (15.2, 18.8, 149.1)], 0.65, 0.43)
            self.pin(19.72, 6.6, 148.7, 0.59)
            self.pin(15.96, 16.55, 147.2, 0.6)
            self.pin(20.8, 3.1, 140.2, 0.56)
            self.panel(S, [(-14, 4, 148), (-14, 17, 143), (-13, 19, 154), (-13, 11, 158)], 5, 1, 0.35, (-1, 0, 0))
        self.side = 1

    def helmet(self):
        self.joint("head", "Helmet")
        self.panel(C, [(-12, -9, 180), (-12, 9, 180), (-12, 7, 172), (-12, -7, 172)], 4, 1.2, 0.37, (-1, 0, 0))
        self.panel(S, [(-12, -8, 171), (-12, 8, 171), (-11, 6, 165), (-11, -6, 165)], 3, 1, 0.28, (-1, 0, 0))
        self.shell(D, [(163, 0, 0, 9, 9), (168, 1, 0, 12, 12), (180, 1, 0, 13, 12), (188, 0, 0, 9, 9)], 16)
        self.shell(
            G,
            [
                (171, 4, 0, 11.3, 11.7),
                (174, 4, 0, 12.1, 12.1),
                (180.5, 3.2, 0, 12.5, 11.8),
                (181.4, 3, 0, 10, 10.8),
            ],
            24,
            0,
            0.68,
        )
        self.shell(
            C,
            [(181, 1.6, 0, 15.4, 12.75), (185, 1, 0, 13, 12.12), (190, 0, 0, 9, 9), (192, -1, 0, 5, 6)],
            16,
            0.25,
        )
        self.shell(S, [(180.35, 1.9, 0, 15.58, 13.35), (181.59, 1.9, 0, 15.52, 13.35)], 24, 0.17, 0.65)
        self.shell(C, [(163, 4, 0, 9, 8), (166, 4, 0, 11, 11.3), (171.8, 4, 0, 11.97, 12.34)], 16, 0.34)
        self.panel(C, [(16, -4, 171.7), (16, 4, 171.7), (14, 3, 164), (14, -3, 164)], 3, 0.84)
        self.panel(C, [(16.7, -5, 182), (16.7, 5, 182), (10.4, 6, 189), (9, -6, 189)], 2, 0.6)
        for self.side in (1, -1):
            self.pin(14.55, 6.4, 183.65, 0.72)
            self.bar(S, (0, 9, 176), (0, 13.4, 176), 5, n=10)
            self.bar(C, (0, 13.37, 176), (0, 14.35, 176), 4, n=10)
            self.bar(D, (0, 14.2, 176), (0, 14.55, 176), 2.13, n=8)
            self.bar(C, (-2, 11.5, 169), (11.8, 11.5, 169), 3.88, n=8, bev=0.47)
            self.bar(S, (11.5, 11.5, 169), (12.47, 11.5, 169), 2.65, n=8)
            self.pin(12.52, 11.5, 169, 1.43)
            self.panel(S, [(14.34, 6, 166), (14.97, 6, 170.1), (11, 10, 171), (11, 10, 167)], 3, 0.21, 0.08)
        self.side = 1

        # Sealed brow, raised protection for the visor and respirator.
        self.shell(S, [(171.46, 4, 0, 12.24, 12.46), (172.38, 4, 0, 12.29, 12.5)], 24, 0.12, 0.64)
        self.shell(E, [(179.53, 3.8, 0, 12.64, 12.22), (180.25, 3.8, 0, 12.7, 12.3)], 28, 0.14, 0.67)
        for self.side in (1, -1):
            self.strap(
                S,
                [(15.7, 6, 181.6), (10.9, 6.6, 187.6), (4, 6.2, 191.3), (-4, 5.7, 192), (-10, 6, 187.6)],
                0.83,
                0.74,
                (0, 0, 1),
            )
            self.strap(
                E,
                [(15.74, 6.72, 181.6), (10.9, 7.37, 187.6), (4, 6.97, 191.3), (-4, 6.47, 192), (-10, 6.77, 187.6)],
                0.55,
                0.65,
                (0, 0, 1),
            )
            self.bar(S, (3, 11.38, 182), (3, 13.2, 182), 1.85, n=10)
            self.bar(E, (3, 13.2, 182), (3, 13.53, 182), 1.19, n=10)
            self.panel(
                C,
                [(14.31, 5.27, 171.51), (10.32, 10.2, 171.34), (9.47, 10.4, 166.2), (13.7, 5.4, 164)],
                2.3,
                0.51,
                0.26,
            )
            for i in range(3):
                x, y = 15.82 - i * 0.82, 5.66 + i * 1.03
                self.strap(D, [(x, y, 169.81), (x - 0.5, y, 166.96)], 0.57, 1.56)
            self.pin(16.41, 3.1, 169.73, 0.45)
            self.pin(15.89, 3.38, 183.65, 0.46)
        self.side = 1
        self.panel(
            S, [(7, -4.29, 190.45), (7, 4.29, 190.45), (-5, 4.29, 192), (-5, -4.29, 192)], 2, 0.58, 0.28, (0, 0, 1)
        )
        self.panel(
            C,
            [(6, -3.65, 191.1), (6, 3.65, 191.1), (-4, 3.65, 192.34), (-4, -3.65, 192.34)],
            1.42,
            0.34,
            0.29,
            (0, 0, 1),
        )
        vs = self.parts["Helmet"][0]
        vs[:] = [(x * 1.085 + 1.55, y * 1.115, 163 + (z - 163) * 1.038 - 1.42) for x, y, z in vs]

    def arm(self):
        b, c = (-2, 40, 130), (2, 51, 112)
        self.joint("upperarm")
        self.folds((0, 20, 150), b, 9.3, 8.48, 6)
        self.bar(L, (-1, 30, 140), (-1.7, 36, 134), 10.39, 9.7, 16, 0.47)
        self.bar(S, (-1.2, 32, 138), (-1.4, 33, 137), 10.47, n=16)
        self.panel(S, [(8, 20, 140), (8, 32, 148), (9, 40, 138), (9, 29, 129)], 5, 1.3, 0.46)
        self.panel(C, [(9, 23, 140), (10, 32, 146), (10, 38, 138), (10, 30, 131)], 4, 1.56, 0.54)
        self.pin(10.98, 31.8, 142.9, 0.54)
        self.pin(10.9, 34.4, 136.5, 0.51)
        self.panel(C, [(-10, 22, 138), (-11, 34, 144), (-11, 39, 137), (-10, 31, 131)], 5, 0.95, 0.54, (-1, 0, 0))
        self.joint("clavicle", "Pauldrons")
        # Broad shoulder guards float over the rotating sleeves.
        for dz, m, span in ((-4.8, S, 1), (-2.75, R, 1.04), (0, C, 1.03)):
            self.add(
                [
                    [(x * 1.17, 17 + (y - 17) * span, z + dz) for x, y, z in row]
                    for row in [
                        [
                            (-10, 17, 154),
                            (10, 17, 154),
                            (13, 29, 148),
                            (10, 37, 144),
                            (-9, 37, 144),
                            (-13, 29, 148),
                        ],
                        [
                            (-10, 17, 158),
                            (10, 17, 158),
                            (13, 29, 152),
                            (10, 37, 147),
                            (-9, 37, 147),
                            (-13, 29, 152),
                        ],
                        [(-7, 18, 162), (7, 18, 162), (9, 29, 157), (6, 34, 153), (-6, 34, 153), (-9, 29, 157)],
                    ]
                ],
                m,
                0.62,
            )
        self.strap(E, [(14, 21, 153.4), (15.38, 29, 149.56), (12.3, 37, 145.5)], 0.65, 0.55)
        self.pin(14.98, 28.7, 151.27, 0.71)
        self.pin(13.45, 22.3, 154.6, 0.59)
        self.panel(
            C, [(9, 18, 161.4), (-9, 18, 161.4), (-8, 31, 155.8), (8, 31, 155.8)], 2.3, 0.65, 0.38, (0, 0, 1)
        )
        self.joint("lowerarm")
        self.shell(
            F,
            [
                (121.1, -2, 40, 2.2, 2.2),
                (123, -2, 40, 6.6, 6.6),
                (127, -2, 40, 8.75, 8.75),
                (131, -2, 40, 9.2, 9.2),
                (135, -2, 40, 7.9, 7.9),
                (138, -2, 40, 4, 4),
            ],
            16,
            0,
            0.96,
        )
        self.folds((-2.15, 39.5, 130.9), (0.67, 45, 121), 8.55, 5.84, 3)
        self.bar(D, (-1, 42.4, 126), c, 8.32, 4.12, 16, 0.51)
        self.bar(E, (-1.33, 42.7, 126.1), (-1, 43.56, 124.83), 9.54, 9.33, 16, 0.2)
        self.bar(C, (-0.84, 43.5, 124.5), (1.54, 49.8, 114), 9.32, 5.95, 16, 0.57)
        self.bar(L, (1.06, 48.13, 116.74), (1.75, 50.83, 112.52), 6.49, 4.87, 16, 0.42)
        self.bar(S, (1.24, 48.6, 116), (1.49, 49.44, 114.65), 6.52, 6.06, 16, 0.19)
        self.bar(C, (1.47, 49.8, 114.3), (2, 51.25, 112), 5.68, 5.0, 16, 0.33)
        self.panel(
            S, [(8.44, 40, 126), (8.44, 48, 131), (9, 54, 123), (8.87, 51, 117), (8.44, 43, 119)], 5, 0.8, 0.42
        )
        self.panel(
            C,
            [(9.3, 41, 125.6), (9.5, 47, 129.8), (9.8, 53, 123), (9.49, 50, 118), (9.49, 44, 120)],
            3,
            0.74,
            0.43,
        )
        self.pin(10.14, 46.6, 126.8, 0.65)
        self.panel(
            S, [(2, 48, 132), (8, 48, 130), (8.3, 53, 124), (2, 55, 123), (-4, 52, 126)], 5, 0.95, 0.48, (0, 1, 0)
        )
        self.panel(
            R,
            [(2, 49, 131), (7, 49, 129.8), (7.7, 54, 124.4), (2, 56, 123.4), (-3, 53, 126)],
            4,
            0.83,
            0.44,
            (0, 1, 0),
        )
        self.strap(E, [(8.4, 45.46, 121.55), (9.9, 48, 123.2), (9.3, 50.2, 125.5)], 1.2, 1.4)
        self.glove()

    def glove(self):
        self.joint("hand")
        self.shell(
            L, [(102, 3.8, 55, 6.23, 3.63), (106, 3.5, 54, 7.1, 4.41), (113, 2, 51, 5.95, 4.6)], 14, 0.45, 0.56
        )
        self.panel(
            S, [(-2, 59.22, 103), (9, 59.22, 103), (8.4, 56.9, 111), (-1.1, 56.9, 111)], 3, 0.8, 0.37, (0, 1, 0)
        )
        # Four individual knuckle pads on the back of the glove.
        for j in range(4):
            x = -0.55 + 2.55 * j
            self.panel(
                C,
                [
                    (x - 1.11, 60, 103.62),
                    (x + 1.11, 60, 103.62),
                    (x + 0.96, 58.4, 108.65),
                    (x - 0.96, 58.4, 108.65),
                ],
                2,
                0.58,
                0.34,
                (0, 1, 0),
            )
        self.strap(L, [(-1.32, 58.3, 109.07), (3.45, 58.48, 109.07), (8.64, 58.3, 109.07)], 1.49, 1.3, (0, 1, 0))
        for finger in ("thumb", "index", "middle", "ring", "pinky"):
            for j in range(1, 4):
                self.bone = finger + f"_0{j}_" + ("l" if self.side > 0 else "r")
                start, end = self.bones[self.bone][:2]
                f, g = [V((x, y * self.side, z)) for x, y, z in (start, end)]
                p = 1.98 - 0.14 * j if finger == "thumb" else 1.65 - 0.09 * j
                self.bar(D, f.lerp(g, -0.14), f.lerp(g, 1.11), p, p - 0.06, 8, 0.14)
                # Raised glove pads are flattened along the knuckle row.
                self.bar(L, f.lerp(g, -0.07), f.lerp(g, 1.03), p + 0.12, p + 0.08, 10, 0.41)
                if finger != "thumb":
                    x, y, z = f
                    self.panel(
                        E if j == 1 else L,
                        [
                            (x - 1.18, y + 1.76, z + 0.33),
                            (x + 1.18, y + 1.76, z + 0.33),
                            (x + 1.13, y + 1.74, g.z + 0.64),
                            (x - 1.13, y + 1.74, g.z + 0.64),
                        ],
                        1.26,
                        0.46,
                        0.24,
                        (0, 1, 0),
                    )

    def leg(self):
        self.joint("thigh")
        self.folds((0, 12, 98), (3, 17, 58), 11.23, 9.22, 7)
        self.bar(S, (1, 13, 91), (2.6, 16.3, 70), 12.2, 11.1, 16, 0.34)
        for z, y in ((91, 13.55), (75, 15.86)):
            self.bar(L, (1.6, y, z), (1.8, y + 0.36, z - 3.8), 12.88, 12.67, 16, 0.35)
            self.bar(E, (1.72, y + 0.23, z - 2), (1.79, y + 0.3, z - 2.85), 12.92, 12.88, 16, 0.14)
        self.bar(R, (2.3, 16.2, 74), (2.65, 16.6, 68), 11.89, 11.21, 16, 0.5)
        self.panel(S, [(13, 4, 94), (14, 20, 95), (12.3, 26, 74), (15, 21, 67.5), (14, 8, 69)], 5, 1.6, 0.61)
        self.panel(R, [(14.7, 7, 76), (14.9, 23, 76), (15.7, 21, 68), (15.5, 9, 69.3)], 4, 0.8, 0.38)
        self.panel(
            C,
            [(14.4, 5, 92), (14.6, 19, 93.5), (14.1, 24.6, 76), (16.4, 21.3, 72.4), (16.3, 9, 73.4)],
            5,
            1.61,
            0.62,
        )
        self.panel(
            C, [(11.7, 3.2, 91), (14.2, 4.9, 91), (15, 8.3, 72.7), (12.7, 7, 70.3), (8.2, 4.1, 73)], 5, 0.68, 0.38
        )
        self.panel(S, [(10, 16, 101), (4.5, 26, 94), (4.4, 30, 78), (12.3, 22, 84)], 6, 2.1, 0.58, (0.54, 0.85, 0))
        self.panel(
            C, [(11.7, 17, 100), (5.5, 26.8, 94), (5.4, 30.5, 81), (13, 22, 85)], 5, 2.05, 0.56, (0.54, 0.85, 0)
        )
        self.strap(E, [(15.68, 7.4, 91), (16.83, 10.38, 74)], 0.61, 0.5)
        self.pin(15.74, 9.43, 89, 0.63)
        self.pin(15.89, 17.1, 89, 0.63)
        self.pin(15.96, 19.5, 71, 0.52)
        self.panel(C, [(-11, 5, 89), (-12, 21, 91), (-10, 25, 75), (-10, 11, 71)], 5, 1.3, 0.53, (-1, 0, 0))
        self.pin(-12.4, 15, 85, 0.64, -1)
        self.panel(C, [(6, 26, 88), (-7, 26, 90), (-7, 27, 73), (7, 27, 74)], 4, 2.2, 0.53, (0, 1, 0))
        self.joint("calf")
        self.folds((3, 17, 64), (1.6, 18.6, 47), 9.72, 9.53)
        self.shin_liner()
        self.bar(L, (2.8, 17.2, 62), (2.6, 17.6, 56), 10.44, 10.31, 16, 0.41)
        self.panel(
            S,
            [(12, 9, 62), (12, 12, 67), (12, 23, 67), (12, 26, 61), (12, 22, 51.4), (12, 12, 51.4)],
            6,
            3.06,
            0.65,
        )
        self.panel(
            C,
            [(14.3, 10, 62), (14.3, 13, 66), (14.3, 22, 66), (14.3, 25, 61), (14.3, 21, 53), (14.3, 13, 53)],
            6,
            2.51,
            0.64,
        )
        self.pin(15.92, 13.7, 62.4, 0.59)
        self.pin(15.92, 21.5, 62.4, 0.59)
        self.shin()

    def shin_liner(self):
        self.bar(D, (2.3, 17.7, 57), (0, 21, 12), 9.06, 7.24, 16)

    def shin(self):
        self.shell(C, [(23, 0, 20, 8.44, 7.94), (41, -2, 19, 10.75, 10.63), (48, 0, 18, 9.56, 10.45)], 16, 0.57)
        self.panel(
            S,
            [(7, 9, 52), (7, 19, 43), (7, 29, 52), (6.7, 29, 41), (7, 22, 18), (7, 17, 18), (7, 8, 41)],
            7,
            1.51,
            0.52,
        )
        self.panel(
            R,
            [
                (9, 8, 55),
                (11, 16, 46),
                (11, 21, 46),
                (8, 29, 56),
                (9, 30, 44),
                (8, 22, 21),
                (9, 18, 21),
                (9, 8, 41),
            ],
            4,
            1.2,
        )
        # Press the crease into the ceramic itself. The ridge tapers to the ankle.
        rows = []
        for x, y, z, w, lift, crown in [
            (10.1, 20, 21, 0.94, 0.4, 0.86),
            (11.4, 18.55, 37, 4.35, 1.2, 1.65),
            (11.3, 18.45, 43, 9.43, 2.1, 2.19),
            (10.45, 18.25, 48, 9.82, 9.0, 2.6),
        ]:
            face = [
                (x + crown * (1 - abs(u)), y + w * u, z + lift * max(0, (abs(u) - 0.25) / 0.75))
                for u in (-1, -0.25, -0.045, 0.045, 0.25, 1)
            ]
            rows.append(face + [(a - 3, b, c) for a, b, c in reversed(face)])
        self.add(rows, C, 0.23)
        self.pin(13.45, 18.55, 43, 0.54)
        self.panel(S, [(-9, 13, 44), (-9, 24, 44), (-8, 23, 37), (-8, 15, 37)], 3, 0.63, 0.24, (-1, 0, 0))
        self.pin(-9.57, 18.3, 41, 0.65, -1)
        self.joint("foot")
        self.shell(S, [(6, -6, 21, 5.84, 8.4), (12, -4, 21, 6.52, 7.6)], 8, 0.39, 0.45)
        self.shell(
            D,
            [(3, 5, 21, 16.3, 9.6), (10, 5, 21, 14, 8.74), (15, 0, 21, 9, 8.54), (20, 0, 21, 8, 8)],
            12,
            0.54,
            0.52,
        )
        self.shell(S, [(0.25, 5, 21, 16.96, 10.4), (5, 5, 21, 16.95, 10.4), (6, 5, 21, 16.5, 9.7)], 12, 0.32, 0.49)
        self.shell(C, [(6, 14, 21, 8.22, 9.9), (9.5, 14, 21, 8.1, 9.52), (12.8, 12, 21, 6, 7.34)], 12, 0.4, 0.52)
        self.shell(C, [(14, 0, 21, 11, 10), (20.5, 0, 21, 9.5, 9.33)], 10, 0.62)
        for y in (11.94, 30.06):
            self.bar(S, (3, y - 1.3, 11), (3, y + 1.3, 11), 3.7, n=12, bev=0.27)
            self.bar(E, (3, y - 1.6, 11), (3, y + 1.6, 11), 2.2, n=10, bev=0.15)
        self.strap(
            S, [(19, 12, 8), (20, 13.5, 11), (20, 21, 11.73), (20, 28.5, 11), (19, 30, 8)], 1.35, 1.58, (0, 0, 1)
        )
        for y in (14.6, 21, 27.4):
            self.shell(E, [(0, 19, y, 3.65, 2.98), (5.5, 19, y, 3.34, 2.92)], 8, 0.24, 0.55)
            self.panel(
                S,
                [(22.71, y - 2.12, 4.2), (22.71, y + 2.12, 4.2), (22.71, y + 2.12, 0.8), (22.71, y - 2.12, 0.8)],
                1,
                0.3,
                0.2,
            )

        self.shin_trim()
        self.ankle()

    def shin_trim(self):
        self.pin(11.9, 11.66, 47, 0.56)
        self.pin(11.9, 25.86, 47, 0.56)

    def ankle(self):
        self.bar(S, (0, 26, 15), (0, 31, 15), 5.42, n=14, bev=0.51)
        self.bar(E, (0, 30, 15), (0, 31.6, 15), 3.49, n=14, bev=0.26)
        self.bar(D, (0, 31, 15), (0, 31.98, 15), 1.69, n=10)
        self.panel(S, [(11, 12, 15), (11, 30, 15), (9, 29, 21), (9, 13, 21)], 5, 1, 0.49)
        self.panel(C, [(11.7, 13, 15.5), (11.7, 29, 15.5), (10, 27, 20), (10, 15, 20)], 4, 0.88, 0.4)
        self.strap(
            L,
            [(11.5, 12, 9), (11.5, 14.4, 12.68), (11.5, 21, 13.92), (11.5, 27.6, 12.68), (11.5, 30, 9)],
            3.5,
            1.2,
            (0, 0, 1),
        )
        for z in (2, 4.5):
            self.strap(D, [(18, 11, z), (10, 10.48, z), (-4, 10.75, z)], 0.66, 1, (0, -1, 0))
            self.strap(D, [(18, 31, z), (10, 31.52, z), (-4, 31.25, z)], 0.66, 1, (0, 1, 0))

    def pouches(self):
        self.joint("pelvis", "Pouches")
        self.shell(S, [(97, -12, 6, 5, 5), (109, -12, 6, 5, 5)], 8, 0.47, 0.54)
        self.panel(
            C,
            [(-17.4, 1.4, 108), (-17.4, 10.5, 108), (-17.4, 10.1, 102), (-17.4, 2, 102)],
            2,
            0.34,
            0.19,
            (-1, 0, 0),
        )
        self.pin(-17.75, 6, 104, 0.76, -1)
        self.shell(S, [(96, 6, 17, 5.6, 4.7), (108, 6, 17, 5.6, 4.7)], 8, 0.53, 0.49)
        self.panel(C, [(12, 12.9, 108), (12, 21.5, 108), (12, 21, 103), (12, 13.5, 103)], 3, 0.32)
        self.pin(12.37, 17.1, 104.78)
        for i in range(2):
            y = 8.52 + 7.13 * i
            x = 15.3 - i * 2.7
            self.shell(
                L,
                [
                    (97.7, x, y, 3.4, 3.45),
                    (99, x + 0.35, y, 3.9, 3.49),
                    (106.8, x + 0.35, y, 3.7, 3.52),
                    (108.9, x, y, 3.44, 3.38),
                ],
                10,
                0.38,
                0.39,
            )
            self.panel(
                C,
                [
                    (x + 4.47, y - 3.21, 108.7),
                    (x + 4.47, y + 3.21, 108.7),
                    (x + 4.47, y + 2.9, 103),
                    (x + 4.47, y - 2.9, 103),
                ],
                3,
                0.46,
                0.39,
            )
            self.strap(S, [(x + 4.94, y, 108.7), (x + 5, y, 104), (x + 4.46, y, 100)], 1.84, 0.93)
            self.pin(x + 4.98, y, 104.1, 0.71)

    def kit(self):
        self.joint("spine_04", "Pack")
        self.shell(
            S,
            [(116, -12, 0, 7, 10), (120, -12, 0, 9, 14), (147, -12, 0, 9, 14), (152, -12, 0, 7, 11)],
            10,
            0.57,
            0.53,
        )
        self.panel(
            C,
            [(-22, -11, 146), (-22, 11, 146), (-22, 13, 130), (-22, 6, 119), (-22, -6, 119), (-22, -13, 130)],
            5,
            1,
            0.42,
            (-1, 0, 0),
        )
        for y in (-10, 10):
            self.pin(-22.4, y, 144, 0.74, -1)
            self.pin(-22.4, y, 128, 0.74, -1)
        # Continuous rolled bezel. The original luminous shield stays flush inside.
        self.bar(D, (-22, 0, 135), (-24, 0, 135), 11.1, n=40, bev=0.28)
        self.bar(S, (-23.86, 0, 135), (-24.86, 0, 135), 10.77, n=40, bev=0.24)
        self.bar(E, (-24.78, 0, 135), (-25.03, 0, 135), 9.83, n=40, bev=0.08)
        self.bar(D, (-24.9, 0, 135), (-25.5, 0, 135), 9.16, n=40, bev=0.17)
        for side in (-1, 1):
            self.panel(
                E,
                [
                    (-26, 0, 126.3),
                    (-26, side * 7.28, 132),
                    (-26, side * 7.28, 137),
                    (-26, side * 5, 132),
                    (-26, 0, 129),
                ],
                1,
                0.21,
                0.08,
                (-1, 0, 0),
            )
        for self.side in (1, -1):
            self.pouches()
            self.joint("spine_04", "Pack")
            self.shell(
                L,
                [
                    (116, -14, 12, 4, 3),
                    (121, -14, 13, 5.55, 3.8),
                    (150, -14, 13, 5.24, 3.77),
                    (155, -14, 12, 4, 3),
                ],
                12,
                0.41,
                0.61,
            )
            self.strap(E, [(-19.1, 13, 147), (-19.5, 13, 142)], 6, 1.31, (-1, 0, 0))
            self.strap(S, [(-20.1, 13, 144), (-20.1, 13, 142.7)], 5.73, 1.3, (-1, 0, 0))
            self.panel(
                C,
                [(-18.75, 10, 140), (-18.75, 16, 140), (-18.75, 16, 123), (-18.75, 10, 121)],
                4,
                0.48,
                0.42,
                (-1, 0, 0),
            )
            self.pin(-19.34, 13, 137, 0.64, -1)
        self.joint("thigh", "Holster")
        self.shell(S, [(72, -2, 27, 6, 3.55), (89, 0, 27, 8.58, 4.13), (96, -2, 27, 7, 4)], 8, 0.39, 0.61)
        self.panel(C, [(4, 30, 92), (-5, 30, 88), (-7, 30, 77), (1, 30, 74)], 3, 1.42, 0.3, (0, 1, 0))
        self.side = 1

    def meshes(self):
        self.torso()
        self.helmet()
        for self.side in (1, -1):
            self.arm()
            self.leg()
        self.side = 1
        self.kit()
        return self.objects()

    def objects(self):
        mats = h.materials() + [bpy.data.materials.new("part6"), bpy.data.materials.new("part7")]
        obs = []
        for slot, (vs, fs, ms, weights) in self.parts.items():
            me = bpy.data.meshes.new(slot)
            me.from_pydata(vs, [], fs)
            for m in mats:
                me.materials.append(m)
            me.polygons.foreach_set("material_index", ms)
            me.validate()
            me.update()
            ob = bpy.data.objects.new(slot, me)
            bpy.context.scene.collection.objects.link(ob)
            for k, inds in weights.items():
                assert k in self.bones, k
                ob.vertex_groups.new(name=k).add(inds, 1, "REPLACE")
            obs.append(ob)
        return obs
