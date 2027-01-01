"""One skeleton, five replaceable regions. +Y is the character's left in Blender."""

import json
from pathlib import Path
from math import sin, cos, pi
from mathutils import Vector as V, Matrix
from spare import Suit, S, D, C, R, E, L, F, G

SPEC = json.loads(Path(__file__).with_name("interfaces.json").read_text())
ENVELOPES = json.loads(Path(__file__).with_name("envelopes.json").read_text())
SLOTS = ("Helmet", "Chest", "Gloves", "Legs", "Boots")
BASE = dict(zip(SLOTS, ("Head", "Torso", "Hands", "Hips", "Feet")))
SETS = ("Base", "A01", "A05", "A03")
# Partial designs are selectable only where a model exists. Preserve controls 0 to 3.
EXTRA = {"Helmet": "A07H", "Chest": "A07L", "Gloves": "A11H"}
OPTIONS = {slot: (*SETS, EXTRA[slot]) if slot in EXTRA else SETS for slot in SLOTS}
WEIGHT = {
    "Base": None,
    "A01": "medium",
    "A05": "heavy",
    "A03": "heavy",
    "A07H": "heavy",
    "A07L": "light",
    "A11H": "heavy",
}
TRIAL = "44433"


def outfit(code):
    for slot, i in zip(SLOTS, code, strict=True):
        kind = OPTIONS[slot][int(i)]
        yield BASE[slot] if kind == "Base" else kind + "_" + slot


PAD = Matrix.Translation((16, -26, 166)) @ Matrix.Rotation(55 * pi / 180, 4, "Z")


def seam_rows():
    for name, item in SPEC["seams"].items():
        for side in (1, -1) if item["bone"].endswith("_l") else (1,):

            def mirror(v):
                return V((v[0], side * v[1], v[2]))

            center = mirror(item["center"])
            axis = mirror(item["axis"]).normalized()
            a, b = item["radii"]
            y = axis.cross(V((1, 0, 0))).normalized()
            x = y.cross(axis)
            n = SPEC["segments"]
            loop = [center + a * x * cos(i * 2 * pi / n) + b * y * sin(i * 2 * pi / n) for i in range(n)]
            assert abs(sum((p - loop[i - 1]).length for i, p in enumerate(loop)) - item["perimeter"]) < 0.001
            bone = item["bone"] if side > 0 else item["bone"].replace("_l", "_r")
            yield name, bone, loop, axis, item


class Seals(Suit):
    def build(self):
        for name, self.bone, loop, axis, item in seam_rows():
            for i, self.slot in enumerate(item["parts"]):
                offset = axis * item["depth"][i] * (2 * i - 1)
                self.add([loop, [p + offset for p in loop]], F)
        return self.objects()


