"""Interchangeability sample: Erbstück light jacket, heavy helm and Glutwerk gauntlets."""

from kit import Starter, V, S, D, C, R, E, L, F, G


class Trial(Starter):
    def meshes(self):
        self.jacket()
        self.crown()
        for self.side in (1, -1):
            self.sleeve()
            self.furnace()
        self.side = 1
        self.kit()
        # The belt kit is already supplied by A01.
        del self.parts["Holster"], self.parts["Pouches"]
        return self.objects()

    def jacket(self):
        # A soft waist. The garment stops at the common waist ring.
        for i in range(3):
            self.joint(f"spine_0{i + 1}")
            z = 105 + 8 * i
            self.shell(
                F,
                [(z - 1, 0, 0, 12.4, 16 + i), (z + 6, 0, 0, 13.2, 17 + i), (z + 10, 0, 0, 12.8, 17 + i)],
                20,
                0.2,
                0.77,
            )
            self.shell(D, [(z + 1, 0, 0, 13, 16.9 + i), (z + 3, 0, 0, 13.25, 17.1 + i)], 18, 0.2, 0.7)
            for self.side in (1, -1):
                self.panel(
                    C,
                    [(13.5, 0, z + 1), (11.9, 12, z + 4), (11.85, 13, z + 10), (14, 0, z + 7)],
                    2,
                    0.58,
                    0.23,
                )
                self.strap(E, [(14.24, 0, z + 1.6), (13.93, 7, z + 3.1), (12.32, 12, z + 4.5)], 0.74, 0.81)
            self.side = 1
        self.joint("spine_05")
        self.shell(
            F,
            [
                (124, 0, 0, 11.6, 18),
                (133, 0, 0, 12.9, 20.6),
                (148, 0, 0, 12.7, 21.2),
                (155, 0, 0, 11.7, 18),
                (160, 0, 0, 11, 14),
            ],
            22,
            0.41,
            0.76,
        )
        self.shell(D, [(153, 0, 0, 12.7, 15.2), (160, 0, 0, 12, 13)], 18, 0.33)
        for self.side in (1, -1):
            self.bar(F, (0, 16, 146), (0, 25, 146), 9.2, 8.35, 16, 0.21)
            self.panel(
                C,
                [(15.15, 0, 127), (11.52, 14, 132), (9.5, 18.6, 151), (11.78, 12, 156), (15.32, 0, 150)],
                3,
                0.5,
                0.44,
            )
            self.strap(
                E,
                [(15.7, 0, 149.8), (15, 6, 152.4), (12, 12, 156.3), (7, 13, 158.7), (-8, 14, 157.5)],
                1.36,
                1.38,
            )
            # Folded diamonds follow the curved jacket, with broad dark cloth between them.
            for row in range(2):
                z = 129 + 10.9 * row
                self.strap(
                    E, [(15.7, 0, z), (15.1, 6, z + 5.4), (12.48, 13, z + 2), (11, 16, z + 3.5)], 0.86, 1
                )
                self.strap(E, [(15.2, 6, z + 5.4), (15.8, 0, z + 10.9)], 0.81, 0.92)
                self.strap(E, [(15.3, 6, z + 5.4), (12.9, 12.4, z + 10.7)], 0.82, 1.05)
                self.pin(15.34, 6, z + 5.4, 0.61)
            self.strap(
                L,
                [(12.45, 14.8, 133), (12.52, 16, 148), (11.25, 15, 155), (4, 16, 157), (-12, 14, 154)],
                3.22,
                2.4,
            )
            self.strap(E, [(13.45, 15, 143), (13.35, 15.6, 147)], 3.82, 2.7)
            self.strap(D, [(13.72, 15.1, 144), (13.68, 15.3, 146.15)], 2.2, 1.21)
        self.side = 1
        # The sash crosses the chest on the side opposite the rifle stock.
        self.joint("spine_04")
        centers = [
            (11.9, -13.6, 111.2),
            (14.5, -11.8, 116.3),
            (16, -7.3, 122),
            (16.87, -2, 129),
            (17.36, 4, 136),
            (16.5, 9.3, 143),
            (15.3, 14.3, 150),
            (11.9, 18, 156.2),
            (3, 18.8, 158.5),
            (-8, 17, 156),
            (-15, 13, 150),
        ]

        def fold(m, shift, width, rise):
            rows = []
            for j, (x, y, z) in enumerate(centers):
                t = min(1, max(0, (j - 6) / 2))
                n = V((1 - t * 2 if j >= 9 else max(0, 1 - t), 0, t if j < 9 else 0.4)).normalized()
                across = V((0, 0.77 + 0.23 * t, -0.64 * (1 - t)))
                lead = V((x, y, z)) + shift * across + rise * n
                a, b = lead - across * width / 2, lead + across * width / 2
                rows.append([a, b, b - 1.42 * n, a - 1.42 * n])
            self.add(rows, m, 0.15)

        fold(R, 0, 9.2, 0)
        for offset in (-4.2, 4.2):
            fold(E, offset, 0.62, 0.25)
        fold(C, -2.8, 0.88, 0.18)
        fold(R, 0.71, 2.74, 0.35)
        self.panel(
            E, [(16.7, -10, 125), (16.7, -4.4, 120.4), (16.7, -8, 116.2), (16.7, -13.8, 120.8)], 2, 0.29, 0.26
        )
        self.panel(
            C,
            [(17.1, -10, 123.7), (17.1, -5.7, 120.3), (17.1, -8.1, 117.5), (17.1, -12.3, 120.8)],
            1,
            0.18,
            0.18,
        )
        self.pin(17.42, -9, 120.6, 0.89)

    def sleeve(self):
        self.joint("upperarm")
        self.folds((0, 21, 149), (-2, 40, 130), 8.36, 7.12, 8)
        self.bar(L, (-1, 32, 138), (-1, 36, 134), 8.28, 7.98, 16, 0.23)
        self.bar(E, (-1, 32.2, 137.8), (-1, 32.8, 137.2), 8.53, n=16, bev=0.15)
        self.joint("clavicle")
        for m, drop, w in [(E, 0, 11.4), (C, 0.62, 10.5)]:
            self.panel(
                m,
                [
                    (w, 18.6, 154.6 + drop),
                    (w, 29, 150 + drop),
                    (w * 0.81, 34.8, 148.7 + drop),
                    (-w * 0.87, 35, 149 + drop),
                    (-w, 27, 151.6 + drop),
                    (-w, 18, 155.8 + drop),
                ],
                3,
                0.6,
                0.4,
                (0, 0, 1),
            )
        self.strap(E, [(10.9, 25, 153.3), (0, 25, 154.3), (-10, 25, 154.7)], 1.12, 1.2, (0, 0, 1))
        self.pin(11.13, 29, 150, 0.61)
        if self.side < 0:
            self.panel(S, [(10, 24, 154), (10, 32, 151), (10, 32, 155), (10, 26, 160)], 6, 0.2, 0.29)
            self.strap(E, [(11, 25, 154), (11, 32, 152)], 0.87, 2)

    def crown(self):
        self.joint("head", "Helmet")
        self.shell(
            D,
            [
                (163, 0, 0, 9.6, 8.6),
                (169, 0.6, 0, 13.8, 12.2),
                (182, 0, 0, 13.5, 12.8),
                (189, -1, 0, 10.1, 9.2),
            ],
            18,
            0.45,
            0.67,
        )
        self.shell(
            C,
            [
                (167, -0.9, 0, 11.1, 10.4),
                (175, -1, 0, 13, 13.3),
                (187, -1, 0, 12.6, 11.35),
                (192, -1, 0, 9.4, 8.6),
            ],
            16,
            0.57,
            0.53,
        )
        self.panel(
            G,
            [
                (15.3, -10.9, 182.6),
                (15, 0, 190),
                (15.3, 10.9, 182.6),
                (15.3, 10.3, 172),
                (16, 5.5, 166),
                (16, -5.5, 166),
                (15.3, -10.3, 172),
            ],
            6,
            1.2,
            0.35,
        )
        for self.side in (1, -1):
            # Gilded steps sweep back from the temples instead of increasing skull size.
            for i, (w, top, bottom) in enumerate(
                [(16.9, 183.8, 175.6), (14.5, 189.5, 182.6), (10.96, 193.8, 188.5)]
            ):
                x = 13.8 - i * 1.6
                for m, inset, advance in [(E, 0, 0), (C, 1, 0.46)]:
                    a = w - inset
                    self.panel(
                        m,
                        [
                            (x + advance, 3, top - inset),
                            (x - 3 + advance, a, top - 1.86 - inset),
                            (x - 3 + advance, a, bottom + inset),
                            (x + advance, 4, bottom + 1 + inset),
                        ],
                        18 if m == E else 3,
                        0.36,
                        0.33,
                    )
                self.strap(
                    E,
                    [(x - 2.6, w - 0.3, top - 1.95), (-5, w - 0.3, top - 1.95), (-9, w - 3, top - 3.8)],
                    1.21,
                    1.25,
                    (0, 1, 0),
                )
            self.strap(
                E, [(17.4, 0, 189), (17.36, 8.6, 181.6), (16.93, 10.4, 172.6), (16.8, 5.3, 166.4)], 2.1, 2.6
            )
            self.panel(
                C,
                [(17, 2, 175.9), (16.1, 8.12, 177), (16.45, 8.1, 170.1), (17, 3.8, 166.4), (17, 1, 167)],
                3,
                0.4,
                0.32,
            )
            self.strap(E, [(17.7, 2.5, 175.6), (17.5, 7.7, 176.8), (17.2, 8.35, 170.8)], 0.79, 1.24)
            self.strap(E, [(17.55, 3.1, 174.8), (17.59, 3.8, 166.7)], 0.62, 0.92)
            self.pin(16.82, 10.51, 176, 0.67)
            # Continue the tiers at the nape, with recessed blue temple inlays.
            for y, z in [(17.08, 178.9), (14.6, 185.25)]:
                self.panel(
                    C,
                    [(9, y, z + 1.52), (-3, y, z + 1.52), (-3, y, z - 1.6), (9, y, z - 1.6)],
                    1.8,
                    0.12,
                    0.19,
                    (0, 1, 0),
                )
                self.bar(E, (3, y, z), (3, y + 0.45, z), 0.89, n=8, bev=0.1)
            self.strap(
                E,
                [(-9.8, 6, 191.7), (-13.1, 6.8, 185), (-13.5, 7.2, 176), (-11.47, 6.3, 169)],
                1.36,
                2,
                (-1, 0, 0),
            )
            self.strap(E, [(17.1, 2.4, 178), (16.98, 7.37, 179.1)], 0.65, 1.94)
        self.side = 1
        self.panel(
            S,
            [(-14.18, -7, 185), (-14.18, 7, 185), (-14.18, 7, 175), (-14.18, 0, 170), (-14.18, -7, 175)],
            3,
            0.41,
            0.42,
            (-1, 0, 0),
        )
        for z in (176, 179, 182):
            self.strap(E, [(-14.9, -5, z), (-14.9, 5, z)], 1.04, 1.36, (-1, 0, 0))
        self.panel(
            E,
            [(14, -4.2, 196.1), (14, 4.2, 196.1), (16.4, 3.2, 186.1), (17, 0, 183.8), (16.4, -3.2, 186.1)],
            19,
            0.41,
            0.43,
        )
        self.panel(
            C,
            [(14.7, -2.87, 195), (14.7, 2.87, 195), (16.64, 2, 187), (17.3, 0, 185.6), (16.64, -2, 187)],
            2,
            0.4,
            0.25,
        )
        self.panel(
            E,
            [
                (17, 0, 178.1),
                (17, 2.1, 175.8),
                (17, 1.36, 166.7),
                (17, 0, 165.4),
                (17, -1.36, 166.7),
                (17, -2.1, 175.8),
            ],
            3,
            0.84,
            0.21,
        )

    def furnace(self):
        self.joint("lowerarm")
        self.folds((-2, 40, 130), (2, 51, 112), 8.16, 4.61)

        def center(t):
            return V((-1.4 + 3.4 * t, 42 + 9 * t, 127.5 - 15 * t))

        self.bar(D, center(0), center(1), 9.15, 6.41, 16, 0.37)
        # Split copper cuffs with a recessed firebox and a pair of steel rams.
        for start, end, radius in [(0.06, 0.24, 9.14), (0.68, 0.915, 7.82)]:
            self.bar(C, center(start), center(end), radius, radius - 0.4, 18, 0.38)
            for t in (start, end):
                self.bar(E, center(t - 0.028), center(t + 0.028), radius + 0.16, n=18, bev=0.14)
        for y in (41, 51.3):
            self.bar(S, (6.4, y, 127), (7.7, y + 4.3, 118.4), 1.71, 1.55, 12, 0.21)
            self.bar(E, (6.36, y, 127.6), (7, y + 1.8, 124), 1.95, 1.94, 12, 0.21)

        def window(m, x, w, h, depth):
            self.panel(
                m,
                [
                    (x, 46.8 + y + 0.49 * z, 121.8 + z - 0.49 * y)
                    for y, z in [(-w, h), (w, h), (w, -h), (-w, -h)]
                ],
                depth,
                0.16,
                0.33,
            )

        window(C, 9.12, 4.67, 4.97, 5)
        window(G, 9.49, 4.15, 4.16, 2)
        for i in (-1, 0, 1):
            y = 46.8 + 2.52 * i
            z = 121.8 - 1.23 * i
            self.strap(R, [(9.93, y - 1.62, z - 3.3), (9.93, y + 1.62, z + 3.3)], 1.26, 1.31)
        for t in (-1, 1):
            self.strap(
                S,
                [(10.12, 43.25 + 1.2 * t, 123.5 + 2.42 * t), (10.12, 50.35 + 1.2 * t, 120.1 + 2.42 * t)],
                0.58,
                1.41,
            )
        for i in (-1, 1):
            self.pin(9.46, 46.8 + 3.09 * i, 121.8 - 5.06 * i, 0.79)
        self.panel(
            C,
            [(-5, 49.5, 130), (4, 49.5, 130), (5.4, 55.8, 119), (-4.2, 55.8, 119)],
            5,
            0.71,
            0.47,
            (0, 1, 0),
        )
        self.bar(E, (0, 52.4, 124), (0, 54.2, 124), 2.52, 2.39, 14, 0.17)
        self.bar(D, (0, 54, 124), (0, 54.7, 124), 1.56, n=10, bev=0.15)
        self.glove()
