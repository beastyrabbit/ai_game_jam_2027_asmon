"""Spare. Profiles in centimetres, +X forward. Mirrored limbs use independent bones."""

from math import sin, cos, pi
import bpy, bmesh
from mathutils import Vector
import blkit as bk
import hardkit as h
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
            [("thigh", hip, knee), ("calf", knee, ankle), ("upperarm", shoulder, elbow), ("lowerarm", elbow, wrist)]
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
            bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=1, affect="EDGES", clamp_overlap=True)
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
        for m, q, h in ((S, 1, 0.31), (D, 0.53, 0.42)):
            self.bar(m, (x - d * 0.32, y, z), (x + d * h, y, z), q * r, n=8, bev=0.035)

    def torso(self):
        self.joint("pelvis")
        self.shell(D, [(88, 0, 0, 7, 10), (95, 0, 0, 12, 16), (106, 0, 0, 11, 16)])
        self.shell(S, [(105, 0, 0, 12, 17), (111, 0, 0, 12, 17)], bev=0.54)
        self.panel(C, [(14, -6, 111), (14, 6, 111), (13, 4, 101), (13, -4, 101)], 4, 1)
        for i in range(5):
            self.joint("spine_0" + str(i + 1))
            z = 105 + i * 10
            a = [15, 14, 16, 19, 21][i]
            self.shell(D, [(z - 1, 0, 0, 10, a - 1), (z + 6, 0, 0, 12, a), (z + 13, 0, 0, 11, a)])
            if i < 3:
                z = 112 + i * 7
                self.panel(S, [(12, -7 - i, z + 6), (12, 7 + i, z + 6), (12, 5 + i, z), (12, -5 - i, z)], 3, 0.8)
        self.joint("neck_01")
        self.shell(D, [(151, 0, 0, 9, 10), (166, 0, 0, 9, 10)])
        self.joint("spine_05")
        self.shell(S, [(151, -1, 0, 14, 15), (158, -2, 0, 15, 15), (161, -2, 0, 14, 14)], 16, 0.25)
        self.shell(D, [(159, -1, 0, 13, 14), (162, -1, 0, 13, 14)], 16, 0.25)
        for self.side in (1, -1):
            self.joint("pelvis")
            self.panel(C, [(10, 8, 105), (6, 16, 109), (6, 15, 115), (11, 7, 112)], 3, 0.8)
            self.joint("spine_04")
            for j in range(2):
                z = 123 + 7 * j
                self.panel(S, [(10, 9, z + 2), (6, 16, z + 10), (4, 18, z + 6), (9, 12, z - 2)], 2, 0.52)
            self.joint("spine_05")
            self.panel(C, [(16, 1, 153), (15, 8, 154), (10, 15, 158), (9, 14, 162), (16, 1, 158)], 4, 0.72)
            self.pin(16.55, 4, 156, 0.55)
            self.panel(R, [(16, 1, 132), (15, 7, 139), (9, 18, 144), (8, 17, 151), (17, 1, 144)], 6, 1.27)
            self.panel(
                C,
                [
                    (17.9, 0.65, 136),
                    (16.4, 6.6, 142.8),
                    (10.9, 17.8, 147.2),
                    (9.7, 14, 153.4),
                    (16.8, 5.3, 151.2),
                    (18, 0.65, 147),
                ],
                6,
                1.5,
            )
            self.pin(18.25, 4.2, 148)
            self.pin(14.1, 14.2, 149)
        self.side = 1

    def helmet(self):
        self.joint("head", "Helmet")
        self.panel(C, [(-12, -9, 180), (-12, 9, 180), (-12, 7, 172), (-12, -7, 172)], 4, 1.2, 0.37, (-1, 0, 0))
        self.panel(S, [(-12, -8, 171), (-12, 8, 171), (-11, 6, 165), (-11, -6, 165)], 3, 1, 0.28, (-1, 0, 0))
        self.shell(D, [(163, 0, 0, 9, 9), (168, 1, 0, 12, 12), (180, 1, 0, 13, 12), (188, 0, 0, 9, 9)], 16)
        self.shell(
            G,
            [(171, 4, 0, 11.3, 11.7), (174, 4, 0, 12.1, 12.1), (180.5, 3.2, 0, 12.5, 11.8), (181.4, 3, 0, 10, 10.8)],
            24,
            0,
            0.68,
        )
        self.shell(
            C, [(181, 1.6, 0, 15.4, 12.75), (185, 1, 0, 13, 12.12), (190, 0, 0, 9, 9), (192, -1, 0, 5, 6)], 16, 0.25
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

    def arm(self):
        a, b, c = (0, 22, 149), (-2, 40, 130), (2, 51, 112)
        self.joint("upperarm")
        self.bar(D, (0, 20, 148), b, 7.8, 7.15, 14)
        self.bar(S, (-1, 30, 140), (-1.7, 36, 134), 9, 8.35, 12)
        self.panel(C, [(8, 24, 139), (9, 32, 144), (9, 37, 137), (9, 30, 132)], 4, 1)
        self.panel(C, [(-10, 26, 138), (-10, 34, 143), (-9, 38, 137), (-10, 31, 132)], 5, 0.62, 0.22, (-1, 0, 0))
        self.joint("upperarm", "Pauldrons")
        for z, m in ((-3.1, R), (0, C)):
            self.add(
                [
                    [(x * 1.04, 18 + (y - 18) * 1.13, h + z + 2) for x, y, h in row]
                    for row in [
                        [(-10, 18, 148), (10, 18, 148), (12, 30, 142), (9, 35, 142), (-10, 35, 142), (-12, 29, 143)],
                        [(-10, 18, 154), (10, 18, 154), (12, 30, 146), (9, 35, 144), (-10, 35, 144), (-12, 29, 146)],
                        [(-6, 19, 157), (6, 19, 157), (8, 29, 151), (6, 32, 149), (-6, 32, 149), (-8, 29, 151)],
                    ]
                ],
                m,
                0.46,
            )
        self.pin(11.98, 25, 150.4, 0.57)
        self.joint("lowerarm")
        self.bar(D, (-3, 37, 133), c, 7.15, 4.12, 14)
        for i in range(3):
            self.bar(
                S if i == 2 else D,
                (-2 + i * 0.35, 39 + i * 1.52, 131 - i * 2.1),
                (-1.75 + i * 0.35, 40 + i * 1.52, 129.56 - i * 2.1),
                8.06 - i * 0.32,
                n=14,
                bev=0.49,
            )
        self.bar(C, (-0.84, 43.5, 124.5), (1.54, 49.8, 114), 7.8, 5.47, 12, 0.42)
        self.bar(S, (1.24, 48.6, 116), (1.5, 49.7, 114.3), 6.08, n=12)
        self.bar(C, (1.7, 50, 113.8), (2.2, 51.25, 111.7), 6.04, n=12)
        self.panel(R, [(7, 42, 128), (7, 47, 130), (8, 52, 124), (8, 49, 121), (8, 44, 124)], 5, 1.02)
        self.pin(8.7, 47.5, 125.45, 0.47)
        self.joint("hand")
        self.shell(D, [(103, 3.8, 55, 5.4, 2.77), (107, 3.5, 54, 5.8, 3.28), (113, 2, 51, 4.77, 3.74)], 10, 0.34)
        self.panel(C, [(0, 58.25, 104), (8, 58.25, 104), (7, 56.74, 111), (0.5, 56.74, 111)], 2, 0.79, 0.19, (0, 1, 0))
        for finger in ("thumb", "index", "middle", "ring", "pinky"):
            for j in range(1, 4):
                self.bone = finger + f"_0{j}_" + ("l" if self.side > 0 else "r")
                start, end = self.bones[self.bone][:2]
                f, g = [V((x, y * self.side, z)) for x, y, z in (start, end)]
                self.bar(D, f.lerp(g, -0.08), g, 1.47 - 0.09 * j, 1.31 - 0.09 * j, 8, 0.21)
                self.bar(S, f.lerp(g, 0.12), f.lerp(g, 0.75), 1.52 - 0.08 * j, n=8, bev=0.15)

    def leg(self):
        self.joint("thigh")
        self.bar(D, (0, 12, 97), (3, 17, 59), 10.0, 8.15, 14)
        self.bar(S, (1, 13, 91), (2.6, 16.3, 70), 10.82, 9.16, 12)
        self.bar(R, (2.3, 16.2, 72), (2.65, 16.6, 68), 10.57, 10.1, 12)
        self.panel(C, [(12.6, 7, 92), (12.9, 18, 93), (11.4, 25, 74), (13.5, 21, 71.5), (13.3, 10, 72)], 4, 1.46)
        self.panel(C, [(8, 17, 101), (4.5, 25, 94), (4.4, 27.7, 82), (10, 22, 87)], 7, 2.4, 0.51, (0.54, 0.85, 0))
        self.pin(14.03, 14.5, 88.6)
        self.panel(C, [(-10, 6, 89), (-11, 20, 91), (-9, 24, 75), (-9, 11, 71)], 4, 1.3, 0.44, (-1, 0, 0))
        self.pin(-11.6, 15, 85, 0.61, -1)
        self.panel(C, [(6, 24, 88), (-6, 24, 90), (-6, 26, 74), (7, 26, 75)], 3, 1.84, 0.43, (0, 1, 0))
        self.joint("calf")
        self.bar(D, (3, 17, 65), (0, 21, 12), 8.78, 5.82, 14)
        for i in range(4):
            self.bar(D, (2.7, 17.5, 63 - i * 3.1), (2.5, 17.7, 60.1 - i * 3.1), 9.48 - i * 0.16, n=14, bev=0.67)
        self.panel(C, [(12, 11, 62), (12, 13, 66), (12, 22, 66), (12, 24, 61), (12, 21, 53), (12, 13, 53)], 6, 3, 0.54)
        self.shell(C, [(25, 0, 20, 7.2, 6.9), (42, -2, 19, 9.3, 9.23), (48, 0, 18, 8.7, 9)], 10, 0.52)
        self.panel(
            R,
            [(9, 8, 55), (11, 16, 46), (11, 21, 46), (8, 29, 56), (9, 30, 44), (8, 22, 21), (9, 18, 21), (9, 8, 41)],
            4,
            1.2,
        )
        self.panel(
            C,
            [
                (10.8, 8, 56.9),
                (12.5, 16, 48),
                (12.5, 21, 48),
                (10, 28, 57.4),
                (11, 28, 46),
                (11.8, 22.4, 37),
                (10.2, 21, 21),
                (10.4, 19, 21),
                (11.7, 14, 39),
                (11.2, 9, 45),
            ],
            3,
            1.47,
            0.31,
        )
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
        for y in (14.6, 21, 27.4):
            self.shell(E, [(0, 19, y, 3.35, 2.68), (5.5, 19, y, 3.14, 2.43)], 8, 0.24, 0.55)

    def kit(self):
        self.joint("spine_04", "Pack")
        self.shell(
            S, [(116, -12, 0, 7, 10), (120, -12, 0, 9, 14), (147, -12, 0, 9, 14), (152, -12, 0, 7, 11)], 10, 0.57, 0.53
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
        self.bar(D, (-22, 0, 135), (-24, 0, 135), 11.1, n=20)
        for j in range(20):
            a = 2 * pi * j / 20
            u, v = sin(a), cos(a)
            self.bar(E, (-24.4, u * 9.2, 135 + v * 9.2), (-24.4, u * 12.7, 135 + v * 12.7), 1.14, n=6)
        self.bar(D, (-24, 0, 135), (-25.5, 0, 135), 9.16, n=16)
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
        mats = h.materials()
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
