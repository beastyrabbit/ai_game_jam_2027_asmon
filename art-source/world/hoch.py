"""Post Relief. Local X points outward on the radial kit. Z=0 is the courtyard floor."""

import math
import random
from math import cos, pi, sin

import ruin
from build_graybox import FACES
from forms import chamfer, polar, rect, steps
from graybox_layout import GALLERY, GALLERY_R, STAIR_R, YARD_R
from metal import pipe

C, D, B, L, G, M = "Keramik", "Stein", "Kante", "Licht", "Glas", "Rille"


def chipped_tread(p, i, a, b, h, step):
    """Sweep the stair nose across its width. Chips cut into both exposed faces."""
    rng = random.Random(i * 418 + 33)
    scars = [
        (rng.uniform(12.32, 16.75), rng.uniform(0.026, 0.171), rng.uniform(0.013, 0.084))
        for _ in range(rng.randint(1, 3))
    ]
    samples = {12.11, 16.89}
    for c, w, _ in scars:
        for t in (-1, -0.82, -0.51, -0.22, 0.05, 0.33, 0.41, 0.58, 0.91, 1):
            if 12.12 < c + t * w < 16.88:
                samples.add(round(c + t * w, 4))
    rows = []
    for r in sorted(samples):
        loss = max(
            d * max(0, 1 - abs(r - c) / w) ** (0.24 + 0.24 * (i % 5)) for c, w, d in scars
        ) * rng.uniform(0.34, 1.16)
        retreat = math.degrees((0.012 + loss * (1.1 + 0.21 * (i % 4))) / r)
        rows.append(
            [
                polar(r, angle, z)
                for angle, z in (
                    (a, h - step - 0.38),
                    (b, h - step - 0.38),
                    (b, h - 0.018 - loss),
                    (b - retreat * 0.34, h - 0.008 - loss * 0.41),
                    (b - retreat, h),
                    (a, h),
                )
            ]
        )
    p.solid(rows, C)
    # A strip of exposed coarse aggregate beneath a broken metal nosing.
    first = len(p.slots) - 2 - (len(rows) - 1) * 6
    for j in range(len(rows) - 1):
        for face in (2, 3):
            p.slots[first + 6 * j + face] = (
                "Bruchkern" if min(row[2][2] for row in rows[j : j + 2]) < h - 0.025 else B
            )
    if i % 4 == 0:
        for c, w, d in scars:
            for j in range(4):
                x = c + rng.uniform(-w, w)
                z = h - step - 0.001
                width = rng.uniform(0.012, 0.036)
                p.solid(
                    [
                        [
                            polar(x + dx, b + 0.11 + dy, z + dz)
                            for dx, dy in ((-k, -0.045), (k, -0.04), (0.38 * k, 0.053), (-0.91 * k, 0.019))
                        ]
                        for k, dz in ((width, 0), (0.54 * width, width * 0.52))
                    ],
                    "Bruchkern",
                )


def worn_rib(p, rows, sign):
    """Notch the two front arrises without cutting into the light socket."""
    rng = random.Random(631 + sign)
    scars = [(0.105, 0.029), (0.233, 0.019), (0.517, 0.012), (0.731, 0.029), (0.899, 0.02)]
    for j, row in enumerate(rows):
        t = j / (len(rows) - 1)
        for k in (6, 7):
            size = max(max(0, 1 - abs(t - c) / w) for c, w in scars)
            x, y, z = row[k]
            row[k] = (x + size * rng.uniform(0.014, 0.063), y - sign * size * rng.uniform(-0.021, 0.021), z)
    start = len(p.slots)
    p.solid(rows, C)
    for i in range(len(rows) - 1):
        if any(abs((i + 0.5) / (len(rows) - 1) - c) < w * 0.78 for c, w in scars):
            p.slots[start + i * 8 + rng.choice((5, 7))] = "Bruchkern"


