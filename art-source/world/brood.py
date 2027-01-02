"""Under Relief. The central 40-m arena and the sight line to the ceiling stay open."""

import math
import random
from math import cos, pi, sin

import cortex
import fixtures
import kit
from build_graybox import FACES
from forms import chamfer, polar, rect, steps
from graybox_layout import CAVE, NEST_Z
from mathutils import Vector
from metal import pipe

D, B, E, F, H = "Erde", "Rinde", "Eihaut", "Nesthaut", "Harzfaden"
PALETTE = {
    "Borke": ((0.048, 0.037, 0.03), 0.79, 0, 0),
    "Bast": ((0.071, 0.05, 0.036), 0.77, 0, 0),
    "Einschnitt": ((0.013, 0.007, 0.005), 0.79, 0, 0),
    "Altbein": ((0.091, 0.104, 0.125), 0.76, 0, 0),
    "Wurzelholz": ((0.03, 0.024, 0.021), 0.71, 0, 0),
    "Elfenbein": ((0.54, 0.43, 0.32), 0.58, 0.08, 0),
    "Restlicht": ((0.63, 0.74, 0.62), 0.4, 0.09, 0.49),
    "Nassstein": ((0.14, 0.11, 0.08), 0.569, 0.015, 0),
    "Schiefer": ((0.12, 0.09, 0.07), 0.646, 0.02, 0),
    D: ((0.08, 0.063, 0.052), 0.48, 0.21, 0),
    B: ((0.165, 0.078, 0.055), 0.64, 0, 0),
    E: ((1, 0.33, 0.076), 0.415, 0, 0.058),
    F: ((0.217, 0.043, 0.039), 0.21, 0.08, 0),
    H: ((0.46, 0.21, 0.048), 0.17, 0.09, 0),
    "Polster": ((0.019, 0.066, 0.079), 0.59, 0.02, 0),
    "Faser": ((0.15, 0.031, 0.12), 0.57, 0.02, 0),
    "Kiemen": ((0.17, 0.16, 0.11), 0.46, 0.04, 0),
    "Blase": ((0.43, 0.39, 0.24), 0.34, 0, 0),
    **{k: kit.PALETTE[k] for k in ("Keramik", "Stein", "Bruchkern", "Altmetall")},
}


def shell(p, material, c, radius, height, seed, tilt=0):
    # Offset each latitudinal ring to make the chambers lean towards the opening.
    k = ((9, 6, 4) if radius > 0.24 else (4, 3, 3))[p.lod]
    rings = []
    for t in steps(k):
        a = 0.025 + t * (pi - 0.05)
        w = radius * sin(a) * (1.02 + 0.12 * cos(a))
        rings.append(
            [
                (
                    c[0] + tilt * t + cos(b) * w * (1 + 0.042 * sin(seed + 5 * b + a)),
                    c[1] + sin(b) * w * (1 + 0.035 * sin(7 * b - a)),
                    c[2] + height * (1 - cos(a)) / 2,
                )
                for b in (j * pi / k for j in range(2 * k))
            ]
        )
    p.solid(rings, material)


