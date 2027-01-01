"""Old swamp paving and repairs inside the outer wall. Local X runs along the tyre tracks."""

from itertools import pairwise
from math import atan2, cos, degrees, hypot, pi, sin
from random import Random

import cult
from forms import chamfer, polar, rect, steps
from mathutils import Vector
from metal import A, O, R, S, block, pipe

PIT = (-63.88, 123.2)
SLOPE = 8 / 102


def cutbank(p):
    # This one piece spans both sloping six-metre banks that meet inside the pit.
    ox, oy = PIT
    corners = [(-74, 118), (-43, 118), (-43, 130), (-74, 130)]
    angles = [atan2(y - oy, x - ox) % (2 * pi) for x, y in corners]
    for i, a in enumerate(angles):
        b = angles[(i + 1) % 4]
        if b < a:
            b += 2 * pi
        rows = []
        for t in steps(6 * p.N):
            theta = a + (b - a) * t
            dx, dy = cos(theta), sin(theta)
            length = (corners[i][1] - oy) / dy if i % 2 == 0 else (corners[i][0] - ox) / dx
            rows.append([(dx * r, dy * r, dy * r * SLOPE + z) for r, z in rect(2.2, length, -0.51, 0)])
        p.solid(rows, "Erde")
    for x0, x1, y0, y1 in (
        (-74, ox - 2.2, 118, 130),
        (ox + 2.2, -43, 118, 130),
        (ox - 2.2, ox + 2.2, 118, oy - 2.2),
        (ox - 2.2, ox + 2.2, oy + 2.2, 130),
    ):
        p.hulls.append(
            (
                [(x - ox, y - oy, z + (y - oy) * SLOPE) for z in (-0.51, 0) for x, y in rect(x0, x1, y0, y1)],
                cult.FACES,
            )
        )


def broken_spire(p):
    # One battered prong. The intact one still defines the old silhouette.
    rows = []
    for z, rx, ry in (
        (0, 1, 1.5),
        (3.4, 1, 1.5),
        (3.85, 1, 1.5),
        (4.11, 1, 1.5),
        (4.88, 1, 1.5),
        (5.42, 1, 1.5),
        (19, 1, 1.5),
        (26, 0.91, 1.42),
        (27.1, 0.867, 1.37),
        (28.7, 0.799, 1.28),
    ):
        rows.append(
            [
                (x, y, z + ([0.42, -0.19, 1.52, -0.72, 0.35, -0.64, 1.47, 0.56][j] if z > 28 else 0))
                for j, (x, y) in enumerate(chamfer(rx, ry, 0.14))
            ]
        )
    for k, j in enumerate((2, 3, 4)):
        x, y, z = rows[j][1]
        rows[j][1] = (x - (0.24, 0.64, 0.31)[k], y, z)
        x, y, z = rows[j][2]
        rows[j][2] = (x, y + (0.42, 0.77, 0.23)[k], z)
    p.solid(rows, "Keramik")
    for j in range(1, 5):
        p.slots[j * 8 + 1] = "Bruchkern"
    p.slots[-1] = "Bruchkern"
    for s in (-1, 1):
        p.box("Kante", (s * 0.83, -1.398, 14.4), (0.093, 0.14, 26.8))
        p.beam("Keramik", (s * 1.74, 0, 0), (s * 0.79, 0, 19), 0.54)
    p.box("Glas", (0, -1.484, 14.5), (0.72, 0.111, 21))
    p.box("Licht", (0, -1.55, 19), (0.053, 0.038, 9))
    rng = Random(81)
    for i in range(9):
        x, y = rng.uniform(-0.68, 0.68), rng.uniform(-1.07, 1.07)
        h = rng.uniform(0.36, 2.42)
        pipe(p, "Altmetall", [(x, y, 27), (x, y, 28.68), (x + 0.27 * sin(i), y + 0.23, 28.71 + h)], 0.061, 5)
    cult.hull(p, (-1, -1.5, 0), (1, 1.5, 30.23))


def patina(p):
    # Clusters of sediment run down from a horizontal joint. Local front +Y.
    rng = Random(167)
    for i in range((34, 16, 6)[p.lod]):
        x = rng.uniform(-1.42, 1.42)
        h = rng.uniform(0.28, 3.8) * (1 - 0.42 * abs(x))
        width = rng.uniform(0.021, 0.126)
        d = i * 0.0012
        rows = []
        for t in steps(p.N):
            r = width * (0.03 + (1 - t) ** 3 + 0.16 * rng.random())
            rows.append(
                [(x + u + 0.021 * sin(11 * t + i), d + v, -h * t) for u, v in rect(-r, r, -0.017, 0.006)]
            )
        p.solid(rows, ("Nassstein", "Bruchkern", "Erde", "Rinde")[i % 4])
    cult.hull(p, (-1.4, 0, -0.08), (1.4, 0.03, 0))


