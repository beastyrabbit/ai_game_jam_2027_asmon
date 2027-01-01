"""Original cosmetic weapon attachment. Local X points forward, Z up. Units in cm."""

from math import pi, tau, cos, sin
import bpy
import bmesh
from mathutils import Vector, Matrix
import hardkit as h

AXIS = 4.52
ORIGIN = Vector((0, 0, AXIS))
BLACK, STEEL, BONE, RED, GOLD, RUBBER, WHITE, LENS, LINING = range(9)
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
WORLD = "SM_MarksmanPrism"
AIM = WORLD + "_Aim"


class Prism:
    def __init__(self, near):
        self.near = near
        self.parts = []
        self.n = 96 if near else 36

    def add(self, o, bevel=0, steps=2):
        if bevel:
            h.bevel(o, bevel, steps if self.near else 1)
        self.parts.append(o)
        return o

    def panel(self, profile, width, y, mat, bevel):
        return self.add(h.prism("casting", profile, width, mat, y), bevel)

    def box(self, lo, hi, z0, z1, width, y, mat, r=0.06, cut=0.08):
        return self.add(
            h.box("plate", lo, hi, z0, z1, width, mat, y, min(cut, (hi - lo) * 0.36, (z1 - z0) * 0.35)), r
        )

    def spin(self, rows, mat, center=ORIGIN, axis=X, n=None, teeth=0, depth=0, poly=0, slant=0):
        """Revolve a section around an arbitrary axis. Both inner and outer walls are present."""
        n = n or self.n
        a = axis.normalized()
        b = Y if abs(a.x) > 0.95 else X
        b = (b - a * a.dot(b)).normalized()
        c = a.cross(b)
        bm = bmesh.new()
        rings = []
        for row in rows:
            x, r = row[:2]
            detail = row[2] if len(row) > 2 else 1
            arc = []
            for j in range(n):
                t = tau * j / n
                rad = r + depth * detail * cos(teeth * t)
                if poly:
                    rad *= 1 + detail * (cos(pi / poly) / cos((t + pi / poly) % (tau / poly) - pi / poly) - 1)
                arc.append(
                    bm.verts.new(center + (x + slant * detail * sin(t)) * a + rad * (cos(t) * b + sin(t) * c))
                )
            rings.append(arc)
        for i, k in zip(rings, rings[1:] + rings[:1]):
            for j in range(n):
                bm.faces.new([i[j - 1], i[j], k[j], k[j - 1]])
        return self.add(h._mesh("turned", bm, mat))

    def band(self, l, u, r, inside, mat, fillet=0.046, **kw):
        f = min(fillet, (u - l) * 0.44, (r - inside) * 0.4)
        if not self.near and (u - l < 0.39 or r - inside < 0.25):
            return self.spin([(l, r), (u, r), (u, inside, 0), (l, inside, 0)], mat, **kw)
        return self.spin(
            [(l, r - f), (l + f, r), (u - f, r), (u, r - f), (u, inside, 0), (l, inside, 0)], mat, **kw
        )

    def disk(self, center, axis, r, d, mat, n=24, fillet=0.04):
        o = h.bar("cap", 0, d, 0, r, mat, n)
        o.data.transform(Matrix.Translation(center) @ X.rotation_difference(axis).to_matrix().to_4x4())
        return self.add(o, fillet, 1) if fillet else self.add(o)

    def line(self, a, b, width, height, normal, mat):
        v = Vector(b) - Vector(a)
        o = h.box("inlay", 0, v.length, -width / 2, width / 2, height, mat)
        o.data.transform(
            Matrix.Translation(a)
            @ Matrix([v.normalized(), normal, v.normalized().cross(normal)]).transposed().to_4x4()
        )
        self.add(o)

    def screw(self, center, axis, r):
        if not self.near:
            self.disk(center, axis, r, 0.049, LINING, 10, 0)
            self.disk(center + axis * 0.045, axis, 0.84 * r, 0.044, STEEL, 10, 0)
            self.disk(center + axis * 0.087, axis, 0.39 * r, 0.006, LINING, 6, 0)
            return
        self.disk(center, axis, r, 0.045, LINING, 16, 0.012)
        p = center + axis * 0.022
        self.band(0, 0.075, 0.82 * r, 0.34 * r, STEEL, 0.019, center=p, axis=axis, n=24 if self.near else 16)
        self.disk(p + axis * 0.024, axis, r * 0.36, 0.027, LINING, 6, 0)
        self.band(0.05, 0.074, r * 0.405, r * 0.305, BLACK, 0.005, center=p, axis=axis, n=6)

    def foot(self):
        self.box(-4.95, 4.76, 0, 0.38, 4.65, 0, STEEL, 0.085, 0.19)
        self.panel(
            [
                (-4.76, 0.3),
                (4.62, 0.3),
                (4.28, 0.94),
                (3.45, 1.43),
                (2.93, 2.52),
                (-3.31, 2.52),
                (-3.57, 1.55),
                (-4.41, 1.12),
            ],
            3.52,
            0,
            BLACK,
            0.13,
        )
        for s in (-1, 1):
            self.box(-4.85, 4.58, 0.28, 0.7, 0.62, s * 2.08, BLACK, 0.06, 0.12)
            self.box(-2.01, 1.66, 0.74, 1.27, 0.1, s * 1.76, LINING, 0.035, 0.16)
            for x in (-3.29, 3.04):
                self.panel(
                    [
                        (x - 0.85, 0.09),
                        (x + 0.82, 0.09),
                        (x + 0.87, 0.64),
                        (x + 0.49, 1.15),
                        (x - 0.58, 1.15),
                        (x - 0.91, 0.78),
                    ],
                    0.55,
                    s * 2.25,
                    STEEL,
                    0.072,
                )
                self.screw(Vector((x, s * 2.51, 0.59)), s * Y, 0.39)
            for j in range(3):
                x = -1.38 + j * 0.37
                self.line(
                    (x, s * 1.813, 0.857),
                    (x + 0.19, s * 1.813, 1.14),
                    0.12,
                    0.025,
                    s * Y,
                    RED if j == 0 else GOLD,
                )
            self.panel(
                [(-3.87, 1.33), (3.36, 1.33), (4.51, 2.42), (3.62, 3.18), (-3.72, 3.18), (-4.36, 2.33)],
                0.6,
                s * 1.64,
                STEEL,
                0.1,
            )

    def barrel(self):
        self.spin(
            [
                (-6.48, 2.18),
                (-6.31, 2.29),
                (-5.27, 2.29),
                (-4.33, 2.57),
                (2.3, 2.57),
                (4.8, 2.31),
                (6.1, 2.38),
                (6.26, 2.25),
                (6.26, 1.93),
                (-6.48, 1.93),
            ],
            BLACK,
        )
        self.spin(
            [
                (-4.89, 2.63),
                (-4.72, 2.83),
                (-3.77, 2.88),
                (1.72, 2.88),
                (3.72, 2.69),
                (4.3, 2.55),
                (4.4, 2.47),
                (4.4, 2.21, 0),
                (-4.89, 2.21, 0),
            ],
            BONE,
            poly=8,
            n=64 if self.near else 40,
        )
        # Recessed red identification band, then a short, slanted glare hood.
        self.band(4.29, 4.79, 2.51, 2.27, RED, 0.06)
        self.band(4.74, 5.08, 2.55, 2.32, STEEL)
        self.spin(
            [
                (5.04, 2.5, 0),
                (5.24, 2.64, 0),
                (6.05, 2.7, 0.18),
                (7.48, 2.9),
                (7.62, 2.82),
                (7.62, 2.53),
                (7.47, 2.45),
                (5.04, 2.14, 0),
            ],
            BLACK,
            slant=0.66,
        )
        self.spin([(7.44, 2.9), (7.51, 2.92), (7.61, 2.86), (7.63, 2.82), (7.49, 2.79)], STEEL, slant=0.66)
        self.band(5.42, 5.59, 2.715, 2.5, GOLD, 0.028)
        self.band(5.73, 6.42, 2.55, 2.02, LINING)
        self.band(6.39, 6.48, 2.39, 2.065, STEEL, 0.02)
        self.band(6.47, 6.55, 2.27, 2.105, GOLD, 0.015)
        # Eyepiece, focus ring, tactile scallops and compliant rim.
        self.band(-5.34, -4.78, 2.64, 2.16, STEEL)
        self.band(-5.52, -5.27, 2.56, 2.17, GOLD)
        self.band(-6.04, -5.52, 2.60, 2.16, BLACK)
        self.band(-7.36, -5.9, 2.82, 2.13, RUBBER, 0.115, teeth=36, depth=0.073, n=180 if self.near else 108)
        self.band(-7.58, -7.31, 2.82, 2.13, STEEL)
        self.spin(
            [
                (-8.14, 2.66),
                (-8.085, 2.76),
                (-7.87, 2.85),
                (-7.64, 2.85),
                (-7.54, 2.76),
                (-7.54, 2.24),
                (-8.06, 2.27),
                (-8.14, 2.37),
            ],
            RUBBER,
        )
        self.band(-8.045, -7.72, 2.36, 2.11, BLACK, 0.04)
        self.band(-8.064, -8.006, 2.266, 2.21, GOLD, 0.014)
        self.band(-7.73, -7.22, 2.26, 2.022, LINING)
        self.band(-7.59, -7.31, 2.16, 1.99, STEEL)
        for i in range(4 if self.near else 1):
            self.band(-7.51 + i * 0.087, -7.464 + i * 0.087, 2.04, 1.967, BLACK, 0.013)
        if self.near:
            # Thin nested baffles and finger pads only resolved in the aiming view.
            for i in range(6):
                self.band(-7.776 + 0.031 * i, -7.759 + 0.031 * i, 2.139, 2.075, LINING, 0.004, n=100)
            for i in range(36):
                t = tau * (i + 0.5) / 36
                start = ORIGIN - X * 8.116
                a = Y * cos(t) + Z * sin(t)
                self.line(start + a * 2.7, start + a * 2.766, 0.058, 0.027, -X, BLACK)
            for s in (-1, 1):
                for i in range(5):
                    a = pi * 0.05 * (i - 2)
                    v = s * Y * cos(a) + Z * sin(a)
                    self.line(
                        ORIGIN - X * 7.85 + v * 2.837, ORIGIN - X * 7.49 + v * 2.82, 0.21, 0.076, v, RUBBER
                    )
        for j in range(48):
            if not self.near and j % 2:
                continue
            t = tau * j / 48
            v = Y * cos(t) + Z * sin(t)
            p = ORIGIN - X * 8.15
            length = 0.15 if j % 4 == 0 else 0.069
            self.line(
                p + v * 2.411,
                p + v * (2.411 + length),
                0.034 if j % 4 else 0.054,
                0.016,
                -X,
                RED if j == 12 else WHITE if j % 4 == 0 else STEEL,
            )
        for j in range(4):
            t = pi * 0.25 + j * pi / 2
            self.screw(ORIGIN - X * 8.139 + 2.555 * (Y * cos(t) + Z * sin(t)), -X, 0.131)
        for s in (-1, 1):
            self.band(
                -0.21, 0.04, 2.03, 1.91, LINING, axis=s * X, center=ORIGIN + X * (-7.06 if s < 0 else 6.32)
            )
        self.glass(-7.06, -X)
        self.glass(6.32, X)

    def glass(self, pos, axis):
        # Closed shallow convex glass with a solid edge.
        n = 108 if self.near else 36
        rings = 10 if self.near else 3
        bm = bmesh.new()
        p = ORIGIN + X * pos
        prev = None
        for sign in (-1, 1):
            for i in range(1, rings + 1) if sign < 0 else range(rings, 0, -1):
                r = 2.025 * i / rings
                d = sign * (0.095 + 0.105 * (1 - (i / rings) ** 2))
                ring = [
                    bm.verts.new(p + axis * d + r * (Y * cos(j * tau / n) + Z * sin(j * tau / n)))
                    for j in range(n)
                ]
                if prev:
                    for j in range(n):
                        bm.faces.new([prev[j - 1], prev[j], ring[j], ring[j - 1]])
                else:
                    bm.faces.new(ring)
                prev = ring
        bm.faces.new(prev)
        self.add(h._mesh("coated optic", bm, LENS))

    def dial(self, p, axis, r):
        b = X
        c = axis.cross(b)

        def band(a, d, ro, ri, m, **kw):
            self.band(
                a, d, ro * r, ri * r, m, center=p, axis=axis, n=kw.pop("n", 48 if self.near else 32), **kw
            )

        self.disk(p, axis, r * 1.02, 0.52, BLACK, 40, 0.088)
        band(0.38, 0.57, 1.035, 0.74, STEEL)
        band(0.555, 0.74, 0.915, 0.64, GOLD)
        band(0.704, 1.31, 1, 0.62, BLACK, teeth=32, n=160 if self.near else 96, depth=0.061, fillet=0.064)
        band(1.28, 1.435, 0.944, 0.77, STEEL)
        self.disk(p + axis * 1.12, axis, r * 0.81, 0.293, RUBBER, 40, 0.036)
        self.screw(p + axis * 1.4, axis, r * 0.293)
        for j in range(24):
            if not self.near and j % 2:
                continue
            v = cos(j * tau / 24) * b + sin(j * tau / 24) * c
            start = p + axis * 1.417
            self.line(
                start + v * r * (0.49 if j % 4 == 0 else 0.615),
                start + v * r * 0.734,
                0.058 if j % 4 == 0 else 0.026,
                0.012,
                axis,
                RED if j == 0 else WHITE,
            )

    def guards(self):
        for s in (-1, 1):
            self.panel(
                [
                    (-4.46, 3.58),
                    (-3.78, 3),
                    (1.65, 3),
                    (3.47, 3.57),
                    (3.97, 4.07),
                    (3.41, 5.45),
                    (2.25, 5.94),
                    (-3.86, 5.94),
                    (-4.46, 5.34),
                ],
                0.29,
                s * 2.68,
                STEEL,
                0.083,
            )
            self.panel(
                [
                    (-4.3, 3.8),
                    (-3.64, 3.21),
                    (0.39, 3.21),
                    (0.89, 3.7),
                    (0.89, 5.18),
                    (0.36, 5.7),
                    (-3.86, 5.7),
                    (-4.3, 5.3),
                ],
                0.18,
                s * 2.85,
                BLACK,
                0.065,
            )
            self.panel(
                [(0.91, 3.26), (2.32, 3.47), (3.42, 3.93), (3.04, 5.28), (1.89, 5.61), (0.91, 5.41)],
                0.15,
                s * 2.88,
                BONE,
                0.053,
            )
            for x, z in [(-3.87, 5.21), (-3.87, 3.82), (0.36, 3.78), (0.36, 5.17), (2.59, 4.57)]:
                self.screw(Vector((x, s * 2.933, z)), Y * s, 0.211 if x < 1 else 0.33)
            for j in range(3):
                x = 1.2 + j * 0.326
                self.line(
                    (x, s * 2.958, 3.89),
                    (x + 0.16, s * 2.958, 5.18),
                    0.124,
                    0.016,
                    s * Y,
                    RED if not j else STEEL,
                )
        self.dial(Vector((-1.21, 0, 6.93)), Z, 1.35)
        self.dial(Vector((-1.47, 2.89, 4.52)), Y, 1.19)
        # Raised cut-metal range glyph on the opposite plate. No borrowed lettering.
        for (x, z), (q, w) in [
            ((0, 1), (0, 0.44)),
            ((0, 0.44), (0.69, 0.44)),
            ((0.51, 1), (0.51, 0)),
            ((0.98, 0.16), (1.56, 0.76)),
            ((1.56, 0.16), (0.98, 0.76)),
        ]:
            self.line(
                (-2.53 + 1.04 * x, -2.95, 4.0 + 1.04 * z),
                (-2.53 + 1.04 * q, -2.95, 4.0 + 1.04 * w),
                0.108,
                0.038,
                -Y,
                WHITE,
            )
        self.box(-2.87, -0.57, 3.63, 3.71, 0.06, -2.96, RED, 0.01, 0.015)
        for i in range(7):
            x = -3.4 + 0.061 * i
            self.line((x, -2.953, 4.16), (x, -2.953, 4.89 if i % 2 else 4.65), 0.027, 0.023, -Y, STEEL)
        # Recessed bridge along the crown and two interrupted shell joints.
        self.box(0.92, 3.22, 6.967, 7.273, 1.1, 0, STEEL, 0.055, 0.12)
        for j in range(3):
            self.box(1.22 + 0.55 * j, 1.49 + 0.55 * j, 7.25, 7.31, 0.86, 0, LINING, 0.02, 0.025)
        for x, r in [(-3.27, 2.90), (1.72, 2.90)]:
            self.band(x, x + 0.068, r, 2.625, STEEL, 0.018, poly=8, n=48 if self.near else 24)

    def build(self, mats):
        self.foot()
        self.barrel()
        self.guards()
        if self.near:
            # Remove whole components hidden behind the eyepiece and projection.
            # Only for the dedicated camera. Margin for small changes in eye position.
            for o in list(self.parts):
                if all(
                    v.co.x > -6.7 and Vector((v.co.y, v.co.z - AXIS)).length < 2.55 * (v.co.x + 19) / 11
                    for v in o.data.vertices
                ):
                    self.parts.remove(o)
                    bpy.data.objects.remove(o, do_unlink=True)
        o = h.finish(AIM if self.near else WORLD, self.parts, mats)
        return o