def egg(p, x, y, h):
    p.smooth_angle = 68
    r = 0.342 * h
    seed = int(137 * h + 21 * x)
    rng = random.Random(seed)

    def skin(t, a, d=0):
        k = math.sqrt(max(0.0002, 4 * t * (1 - t)))
        R = (
            r
            * k
            * (1.15 - 0.32 * t)
            * (
                0.972
                + 0.076 * sin(a * 5 + 4 * t + seed)
                + 0.027 * cos(a * 7 - t * 9)
                + 0.018 * sin(a * 12 + sin(28 * t))
            )
            + d
        )
        return Vector((x + 0.094 * h * t + R * cos(a), y + 0.034 * sin(3 * t) + R * sin(a), h * t))

    n = ((28, 18, 10) if h > 0.87 else (18, 12, 8))[p.lod]
    p.solid([[skin(0.5 - 0.4999 * cos(pi * t), a * 2 * pi / n) for a in range(n)] for t in steps(n // 2)], E)
    for i in range((8, 5, 3)[p.lod]):
        a = i * 2.399
        peak = 0.29 + 0.21 * cos(i * 27 + seed)

        def cuff(t, u, peak=peak, a=a, i=i):
            return skin(
                0.012 + t * peak,
                a + u * 0.44 * (1 - 0.83 * t) + 0.21 * sin(t * 4 + i),
                0.019 + 0.041 * sin(pi * t) + 0.01 * cos(u * 18),
            )

        p.solid(
            [
                [cuff(t, u) for u in (-1, -0.53, 0, 0.61, 1)]
                + [skin(0.012 + t * peak, a + 0.21 * sin(t * 4 + i), -0.031)]
                for t in steps(p.N)
            ],
            B if i % 2 else F,
        )
    for i in range(((9, 5, 3) if h > 0.87 else (6, 4, 2))[p.lod]):
        a = i * 2.399
        height = rng.uniform(0.43, 0.965)
        twist = rng.uniform(-0.88, 0.97)

        def vein(t, a=a, twist=twist):
            return a + twist * t + 0.115 * sin(13 * t + a) + 0.036 * sin(37 * t + a)

        times = [0.018 + u * (height - 0.018) for u in steps((15, 10, 5)[p.lod])]
        pipe(
            p,
            H if i % 3 else B,
            [skin(t, vein(t), 0.005) for t in times],
            [h * (0.003 + 0.054 * (1 - t / height) ** 2) for t in times],
            (7, 5, 4)[p.lod],
        )
        if not p.lod and h > 0.62 and i % 2 == 0:
            for j in range(2):
                start = height * (0.35 + 0.19 * j)
                pipe(
                    p,
                    H if i % 3 == 0 else F,
                    [
                        skin(start + 0.23 * u, vein(start + 0.23 * u) + (-1) ** j * 0.48 * u, 0.002)
                        for u in steps(7)
                    ],
                    [0.002 + 0.006 * (1 - u) for u in steps(7)],
                    4,
                )
            for j in range(2):
                q = skin(rng.uniform(0.15, 0.43), a + rng.uniform(-0.35, 0.35), 0.005)
                s = rng.uniform(0.008, 0.028)
                shell(p, F if j else H, (q.x, q.y, q.z - s), s, s * 1.83, i)
        if i % 2 == 0:
            end = skin(0.11, a)
            path = [
                Vector((x + r * 1.42 * cos(a), y + r * 1.42 * sin(a), 0.018)).lerp(end, t)
                + Vector((0.018 * sin(t * 9), 0, -0.045 * sin(pi * t)))
                for t in steps(6)
            ]
            pipe(p, B, path, [0.016 + 0.037 * t for t in steps(6)], 6)
    p.hulls.append(([(x + u, y + v, z) for z in (0, h * 0.93) for u, v in rect(-r, r, -r, r)], FACES))


def eggs(p):
    for x, y, h in (
        (-0.906, 0.022, 0.94),
        (-0.15, 0.312, 1.4),
        (0.77, 0.12, 1.06),
        (0.15, -0.429, 0.68),
        (1.06, -0.395, 0.46),
        (-0.568, -0.485, 0.363),
    ):
        egg(p, x, y, h)
    # Interlocking whorls cradle the clutch. Keep their height below the small eggs.
    rng = random.Random(889)
    for i in range((23, 13, 6)[p.lod]):
        a = i * 2.399
        r = rng.uniform(0.72, 1.08)
        x, y = 1.22 * r * cos(a), 0.766 * r * sin(a)
        h = rng.uniform(0.082, 0.218)
        shell(p, ("Polster", B, "Faser", "Kiemen")[i % 4], (x, y, -0.041), h * 0.87, h, i, 0.067 * cos(a))
        if not p.lod and i % 2 == 0:
            shell(p, "Blase", (x + 0.043, y + 0.062, h * 0.37), 0.039, 0.098, i)
    rng = random.Random(582)
    for i in range((16, 10, 5)[p.lod]):
        a = i * 2.39
        r = rng.uniform(0.57, 1.05)
        x, y = 1.19 * r * cos(a), 0.87 * r * sin(a)
        h = rng.uniform(0.046, 0.13)
        shell(p, ("Blase", B, "Polster", F)[i % 4], (x, y, -0.015), h * 0.49, h, i)
    for i in range((18, 10, 5)[p.lod]):
        a = i * 2.399
        r = rng.uniform(0.43, 1.08)
        x, y = 1.1 * r * cos(a), 0.8 * r * sin(a)
        pipe(
            p,
            (B, "Polster", F, "Faser")[i % 4],
            [
                (
                    x + 0.24 * t,
                    y + 0.049 * sin(6 * t + a),
                    0.019 + 0.073 * sin(pi * t) ** 0.6 + 0.022 * sin(17 * t + a),
                )
                for t in steps(p.N)
            ],
            [0.011 + 0.071 * sin(t * pi) for t in steps(p.N)],
            6,
        )
    for i in range((12, 8, 4)[p.lod]):
        a = i * 2.399
        pipe(
            p,
            ("Faser", F, H, "Polster")[i % 4],
            [
                (
                    1.28 * (0.18 + t * 0.82) * cos(a + 0.58 * t),
                    0.98 * (0.18 + t * 0.82) * sin(a + 0.58 * t),
                    0.02 + 0.055 * sin(pi * t) + 0.014 * sin(22 * t),
                )
                for t in steps(p.N)
            ],
            [0.015 + 0.053 * (1 - t) for t in steps(p.N)],
            5,
        )


def root(p):
    # Elliptical arch in the YZ plane. Four metres of clearance under the crown.
    p.smooth_angle = 49
    samples = steps((30, 12, 6)[p.lod])
    for strand in range((7, 4, 2)[p.lod]):
        n = (15 if not strand else 7, 7, 5)[p.lod]
        rows = []
        for t in samples:
            a = pi * t
            phase = strand * 2.39 + 6 * t
            d = 0.274 if strand else 0
            x = 0.21 * sin(2 * a) + d * sin(phase)
            y = 2.73 * math.copysign(abs(cos(a)) ** 0.45, cos(a)) + d * cos(phase)
            z = 4.68 * sin(a) ** 0.39 + 0.09 * sin(8 * a) + d * sin(phase)
            r = (0.243 if not strand else 0.089) * (1 + 0.23 * sin(12 * t + strand))
            rows.append(
                [
                    (x + radius * cos(b), y + radius * sin(b) * cos(a), z + radius * sin(b) * sin(a))
                    for b in (j * 2 * pi / n for j in range(n))
                    for radius in [r * (1 + 0.132 * sin(5 * b + phase * 1.43) + 0.055 * cos(7 * b - 4 * t))]
                ]
            )
        first, face = len(p.v), len(p.f)
        p.solid(rows, "Borke" if strand % 3 != 1 else "Bast")
        cortex.chart(p, first, face, n, len(rows))
        if not strand and not p.lod:
            for k in (0, 4, 7, 11):
                cortex.sweep(
                    p,
                    B if k else "Polster",
                    [row[k] for row in rows],
                    [0.015 + 0.026 * sin(14 * t + k) ** 2 for t in samples],
                    5,
                )
    for sign in (-1, 1):
        for i in range(4):
            x = -0.17 + 0.19 * i
            cortex.sweep(
                p,
                "Bast",
                [
                    (x + off, sign * y, z)
                    for off, y, z in [
                        (-0.86, 2.38, -0.06),
                        (-0.57, 2.58, 0.16),
                        (-0.17, 2.73, 0.63),
                        (0, 2.81, 1.45),
                        (0.17, 2.61, 2.77),
                    ]
                ],
                [0.05, 0.12, 0.17, 0.09, 0.035],
                (10, 7, 5)[p.lod],
            )
    for y in (-2.71, 2.71):
        p.hulls.append(
            ([(x, y + dy, z) for z in (0, 4.52) for x, dy in rect(-0.42, 0.42, -0.33, 0.33)], FACES)
        )
    p.hulls.append(([(x, y, z) for z in (4.22, 4.98) for x, y in rect(-0.4, 0.4, -2.62, 2.62)], FACES))


def growth(p):
    # Tuck the lobes under one another. Only the raised seams show purple.
    rng = random.Random(920)
    p.smooth_angle = 68
    for i in range((12, 7, 4)[p.lod]):
        a = rng.uniform(-1.26, 0.26)
        b = rng.uniform(-0.51, 0.51)
        length = rng.uniform(0.73, 1.53)
        width = rng.uniform(0.116, 0.213)
        h = rng.uniform(0.102, 0.183)
        pts = []
        ridge = []
        for t in steps((12, 7, 4)[p.lod]):
            swell = (0.069 + 0.931 * sin(pi * t) ** 0.52) * (
                0.9 + 0.12 * cos(15 * t + i) + 0.053 * sin(t * 34 + i)
            )
            x = a + length * t
            y = b + 0.129 * sin(i + t * 5) + 0.058 * cos(t * 9 + i)
            z = -0.018 + 0.027 * sin(t * 5 + i)
            row = []
            n = (8, 6, 5)[p.lod]
            for j in range(n):
                theta = 2 * pi * j / n
                k = swell * (1 + 0.07 * sin(8 * t + i + theta * 3))
                row.append((x, y + width * k * cos(theta), z + h * k * (0.28 + sin(theta))))
            pts.append(row)
            ridge.append((x, y + 0.027 * sin(6 * t + i), z + h * swell * 1.24))
        p.solid(pts, ("Polster", "Faser", "Polster", B, "Polster", "Polster")[i % 6])
        if i % 3 == 0 and not p.lod:
            pipe(p, "Faser", ridge, [0.003 + 0.021 * sin(pi * t) ** 0.7 for t in steps(12)], 6)
    for i in range((7, 3, 0)[p.lod]):
        h = rng.uniform(0.069, 0.153)
        shell(
            p,
            ("Kiemen", "Polster", "Blase")[i % 3],
            (rng.uniform(-0.74, 0.61), rng.uniform(-0.51, 0.51), 0.019),
            h * 0.54,
            h,
            i,
        )
    p.box(D, (0, 0, -0.013), (1.85, 0.61, 0.039), collision=True)


def fan(p):
    p.smooth_angle = 58
    for j in range(2):

        def leaf(u, t, j=j):
            a = u * 1.35 + j * 1.37
            w = (0.44 - 0.17 * j) * t * (1 + 0.07 * sin(8 * a))
            return Vector(
                (w * cos(a), w * sin(a), 0.33 - 0.081 * j + 0.08 * t - 0.19 * t * t + 0.029 * sin(12 * a) * t)
            )

        pipe(p, "Polster", [(0, 0, 0), leaf(0, 0)], [0.049, 0.025], 6)
        for k in range(2 * p.N):
            u = -1 + k / p.N
            p.solid(
                [
                    [
                        leaf(v, t) + Vector((0, 0, dz))
                        for t, dz in ((0.05, 0), (0.61, 0.022), (1, 0), (0.62, -0.008), (0.05, -0.019))
                    ]
                    for v in (u, u + 1 / p.N)
                ],
                ["Polster", "Polster", "Kiemen", "Kiemen", "Kiemen"],
            )
            if not p.lod:
                pipe(p, "Kiemen", [(0, 0, 0.19), leaf(u, 0.71), leaf(u, 1)], [0.019, 0.012, 0.003], 4)
    p.hulls.append(([(x, y, z) for z in (0, 0.26) for x, y in rect(-0.06, 0.31, -0.23, 0.25)], FACES))


def resin(p, start, end, drop, seed):
    # Draped sheet, thinning into cords with stretched fluid tips.
    rng = random.Random(seed)
    a, b = Vector(start), Vector(end)

    def edge(t):
        return a.lerp(b, t) - Vector((0, 0, drop * (4 * t * (1 - t)) ** 0.61))

    # Irregular apertures in the skin. Their edges feed the hanging drops.
    normal = (b - a).cross(Vector((0, 0, 1))).normalized()
    for lo, hi in ((0.007, 0.19), (0.19, 0.57), (0.57, 0.991)):
        rows = []
        for f in steps(max(3, p.N // 2)):
            t = lo + (hi - lo) * f
            v = edge(t)
            width = 0.009 + drop * (0.46 - 0.391 * sin(pi * f) ** 0.52) * sin(pi * t) ** 0.54
            top = v + Vector((0, 0, width))
            rows.append([v - normal * 0.008, v + normal * 0.008, top + normal * 0.005, top - normal * 0.005])
        p.solid(rows, H)
    q = steps(p.N)
    for k in range((4, 2, 1)[p.lod]):
        path = [edge(t) + Vector((0.011 * k * sin(t * pi), 0, drop * k * 0.16 * sin(pi * t))) for t in q]
        pipe(p, H, path, [0.012 + drop * 0.046 * (1 - 0.79 * sin(t * pi)) for t in q], 5)
    for i in range((8, 4, 2)[p.lod]):
        t = rng.uniform(0.06, 0.94)
        h = drop * rng.uniform(0.39, 2.4)
        v = edge(t)
        pipe(
            p,
            H,
            [v - Vector((0, 0, h * f)) for f in (0, 0.13, 0.35, 0.85, 0.966, 1)],
            [0.055, 0.019, 0.009, 0.006, 0.02, 0.005],
            5,
        )
        if p.lod == 0:
            pipe(
                p,
                H,
                [edge(t - 0.048), v - Vector((0, 0, h * 0.23)), edge(t + 0.051)],
                [0.018, 0.006, 0.019],
                4,
            )


def web(p):
    p.smooth_angle = 57
    resin(p, (0, -2.62, 0.02), (0.06, 0.57, 0), 1.28, 27)
    resin(p, (0.06, 0.57, 0), (0, 2.63, 0), 0.64, 72)
    p.box(H, (0, 0, -0.014), (0.08, 1.66, 0.067), collision=True)


def crag(p):
    # Shattered, inclined lintel. Preserve the original gameplay hull.
    p.smooth_angle = 59
    rng = random.Random(854)

    def point(u, v, w):
        return (
            u * (1.08 - 0.21 * w) + 0.23 * w,
            v * (1.08 - 0.18 * w) - 0.19 * w,
            w * (1.99 + 0.88 * u - 0.36 * v + 0.056 * sin(8 * v + u)),
        )

    for i in range(6):
        v = (i - 2.5) * 0.622
        border = [
            (x * rng.uniform(0.94, 1.07), v + y * rng.uniform(0.85, 1.12))
            for x, y in chamfer(1.16, 0.41, 0.13)
        ]
        p.solid(
            [
                [point(x * s, y * s, w) for x, y in border]
                for s, w in ((1.08, -0.03), (1.01, 0.32), (0.89, 0.82), (0.92, 0.983))
            ],
            "Wurzelholz",
        )
    for i in range(3):
        for j in range(5):
            u, v = (i - 1) * 0.7, (j - 2) * 0.667
            outline = [
                (x * rng.uniform(0.45, 1.12), y * rng.uniform(0.49, 1.13))
                for x, y in chamfer(0.363, 0.35, rng.uniform(0.035, 0.145))
            ]
            h = rng.uniform(0.98, 1.061)
            p.solid(
                [
                    [point(u + x * s, v + y * s, w) for x, y in outline]
                    for s, w in ((0.99, 0.916), (1, h - 0.013), (0.94, h))
                ],
                "Bruchkern",
            )
            p.slots[-1] = "Elfenbein" if (i + j * 3) not in (0, 3, 7, 9, 10, 14) else "Stein"
            if not p.lod:
                for k in range(2):
                    a, b = rng.choice(outline), rng.choice(outline)
                    if a == b:
                        continue
                    pipe(
                        p,
                        "Wurzelholz",
                        [
                            point(
                                u + a[0] * (1 - t) + b[0] * t + 0.037 * sin(t * 16),
                                v + a[1] * (1 - t) + b[1] * t,
                                h + 0.002,
                            )
                            for t in steps(6)
                        ],
                        0.012,
                        4,
                    )

    # Roots wrap the two long faces and branch out across the capstones.
    # Sample the same paths at every distance so the outline stays in place.
    def buttress(side, end, index, across):
        seed = 8.15 * index + 2.3 * side + 5.85 * end
        length = 0.9 + 0.16 * sin(seed)
        spread = 0.52 + 0.23 * cos(3 * seed)
        size = 0.166 + 0.059 * sin(1.7 * seed)
        q = steps((14, 7, 4)[p.lod])

        def center(t):
            along = across + 0.174 * sin(6.6 * t + seed) + 0.081 * sin(10 * t - seed)
            lift = length * t**1.25
            run = spread * (1 - t) ** 3 - 0.27 * t**7 + 0.052 * sin(9 * t + seed)
            if end:
                return Vector(point(along, side * (1.99 + run - 0.15 * t), lift))
            return Vector(point(side * (1.21 + run - 0.147 * t), along, lift))

        def radius(t):
            return size * (1 - 0.75 * t**4) * (1 + 0.209 * cos(13 * t + seed) + 0.084 * sin(21 * t))

        wood = B if index % 3 == 1 else "Wurzelholz"
        n = (11, 7, 6)[p.lod]
        rings = []
        outward = Vector((0, side, 0) if end else (side, 0, 0))
        for t in q:
            tangent = (center(t + 0.002) - center(max(0, t - 0.002))).normalized()
            across_axis = tangent.cross(outward).normalized()
            front = across_axis.cross(tangent)
            c = center(t)
            ring = []
            for j in range(n):
                b = 2 * pi * j / n
                a = b + 0.51 * sin(seed + 5 * t) + 0.64 * t
                r = radius(t) * (1 + 0.131 * cos(4 * b) + 0.049 * sin(3 * b + 8 * t))
                ring.append(c + r * (front * cos(a) + across_axis * sin(a)))
            rings.append(ring)
        p.solid(rings, wood)
        if p.lod == 0:
            # One fork peels away from the stem and sinks into the next seam.
            k = 1 if index % 2 else -1
            branch = []
            for t in steps(8):
                u = 0.16 + 0.78 * t
                offset = 0.34 * k * sin(t * pi)
                lateral = Vector((offset, 0, 0) if end else (0, offset, 0))
                branch.append(center(u) + lateral + outward * (0.101 - 0.12 * t**3))
            pipe(p, B if index % 3 else "Faser", branch, [size * (0.48 - 0.43 * t) for t in steps(8)], 7)
            for k in (0, -2):
                pipe(
                    p,
                    "Polster" if index % 4 == 0 and not k else B,
                    [row[k] for row in rings],
                    [radius(t) * (0.128 + 0.067 * sin(t * 17 + k)) for t in q],
                    5,
                )
            if index in (1, 4, 6):
                # Small amber blisters follow the seam at a fork.
                for j, r in enumerate((0.042, 0.023, 0.013)):
                    v = rings[6 + j][0] - Vector((0, 0, r * 0.67))
                    shell(p, H, v, r, r * 1.53, seed + j)

        return rings

    def sap(left, right, seed):
        # The threads cling to the exposed flanks instead of passing through the rock.
        if p.lod == 2:
            return
        a, b = left[-3][0], right[-2][0]
        sag = min(0.26, 0.39 * (b - a).length)
        q = steps((10, 5)[p.lod])
        line = [a.lerp(b, t) - Vector((0, 0, sag * sin(pi * t))) for t in q]
        pipe(p, H, line, [0.008 + 0.028 * (2 * t - 1) ** 4 for t in q], 6)
        if p.lod == 0:
            for j in (2, 4, 5, 8):
                r = 0.031 + 0.149 * sin(seed + 11 * j) ** 2
                pipe(
                    p,
                    H,
                    [line[j] - Vector((0, 0, r * t)) for t in (0, 0.19, 0.76, 0.95, 1)],
                    [0.017, 0.006, 0.004, 0.012, 0.003],
                    6,
                )

    for side in (-1, 1):
        # Branches curl over the exposed lip and taper into cracks in the ceramic.
        for j in range((3, 2, 1)[p.lod]):
            q = steps((18, 9, 5)[p.lod])
            path = []
            for t in q:
                curl = 0.41 * t**6
                x = 1.22 - 0.11 * t - curl + 0.068 * sin(7 * t + j)
                y = 1.88 - 1.18 * j - 1.28 * t + 0.22 * sin(6 * t + j)
                h = 0.26 + 0.77 * sin(1.61 * t) + 0.047 * sin(9 * t + j)
                path.append(Vector(point(side * x, y, h)))
            pipe(p, B, path, [0.026 + 0.088 * sin(pi * t) ** 0.62 for t in q], (10, 7, 5)[p.lod])
            if not p.lod:
                shoot = [
                    v + Vector((side * 0.081 * sin(pi * t), 0.067 * sin(t * 11), 0.038 * cos(t * 8)))
                    for t, v in zip(q, path, strict=True)
                ]
                pipe(p, "Wurzelholz", shoot, [0.013 + 0.031 * sin(pi * t) for t in q], 6)
        for end, anchors in (
            (False, (-1.54, -0.91, -0.39, 0.118, 0.67, 1.17, 1.61)),
            (True, (-0.92, -0.36, 0.11, 0.54, 0.943)),
        ):
            roots = [buttress(side, end, i, v) for i, v in enumerate(anchors)]
            for j in (0, len(roots) - 2):
                sap(roots[j], roots[j + 1], side * j + end)
        for i in range((8, 4, 2)[p.lod]):
            x = rng.uniform(-1.06, 1.06)
            y = side * rng.uniform(1.71, 2.24)
            h = rng.uniform(0.12, 0.95)
            p.solid(
                [
                    [point(x + u * f, y + v * f, h * w) for u, v in chamfer(0.24, 0.22, 0.059)]
                    for f, w in ((1.24, 0), (0.97, 0.64), (0.59, 1))
                ],
                "Wurzelholz",
            )
            p.slots[-1] = "Bruchkern"
        for i in range(3):
            u = side * (0.81 - 0.05 * i)
            pipe(
                p,
                "Altmetall",
                [point(u, -1.91, 0.083), point(u, -1.96, 0.79), point(u, -1.69, 0.99)],
                0.038,
                6,
            )
    p.hulls.append(
        (
            [
                (u * s + 0.29 * t, v * s, t * 3.5)
                for t, s in ((0, 1), (1, 0.73))
                for u, v in rect(-1.25, 1.25, -2, 2)
            ],
            FACES,
        )
    )


def strand(p, index):
    # One continuous buttress from the gallery foot to the crushed roof.
    p.smooth_angle = 83
    phase = index * 2.39

    def path(t):
        a = t * pi / 2
        k = sin(pi * t)
        r = 17.9 - 14.5 * (1 - cos(a)) ** 1.61 + 1.34 * sin(9 * t + phase) * k
        y = (
            (1.54 + index * 0.86) * sin(t * 5 + phase) * k
            + 0.42 * cos(21 * t + phase)
            + 0.21 * sin(32 * t + phase)
        )
        z = (
            19.83 * sin(a) ** 1.11
            - 2.45 * sin(pi * t) ** 2 * t
            - (1.16 + 0.73 * cos(phase)) * sin(3 * pi * t) ** 2
            + 1.61 * cos(t * 11 + phase) * k
        )
        return Vector((r - 17.9 - 1.45 * k**5, y * min(1, 0.2 + t**2 * 5), z))

    for j in range((5, 3, 1)[p.lod]):
        q = steps((32, 18, 11)[p.lod])
        line = []
        sizes = []
        for t in q:
            # Keep the full transported frame and profile from the creature's grip rig.
            w = 0.23 + 0.088 * sin(t * 17 + phase) + 0.12 * sin(32 * t + phase) + 0.37 * t**1.7
            a = j * 1.57 + t * (3 + index) + 0.39 * sin(t * 13 + j)
            off = Vector((cos(a) * (1 - t), sin(a), cos(a) * t))
            line.append(path(t) + off * (w * (0.77 + 0.34 * sin(t * 8 + j)) if j else 0))
            sizes.append(w * (1 if not j else (0.34 if j < 3 else 0.166)) + 0.018)
        before = len(p.v)
        sides = (10, 7, 5)[p.lod] if not j else (5, 4, 3)[p.lod]
        cortex.sweep(p, ("Wurzelholz", B, "Wurzelholz", "Polster", B)[j], line, sizes, sides)
        # Ridges are grown along each strand, breaking both silhouette and highlights.
        for i in range(len(line)):
            for k in range(sides):
                v = before + i * sides + k
                gain = 1 + 0.17 * sin(phase + k * 2.7 + 0.3 * i) + 0.092 * cos(i * 1.72 + k)
                # Widen and round the foot only after transporting the original axes.
                base = max(0, 1 - line[i].z / 9)
                gain = (1 + (gain - 1) * (1 - 0.74 * base)) * (1 + 0.68 * base**2)
                p.v[v] = line[i].lerp(p.v[v], gain)
                if i == 0:
                    p.v[v].z -= 0.35
        if j == 0:
            cortex.runners(p, line, phase)
            if not p.lod:
                cortex.scar(p, line, sizes, sides, before, index)
        if j == 0 and not p.lod:
            for k in (0, 3, 7):
                cortex.sweep(
                    p,
                    B if k else "Wurzelholz",
                    [p.v[before + i * sides + k] for i in range(len(line))],
                    [w * 0.105 for w in sizes],
                    3,
                )
    p.hulls.append(([(x, y, z) for z in (0, 6) for x, y in rect(-0.24, 0.24, -0.26, 0.26)], FACES))


def wall(p, gate=False):
    base = 6 if gate else 0
    if gate:
        for y in (-3.28, 3.28):
            p.box("Stein", (20.21, y, 3), (0.91, 0.56, 6), collision=True)
    p.smooth_angle = 76
    p.arc("Borke", 20.51, 20.65, base, 12.16, -10, 10)
    p.lathe("Borke", [(20.14, 12), (8.44, 20), (8.44, 20.49), (20.65, 12.21)], -10, 10)
    if p.lod < 2:
        # Fold the bark around deep furrows. Entire profile stays outside the play radius.
        for j in range(7):
            a = -8.7 + 2.88 * j
            line = []
            radii = []
            for t in steps((21, 11)[p.lod]):
                r = 0.337 + 0.17 * sin(8 * t + j) ** 2 + 0.081 * sin(t * 27 + j)
                r *= 1 - 0.43 * t + 0.35 * t * t
                phi = a + 1.16 * sin(t * 8 + j * 0.66) + 0.43 * cos(13 * t + j)
                line.append(Vector(polar(20.06 + r * 1.33, phi, base + 0.007 + (12 - base) * t)))
                radii.append(r)
            n = (15, 8)[p.lod]
            start = len(p.v)
            cortex.sweep(p, B if j % 3 else "Wurzelholz", line, radii, n)
            for i, v in enumerate(line):
                for k in range(n):
                    ix = start + i * n + k
                    p.v[ix] = v.lerp(
                        p.v[ix], 1 + 0.19 * sin(2.63 * k + i * 0.45) + 0.105 * cos(i * 0.34 - k * 4)
                    )
            assert min(Vector(v).xy.length for v in p.v[start:]) >= 20
    p.wedge(20, 20.65, base, 12, -10, 10)
    p.hulls.append(
        (
            [
                polar(r, a, h + dz)
                for dz in (0, 0.43)
                for r, h, a in ((8.44, 20, -10), (20, 12, -10), (20, 12, 10), (8.44, 20, 10))
            ],
            FACES,
        )
    )


def rib(p):
    p.smooth_angle = 68

    def section(w, d, t, off):
        if off:
            return chamfer(w, d, min(0.025, w * 0.39))
        n = (18, 10, 6)[p.lod]
        return [
            (w * cos(a) * (1 + 0.084 * sin(4 * a + 5 * t)), d * sin(a) * (1 + 0.117 * cos(3 * a + 9 * t)))
            for a in [math.tau * i / n for i in range(n)]
        ]

    for side in (-1, 1):

        def foot(t, x=0, y=0, side=side):
            return (18.73 - 0.82 * t + x, side * (3.25 * (1 - cos(t * pi / 2)) + y), 6.82 * sin(t * pi / 2))

        for mat, off, w in (
            ("Altbein", 0, 0.44),
            ("Altmetall", -0.45, 0.045),
            ("Restlicht", -0.504, 0.012),
        ):
            p.solid(
                [
                    [
                        foot(t, x + off, y * (0.74 + 0.81 * t**4 + 0.91 * (1 - t) ** 4))
                        for x, y in section(w, 0.43 if not off else 0.035, t, off)
                    ]
                    for t in steps(p.N)
                ],
                mat,
            )
    for mat, off, w in (("Altbein", 0, 0.54), ("Altmetall", -0.55, 0.052), ("Altmetall", -0.607, 0.016)):
        p.solid(
            [
                [
                    (18.35 - 11.2 * t**2 + x + off, y, 3.68 + 15.91 * (1 - (1 - t) ** 1.11) + t * (x + off))
                    for x, y in section(w, 0.64 - 0.38 * t if not off else 0.045, t, off)
                ]
                for t in steps(2 * p.N)
            ],
            mat,
        )
    # The pressure from the roof has split the mounting collars.
    for z in (0.19, 3.54, 3.83):
        x = 18.73 - 0.82 * z / 10.7
        w = 0.68 if z < 1 else 0.755
        p.solid(
            [
                [(x + u, v, z + h) for u, v in chamfer(0.51 + cut, w + cut, 0.095)]
                for h, cut in ((-0.088, 0.021), (0.013, 0.066), (0.084, 0.036))
            ],
            "Altmetall",
        )
    if p.lod < 2:
        for i in range(9 if not p.lod else 4):
            q = steps(p.N)
            a = i * 2.399
            cortex.sweep(
                p,
                B if i % 2 else "Wurzelholz",
                [
                    (
                        18.216 - 0.344 * t + 0.14 * cos(a + 5 * t),
                        0.72 * sin(a + t * 3) + 0.45 * sin(a) * (1 - t) ** 3,
                        (0.92 + 1.97 * abs(sin(a))) * t,
                    )
                    for t in q
                ],
                [0.017 + (0.074 + 0.064 * abs(cos(a))) * (1 - t) ** 0.65 for t in q],
                6,
            )
    p.wedge(18.47, 19.77, 0, 9, -1, 1)


def infestation(p):
    for i in range((8, 4, 2)[p.lod]):
        a = i * 2.39
        q = steps(p.N + 3)
        cortex.sweep(
            p,
            ("Polster", B, "Wurzelholz", "Faser")[i % 4],
            [
                (
                    17.79 + 0.14 * sin(a + t * 16),
                    5.63 * (t - 0.5),
                    0.09 + 0.18 * cos(a + t * 16) + 0.085 * sin(t * 12),
                )
                for t in q
            ],
            0.093 + 0.073 * sin(i * 0.9),
            5,
        )
    p.wedge(17.65, 18.02, -0.09, 0.19, -8, 8)


def ring(p):
    rng = random.Random(44)
    for j in range(6):
        a, b = -28 + j * 9.33, -18.72 + j * 9.33
        if p.lod < 2:
            for angle in (a + 0.33, b - 0.33):
                p.arc("Altmetall", 6.584, 7.735, -0.458, 0.447, angle - 0.135, angle + 0.135, 1)
                if not p.lod:
                    for z in (-0.264, 0.26):
                        pipe(p, "Bruchkern", [polar(r, angle, z) for r in (6.526, 6.608)], 0.053, 6)
        for mat, dr, dz, w, h in (
            ("Elfenbein", 0, 0, 0.54, 0.42),
            ("Altmetall", 0, -0.43, 0.48, 0.052),
            ("Restlicht", -0.36, -0.49, 0.039, 0.014),
        ):
            rows = []
            for t in steps(max(2, p.N // 2)):
                row = []
                for x, z in chamfer(w, h, min(0.067, h * 0.35)):
                    cut = rng.uniform(-1.42, 1.72) if (j, t) in ((0, 0), (5, 1)) else 0
                    row.append(polar(7.16 + dr + x, a + (b - a) * t + cut, z + dz))
                rows.append(row)
            p.solid(rows, mat)
            p.slots[-2:] = ["Bruchkern"] * 2
        p.wedge(6.61, 7.71, -0.49, 0.42, a, b)
    for j in range((18, 8, 3)[p.lod]):
        a = rng.choice((-1, 1)) * rng.uniform(25, 27.8)
        r = rng.uniform(6.74, 7.55)
        p.solid(
            [
                [
                    polar(r + x * s, a + t * 1.96 * (1 if a > 0 else -1), z * s)
                    for x, z in chamfer(0.155, rng.uniform(0.14, 0.41), 0.061)
                ]
                for s, t in ((1, 0), (0.45, 1))
            ],
            "Bruchkern",
        )
    resin(p, polar(7, -17, -0.41), polar(7, -3, -0.41), 0.61, 64)
    resin(p, polar(7.18, 7, -0.41), polar(7.18, 24, -0.41), 0.83, 39)


def cavefloor(p):
    rng = random.Random(148)
    p.arc(D, 0.01, 20.15, -0.39, -0.042, -10, 10)
    for i in range(10):
        r = i * 2 + 0.013
        n = 1 + i // 3
        for j in range(n):
            a = -10 + j * 20 / n
            # Randomly spalled edges above the unchanged flat collision.
            outline = []
            corners = rect(r, r + 1.98, a + 0.049, a + 20 / n - 0.049)
            for c, d in zip(corners, corners[1:] + corners[:1]):
                for k in range((6, 3, 1)[p.lod]):
                    t = k / (6, 3, 1)[p.lod]
                    rad, angle = Vector(c).lerp(Vector(d), t)
                    loss = rng.uniform(0.003, 0.074) if i else 0.001
                    outline.append((rad + loss * (r + 1 - rad), angle + loss * (a + 10 / n - angle)))
            p.solid(
                [[polar(u, v, z + rng.uniform(-0.017, 0.009)) for u, v in outline] for z in (-0.081, 0)],
                "Bruchkern",
            )
            p.slots[-1] = "Nassstein" if (j + i + 1) % 4 else "Schiefer"
            if i >= 2 and not p.lod:
                for k in range(6):
                    u, v = rng.choice(outline)
                    d = rng.uniform(0.019, 0.095)
                    p.solid(
                        [
                            [
                                polar(u + dx * f, v + dy * f * 55 / u, z)
                                for dx, dy in (
                                    (-d, 0.17 * d),
                                    (-0.28 * d, -d * 0.61),
                                    (d, 0.22 * d),
                                    (0.38 * d, 0.41 * d),
                                )
                            ]
                            for f, z in ((1, -0.027), (0.6, d * 0.32))
                        ],
                        "Schiefer" if k % 3 else "Erde",
                    )
            if i >= 3 and not p.lod and (i + j) % 3:
                start = Vector(polar(r + 0.07, a + 0.54, 0))
                end = Vector(polar(r + 1.85, a + 14 / n, 0))
                path = [start.lerp(end, t) + Vector((0, rng.uniform(-0.114, 0.114), 0.004)) for t in steps(9)]
                pipe(p, "Wurzelholz", path, 0.006, 3)
    p.wedge(0.01, 20.25, -0.39, 0, -10, 10)


def bubbles(p):
    p.smooth_angle = 58
    for i in range((13, 7, 3)[p.lod]):
        r = 0.148 if not i else 0.027 + 0.054 * abs(sin(i * 1.3))
        x, y, _ = polar(0.21 if i else 0, i * 137, 0)
        shell(p, "Blase", (x, y, -0.021), r, r * 2.39, i, 0.035)
    p.box("Polster", (0, 0, 0.014), (0.34, 0.26, 0.081), collision=True)


def shed(p):
    p.smooth_angle = 46
    for j in range((10, 7, 5)[p.lod]):
        t = j / (10, 7, 5)[p.lod]
        w = 0.16 * (0.51 + 0.55 * sin(pi * t))
        x = t - 0.5
        y = 0.14 * sin(4 * t)
        p.solid(
            [
                [
                    (x + dx, y + r * cos(u), 0.037 + 0.81 * r * sin(u))
                    for dx, r in rect(-0.071, 0.058, w - 0.025, w)
                ]
                for u in (q * (pi - 0.37) + 0.19 for q in steps(p.N))
            ],
            B if j % 3 else H,
        )
        if p.lod == 0:
            for s in (-1, 1):
                pipe(
                    p,
                    B,
                    [
                        (x, y + s * w, 0.095),
                        (x - 0.04, y + s * w * 1.31, 0.057),
                        (x - 0.13, y + s * w * 1.7, 0.015),
                    ],
                    [0.014, 0.009, 0.003],
                    5,
                )
    p.box(F, (0, 0.07, 0.031), (0.87, 0.147, 0.05), collision=True)


def bulge(p):
    p.smooth_angle = 68

    def surface(t, a, extra=0):
        k = math.sqrt(max(0.0002, 4 * t * (1 - t)))
        u = a + 0.57 * t + 0.095 * sin(t * 9 + a)
        r = 0.668 * k * (1.12 - 0.24 * t) * (0.984 + 0.038 * sin(u * 6 + 5 * t)) + extra
        return Vector((0.14 * t + r * cos(u), r * sin(u), -0.057 + 2.44 * t))

    n = (32, 18, 10)[p.lod]
    p.solid([[surface(t, 2 * pi * j / n) for j in range(n)] for t in steps(n // 2)], F)
    for i in range((13, 8, 4)[p.lod]):
        a = i * 2.399
        q = steps(p.N * 2)
        pipe(
            p,
            (B, F, H)[i % 3],
            [surface(t, a, -0.006) for t in q],
            [0.009 + (0.063 if i % 3 == 0 else 0.024) * sin(pi * t) ** 0.77 for t in q],
            6,
        )
    for i in range((7, 4, 0)[p.lod]):
        rows = []
        for t in steps(p.N):
            u = 0.018 + t * (0.157 + 0.182 * abs(sin(i * 3.8)))
            rows.append(
                [
                    surface(u, i * 0.899 + v * (1 - 0.95 * t), 0.021 + 0.025 * sin(pi * t))
                    for v in (-0.43, -0.23, 0, 0.24, 0.43)
                ]
                + [surface(u, i * 0.899, -0.037)]
            )
        p.solid(rows, B if i % 2 else "Polster")
    p.hulls.append(([(x, y, z) for z in (0, 2.32) for x, y in rect(-0.49, 0.62, -0.51, 0.51)], FACES))


def fall(p):
    # Broken fan of floor plates slumped against the nest.
    rng = random.Random(855)
    for i in range((26, 13, 7)[p.lod]):
        a = i * 137.5
        r = rng.uniform(0.36, 1.58)
        x, y, _ = polar(r, a, 0)
        size = rng.uniform(0.085, 0.37) if i < 9 else rng.uniform(0.046, 0.136)
        h = size * rng.uniform(0.18, 0.56)
        border = [polar(size * rng.uniform(0.57, 1.03), j * 60 + rng.uniform(-16, 16), 0) for j in range(6)]
        p.solid(
            [
                [(x + k * u, 0.59 * y + k * v * 0.71, z + u * 0.15 + v * 0.08) for u, v, _ in border]
                for k, z in ((1, -h), (0.99, h * 0.75), (0.77, h))
            ],
            "Bruchkern",
        )
        p.slots[-1] = ("Stein", "Erde", "Altmetall")[i % 3]
    p.box(D, (0, 0, -0.076), (1.72, 0.8, 0.168), collision=True)


def gallery(p):
    p.arc("Stein", 17.84, 20.14, -0.38, 0, -8, 8)
    p.arc("Keramik", 17.78, 17.92, -0.4, -0.06, -8, 8)
    p.arc("Altmetall", 17.73, 17.94, -0.09, 0.035, -8, 8)
    # Old amber blisters pool in the ledges above the accessible clutches.
    for i in range((9, 5, 2)[p.lod]):
        x, y, z = polar(18.14 + 0.09 * sin(i * 7), -5.8 + i * 1.35, 0)
        h = 0.27 + 0.46 * sin(i * 0.88) ** 2
        shell(p, "Blase" if i % 3 else "Polster", (x, y, z - 0.062), h * 0.39, h, i, 0.074 * sin(i))
    p.wedge(17.78, 20.14, -0.38, 0.03, -8, 8)


def cap(p):
    # A broken canopy over the boss slot. Leave the centre unobstructed.
    p.arc("Stein", 0.01, 8.61, 20, 20.47, 0, 360, 6 * p.N)
    for i in range(12):
        a = i * 30
        q = steps((18, 10, 5)[p.lod])
        line = []
        radii = []
        for t in q:
            angle = a + 41 * t + 11 * sin(5 * t + i)
            r = 9.56 - 6.64 * sin(t * pi * 0.56) + 0.65 * cos(10 * t + i)
            z = 19.99 - 0.091 * sin(t * pi) + 0.065 * sin(t * 7 + a)
            line.append(Vector(polar(r, angle, z)))
            radii.append(
                0.038 + (0.104 + 0.054 * cos(t * 15 + i) + 0.048 * sin(19 * t) ** 2) * (1 - 0.83 * t**4)
            )
        cortex.sweep(p, "Wurzelholz" if i % 3 else B, line, radii, (10, 6, 4)[p.lod])
        if not p.lod:
            cortex.sweep(
                p,
                B,
                [
                    v + Vector(polar(r * 0.89, a + 590 * t, -0.41 * r))
                    for v, r, t in zip(line, radii, q, strict=True)
                ],
                [r * 0.216 for r in radii],
                5,
            )
    for a in range(0, 360, 20):
        p.wedge(0.01, 8.61, 20, 20.47, a, a + 20)


def niche(p):
    for y in (-3.46, 3.46):
        p.box("Bruchkern", (23, y, 2.51), (6.64, 0.92, 5.1), collision=True)
    p.box("Stein", (23, 0, -0.17), (6.7, 6, 0.34), collision=True)
    p.box("Stein", (23, 0, 5.48), (6.7, 6, 0.96), collision=True)


NAME = "brut"
STRANDS = {f"Strang{i + 1}": lambda p, i=i: strand(p, i) for i in range(6)}
DECOR = (*STRANDS, "Blattpilz", "Bruchsaum", "Befall", "Haut", "Harzfaeden", "Brutbelag", "Blasen")
KIT = {
    **STRANDS,
    "Blattpilz": fan,
    "Wurzelbogen": root,
    "Eigruppe": eggs,
    "Ei": lambda p: egg(p, 0, 0, 1.5),
    "Wandwulst": bulge,
    "Brutbelag": growth,
    "Deckungsfels": crag,
    "Haut": shed,
    "Blasen": bubbles,
    "Harzfaeden": web,
    "Hoehlenwand": wall,
    "Durchlass": lambda p: wall(p, True),
    "Gewoelberippe": rib,
    "Ringbruch": ring,
    "Nestgalerie": gallery,
    "Befall": infestation,
    "Bruchsaum": fall,
    "Nestboden": cavefloor,
    "Deckenkappe": cap,
    "Nische": niche,
}
MOTION = {
    "Wandwulst": (0, 4.7, 0.063),
    "Blasen": (2, 2.71, 0.105),
    "Harzfaeden": (2, 3.84, 0.124),
    "Eigruppe": (2, 5.7, 0.018),
    "Ei": (2, 5.1, 0.022),
}


def at(a, r, z=0, t=0):
    x, y, _ = polar(r, a, 0, t)
    return (CAVE[0] + x, CAVE[1] + y, NEST_Z + z)


def layout():
    for k in ("Deckenkappe", "Nische"):
        yield k, at(0, 0), (0, 0, 0)
    for a in range(0, 360, 20):
        rot = (0, 0, a)
        for k in ("Durchlass" if a % 180 == 0 else "Hoehlenwand", "Nestboden"):
            yield k, at(a, 0), rot
        yield "Gewoelberippe", at(a, 0), (0, 0, a + 10)
        if a % 60:
            yield "Nestgalerie", at(a, 0, 7), rot
            yield "Befall", at(a, 0, 7), rot
            if a % 80:
                yield "Harzfaeden", at(a, 17.74, 7), rot
            yield "Brutbelag", at(a, 18.19, 7), (0, 0, a + 90)
        if a % 180 == 0:
            continue
        yield "Wandwulst", at(a, 19.84), (0, 0, a + 180)
        yield "Brutbelag", at(a, 18.54), (0, 0, a + 90)
    for a, h, tilt in ((19, 10.48, -3), (142, 10.61, 2), (202, 10.49, -3), (321, 10.69, 4)):
        yield "Ringbruch", at(a, 0, h), (0, tilt, a)
    rng = random.Random(1073)
    for j in range(62):
        a = j * 360 / 62 + rng.uniform(-2.6, 2.6)
        if abs((a + 90) % 180 - 90) < 13:
            continue
        yield (
            rng.choice(list(STRANDS)),
            at(a, rng.uniform(17.92, 19.8)),
            (rng.uniform(-5, 5), 0, a + rng.uniform(-27, 27)),
        )
    for a in (16, 20, 39, 49, 53, 61, 72, 81, 91, 97, 102, 111, 118, 123, 136, 149, 162, 210, 270, 323):
        yield (
            rng.choice(list(STRANDS)),
            at(a, 18.86),
            (rng.uniform(-7, 7), 0, a + rng.choice((-1, 1)) * rng.uniform(34, 54)),
        )
    for a in (0, 120, 240):
        yield "Deckungsfels", at(a, 9.75), (0, 0, a)
        for j in range(13):
            b = a + j * 360 / 13
            x, y, z = at(a, 9.75)
            u, v, _ = polar(1.48 + 0.65 * abs(sin(math.radians(b - a))), b, 0)
            yield "Brutbelag", (x + u, y + v, z), (0, 0, b + 90)
            if j % 3 == 0:
                yield "Bruchsaum", (x + u * 1.1, y + v * 1.1, z), (0, 0, b + 90)
                yield "Haut", (x + u * 1.41, y + v * 1.41, z), (0, 0, b + 19)
            if j in (3, 9):
                yield "Blasen", (x + u * 1.19, y + v * 1.19, z), (0, 0, b)
                yield "Blattpilz", (x + u * 1.09, y + v * 1.09, z + 0.12), (0, 0, b + 24)
    for a in (195, 207, 218, 101, 132, 268, 255, 262, 273, 303, 310, 38, 51, 96, 287, 278):
        for i in range(4):
            angle = a + i * 3.1
            r = 11.11 + i * 0.84 + 0.59 * sin(a)
            yield "Brutbelag", at(angle, r), (0, 0, a + 31 + i * 11)
        yield "Bruchsaum", at(a, 12.42), (0, 0, a + 13)
        if a % 3 == 0:
            yield "Blasen", at(a, 12.49), (0, 0, a)
            yield "Blattpilz", at(a + 1, 12.15), (0, 0, a + 12)
    for a in (230, 238, 244, 249, 252, 268, 277, 281, 284, 289, 295, 301, 309, 312):
        radius = 9.31 + 0.78 * sin(a)
        yield "Brutbelag", at(a, radius), (0, 0, a + 65)
        if a % 4 == 0:
            yield "Blattpilz", at(a, radius, 0.06), (0, 0, a)
            yield "Blasen", at(a + 2, radius), (0, 0, a)
    for a in (237, 243, 248, 255, 262, 272, 278, 283, 293, 299, 304, 311):
        yield "Brutbelag", at(a, 8.68 + 0.46 * sin(a)), (0, 0, a + 53)
    for a in (247, 253, 257, 260, 266, 269, 274, 279):
        yield "Brutbelag", at(a, 10.03 + 0.63 * sin(a)), (0, 0, a + 78)
    for a in (45, 135, 225, 315):
        yield "Eigruppe", at(a, 16.75), (0, 0, a - 90)
    for y in (-1.8, 0, 1.8):
        yield "Ei", at(0, 24.1, 0, y), (0, 0, 0)
    yield "Wurzelbogen", at(180, 19.97), (0, 0, 0)


def assemble(scene, parts, layout, mats, folder):
    import json

    import bpy
    import common
    from check_graybox import Walker
    from mathutils.bvhtree import BVHTree
    from preview_kit import light

    verts, faces = [], []
    for key, pos, rot in layout:
        if key in DECOR or key == "Ei":
            continue
        matrix = kit.pose(pos, rot)
        for vs, fs in parts[key][1]:
            n = len(verts)
            verts.extend(matrix @ Vector(v) for v in vs)
            faces.extend([[n + i for i in f] for f in fs])
    walk = Walker.__new__(Walker)
    walk.bvh = BVHTree.FromPolygons(verts, faces)
    walk.floors, walk.free = {}, {}
    assert walk.sees(at(180, 19, 1.62), at(0, 0, 18))
    for a in (0, 120, 240):
        assert not walk.sees(at(0, 0, 1.64), at(a, 12.5, 1.64))
        assert walk.sees(at(a, 12.5, 0.1), at(a, 12.5, 2))
    for y in (-1.99, 0, 1.99):
        for z in (0.08, 1.8, 4):
            assert walk.sees(at(180, 22, z, y), at(180, 15, z, y))
            assert walk.sees(at(0, 17, z, y), at(0, 26, z, y))
    assert walk.path(at(180, 20), at(0, 0)) and walk.path(at(0, 0), at(0, 25))
    for a in range(0, 360, 10):
        assert walk.sees(at(0, 0, 0.16), at(a, 5.5, 0.16))
    instances = json.loads((folder / "teile.json").read_text())
    rng = random.Random(17)
    strands = iter([o for o in scene.objects if o.name.split(".")[0] in STRANDS])
    for entry, (name, pos, rot) in zip(instances, layout, strict=True):
        if name in STRANDS:
            obj = next(strands)
            assert (obj.location - Vector(pos)).length < 0.001
            entry["scale"] = [
                round(rng.uniform(lo, hi), 4) for lo, hi in ((0.91, 1.17), (0.67, 1.42), (0.91, 1.07))
            ]
            obj.scale = entry["scale"]
        if name in MOTION:
            entry["pivotCm"] = entry["cm"]
            entry["phaseRad"] = round(0.11 * pos[0] + 0.31 * pos[1], 5)
    # Check the visible roots as well. Non-blocking geometry must not hide a door.
    bpy.context.view_layer.update()
    verts, faces = [], []
    for obj in scene.objects:
        if obj.name.split(".")[0] not in STRANDS:
            continue
        n = len(verts)
        verts.extend(obj.matrix_world @ v.co for v in obj.data.vertices)
        faces.extend([[n + i for i in p.vertices] for p in obj.data.polygons])
    assert min((v - Vector(at(0, 0))).xy.length for v in verts if v.z < NEST_Z + 4) > 16
    walk.bvh = BVHTree.FromPolygons(verts, faces)
    assert walk.sees(at(180, 19, 1.62), at(0, 0, 18))
    for a in (0, 180):
        for i in range(-10, 11):
            for j in range(1, 21):
                assert walk.sees(at(a, 14, j * 0.2, i * 0.2), at(a, 24, j * 0.2, i * 0.2)), (a, i, j)
    common.write_json(folder / "teile.json", instances)
    materials = json.loads((folder / "material.json").read_text())
    materials["M_Restlicht"] = {"colorLinear": PALETTE["Restlicht"][0], "emission": 0.49}
    common.write_json(folder / "material.json", materials)
    for obj in scene.objects:
        key = obj.name.split(".")[0]
        if obj.type == "MESH" and key in MOTION:
            axis, period, amp = MOTION[key]
            phase = round(0.11 * obj.location.x + 0.31 * obj.location.y, 5)
            obj.driver_add(
                "scale", axis
            ).driver.expression = f"1+{amp}*sin((frame-1)*{math.tau / 24 / period}+({phase}))"
    lamps = []
    # Grazing light through the broken upper shaft. Keep the walls below the figure.
    for a, r, h, power, col, size, target in [
        (14, 3, 17.72, 3880, (0.37, 0.74, 1), 3.8, at(180, 6, 6)),
        (155, 12, 13.42, 3520, (0.73, 0.89, 1), 5, at(180, 6, 10.8)),
        (221, 12, 10.96, 1910, (0.26, 0.61, 1), 4, at(180, 5, 11.3)),
        (179, 6, 16.65, 2450, (0.43, 0.76, 1), 3.3, at(0, 0, 0.52)),
        (58, 9, 13.5, 1550, (0.19, 0.52, 0.83), 4.7, at(77, 13, 1)),
        (275, 9, 12, 1350, (0.21, 0.54, 0.81), 4.7, at(275, 12, 1)),
    ]:
        pos = at(a, r, h)
        light("AREA", pos, target, col, power, size)
        lamps.append(
            {
                "cm": [round(v * 100, 3) for v in (pos[0], -pos[1], pos[2])],
                "aimCm": [round(v * 100, 3) for v in (target[0], -target[1], target[2])],
                "powerW": power,
                "colorLinear": col,
                "diameterCm": size * 100,
            }
        )
    data = fixtures.update(
        {
            "instances": instances,
            "motion": {
                "SM_Brut_" + k: {"scaleAxis": "XYZ"[ax], "periodSeconds": period, "amplitude": amp}
                for k, (ax, period, amp) in MOTION.items()
            },
            "lights": lamps,
            "nonBlocking": ["SM_Brut_" + k for k in DECOR],
        },
    )
    fixtures.preview(data)
    common.write_json(folder / "hoehle.json", data)
    scene.world = bpy.data.worlds.new("Schacht")
    scene.world.color = (0.039, 0.097, 0.119)
    from forms import Part

    fog = common.material("Feuchte Luft", (0.21, 0.23, 0.27))
    tree = fog.node_tree
    out = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
    tree.nodes.remove(next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED"))
    vapor = tree.nodes.new("ShaderNodeVolumeScatter")
    vapor.inputs["Density"].default_value = 0.0047
    vapor.inputs["Anisotropy"].default_value = 0.21
    tree.links.new(vapor.outputs[0], out.inputs["Volume"])
    air = Part(0)
    air.box("Luft", at(0, 0, 10), (43, 43, 21))
    air.object("Nebel", {"Luft": fog})
    common.camera(scene, at(259, 14.19, 1.48), at(0, 1.02, 4.39), 17.4)


def verify(scene):
    for frame in (1, 41, 97):
        scene.frame_set(frame)
        for obj in scene.objects:
            key = obj.name.split(".")[0]
            if obj.type == "MESH" and key in MOTION:
                axis, period, amp = MOTION[key]
                expected = 1 + amp * sin(
                    (frame - 1) * math.tau / 24 / period + 0.11 * obj.location.x + 0.31 * obj.location.y
                )
                assert abs(obj.scale[axis] - expected) < 0.00001
    scene.frame_set(1)