class Starter(Suit):
    def joint(self, k, slot="Suit"):
        super().joint(k, slot)
        if slot in ("Helmet", "Pouches", "Holster", "Boots"):
            return
        if k in ("pelvis", "thigh", "calf"):
            self.slot = "Legs"
        elif k in ("foot", "ball"):
            self.slot = "Boots"
        elif k in ("lowerarm", "hand"):
            self.slot = "Gloves"
        else:
            self.slot = "Chest"

    def objects(self):
        # Keep the inner crook of the knee clear when bending. The two guards
        # can slide over the flexible undersuit without locking to one another.
        for slot in ("Boots", "Legs", "Chest", "Gloves", "Helmet"):
            if slot not in self.parts:
                continue
            vs, fs, ms, weights = self.parts[slot]
            for k, indices in weights.items():
                for i in indices:
                    x, y, z = vs[i]
                    # Lower the hard collar at the nape and relieve the underside
                    # of the helmet. Only the soft neck seal can enter that gap.
                    if slot == "Chest" and k == "spine_05":
                        z -= max(0, z - 154) * (0.32 + min(1, max(0, (5 - x) / 15)) * 0.38)
                    if slot == "Chest" and k == "neck_01":
                        x, y, z = x * 0.72, y * 0.68, 151 + (z - 151) * 0.72
                    if slot == "Helmet":
                        z += max(0, 172 - z) * (0.32 + min(1, max(0, -x / 8)) * 0.24)
                    if slot == "Boots" and k.startswith("calf"):
                        z -= max(0, z - 36) * min(0.69, max(0, (6 - x) / 12) * 0.76)
                    if slot == "Legs" and k.startswith("thigh"):
                        z -= max(0, z - 77) * min(0.53, max(0, (x - 3) / 10) * 0.59)
                        z += max(0, 77 - z) * min(0.42, max(0, (4 - x) / 13) * 0.45)
                    if slot == "Chest" and k.startswith("clavicle"):
                        if isinstance(self, Heavy):
                            z += max(0, 170 - z) * 0.26
                        else:
                            z += max(0, 150 - z) * 0.55
                    if slot == "Chest" and k.startswith("upperarm") and x > 4:
                        x -= min(1.7, (x - 4) * 0.36) * min(1, max(0, (139 - z) / 4))
                    if slot == "Gloves" and k.startswith("lowerarm"):
                        z -= max(0, z - 120) * 0.19
                        x = 1 + (x - 1) * 0.92
                    vs[i] = (x, y, z)
        objects = super().objects()
        chest = next(o for o in objects if o.name == "Chest")
        top = chest.vertex_groups["cloth_top"]
        hem = chest.vertex_groups.new(name="cloth_hem")
        for i in self.parts["Chest"][3]["cloth_top"]:
            t = min(1.0, max(0.0, (117.5 - chest.data.vertices[i].co.z) / 5))
            if t:
                hem.add([i], t, "REPLACE")
                if t == 1:
                    top.remove([i])
                else:
                    top.add([i], 1 - t, "REPLACE")
        return objects

    def pouches(self):
        # The belt rail stays put. Buckle, flap and contents move as one.
        self.joint("pelvis", "Pouches")
        self.strap(L, [(-17.25, 6, 106), (-17.25, 6, 104.15)], 7.7, 8.0, (-1, 0, 0))
        self.bar(S, (-17.5, 1.3, 105), (-17.5, 10.7, 105), 1.04, n=10, bev=0.11)
        self.bone = "pouch_l" if self.side > 0 else "pouch_r"
        self.shell(
            L,
            [
                (94.7, -19.8, 6, 2.1, 3.8),
                (96, -20, 6, 3, 4.7),
                (102, -19.8, 6, 3.2, 4.9),
                (105, -19.6, 6, 2.34, 4.48),
            ],
            12,
            0.39,
            0.44,
        )
        self.panel(
            F,
            [
                (-23.3, 1.4, 104.7),
                (-23.3, 10.6, 104.7),
                (-23.46, 10.4, 100.5),
                (-23.58, 6, 99),
                (-23.46, 1.6, 100.5),
            ],
            3,
            0.36,
            0.25,
            (-1, 0, 0),
        )
        self.strap(
            L, [(-22, 6, 105.5), (-23.99, 6, 104), (-24.13, 6, 100), (-23.57, 6, 96.8)], 2.3, 0.65, (-1, 0, 0)
        )
        self.strap(E, [(-24.34, 6, 101.4), (-24.34, 6, 99.4)], 3.3, 0.5, (-1, 0, 0))
        self.pin(-24.39, 6, 100.4, 0.68, -1)

    def loose(self):
        for self.side in (1, -1):
            self.joint("spine_04")
            self.strap(L, [(-20.9, 14.5, 141), (-21.3, 14.5, 137)], 4.3, 4, (-1, 0, 0))
            self.bar(S, (-21.5, 12, 137), (-21.5, 17, 137), 0.87, n=10, bev=0.1)
            self.bone = "strap_l" if self.side > 0 else "strap_r"
            h = 124 if self.side > 0 else 122
            self.strap(
                L,
                [(-21.9, 14.5, 137.42), (-22, 14.5, 133), (-22.8, 14.8, h + 3), (-23.6, 15, h)],
                3.12,
                0.56,
                (-1, 0, 0),
            )
            self.strap(R, [(-23.02, 14.8, h + 3), (-23.27, 14.9, h + 2)], 3.15, 0.36, (-1, 0, 0))
            self.strap(E, [(-23.53, 15, h + 1), (-23.77, 15, h)], 3.32, 0.81, (-1, 0, 0))
        self.side = 1
        self.joint("spine_04")
        self.strap(S, [(-24.4, 0, 121.15), (-24.4, 0, 119.18)], 10.2, 5.7, (-1, 0, 0))
        for y in (-4, 4):
            self.pin(-24.44, y, 120.36, 0.55, -1)
        # One continuous, creased fabric panel. Weights taper across its fold.
        self.bone = "cloth_top"
        rows = []
        for j in range(7):
            line = []
            for i in range(-5, 6):
                u, t = i / 5, j / 6
                x = -23.64 - 1.6 * t * t - (0.18 + 0.38 * t) * sin(9 * u + 1.6 * t)
                y = u * (4.55 + 0.55 * t)
                z = 120.5 - 10.5 * t + t * t * (0.68 * u + 0.24 * sin(5 * u))
                line.append((x, y, z))
            rows.append(line + [(x + 0.34, y, z) for x, y, z in reversed(line)])
        self.add(rows, F)
        points, faces, materials, _ = self.parts[self.slot]
        for i in range(len(faces) - len(rows[0]), len(faces)):
            if max(points[j][2] for j in faces[i]) < 113:
                materials[i] = R

    def kit(self):
        super().kit()
        self.loose()
        # Raised front lip with a low back for the helmet when aiming prone.
        self.joint("spine_05")
        self.shell(S, [(158, 0, 0, 14.4, 15.2), (164, 0, 0, 14.25, 15.1)], 24, 0.34)
        self.shell(C, [(161, 0, 0, 14.85, 15.42), (163.2, 0, 0, 14.8, 15.37)], 24, 0.22)
        self.joint("neck_02")
        self.shell(F, [(158, 0, 0, 7.8, 7.8), (164.8, 0, 0, 7.65, 7.65)], 24, 0.14, 1)
        for z in (160, 161.6, 163.2):
            self.shell(D, [(z, 0, 0, 8.35, 8.35), (z + 1, 0, 0, 8.25, 8.25)], 24, 0.18, 1)
        self.side = -1
        self.joint("clavicle")
        # A shoulder stop above the moving biceps. Its inner edge meets the butt pad.
        self.panel(S, [(12, 26, 165.9), (12, 32, 165.9), (12, 33, 155), (12, 23, 152)], 9, 0.6, 0.35)
        self.panel(
            C, [(14.8, 26.2, 165.4), (14.8, 31.8, 165.4), (14, 32, 157), (14, 25.9, 156)], 4, 0.48, 0.41
        )
        self.panel(
            D, [(15.86, 26.36, 166.4), (15.86, 30, 166.4), (15.86, 30, 159), (15.86, 26.36, 159)], 2, 0, 0.12
        )
        for z in (158, 163):
            self.pin(14.86, 31, z, 0.56)
        self.side = 1

    def shin_liner(self):
        self.slot = "Boots"
        super().shin_liner()
        self.slot = "Legs"

    def shin_trim(self):
        self.joint("calf", "Boots")
        super().shin_trim()
        self.joint("foot")

    def shin(self):
        self.slot = "Boots"
        super().shin()