def patch(p, mode):
    if mode == 2:
        # A bent sheet between intact edge lips. No flat backer across the depression.
        rows = []
        for t in steps(p.N * 2):
            y = (t - 0.5) * 4
            dent = 0.55 * sin(t * pi) ** 2 * (1 + 0.154 * sin(19 * t))
            rows.append([(x - dent * (1 - abs(z) * 0.29), y, z) for x, z in rect(-0.427, 0.427, -2, 2)])
        p.solid(rows, R)
        for z in (-1.6, 0.01, 1.46):
            pipe(
                p,
                S,
                [
                    (
                        0.45 - 0.55 * sin(t * pi) ** 2 * (1 + 0.154 * sin(19 * t)) * (1 - abs(z) * 0.29),
                        4 * t - 2,
                        z + 0.19 * sin(6 * t),
                    )
                    for t in steps(p.N * 2)
                ],
                0.091,
                6,
            )
        cult.hull(p, (-0.46, -2, -2), (0.46, 2, 2))
        return
    p.box(S, (0, 0, 0), (0.88, 4, 4), collision=True)
    for side in (-1, 1):
        for j in range(3):
            y = j * 1.31 - 1.31
            p.box((R, S, "Altmetall")[(mode + j) % 3], (0.45 * side, y, 0), (0.066, 1.26, 3.87))
            if mode == 1:
                for i in range(4):
                    p.box(A, (0.494 * side, y - 0.51 + i * 0.32, 0), (0.043, 0.047, 3.77))
            else:
                p.beam(A, (side * 0.51, y - 0.55, -1.86), (side * 0.51, y + 0.55, 1.86), 0.089)
        if mode == 0:
            for j in range(2):
                block(
                    p, (R, A)[j], (0.55 * side, 0.41 - j, 0.71 - j * 1.62), (0.088, 2.44, 1.32), radius=0.036
                )
                for dy in (-1.05, 1.05):
                    for dz in (-0.51, 0.51):
                        cult.nut(p, (0.609 * side, 0.41 - j + dy, 0.71 - j * 1.62 + dz), (side, 0, 0), 0.067)
        for z in (-1.89, 1.88):
            p.box(O, (0.518 * side, 0, z), (0.066, 4, 0.114))


def puddle(p):
    for j in range(3 if p.lod < 2 else 1):
        n = 5 * p.N
        edge = []
        for i in range(n):
            angle = 2 * pi * i / n
            r = (1 + 0.11 * sin(5 * angle) + 0.17 * cos(3 * angle) + 0.044 * sin(13 * angle)) * (
                1 if not j else 0.23
            )
            edge.append((2.26 * r * cos(angle) + 2 * j, 1.14 * r * sin(angle) - 0.61 * j))
        for mat, k, z in (("Nassstein", 1.17, 0.003), ("Wasser", 1, 0.009)):
            p.solid([[(x * k, y * k, h) for x, y in edge] for h in (-0.03, z)], mat)
    cult.hull(p, (-1, -0.44, -0.02), (1, 0.44, 0))


def tracks(p):
    rng = Random(76)
    for sign in (-1, 1):
        y = sign * 1.29
        for offset, mat, r, z in (
            (0, "Nassstein", 0.364, 0.002),
            (-0.29, "Erde", 0.048, 0.024),
            (0.29, "Erde", 0.049, 0.021),
        ):
            rows = []
            for t in steps(2 * p.N):
                rows.append(
                    [
                        (
                            8 * t - 4,
                            y + offset + dy + 0.046 * sin(t * pi * 2) + rng.uniform(-0.041, 0.041),
                            dz + rng.uniform(-0.007, 0.014),
                        )
                        for dy, dz in rect(-r, r, -0.05, z)
                    ]
                )
            p.solid(rows, mat)
        if p.lod < 2:
            for j in range(p.N * 3):
                x = rng.uniform(-3.92, 3.92)
                yy = y + rng.choice((-1, 1)) * rng.uniform(0.34, 0.72)
                r = rng.uniform(0.028, 0.114)
                p.solid(
                    [
                        [(x + dx * k, yy + dy * k, z) for dx, dy in chamfer(r, 0.71 * r, 0.33 * r)]
                        for k, z in ((1, -0.027), (0.83, 0.013), (0.32, r * 0.44))
                    ],
                    "Schiefer" if j % 3 else "Nassstein",
                )
            for j in range(24):
                for s in (-1, 1):
                    p.box(
                        "Erde",
                        (-3.89 + j / 3, y + s * 0.12 + 0.046 * sin(j * pi / 12), 0.007),
                        (0.088, 0.246, 0.017),
                        s * 27,
                    )
    cult.hull(p, (-4, -1.61, -0.025), (4, 1.61, 0.01))