def rib(p, live=False):
    # A bent, fluted blade splits into two long leaves under the balcony.
    for sign in (-1, 1):
        rows, seam, lip = [], [], []
        for t in steps(144 if not p.lod else 2 * p.N):
            theta = t * pi / 2
            z = 5.57 * sin(theta)
            spread = (1 - cos(theta)) ** 3
            x = 0.13 - 0.27 * t - 0.2 * t**5
            w = 0.27 + 0.34 * (1 - t) ** 5 + 0.40 * spread
            y = 0.15 + 2.06 * spread
            h = 0.231 + 0.15 * (1 - t) ** 5 + 1.92 * spread
            rows.append([(x + a, sign * (y + b), z) for a, b in chamfer(w, h, min(w, h) * 0.45)])
            seam.append([(x - w + a, sign * (y + b), z) for a, b in rect(-0.018, 0.014, -0.027, 0.027)])
            lip.append([(x - w + a, sign * (y + b), z) for a, b in rect(-0.01, 0.018, 0.04, 0.075)])
        if not p.lod:
            worn_rib(p, rows, sign)
        else:
            p.solid(rows, C)
        # Leave the chipped edge dense, and sample the unbroken metal inlays more sparsely.
        p.solid(seam[::3] if not p.lod else seam, L if live and sign == 1 else M)
        if p.lod < 2:
            p.solid(lip[::3] if not p.lod else lip, B)
    for x, z, w, h in ((0, 0, 0.51, 0.47), (-0.08, 5.48, 0.29, 0.26)):
        p.hulls.append(([(x + a, b, z + dz) for dz in (0, 0.12) for a, b in rect(-w, w, -h, h)], FACES))
    p.hulls = [(p.hulls[0][0][:4] + p.hulls[1][0][4:], FACES)]