class Base(Suit):
    def meshes(self):
        self.joint("pelvis", "Legs")
        self.shell(
            F, [(85, 0, 0, 6, 9), (90, 0, 0, 10.4, 16), (98, 0, 0, 11.6, 17.4), (105, 0, 0, 11.8, 16.3)], 22
        )
        self.shell(D, [(100, 0, 0, 12.2, 17.1), (105, 0, 0, 12.4, 16.9)], 22)
        for i in range(3):
            self.joint("spine_0" + str(i + 1), "Chest")
            z = 105 + 8 * i
            self.shell(
                F,
                [
                    (z - 1, 0, 0, 11.6 + i * 0.4, 15.8 + i),
                    (z + 6, 0, 0, 12 + i * 0.4, 16 + i),
                    (z + 10, 0, 0, 12.2 + i * 0.4, 16.8 + i),
                ],
                22,
            )
            for side in (1, -1):
                self.side = side
                self.panel(
                    D,
                    [
                        (12.6 + i * 0.4, 1, z + 1),
                        (11.6 + i * 0.4, 10, z + 4),
                        (10.9 + i * 0.4, 12, z + 8),
                        (12.8 + i * 0.4, 1, z + 6),
                    ],
                    1,
                    0.75,
                    0.22,
                )
        self.side = 1
        self.joint("spine_05", "Chest")
        self.shell(
            F,
            [
                (126, 0, 0, 12, 17.7),
                (136, 0, 0, 12.9, 19.5),
                (144, 0, 0, 13, 21),
                (151, -1, 0, 11.6, 21.6),
                (157, -1, 0, 8.5, 12),
                (160, -1, 0, 7.4, 7.4),
            ],
            24,
            0.24,
        )
        self.shell(D, [(155, 0, 0, 8.9, 9.3), (160, 0, 0, 7.6, 7.7)], 20)
        self.strap(S, [(12.6, 0, 130), (13.28, 0, 143), (11, 0, 151), (7.7, 0, 159)], 1.05, 0.5)
        for self.side in (1, -1):
            self.joint("spine_05", "Chest")
            self.strap(
                L,
                [
                    (10.8, 10.6, 132),
                    (11.3, 12, 144),
                    (8, 15, 153),
                    (0, 15, 156),
                    (-11, 12, 147),
                    (-12, 10, 131),
                ],
                2.3,
                0.96,
            )
            self.strap(E, [(11.2, 11.1, 136), (11.54, 11.55, 139)], 2.6, 0.6)
            self.panel(D, [(12, 1.4, 148), (11, 11, 149), (10.7, 12, 140), (13, 1.4, 137)], 2, 0.64, 0.36)
            self.strap(S, [(13.8, 2, 138), (12.3, 9.3, 140)], 0.44, 0.55)
            self.joint("upperarm", "Chest")
            self.shell(
                F,
                [
                    (140, 0, 22, 6, 6),
                    (146, 0, 22, 8, 7.7),
                    (151, 0, 21, 7.65, 7.15),
                    (154, 0, 20, 5, 5),
                    (155, 0, 20, 2, 2),
                ],
                18,
                0.3,
            )
            self.folds((0, 21, 148), (-2, 40, 130), 7.1, 6.05, 5)
            self.bar(D, (-0.5, 25, 145), (-1, 32, 139), 8.35, 7.98, 16)
            self.bar(L, (-0.8, 29, 141), (-1.1, 31, 139), 8.48, n=16)
            self.joint("lowerarm", "Gloves")
            self.folds((-2, 39, 131), (2, 51, 112), 6.21, 3.8)
            self.bar(D, (1, 48, 117), (2, 51, 112), 5.12, 4.52, 16)
            self.joint("hand", "Gloves")
            self.shell(
                L, [(102, 4, 55, 5.25, 2.55), (107, 3.2, 53.8, 5.44, 3.2), (113, 2, 51, 4.61, 3.57)], 16, 0.45
            )
            for finger in ("thumb", "index", "middle", "ring", "pinky"):
                for i in range(1, 4):
                    self.bone = f"{finger}_0{i}_" + ("l" if self.side > 0 else "r")
                    a, b = [V((x, y * self.side, z)) for x, y, z in self.bones[self.bone][:2]]
                    r = (1.52 if finger == "thumb" else 1.29) - i * 0.065
                    self.bar(L, a.lerp(b, -0.18), a.lerp(b, 1.14), r, r - 0.06, 10, 0.34)
            self.joint("thigh", "Legs")
            self.folds((0, 10.5, 98), (3, 17, 59), 9.5, 7.2, 7)
            self.bar(D, (0.8, 12.6, 90), (1, 13.4, 85), 10.53, 10.3, 18)
            self.joint("calf", "Legs")
            self.folds((3, 17, 64), (2.4, 17.8, 51), 7.6, 7.14)
            self.panel(D, [(10, 11, 63), (10, 22, 63), (10, 22, 55), (10, 12, 54)], 3, 1.42, 0.58)
            self.slot = "Boots"
            self.folds((2.4, 17.8, 49), (0, 21, 15), 7.31, 5.08, 6)
            self.bar(D, (0.4, 20.36, 22), (0, 21, 13), 6.3, 6.13, 16)
            self.joint("foot", "Boots")
            self.shell(
                L,
                [(1, 5, 21, 13.9, 6.55), (6, 5, 21, 13.7, 6.22), (10, 1, 21, 9, 6), (15, 0, 21, 6, 6)],
                16,
                0.34,
            )
            self.shell(D, [(0, 5, 21, 14.4, 6.86), (2.5, 5, 21, 14.4, 6.86)], 16, 0.4)
        self.side = 1
        self.face()
        # Taper the ripples in the thinner unarmoured sleeves and trousers.
        for slot in ("Chest", "Gloves", "Legs", "Boots"):
            vs, fs, ms, weights = self.parts[slot]
            for k, indices in weights.items():
                if not k.startswith(("thigh", "calf", "upperarm", "lowerarm")):
                    continue
                a, b = map(V, self.bones[k][:2])
                axis = (b - a).normalized()
                for i in indices:
                    pt = V(vs[i])
                    core = a + (pt - a).project(axis)
                    d = pt - core
                    vs[i] = tuple(core + d * 0.91)
        return self.objects()

    def face(self):
        self.joint("head", "Helmet")
        # Warm leather and the light ceramic tile are tinted separately on the head.
        self.shell(L, [(163, 0, 0, 6.6, 6.6), (172, 0, 0, 6, 6)], 24, 0.15, 0.98)
        self.shell(
            L,
            [
                (165.1, 6.2, 0, 3.8, 3.35),
                (166.2, 4.3, 0, 6.7, 5.3),
                (169, 2, 0, 8.78, 7.3),
                (172, 1, 0, 9.9, 7.9),
                (175, 0.3, 0, 10, 8.54),
                (177, 0, 0, 9.53, 8.69),
                (179, 0, 0, 10, 8.7),
                (182, -0.46, 0, 9.92, 8.36),
                (185, -0.83, 0, 8.76, 7.62),
                (188, -1, 0, 5.3, 5.26),
                (189, -1, 0, 2, 2),
            ],
            32,
            0,
            0.81,
        )
        # Short hair, temple fade and a separate jawline.
        self.shell(
            D,
            [(164.65, 6, 0, 3.8, 3.5), (166.04, 4.2, 0, 6.53, 5.75), (167.55, 3.2, 0, 7.9, 6.61)],
            26,
            0.16,
            0.75,
        )
        self.shell(
            D,
            [
                (181, -1.62, 0, 10.4, 8.9),
                (184, -1.18, 0, 10.48, 8.71),
                (187, -1.4, 0, 8.45, 7.84),
                (189, -1, 0, 5.9, 5.45),
                (190, -1, 0, 2.34, 2.46),
            ],
            28,
            0.14,
        )
        self.shell(
            L,
            [
                (172.5, 10, 0, 1.7, 1.16),
                (173.1, 10.76, 0, 2.15, 1.54),
                (174, 10.57, 0, 2, 1.36),
                (178.8, 9.24, 0, 0.97, 0.85),
            ],
            14,
            0.14,
        )
        self.strap(
            D,
            [
                (10.24, -3, 169.45),
                (10.98, -1, 169.84),
                (11, 0, 169.78),
                (10.98, 1, 169.84),
                (10.24, 3, 169.45),
            ],
            0.29,
            0.5,
        )
        self.strap(L, [(10.2, -2.8, 169.2), (11, 0, 169.38), (10.2, 2.8, 169.2)], 0.56, 0.36)
        for self.side in (1, -1):
            self.shell(
                L,
                [(171, 0, 8.35, 1.2, 0.84), (175, -0.3, 8.4, 2, 1.38), (178, -0.24, 8.21, 1.51, 0.91)],
                14,
                0.24,
            )
            self.strap(
                D,
                [(0.2, 8.29, 175), (3, 7.94, 170), (7.7, 5.99, 167.12), (10.36, 2.1, 166.4)],
                2.14,
                0.91,
                (0, 1, 0),
            )
            self.bar(D, (-0.86, 9.38, 173.7), (-0.86, 9.84, 173.7), 0.97, n=12)
            self.shell(
                D, [(171, -1.8, 7.5, 1.48, 0.67), (177, -1.5, 7.5, 3.6, 1.57), (183, -1, 7, 6.3, 1.69)], 18
            )
            self.bar(D, (10.6, 0.92, 172.88), (11.8, 0.92, 172.79), 0.39, n=10)
            self.strap(D, [(9.93, 1.05, 177.94), (9.76, 3.8, 178.79), (8.02, 6.54, 178.3)], 0.89, 0.8)
            self.shell(
                C,
                [(175.83, 9, 3.62, 0.6, 1.6), (176.35, 9, 3.62, 1.05, 2.16), (176.94, 9, 3.62, 0.62, 1.59)],
                16,
                0.11,
            )
            self.bar(G, (9.32, 3.5, 176.39), (10.15, 3.5, 176.39), 0.568, n=14, bev=0.1)
            self.strap(L, [(9.89, 1.44, 176.36), (10.04, 3.57, 176.99), (8.79, 5.91, 176.7)], 0.43, 0.57)
            self.strap(L, [(9.89, 1.44, 176.36), (10.04, 3.57, 175.76), (8.79, 5.91, 176.7)], 0.32, 0.53)
        self.side = 1