def grass(p):
    rng = Random(56)
    for i in range((53, 23, 7)[p.lod]):
        x, y = rng.uniform(-1.31, 1.31), rng.uniform(-0.106, 0.106)
        a = rng.uniform(-pi, pi)
        h = rng.uniform(0.11, 0.49)
        r = rng.uniform(0.011, 0.038)
        p.solid(
            [
                [
                    (x + dx * cos(a) - dy * sin(a), y + dx * sin(a) + dy * cos(a), z)
                    for dx, dy in ((-k, t), (0.01 * k, t + 0.009), (k, t))
                ]
                for k, t, z in ((r, 0.0, -0.045), (r * 0.69, 0.046, h * 0.61), (0.002, h * 0.49, h))
            ],
            "Polster" if i % 3 else "Flicken",
        )
    cult.hull(p, (-1, -0.07, -0.04), (1, 0.07, 0.012))


def portal(w):
    w.zone = "raum1_eingangshalle"
    rng = Random(72)
    for x in (-42.5, -39.5, -36.5, -33.5):
        for z in (3.6, 7.2, 10.8, 14.4, 18) if abs(x + 38) > 3 else (11.33, 14.66, 18):
            if rng.random() < 0.77:
                w.put(
                    "Laufspur",
                    (x, 63.009, z - 0.07),
                    0,
                    (rng.uniform(0.48, 0.97), 1, rng.uniform(0.49, 1.21)),
                )
    for s in (-1, 1):
        for j in range(5):
            x = -38 + 8 * s
            w.put("Laufspur", (x, 65.502, 3.8 + j * 3.73), 0, (0.59, 1, rng.uniform(0.83, 1.73)))
            w.put(
                "SM_P_Moos",
                (x + rng.uniform(-0.51, 0.51), 65.54, 0.36 + j * 0.62),
                0,
                (1.44, 1.82, 0.58),
                roll=-90,
            )
        for j in range(10):
            x = -38 + s * rng.uniform(3.21, 6.21)
            z = rng.uniform(15.7, 18.3)
            w.put("SM_P_UferRanke", (x, 63.32, z), 90, (rng.uniform(1, 2.52), 1.45, 1.48), pitch=-85)
            w.put("SM_P_Moos", (x, 63.035, z - 0.84), 0, (1.74, 1.31, 0.68), roll=-90)
        for j in range(5):
            x = -38 + s * (6.26 + j * 0.86)
            w.put("Hoch_Bruch", (x, 65.74 + rng.uniform(-0.4, 0.8), 0.04), j * 98, (0.6, 0.68, 0.78))
            w.put("SM_Kriechwurzel", (x, 66.1, 0.046), j * 65, (2.21, 2.84, 2), minLOD=1)
            w.put("Gras", (x, 66.5, 0.04), 26 * j)
        for j in range(3):
            x = -38 + s * (4.41 + 0.84 * j)
            w.put("SM_P_Moos", (x, 63.06, 5.23 + j * 1.1), 0, (1.78, 1.38, 0.67), roll=-90)
        for j in range(4):
            w.put(
                "SM_P_UferRanke",
                (-38 + s * (6.83 + j * 0.56), 65.57, 9.81 + j * 1.11),
                90,
                (2.1, 1.6, 2.51),
                pitch=-86,
            )
    for x, y, z in ((-43.13, 64.45, 4.71), (-33.61, 63.014, 7.22), (-45.95, 65.53, 7.14)):
        w.put("Laufspur", (x, y, z), 0, (1.25, 1.5, 0.94))
    w.area((-39, 70, 6), (-38, 63, 7), 292, 6, (0.51, 0.62, 0.48))