def gallery(p, r=GALLERY_R, outer=YARD_R + 0.25, rail=True):
    p.lathe(
        [M, M, C, C, C, B, C],
        [
            (r + 0.08, 5.53),
            (outer, 5.34),
            (outer, 5.96),
            (r + 0.06, 5.96),
            (r, 5.9),
            (r, 5.62),
            (r + 0.03, 5.56),
        ],
        -7.5,
        7.5,
    )
    p.arc(M, r - 0.01, r + 0.04, 5.61, 5.65, -7.42, 7.42)
    p.arc(B, r - 0.01, r + 0.08, 5.925, 6, -7.5, 7.5)
    for k in range(3):
        a = -7.5 + 5 * k
        p.arc(C, r + 0.08, outer, 5.95, 6, a + 0.015, a + 4.985, p.N // 3)
        p.wedge(r, outer, 5.5, 6, a, a + 5)
        if not p.lod:
            p.arc(B, r + 0.13, r + 0.15, 5.99, 6.003, a + 0.03, a + 4.97, 4)
            p.box(B, polar(r - 0.005, a, 5.79), (0.012, 0.025, 0.245), a)
    # Stepped soffit. The rib loads spread into a copper shoe under each seam.
    for offset, h, width, material in (
        (0.28, 5.403, 0.146, B),
        (0.61, 5.382, 0.438, D),
        (1.81, 5.328, 0.092, B),
    ):
        p.arc(material, r + offset, r + offset + width, h, 5.61, -7.48, 7.48, p.N)
    for i in range(3):
        a = -7.42 + i * 5
        p.arc(M, r - 0.024, r + 0.041, 5.669, 5.854, a, a + 4.78, max(2, p.N // 2))
        if p.lod < 2:
            p.arc(B, r - 0.047, r + 0.074, 5.546, 5.951, a + 0.04, a + 0.35, 1)
            p.arc(C, r + 0.31, outer - 0.16, 5.273, 5.552, a + 0.04, a + 0.71, 1)
            if not p.lod:
                p.arc(B, r + 0.14, r + 0.92, 5.214, 5.591, a - 0.04, a + 0.82, 1)
                for radius in (r + 0.277, r + 0.75):
                    pipe(p, M, [polar(radius, a + 0.39, z) for z in (5.18, 5.23)], 0.043, 6)
    if rail:
        for h in (6.68, 7.06):
            p.arc(B, r + 0.065, r + 0.13, h, h + 0.055, -7.5, 7.5)
        for a in (-7.5, 0):
            p.box(B, polar(r + 0.1, a, 6.55), (0.072, 0.055, 1.1), a)
        p.wedge(r, r + 0.19, 6, 7.1, -7.5, 7.5)


def landing(p):
    gallery(p, STAIR_R, GALLERY_R, True)
    for z in (6.68, 7.06):
        p.box(B, polar(14.5, -7.5, z + 0.025), (5, 0.065, 0.055), -7.5)
    for r in (14.5, 16.9):
        p.box(B, polar(r, -7.5, 6.55), (0.065, 0.065, 1.1), -7.5)
    p.box(M, polar(14.5, -7.5, 5.45), (5, 0.16, 0.17), -7.5)
    p.wedge(12, 17, 6, 7.1, -7.5, -7.05)


def stair(p):
    # Thirty-six actual treads. A continuous rising ribbon on either side.
    n = 36 if p.lod < 2 else 18
    step = GALLERY / n
    for i in range(n):
        a, b = i * 45 / n, (i + 1) * 45 / n
        h = GALLERY - i * step
        if not p.lod:
            chipped_tread(p, i, a, b, h, step)
        else:
            p.arc(C, 12.11, 16.89, h - step - 0.38, h, a, b, 1)
    # Dark anti-slip inserts follow the line of travel. Small chips interrupt the edge band.
    if p.lod < 2:
        for i in range(36):
            a, b = i * 1.25, (i + 1) * 1.25
            h = 6 - i / 6
            for r in (12.36, 16.02):
                p.arc(D, r, r + 0.61, h - 0.041, h + 0.002, a + 0.038, b - 0.196, 1)
                if i % 3 == 0:
                    p.arc(B, r + 0.074, r + 0.482, h - 0.076, h - 0.041, b - 0.07, b + 0.012, 1)
            if i % 3 == 2:
                p.arc(D, 13.07, 15.92, h - 0.108, h - 0.051, b - 0.04, b + 0.016, 1)
                p.arc(B, 14.18, 14.82, h - 0.089, h - 0.065, b - 0.03, b + 0.021, 1)
            if not p.lod:
                for j in range(2):
                    p.arc(M, 13.07, 15.92, h - 0.026, h + 0.003, a + 0.21 + j * 0.21, a + 0.296 + j * 0.21, 1)
    p.arc(M, 12.06, 16.94, 5.41, 5.68, 0, 45, 4 * p.N, -6)
    for side in (-1, 1):
        r = 14.5 + side * 2.39
        for mat, profile in (
            (C, chamfer(0.127, 0.48, 0.044)),
            (B, rect(-0.134, 0.134, 0.436, 0.49)),
            (M, rect(0.119, 0.143, 0.27, 0.325)),
            (M, rect(0.12, 0.136, 0.205, 0.251)),
        ):
            rows = []
            for t in steps(3 * p.N):
                # Full height at the landing, narrowing as the ribbon touches down.
                h = 6 * (1 - t)
                scale = 0.96 + 0.53 * (1 - t) ** 5 - 0.50 * t**16
                rows.append([polar(r + side * x, 45 * t, h - 0.33 + (0.48 + z) * scale) for x, z in profile])
            p.solid(rows, mat)
        # Continuous handrail with socketed supports and enamel guide lights.
        for offset, mat, width in ((0.965, B, 0.047), (0.858, D, 0.026)):
            path = [polar(r, 45 * t, 6 * (1 - t) + offset + 0.271 * (1 - t) ** 9) for t in steps(p.N * 3)]
            pipe(p, mat, path, width, (9, 6, 4)[p.lod])
        for j in range(7):
            t = (j + 0.21) / 6.45
            angle = 45 * t
            z = 6 * (1 - t)
            p.box(M, polar(r, angle, z + 0.516), (0.147, 0.098, 0.918 + 0.51 * (1 - t) ** 8), angle)
            for h, mat, w in ((0.411, D, 0.244), (0.12, B, 0.27), (0.571, B, 0.313)):
                p.box(mat, polar(r, angle, z + h), (w, 0.158, 0.057 if h != 0.411 else 0.297), angle)
            if p.lod < 2:
                p.box(M, polar(r + 0.14 * side, angle, z + 0.267), (0.05, 0.119, 0.436), angle)
                p.box(L, polar(r + 0.167 * side, angle, z + 0.274), (0.012, 0.036, 0.201), angle)
                for h in (0.151, 0.398):
                    pipe(p, B, [polar(r + side * x, angle, z + h) for x in (0.151, 0.189)], 0.027, 6)
    for i in range(9):
        a = i * 5
        h = 6 - i * 2 / 3
        p.wedge(12, 17, h - 0.52, h, a, a + 5, -2 / 3)
        for r in (12, 16.78):
            p.wedge(r, r + 0.22, h - 0.14, h + 0.88, a, a + 5, -2 / 3)


def orbit(p, r=6.5):
    # One 22.5-degree sector. Keep the lower light continuous across the joints.
    p.lathe(
        [B, M, C, C, B, C, C, C],
        [
            (r, -0.2),
            (r + 0.09, -0.29),
            (r + 0.7, -0.29),
            (r + 0.82, -0.19),
            (r + 0.82, 0.29),
            (r + 0.76, 0.36),
            (r + 0.06, 0.36),
            (r, 0.3),
        ],
        0,
        22.5,
    )
    for x in (0.12,):
        p.arc(L, r + x - 0.034, r + x + 0.034, -0.31, -0.282, 0, 22.5)
    p.arc(B, r + 0.805, r + 0.84, 0.205, 0.25, 0, 22.5)
    if p.lod < 2:
        for i in range(3):
            a = i * 7.5
            p.arc(B, r - 0.012, r + 0.015, -0.2, 0.29, a, a + 0.11, 1)
            p.arc(B, r + 0.815, r + 0.83, -0.18, 0.27, a, a + 0.11, 1)
            p.arc(M, r + 0.06, r + 0.72, 0.36, 0.37, a + 0.12, a + 7.48, 4)
    p.wedge(r, r + 0.82, -0.29, 0.36, 0, 22.5)


def machine(p):
    n = (16, 12, 8)[p.lod]
    profile = [
        (0.025, 4.6),
        (0.79, 6.37),
        (1.2, 6.8),
        (1.62, 9.3),
        (2.09, 14.7),
        (1.94, 17.4),
        (1.46, 18.55),
        (0.17, 19),
    ]
    for i in range(n):
        a, b = 360 * i / n, 360 * (i + 1) / n
        # Separate blades expose slivers of the illuminated core.
        rows = []
        for r, z in profile:
            d = 0.91 if i % 4 == 0 else 1
            rows.append(
                [
                    polar(r * k * d, ang, z)
                    for k, ang in ((0.73, a + 0.25), (1, a + 0.25), (1, b - 0.25), (0.73, b - 0.25))
                ]
            )
        p.solid(rows, [B, G, B, M])
        if i % 4 == 0 or not p.lod:
            for k, mat, w in ((0.995, B, 0.8), (0.96, M, 1.8)):
                p.solid(
                    [
                        [polar(r * f, ang, z) for f, ang in rect(k - 0.04, k + 0.02, a - w, a + w)]
                        for r, z in profile
                    ],
                    mat,
                )
    for i in range(4):
        a = i * 90 + 18
        p.solid(
            [
                [polar(r + dx, a, z, y) for dx, y in chamfer(w, h, min(w, h) * 0.42)]
                for r, z, w, h in (
                    (0.08, 4.75, 0.045, 0.02),
                    (0.98, 6.42, 0.09, 0.13),
                    (1.87, 9.3, 0.16, 0.19),
                    (2.24, 14.4, 0.14, 0.12),
                    (1.98, 17.42, 0.07, 0.07),
                )
            ],
            B,
        )
        p.solid(
            [
                [polar(r + dx, a, z, y) for dx, y in rect(-0.03, 0.026, -w, w)]
                for r, z, w in (
                    (0.13, 4.83, 0.012),
                    (1.071, 6.42, 0.045),
                    (2.035, 9.3, 0.069),
                    (2.38, 14.4, 0.039),
                    (2.05, 17.42, 0.02),
                )
            ],
            L,
        )
    p.arc(G, 0.02, 0.71, 6.4, 18.5, 0, 360, 4 * p.N)
    for z, r in ((6.73, 1.14), (7.98, 1.405), (11.74, 1.845), (14.41, 2.067), (17.62, 1.86)):
        for i in range(8):
            a = i * 45
            p.arc(L if z == 7.98 else M, r - 0.08, r + 0.008, z, z + 0.055, a + 2, a + 42, p.N // 2)
            p.arc(B, r - 0.12, r + 0.017, z + 0.067, z + 0.112, a, a + 45, p.N // 2)
            if not p.lod:
                for j in range(4):
                    p.arc(B, r - 0.04, r + 0.027, z - 0.105, z - 0.03, a + 5 + j * 3, a + 6 + j * 3, 1)
    for r, z, w, h in ((0.035, 4.6, 1.23, 6.85), (1.23, 6.85, 2.09, 14.7), (2.09, 14.7, 1.48, 18.6)):
        p.hulls.append(
            ([polar(rad, a, zz) for rad, zz in ((r, z), (w, h)) for a in (45, 135, 225, 315)], FACES)
        )


def gate(p):
    # Half of a pentagonal portal. Mirror by turning 180 degrees around Z.
    for x, w, mat, t in (
        (0, 0.51, M, 0.46),
        (-0.21, 0.32, C, 0.32),
        (-0.39, 0.056, M, 0.18),
        (-0.43, 0.05, B, 0.45),
    ):
        p.solid(
            [
                [(x + dx, y + dy * sy, z + dy * sz) for dx, dy in rect(-w / 2, w / 2, 0, t)]
                for y, z, sy, sz in (
                    (2.54, 0, 1, 0),
                    (2.54, 3.54, 1, 0.28),
                    (2.04, 4.23, 0.54, 1),
                    (0, 4.23, 0, 1),
                )
            ],
            mat,
        )
    if not p.lod:
        for i in range(4):
            h = 0.28 + i * 0.84
            p.box(B, (-0.412, 2.77, h), (0.069, 0.409, 0.105))
            p.box(G, (-0.445, 2.77, h), (0.018, 0.28, 0.053))
    p.hulls.append(([(x, y, z) for z in (0, 4.25) for x, y in rect(-0.42, 0.25, 2.54, 3)], FACES))
    p.hulls.append(([(x, y, z) for z in (4.23, 4.66) for x, y in rect(-0.42, 0.25, 0, 2.54)], FACES))


def door(p):
    p.box(M, (0, 0, 2.3), (0.22, 5, 4.6), collision=True)
    for s in (-1, 1):
        p.box(D, (-0.14, s * 1.25, 2.3), (0.09, 2.38, 4.48))
        p.box(B, (-0.2, s * 0.087, 2.3), (0.05, 0.074, 4.5))
        p.box(M, (-0.23, s * 0.086, 2.98), (0.012, 0.036, 1.05))
        if not p.lod:
            for z in (0.224, 2.26, 4.36):
                p.box(B, (-0.205, s * 2.186, z), (0.047, 0.434, 0.117))
                p.box(M, (-0.227, s * 2.18, z), (0.017, 0.291, 0.064))
            for z in (1.21, 1.34, 1.47):
                p.box(B, (-0.204, s * 0.411, z), (0.041, 0.35, 0.038))
        if p.lod < 2:
            for i in range(6):
                p.box(M, (-0.19, s * 1.3, 0.44 + i * 0.72), (0.025, 2.2, 0.026))


def lamp(p):
    for r, z, h, mat in (
        (0.42, 0, 0.065, B),
        (0.34, 0.06, 0.12, G),
        (0.09, 0.18, 1.04, L),
        (0.25, 1.23, 0.045, B),
    ):
        p.arc(mat, 0.012, r, z, z + h, 0, 360, 3 * p.N)
    for a in range(0, 360, 120):
        p.solid(
            [
                [polar(r + x, a, z, y) for x, y in rect(-0.043, 0.043, -0.043, 0.043)]
                for r, z in ((0.28, 0.1), (0.14, 0.37), (0.19, 1.2), (0.26, 1.38))
            ],
            C,
        )
    p.hulls.append(([(x, y, z) for z in (0, 1.35) for x, y in rect(-0.23, 0.23, -0.23, 0.23)], FACES))


def wall(p):
    p.box(M, (0.22, 0, 2), (0.36, 4, 4), collision=True)
    for s in (-1, 1):
        p.box(D, (0, s * 1.015, 2), (0.1, 1.94, 3.96))
        p.box(B, (-0.06, s * 1.95, 2), (0.04, 0.04, 4))
        if not p.lod:
            for h in (0.18, 3.54):
                p.box(M, (-0.056, s * 0.997, h), (0.019, 1.84, 0.072))
                p.box(B, (-0.068, s * 0.997, h), (0.012, 1.64, 0.019))
            p.box(M, (-0.062, s * 0.131, 1.853), (0.024, 0.052, 3.22))
            p.box(B, (-0.074, s * 0.13, 0.451), (0.009, 0.051, 0.372))
    p.box(L, (-0.06, 0, 3.52), (0.028, 1.65, 0.043))


def tile(p):
    # Fractured, uneven flags with rolled edges over a continuous waterproof bed.
    rng = random.Random(72)
    p.box(M, (0, 0, -0.17), (4, 4, 0.26), collision=True)
    for i in range(2):
        for j in range(2):
            x, y = i * 2 - 2, j * 2 - 2
            size = 2
            pts = [(x + a, y + b) for a, b in rect(0.006, size - 0.006, 0.006, size - 0.006)]
            if p.lod < 2:
                m, n = rng.uniform(0.14, 0.74), rng.uniform(1, 1.9)
                paths = [
                    pts[:2]
                    + [(x + 1.994, y + n), (x + 1.1, y + 0.86), (x + 0.82, y + 1), (x + 0.006, y + m)],
                    [(x + 0.006, y + m), (x + 0.82, y + 1), (x + 1.1, y + 0.86), (x + 1.994, y + n)]
                    + pts[2:],
                ]
            else:
                paths = [pts]
            for path in paths:
                h = rng.uniform(-0.009, 0.004)
                p.solid(
                    [
                        [(x + 1 + (a - x - 1) * scale, y + 1 + (b - y - 1) * scale, z) for a, b in path]
                        for scale, z in ((1, -0.07), (0.995, h - 0.018), (0.976, h))
                    ],
                    D,
                )
    p.hulls[0] = ([(x, y, z) for z in (-0.3, 0) for x, y in rect(-2, 2, -2, 2)], FACES)


def facade(p):
    # One bay of backing wall with an inset tall dark pane, the same span as a balcony tile.
    p.arc(M, 22.26, 22.7, 0, 16, -7.5, 7.5)
    for s in (-1, 1):
        p.box(D, polar(22.15, s * 5.7, 8), (0.46, 1.29, 16), s * 5.7)
        p.box(B, polar(21.9, s * 4.25, 8), (0.06, 0.08, 16), s * 4.25)
    for z in (0, 6):
        p.arc(G, 22.18, 22.27, z + 0.42, z + 5.29, -4.1, 4.1)
        p.arc(M, 22.1, 22.2, z + 4.57, z + 4.64, -2.36, 2.36)
        if p.lod < 2:
            for a in (-3, -1, 1, 3):
                p.box(M, polar(22.14, a, z + 2.9), (0.14, 0.07, 4.94), a)
        # Recessed windows, curved stone reveals and overlapping lintels.
        for sign in (-1, 1):
            for m, dx, dy, w in ((C, 0, 0, 0.117), (B, -0.111, -0.164, 0.036)):
                rows = []
                for t in steps(p.N + 1):
                    y = sign * (1.744 + dy) * (1 - t**4)
                    x = 21.969 - 0.25 * t**5 + dx
                    rows.append([(x + a, y + b, z + 0.29 + 5.047 * t) for a, b in chamfer(w, w, 0.29 * w)])
                p.solid(rows, m)
            for h, d, w, m in ((0.459, 0.31, 0.662, D), (0.77, 0.339, 0.619, B), (4.31, 0.416, 0.49, D)):
                p.box(m, (22.01 - d * 0.47, sign * 2.174, z + h), (d, w, 0.111 if m == B else 0.428))
            if p.lod < 2:
                p.box(M, (21.871, sign * 2.166, z + 2.55), (0.198, 0.307, 3.346))
                p.box(B, (21.742, sign * 2.166, z + 2.55), (0.078, 0.128, 3.1))
                p.box(L, (21.686, sign * 2.166, z + 3.03), (0.053, 0.035, 1.724))
                for h in (1.121, 2.127, 3.96):
                    p.box(D, (21.69, sign * 2.166, z + h), (0.124, 0.364, 0.103))
        for h, mat, w in ((0.285, D, 0.355), (0.541, B, 0.071), (4.64, M, 0.153), (5.391, B, 0.091)):
            p.arc(mat, 21.82, 22.214, z + h - w / 2, z + h + w / 2, -5.24, 5.24, p.N)
    for sign in (-1, 1):
        p.box(D, (22.09, sign * 1.64, 13.57), (0.51, 2.568, 4.671))
        p.box(B, (21.811, sign * 1.54, 13.61), (0.123, 0.14, 4.433))
        if p.lod < 2:
            for j in range(4):
                p.box(M, (21.828, sign * 1.697, 11.86 + j * 0.202), (0.047, 1.897, 0.11))
    p.box(G, (21.979, 0, 13.45), (0.226, 0.633, 4.71))
    p.box(L, (21.844, 0, 13.85), (0.074, 0.05, 2.741))
    p.wedge(22.1, 22.7, 0, 16, -7.5, 7.5)


def lintel(p, upper=False):
    base = 6 if upper else 0
    if upper:
        p.arc(D, 22, 22.7, 0, 6, -7.5, 7.5)
        p.wedge(22, 22.7, 0, 6, -7.5, 7.5)
    p.arc(D, 22, 22.7, base + 4.6, 16, -7.5, 7.5)
    p.wedge(22, 22.7, base + 4.6, 16, -7.5, 7.5)
    for s in (-1, 1):
        p.box(M, (22.34, s * 2.75, base + 2.3), (0.72, 0.5, 4.6), collision=True)
    p.arc(B, 21.95, 22, base + 4.84, base + 4.98, -7.45, 7.45)
    for sign in (-1, 1):
        for j in range(2):
            rows = []
            for t in steps(p.N):
                y = sign * (2.674 - 0.19 * j) * (1 - t**3)
                z = base + 4.734 + 4.073 * t - 0.14 * j
                rows.append(
                    [
                        (21.831 + x, y + v * (1 - t), z + v * t)
                        for x, v in rect(-0.159, 0.22, -0.12 if not j else -0.03, 0.12 if not j else 0.03)
                    ]
                )
            p.solid(rows, C if not j else B)
        if p.lod < 2:
            for i in range(3):
                y = sign * (0.374 + i * 0.532)
                p.box(M, (21.881, y, base + 6.143), (0.303, 0.396, 2.079 - i * 0.326))
                p.box(B, (21.719, y, base + 6.338), (0.067, 0.051, 1.66 - i * 0.33))
    for z in (base + 4.98, base + 9.04):
        p.arc(M, 21.599, 22.07, z, z + 0.185, -7.42, 7.42, p.N)
        p.arc(B, 21.58, 21.68, z + 0.064, z + 0.119, -7.42, 7.42, p.N)


def roof(p):
    p.lathe(M, [(22.5, 15.95), (12, 20), (12, 20.4), (22.5, 16.35)], -7.5, 7.5)
    p.arc(B, 11.87, 12.17, 19.83, 20.5, -7.5, 7.5)
    p.hulls.append(
        (
            [
                polar(r, a, h + dz)
                for dz in (0, 0.4)
                for r, h, a in ((12, 20, -7.5), (22.5, 15.95, -7.5), (22.5, 15.95, 7.5), (12, 20, 7.5))
            ],
            FACES,
        )
    )


def vault(p):
    p.solid(
        [
            [(x + dx, dy, z) for dx, dy in chamfer(w, w, 0.09)]
            for x, z, w in ((21.63, 6, 0.49), (21.72, 8, 0.35), (22, 10.05, 0.44))
        ],
        D,
    )
    for y, thick, mat in ((0, 0.41, D), (-0.43, 0.034, B), (0.43, 0.034, B), (0.14, 0.044, M)):
        p.solid(
            [
                [
                    (22.0 - 10 * (1 - cos(t * pi / 2)) + x, y + dy, 10 + 10 * sin(t * pi / 2) + x * t)
                    for x, dy in rect(-0.27, 0.28, -thick, thick)
                ]
                for t in steps(p.N * 2)
            ],
            mat,
        )
    p.hulls.append(([(x, y, z) for z in (6, 16) for x, y in rect(21.3, 22, -0.4, 0.4)], FACES))


KIT = {
    "Rippe": rib,
    "Lichtrippe": lambda p: rib(p, True),
    "Absturz": ruin.wreck,
    "Bruch": lambda p: ruin.rubble(p, 81),
    "Schale": lambda p: ruin.rubble(p, 413),
    "Harz": ruin.resin,
    "Bruchboden": ruin.cracked,
    "Galerie": gallery,
    "GalerieOffen": lambda p: gallery(p, rail=False),
    "Absatz": landing,
    "Treppe": stair,
    "Ring": orbit,
    "RingAussen": lambda p: orbit(p, 9),
    "Spindel": machine,
    "Torhaelfte": gate,
    "Tuer": door,
    "Leuchte": lamp,
    "Wand": wall,
    "Boden": tile,
    "Bogenwand": facade,
    "Dachschale": roof,
    "Gewoelbe": vault,
    "Sturz": lintel,
    "SturzOben": lambda p: lintel(p, True),
}


def courtyard():
    """Asset, position, XYZ rotation in degrees. Identical poses for all three states."""
    for x in range(-24, 25, 4):
        for y in range(-24, 25, 4):
            if math.hypot(x, y) < 25.5:
                yield (
                    "Bruchboden" if (13 * x + 7 * y) // 4 % 7 in (2, 4) else "Boden",
                    (x, y, 0),
                    (0, 0, 90 * ((3 * x + y) // 4 % 4)),
                )
    for a in range(0, 360, 15):
        rot = (0, 0, a)
        if a not in (60, 105, 240, 270, 285, 300, 315):
            yield "Dachschale", (0, 0, 0), rot
        yield "GalerieOffen" if a == 180 else "Galerie", (0, 0, 0), rot
        if a % 30 == 15:
            yield ("Lichtrippe" if a in (45, 135, 225) else "Rippe"), polar(17.82, a, 0), rot
            yield "Gewoelbe", (0, 0, 0), (0, 0, a + 7.5 if a in (75, 285, 315) else a)
        if a in (0, 60, 180, 270, 75, 285, 315):
            h = 6 if a in (75, 285, 315) else 0
            yield "SturzOben" if h else "Sturz", (0, 0, 0), rot
            for t in (0, 180):
                yield "Torhaelfte", polar(22, a, h), (0, 0, a + t)
            if a in (270, 0, 315):
                yield "Tuer", polar(22.35, a, h), rot
            continue
        yield "Bogenwand", (0, 0, 0), rot
    yield from ruin.deposits()
    yield "Absatz", (0, 0, 0), (0, 0, 180)
    yield "Treppe", (0, 0, 0), (0, 0, 187.5)
    yield "Spindel", (0, 0, 0), (0, 0, 8)
    for key, z, tilt in (("Ring", 9.25, -5), ("RingAussen", 12.3, 6)):
        for i in range(14):
            yield key, (0, 0, z), (0, tilt, (i + 2) * 22.5 + (14 if key == "Ring" else 104))
