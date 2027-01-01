"""03 Leitplanke, heavy. All dimensions in cm in the common rest pose."""

from kit import Heavy, S, D, C, R, E, L, F, G


def clipped(poly, boundary, sign):
    """Cut the warning bands right at the rolled edge of the plough."""
    result = []

    def side(p):
        return sign * (p[0] - 0.84 * (p[1] - 130) - boundary)

    for i, b in enumerate(poly):
        a = poly[i - 1]
        da, db = side(a), side(b)
        if da * db < 0:
            result.append(tuple(x + (y - x) * da / (da - db) for x, y in zip(a, b)))
        if db >= 0:
            result.append(b)
    return result


class Barricade(Heavy):
    def torso(self):
        self.joint("pelvis")
        self.shell(F, [(86, 0, 0, 9, 12), (95, 0, 0, 13, 18), (105, 0, 0, 13, 20)], 20)
        self.shell(L, [(97, 0, 0, 14.4, 21.5), (106, 0, 0, 14.8, 21)], 20, 0.48, 0.64)
        self.panel(S, [(16, -9, 105), (16, 9, 105), (14, 5, 89), (14, -5, 89)], 4, 1.3, 0.8)
        self.panel(E, [(18, -5, 103), (18, 5, 103), (16, 3, 92), (16, -3, 92)], 3, 0.5, 0.46)
        self.strap(D, [(18.6, -6, 101), (18.6, 6, 101)], 2, 1.3)
        for self.side in (1, -1):
            self.strap(D, [(13, 12, 105.5), (13, 12, 97.5)], 4.7, 4.1)
            self.strap(E, [(15.3, 12, 104.7), (15.3, 12, 98.4)], 3.8, 1.3)
            self.pin(16, 12, 101.4, 0.74)
        self.side = 1
        for i in range(3):
            self.joint(f"spine_0{i + 1}")
            z = 106 + 7.8 * i
            self.shell(D, [(z - 1, 0, 0, 13, 18), (z + 10, 0, 0, 14, 20)], 18)
            self.shell(S, [(z, 0, 0, 14.1, 19.5), (z + 6, 0, 0, 15.2, 20.33)], 16, 0.32, 0.6)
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
        self.shell(E, [(159, 0, 0, 15.8, 18), (162, 0, 0, 15.67, 17.92)], 20, 0.55, 0.72)
        self.panel(R, [(16, -16, 157), (16, 16, 157), (17, 13, 144), (17, -13, 144)], 6, 1.4, 0.65)
        self.panel(S, [(17, -11, 156), (17, 11, 156), (18, 9, 151), (18, -9, 151)], 3, 0.7, 0.41)
        for y in range(-7, 8, 2):
            self.strap(E, [(18, y, 155.7), (18.5, y, 151.6)], 0.9, 1.2)
        for self.side in (1, -1):
            self.bar(D, (0, 16, 146), (0, 26, 146), 12, n=16, bev=0.64)
            self.strap(L, [(14, 15, 144), (14.6, 15, 155), (7, 15, 159), (-12, 14, 156)], 4.8, 2.4)
            self.strap(E, [(15.7, 15, 148), (15.4, 15, 154)], 3.7, 1.7)
            self.pin(16, 15, 152, 0.81)
        self.side = 1
        # The sloping blade is carried above the hinge of the waist.
        outline = [(-23, 116), (23, 116), (24, 119), (17, 147), (15, 149), (-15, 149), (-17, 147), (-24, 119)]

        def plate(material, points, offset, depth, bevel):
            self.panel(
                material, [(21.9 - (z - 116) * 0.097 + offset, y, z) for y, z in points], depth, 0, bevel
            )

        plate(S, outline, 0, 9, 0.78)
        face = [(0.943 * y, 132.5 + 0.924 * (z - 132.5)) for y, z in outline]
        plate(R, face, 0.64, 2, 0.42)
        for edge in (-31, -12, 7, 26):
            band = clipped(clipped(face, edge, 1), edge + 8, -1)
            if band:
                plate(C, band, 0.81, 0.45, 0.055)
        self.strap(E, [(22.34, -22, 116.7), (22.34, 22, 116.7)], 1.49, 1.28)
        for z, ys in [(119.6, (-20, -10, 0, 10, 20)), (145, (-14, 14))]:
            for y in ys:
                self.pin(22.7 - (z - 116) * 0.097, y, z, 0.92)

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
            S,
            [
                (165, 1, 0, 12, 10),
                (169, 2, 0, 14, 13),
                (185, 1, 0, 14, 13),
                (191, -1, 0, 11, 11),
                (193, -1, 0, 7, 8),
            ],
            16,
            0.55,
            0.57,
        )
        for m, x, w, h in [(E, 16.1, 12.4, 11.3), (G, 16.7, 11.4, 10.4)]:
            self.panel(
                m,
                [
                    (x, y, 177 + z)
                    for y, z in [
                        (-w + 3, h),
                        (w - 3, h),
                        (w, h - 3),
                        (w, -h + 6),
                        (w - 5, -h),
                        (-w + 5, -h),
                        (-w, -h + 6),
                        (-w, h - 3),
                    ]
                ],
                4,
                0.35,
                0.37,
            )
        for i, w in enumerate((7.5, 10, 11, 11.4, 10.4)):
            z = 168 + 4.4 * i
            self.panel(
                E,
                [(16.9, -w, z + 1), (16.9, w, z + 1), (18.5, w - 0.7, z - 1.1), (18.5, -w + 0.7, z - 1.1)],
                2,
                0.58,
                0.23,
            )
        for self.side in (1, -1):
            for m, y, r in [(D, 13.5, 6.6), (E, 14.5, 5.7), (S, 15.3, 4.7), (R, 15.6, 3.8), (D, 15.8, 2)]:
                self.bar(m, (0, y - 2.4, 177), (0, y, 177), r, n=14, bev=0.21)
            self.strap(
                S,
                [(16, 6.6, 166.4), (17.2, 11.5, 172), (17.2, 12, 184), (12, 10.6, 189), (-5, 9.5, 191)],
                1.6,
                2.2,
            )
            self.pin(17.5, 11.25, 174, 0.76)
            self.strap(
                E,
                [(15, 4, 187), (9, 4, 191.7), (4, 4, 193.5), (-7, 4, 193.1), (-11, 4, 187)],
                1.6,
                1.5,
                (0, 0, 1),
            )
        self.side = 1
        self.strap(
            R, [(16, 0, 187), (9, 0, 192), (4, 0, 193.6), (-7, 0, 193.3), (-11, 0, 188)], 3.2, 1.46, (0, 0, 1)
        )

    def arm(self):
        self.joint("upperarm")
        self.folds((0, 21, 149), (-2, 40, 130), 9.2, 8.26, 6)
        for i in range(3):
            self.bar(
                S if i != 1 else L,
                (-1, 30 + 2 * i, 141 - 2 * i),
                (-1, 31.25 + 2 * i, 139.75 - 2 * i),
                10.4 - 0.35 * i,
                n=16,
                bev=0.31,
            )
        self.joint("clavicle")

        # A hollow wheel arch with a rolled outer rim and a hooded marker light.
        def arch(mat, sections, thickness):
            rings = []
            for y, z, w, h in sections:
                profile = [
                    (-w, -h),
                    (-0.83 * w, -0.47 * h),
                    (-0.42 * w, -0.09 * h),
                    (0, 0),
                    (0.56 * w, -0.14 * h),
                    (0.9 * w, -0.58 * h),
                    (w, -h),
                ]
                rings.append(
                    [(x - 1, y, z + d) for x, d in profile]
                    + [(x * 0.9 - 1, y, z + d - thickness) for x, d in profile[::-1]]
                )
            # Sweep the tip back to clear a raised gauntlet.
            for row in rings:
                for i, (x, y, z) in enumerate(row):
                    t = max(0, (y - 38) / 8.7)
                    row[i] = (x - max(0, x - 6) * 0.52 * t, y, z - 8 * t)
            self.add(rings, mat, 0.44)

        self.bar(D, (0, 20, 151), (0, 37, 146), 13, 12, 16, 0.47)
        arch(S, [(23, 165, 14, 15), (32, 163, 16, 16), (40, 159, 17, 11), (46, 153, 16, 5)], 4)
        arch(R, [(23, 167, 14.6, 15), (32, 165, 16.6, 16), (40, 161, 17.6, 11), (46, 155, 16.4, 5)], 2.9)
        arch(E, [(22.8, 168, 15, 16), (24.8, 168, 15, 16)], 4.2)
        arch(E, [(45, 157, 16.9, 6), (46.7, 155, 16.5, 5)], 3.2)
        for y, z in [(26, 154), (36, 153), (39, 151)]:
            self.pin(14.3 if y < 30 else 15.1, y, z, 0.9)
        for m, x, w, h in [(S, 8, 3.95, 3.06), (D, 8.6, 3.49, 2.64), (C, 9, 2.95, 1.76)]:
            self.panel(
                m,
                [(x, 33.3 + dy, 165.4 + dz - dy * 0.22) for dy, dz in [(-w, h), (w, h), (w, -h), (-w, -h)]],
                6,
                0.22,
                0.38,
            )
        self.strap(E, [(9.4, 33.3, 163.5), (9.4, 33.3, 167.3)], 0.55, 0.59)
        self.joint("lowerarm")
        self.folds((-2, 40, 130), (2, 51, 112), 8.16, 4.61)
        self.bar(L, (-1.6, 42, 127), (1.6, 50, 113), 9.51, 6.38, 16, 0.47)
        for i in range(3):
            a = (-1.5 + 1.25 * i, 42 + 3.45 * i, 127 - 6 * i)
            b = (a[0] + 0.48, a[1] + 1.6, a[2] - 2.7)
            self.bar(E, a, b, 10.1 - i * 1.04, 9.7 - i * 1.04, 16, 0.37)
        self.panel(
            R, [(9.3, 39, 127), (9.3, 50, 131), (9.3, 54, 125), (9.3, 49, 116), (9.3, 42, 119)], 5, 0.7, 0.59
        )
        self.strap(E, [(10.1, 40, 124), (10.1, 51, 128)], 1.1, 1.3)
        self.pin(10, 45, 121, 0.86)
        self.pin(10, 49, 123, 0.86)
        self.bar(S, (1, 48, 117), (2, 51, 112), 7, 5.23, 16, 0.48)
        self.glove()

    def tread(self, x, y, z, width, height):
        # Stagger the left and right lugs so daylight remains between the blocks.
        for side in (-1, 1):
            path = [
                (0.36, 0),
                (0.36, height * 0.83),
                (width - 1, -0.1),
                (width, -2.5),
                (width, -height * 0.81),
            ]
            self.panel(
                S,
                [(x - 3.8 * (d / width) ** 2, y + side * d, z + h + side * 0.61) for d, h in path],
                4,
                0.56,
                0.4,
            )

    def leg(self):
        self.joint("thigh")
        self.folds((0, 12, 98), (3, 17, 58), 11.13, 8.72, 7)
        self.bar(S, (1, 13, 93), (2.6, 16.2, 71), 12.24, 12.15, 16, 0.52)
        self.bar(D, (1, 14, 88), (2.5, 16.16, 71), 13, 13.54, 16, 0.64)
        self.bar(L, (2.21, 16, 72), (2.71, 16.8, 67), 13.1, 11, 16, 0.48)
        self.shell(
            D, [(69, 8, 16, 7.7, 10.4), (77, 8, 15, 7.8, 11.5), (94, 7, 14, 7.6, 10.6)], 16, 0.55, 0.72
        )
        for i in range(3):
            self.tread(18, 15, 75 + 7.9 * i, 11.6, 5.6)
        self.joint("calf")
        self.folds((3, 17, 64), (2.4, 17.8, 51), 9.26, 8.32)
        self.bar(D, (3, 17, 65), (2.61, 17.8, 53), 10.3, 10.5, 16)
        self.shell(D, [(53, 8, 17.5, 7.2, 10.5), (65, 8, 17.5, 7.5, 10.8)], 16, 0.47, 0.74)
        for z in (57.4, 63.35):
            self.tread(17.7, 17.5, z, 11.45, 5.7)
        self.slot = "Boots"
        self.shell(
            D,
            [
                (13, 0, 21, 11, 11),
                (19, 0, 20, 14.45, 14.02),
                (42, 1, 19, 12.62, 12.67),
                (49, 2, 18, 11.4, 11.6),
            ],
            16,
            0.7,
            0.68,
        )
        self.shell(
            D, [(18, 8, 21, 7.4, 12.5), (41, 8, 19, 7.3, 11.6), (50, 8, 18, 7.2, 10.4)], 16, 0.43, 0.76
        )
        for i in range(4):
            self.tread(17.6, 20.4 - 0.64 * i, 24.5 + 6.9 * i, 13.68 - i * 0.47, 6.3)
        for z in (23, 39):
            self.bar(S, (0, 26, z), (0, 32, z), 4, n=12, bev=0.42)
            self.bar(E, (0, 31, z), (0, 33, z), 2.3, n=10, bev=0.2)
        self.joint("foot")
        self.shell(
            D,
            [(0, 6, 21, 18, 11.6), (5, 6, 21, 18, 11.6), (15, 1, 21, 13, 10), (20, 0, 21, 10, 9)],
            12,
            0.61,
            0.47,
        )
        self.shell(E, [(4, 6, 21, 18.3, 12.1), (6.7, 6, 21, 18.4, 12)], 12, 0.48, 0.41)
        self.shell(
            S, [(6, 10, 21, 14.3, 11.6), (11, 9, 21, 14, 11.1), (16, 5, 21, 12.3, 10.5)], 12, 0.81, 0.48
        )
        self.strap(E, [(22, 10.8, 10), (23.4, 14, 11), (23.4, 28, 11), (22, 31.2, 10)], 1.3, 1.55)
        for y in (12, 18, 24, 30):
            self.shell(D, [(0.1, 21, y, 4.62, 2.84), (4, 21, y, 4.51, 2.72)], 8, 0.28, 0.52)