def field(w):
    w.zone = "aussen_hof"
    rng = Random(264)
    # Paving survives around the original buildings and on short stretches of service road.
    for x in range(-86, 65, 4):
        for y in range(-62, 87, 4):
            if (
                -66 < x < -26
                and -42 < y < 20
                or -46 < x < -30
                and 17 <= y <= 65
                or -81 < x < -62
                and -10 < y < 17
                or -29 < x < 30
                and -27 < y < 49
                or -69 < x < -41
                and 13 < y < 40
                or -58 < x < -18
                and y >= 62
                or 35 < x < 49
                and 4 < y < 20
            ):
                continue
            d = min(
                hypot(x - 42, y - 12),
                hypot(x - 40, y - 42),
                hypot(x + 22, y + 34),
                hypot(x + 68, y - 39),
                hypot(x - 12, y - 62),
            )
            chance = 0.61 if d < 14 else 0.36 if d < 22 or abs(y) < 5 or abs(x) < 6 else 0.103
            if rng.random() < chance:
                w.put(
                    rng.choice(("Hoch_Boden", "Hoch_Bruchboden", "Hoch_Bruchboden")),
                    (x, y, rng.uniform(-0.014, 0.016)),
                    90 * rng.randrange(4),
                    (1, 1, 0.52),
                )
                if rng.random() < 0.73:
                    w.put(
                        "Gras",
                        (x + 0.34, y + 1.98, 0.006),
                        rng.uniform(-4, 4),
                        (rng.uniform(0.48, 1.41), 1, rng.uniform(0.57, 1.28)),
                    )
                if rng.random() < 0.18:
                    w.put("SM_P_Moos", (x - 0.23, y + 1.77, 0.018), rng.uniform(0, 360), (2.6, 1.9, 1))
            elif rng.random() < 0.16:
                w.put(
                    "Pfuetze",
                    (x, y, -0.021 + rng.random() * 0.01),
                    rng.uniform(0, 360),
                    (rng.uniform(0.51, 1.79), rng.uniform(0.71, 2), 1),
                )
    for line in (
        ((-38, 88), (-38, 65)),
        ((-26, 81), (33, 68), (52, 54), (53, 6), (62, -1)),
        ((46, 0), (26, 0)),
        ((49, -5), (44, -47), (33, -52), (3, -53), (0, -65)),
        ((0, -28), (0, -54)),
        ((-59, 79), (-75, 61), (-75, 21)),
        ((-76, -16), (-71, -48), (-47, -56), (-18, -54)),
    ):
        for a, b in pairwise(line):
            dx, dy = b[0] - a[0], b[1] - a[1]
            length = hypot(dx, dy)
            n = round(length / 8)
            angle = degrees(atan2(dy, dx))
            for i in range(n):
                t = (i + 0.5) / n
                x, y = a[0] + t * dx, a[1] + t * dy
                w.put(
                    "Fahrspur",
                    (x, y, 0.024 if y > 62 and -58 < x < -18 else -0.009),
                    angle,
                    (length / n / 8, 1, 1),
                )
                if i % 3 == 0:
                    w.put(
                        "Pfuetze",
                        (x + 0.67, y, 0.028 if y > 62 and -58 < x < -18 else 0.001),
                        angle + 17,
                        (0.71, 0.56, 1),
                    )
    # Broken equipment islands sit off the quest routes. Only cover receives gameplay collision.
    positions = [
        (-49, 77, -41),
        (-26, 70, 16),
        (-69, 68, 31),
        (-69, 24, -29),
        (-72, -29, 26),
        (-59, -43, 3),
        (-33, -49, -8),
        (-17, -34, 22),
        (-7, -46, -6),
        (12, -37, 24),
        (27, -54, 5),
        (48, -35, 31),
        (57, -15, 14),
        (41, -8, -17),
        (53, 20, 3),
        (43, 32, 14),
        (38, 49, -18),
        (21, 65, 2),
        (4, 53, 31),
        (-18, 53, -29),
    ]
    for i, (x, y, a) in enumerate(positions):
        base = Vector((x, y, 0.018))
        w.put("Deckung", base, a, useUCX=True)
        w.put("Hoch_Bruch", base + Vector(polar(1.86, a, 0)), a + 131, (0.62, 0.73, 0.68))
        w.put("Gras", base + Vector(polar(0, a, 0, -0.81)), a)
        w.put("SM_P_Moos", base + Vector(polar(1, a, 0, 0.62)), a + 68, (2.76, 1.75, 1.52))
        w.put("Cult_Kabel", base + Vector(polar(-1.59, a, 0.011, 0.79)), a + 13)
        key = (
            "Quartier_Aggregat",
            "Quartier_Fass",
            "Cult_Kiste",
            "Quartier_Schubkarre",
            "Landing_Werkzeugkasten",
        )[i % 5]
        w.put(key, base + Vector(polar(-2.41, a, 0)), a + i * 61, (0.81, 0.81, 0.82))
        if i % 3 == 0:
            w.put("Lager_Feldlicht", base + Vector(polar(-0.87, a, 0.931)), a)
        if i % 2 == 0:
            w.put(
                "SM_Kriechwurzel", base + Vector(polar(0, a, 0, -0.7)), a + 81, (1.73, 1.78, 1.55), minLOD=1
            )
    w.zone = "aussen_mauer"
    for i in range(3):
        for j in range(2):
            w.put("Cult_Geruest", (63.89, 37 + 4 * i, 4 * j), 180)
            w.put("Tragwerk", (64.89, 37 + i * 4, 4 * j + 3.89), 0, (2, 4, 0.146))
    w.area((61.23, 29.3, 4.52), (66, 29, 1.36), 689, 3, (1, 0.68, 0.37))
    w.area((60.62, 38.3, 5.11), (65, 39, 2.8), 912, 4, (1, 0.58, 0.29))
    w.put("Cult_Plane", (63.68, 40.8, 4.03), 180, (0.81, 1.14, 0.91))
    w.put("Quartier_Aggregat", (61.8, 39.2, 0), 166)
    for y in (35, 39, 43):
        w.put("Cult_Kabel", (62, y, 0.005), 90)
    for x, y in ((62, 27.2), (63, 29.3), (62, 31.11)):
        w.put("Hoch_Bruch", (x, y, 0.016), y * 22, (0.89, 0.81, 1.24))