class Heavy(Starter):
    """A05. Recessed furnace vents, split piston guards and transverse shoulder drums."""

    def vent(self, x, y, z, width, height, count):
        self.panel(
            S,
            [
                (x, y - width, z + height),
                (x, y + width, z + height),
                (x, y + width, z - height),
                (x, y - width, z - height),
            ],
            3,
            0.25,
            0.54,
        )
        self.panel(
            G,
            [
                (x + 0.34, y - width + 0.62, z + height - 0.68),
                (x + 0.34, y + width - 0.62, z + height - 0.68),
                (x + 0.34, y + width - 0.62, z - height + 0.68),
                (x + 0.34, y - width + 0.62, z - height + 0.68),
            ],
            1,
            0.12,
            0.28,
        )
        for i in range(count):
            h = z - height + (i + 1) * 2 * height / (count + 1)
            self.bar(E, (x + 0.51, y - width + 0.64, h), (x + 0.51, y + width - 0.64, h), 0.59, n=8, bev=0.1)

    def torso(self):
        self.joint("pelvis")
        self.shell(F, [(86, 0, 0, 9, 12), (95, 0, 0, 13, 18), (105, 0, 0, 13, 20)], 20)
        self.shell(L, [(97, 0, 0, 14.4, 21.5), (106, 0, 0, 14.8, 21)], 20, 0.48, 0.64)
        self.panel(S, [(16, -8, 105), (16, 8, 105), (14, 6, 89), (14, -6, 89)], 4, 1.3, 0.8)
        self.panel(C, [(17, -7, 104), (17, 7, 104), (16, 4, 91), (16, -4, 91)], 3, 0.94, 0.59)
        self.vent(18.5, 0, 101, 5.2, 2.7, 1)
        for j in range(3):
            self.joint("spine_0" + str(j + 1))
            z = 106 + j * 7.8
            self.shell(D, [(z - 1, 0, 0, 13, 18), (z + 10, 0, 0, 14, 20)], 18)
            self.shell(S, [(z, 0, 0, 14.1, 19.5), (z + 6, 0, 0, 15.2, 20.33)], 16, 0.32, 0.6)
            self.panel(
                C if j == 1 else E,
                [(16, -11, z + 6), (16, 11, z + 6), (16, 7, z + 0.5), (16, -7, z + 0.5)],
                5,
                0.84,
                0.38,
            )
        self.joint("spine_05")
        self.shell(
            S,
            [
                (123, 0, 0, 14.3, 18),
                (131, 0, 0, 16.76, 23),
                (150, 0, 0, 16.9, 24),
                (158, -0.7, 0, 14.2, 20),
                (162, 0, 0, 13.4, 16),
            ],
            20,
            0.6,
            0.62,
        )
        self.shell(D, [(159, 0, 0, 14.6, 16.8), (164.2, 0, 0, 14.6, 16)], 20, 0.4)
        self.shell(C, [(159, 0, 0, 15.8, 18), (162, 0, 0, 15.67, 17.92)], 20, 0.55, 0.72)
        outline = [(-12, 157), (12, 157), (20, 147), (18, 133), (11, 126), (-11, 126), (-18, 133), (-20, 147)]
        self.panel(C, [(19.35 - abs(y) * 0.13, y, z) for y, z in outline], 7, 2.3, 0.83)
        self.vent(21.3, 0, 141.4, 11.44, 8.7, 4)
        self.vent(17.66, 0, 157.5, 6.35, 2.67, 1)
        for self.side in (1, -1):
            self.panel(
                S, [(17.1, 13, 134), (14.6, 20, 137), (15.1, 20, 147), (17.36, 13, 149)], 4, 0.95, 0.48
            )
            for z in (138, 141, 144):
                self.strap(E, [(18.26, 14.1, z), (16.7, 18.75, z + 0.84)], 0.91, 1.3)
            self.strap(
                E,
                [
                    (15.7, 14, 130),
                    (19.8, 12.4, 134),
                    (19.8, 12.4, 149),
                    (14, 12.4, 156),
                    (8, 14, 160),
                    (-12, 14, 156),
                ],
                2.14,
                2,
            )
            self.pin(18.61, 15.74, 143, 0.95)
            self.pin(18.5, 14.2, 134, 0.8)
            self.bar(S, (0, 16, 146), (0, 26, 146), 12, n=16, bev=0.64)
        self.side = 1

    def helmet(self):
        self.joint("head", "Helmet")
        self.shell(
            D,
            [(163, 0, 0, 10, 9), (168, 1, 0, 13.8, 12.5), (184, 1, 0, 13, 12.2), (190, 0, 0, 10, 9)],
            18,
            0.39,
            0.61,
        )
        self.shell(
            C,
            [
                (164, 1, 0, 12, 10),
                (169, 2, 0, 14.36, 13),
                (185, 1, 0, 14.18, 13),
                (190, 0, 0, 11.5, 11),
                (193, -1, 0, 7.2, 8),
            ],
            16,
            0.57,
            0.53,
        )
        for m, x, w, h in [(S, 16.6, 12.5, 10.45), (E, 17.2, 11.62, 9.43), (G, 17.56, 10.35, 8.38)]:
            self.panel(
                m,
                [
                    (x, y, 177 + z)
                    for y, z in [
                        (-w + 3, h),
                        (w - 3, h),
                        (w, h - 3),
                        (w, -h + 3),
                        (w - 3, -h),
                        (-w + 3, -h),
                        (-w, -h + 3),
                        (-w, h - 3),
                    ]
                ],
                3,
                0.57,
                0.46,
            )
        self.vent(17.51, 0, 166.78, 5.76, 2, 1)
        for self.side in (1, -1):
            for m, y, r in [
                (D, 13.61, 6.79),
                (S, 14.55, 5.7),
                (C, 15.44, 4.35),
                (E, 15.68, 2.6),
                (G, 15.82, 1.58),
            ]:
                self.bar(m, (0, y - 2.6, 177), (0, y, 177), r, n=16, bev=0.23)
            self.strap(
                S,
                [(14.85, 7, 186.9), (10.2, 7, 191), (4, 7, 193.5), (-7, 7, 193.13), (-11, 7, 188)],
                1.9,
                1.65,
                (0, 0, 1),
            )
            for z in (169.98, 184.1):
                self.pin(17.5, 9.73, z, 0.56)
        self.side = 1

    def arm(self):
        self.joint("upperarm")
        self.folds((0, 21, 149), (-2, 40, 130), 9.2, 8.26, 6)
        for i in range(3):
            self.bar(
                S,
                (-1, 30 + 2 * i, 141 - 2 * i),
                (-1, 31.25 + 2 * i, 139.75 - 2 * i),
                10.4 - 0.35 * i,
                n=18,
                bev=0.31,
            )
        self.joint("clavicle")

        # Angled axles, cast rims and service bolts on the outer face.
        def axle(y):
            return (-0.8, y, 153 - (y - 22) * 0.28)

        for m, y0, y1, r, r2 in [
            (D, 20, 40, 14.34, 14.7),
            (S, 20, 25, 15.4, 16.08),
            (C, 24, 34, 16.4, 16.6),
            (E, 33.6, 35, 16.85, 16.79),
            (D, 35, 38, 16.3, 16),
            (S, 37, 39, 16.29, 16.27),
            (C, 39, 44, 15.66, 13.68),
            (S, 43, 45, 9, 8.5),
            (D, 44, 45.6, 6.6, 6),
            (E, 45, 46.2, 4, 3.8),
        ]:
            self.bar(m, axle(y0), axle(y1), r, r2, 24, 0.46)
        for i in range(12):
            t = i * pi / 6
            a = V(axle(44)) + V((10.75 * cos(t), 2.88 * sin(t), 10.29 * sin(t)))
            self.bar(S, a - V((0, 1.6, -0.45)), a + V((0, 0.48, -0.14)), 0.84, n=8, bev=0.11)
            b = V(axle(36.2)) + V((16.27 * cos(t), 4.21 * sin(t), 15.65 * sin(t)))
            self.bar(E, b - V((0, 1.07, -0.29)), b + V((0, 1.07, -0.29)), 0.68, n=8, bev=0.12)
        self.joint("lowerarm")
        self.folds((-2, 40, 130), (2, 51, 112), 8.16, 4.61)
        self.bar(S, (-1.6, 42, 127), (1.6, 50, 113), 9.51, 6.38, 16, 0.47)
        for yy in (0, 8):
            self.bar(D, (7, 39 + yy, 126), (7, 47 + yy, 115), 2.87, 2.63, 14)
            self.bar(E, (8, 39 + yy, 126), (8, 47 + yy, 115), 2.46, 2.32, 14)
        self.panel(
            C, [(10, 40, 129), (10, 51, 132), (10, 55, 125), (10, 50, 116), (10, 42, 119)], 5, 0.85, 0.67
        )
        self.vent(11, 47, 124, 3.23, 4, 2)
        self.panel(C, [(-6, 50, 131), (4.5, 50, 131), (5, 57, 119), (-5, 57, 119)], 6, 1.1, 0.56, (0, 1, 0))
        self.bar(C, (1, 48, 117), (2, 51, 112), 7, 5.23, 16, 0.48)
        self.glove()

    def leg(self):
        self.joint("thigh")
        self.folds((0, 12, 98), (3, 17, 58), 11.13, 8.72, 7)
        self.bar(S, (1, 13, 93), (2.6, 16.2, 71), 12.24, 12.15, 16, 0.52)
        self.bar(C, (1, 14, 88), (2.5, 16.16, 71), 13, 13.54, 16, 0.64)
        self.bar(D, (2.21, 16, 72), (2.71, 16.8, 67), 13.1, 11, 16, 0.48)
        self.panel(S, [(14, 6, 93), (14, 20, 94), (16, 26, 75), (16, 23, 70), (16, 7, 70)], 5, 1.25, 0.78)
        self.panel(C, [(16, 7, 92), (16, 19, 93), (17, 24, 74), (17, 9, 72)], 4, 1.19, 0.61)
        self.vent(17.5, 14, 87, 5, 3.33, 2)
        self.strap(E, [(13, 21, 91), (17.6, 22, 75)], 1.03, 1.5)
        self.pin(17.3, 12, 75, 0.84)
        self.pin(17.3, 20, 76, 0.84)
        self.joint("calf")
        self.folds((3, 17, 64), (2.4, 17.8, 51), 9.26, 8.32)
        self.bar(D, (3, 17, 65), (2.61, 17.8, 53), 10.3, 10.5, 16)
        self.panel(S, [(14, 8, 65), (14, 26, 65), (14, 25, 53), (14, 10, 53)], 6, 2, 0.75)
        self.vent(16, 17.4, 59, 6.7, 4.51, 3)
        self.slot = "Boots"
        self.shell(
            S,
            [
                (13, 0, 21, 11, 11),
                (27, 0, 20, 13.1, 12.8),
                (46, 1, 18.3, 11.7, 11.3),
                (51, 2, 18, 10.3, 10.3),
            ],
            16,
            0.54,
            0.67,
        )
        self.shell(
            C,
            [
                (16, 0, 21, 13.9, 13.56),
                (21, 0, 20, 14.45, 14.02),
                (42, 1, 19, 12.62, 12.67),
                (49, 2, 18, 11.4, 11.6),
            ],
            16,
            0.84,
            0.68,
        )
        self.panel(C, [(14, 9, 50), (14, 27, 50), (15, 32, 20), (16, 10, 20)], 6, 0.8, 0.68)
        self.vent(16, 19.5, 34.4, 8.73, 10.7, 5)
        for y in (10, 29):
            self.pin(15.15, y, 22.94, 0.85)
        for z in (24, 41):
            self.bar(S, (0, 26, z), (0, 33, z), 5.24, n=12, bev=0.5)
            self.bar(E, (0, 32, z), (0, 34, z), 3.7, n=12, bev=0.22)
        self.joint("foot")
        self.shell(
            D,
            [(0, 6, 21, 18, 11.6), (5, 6, 21, 18, 11.6), (15, 1, 21, 13, 10), (20, 0, 21, 10, 9)],
            12,
            0.61,
            0.47,
        )
        for i in range(3):
            self.shell(
                S if i != 1 else E,
                [
                    (4 + i * 3.5, 10 - i * 2.35, 21, 14, 11.5 - i * 0.36),
                    (8.2 + i * 3.5, 9 - i * 2.35, 21, 13.8, 11.4 - i * 0.38),
                ],
                12,
                0.47,
                0.47,
            )
        for y in (12, 18, 24, 30):
            self.shell(E, [(0.1, 21, y, 4.62, 2.84), (4, 21, y, 4.51, 2.72)], 8, 0.28, 0.52)