def cover(p):
    block(p, S, (0, 0, 0.43), (3.41, 1.22, 0.86), radius=0.082, collision=True)
    for y in (-0.62, 0.62):
        for i in range(3):
            block(p, R if i != 1 else A, (1.12 * (i - 1), y, 0.41), (1.041, 0.051, 0.69), radius=0.02)
        p.box("Ocker", (0, y * 1.052, 0.56), (3.36, 0.018, 0.082))
    for x in (-1.43, 1.43):
        p.box(O, (x, 0, 0.45), (0.141, 1.37, 0.91))
    p.box("Altmetall", (0, 0, 0.889), (3.53, 1.34, 0.083))


LANDING = {"Bruchspitze": broken_spire, "Grubenrand": cutbank}
BASTION = {
    "Deckung": cover,
    "Laufspur": patina,
    "Flicken": lambda p: patch(p, 0),
    "Wellblech": lambda p: patch(p, 1),
    "Delle": lambda p: patch(p, 2),
    "Pfuetze": puddle,
    "Fahrspur": tracks,
    "Gras": grass,
}


def routes(w):
    from journey import GRAY

    walk = w.walker(
        {b["zone"] for b in GRAY["boxes"] if b["kind"] != "door"} | {"bodenplatte_porter", "porter_sperre"}
    )
    white = [(-38, 87), (-22, 72), (33, 55), (33, 0), (22, 0), (14, 0), (14, -6), (8, -12)]
    for line in (white, [(0, -22), (0, -65)], [(66, 0), (22, 0)]):
        for a, b in pairwise(line):
            for i in range(501):
                point = Vector((*a, 0)).lerp(Vector((*b, 0)), i / 500)
                assert walk.fits(*point), point
    for target in ((31.6, 12, 0), (65, 46, 0), (58, 2, 0), (-13, -57, 0)):
        assert walk.path((33, 0, 0), target), target
    print("Wave routes OK")


def bank_check(w):
    # Check all visible bank edges and the open centre, including the two adjacent strips.
    from mathutils.bvhtree import BVHTree

    points, faces = [], []
    for obj, row in zip(w.objects, w.rows, strict=True):
        if row["zone"] != "aussen_zufahrt" or row["mesh"] not in (
            "SM_Landing_Grubenrand",
            "SM_Landing_Ufer",
            "SM_Landing_Wasser",
        ):
            continue
        base = len(points)
        points.extend(obj.matrix_world @ v.co for v in obj.data.vertices)
        faces.extend(tuple(base + i for i in face.vertices) for face in obj.data.polygons)
    surface = BVHTree.FromPolygons(points, faces)
    for i in range(180):
        for r in (0, 2.14, 2.23, 3.98):
            angle = 2 * pi * i / 180
            x, y = PIT[0] + r * cos(angle), PIT[1] + r * sin(angle)
            hit = surface.ray_cast(Vector((x, y, 6)), Vector((0, 0, -1)))[0]
            assert (hit is None) == (r < 2.2), (x, y, r, hit)
    print("A1 cut OK")
