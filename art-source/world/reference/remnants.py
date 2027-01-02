"""Last fittings from existing stone, patina and field-stock finishes."""

from math import cos, pi, sin
from random import Random

from forms import chamfer, steps
from metal import block, pipe
from service import A, D, L, R, U, W, Y, Z, rod


def plinth(p):
    # The loose facing stops at the original 1.2 m square. Chipped courses expose
    # a continuous dark core. The lamp stands on the intact circular bearing.
    block(p, "Jade", (0, 0, -0.014), (0.835, 0.835, 0.932), radius=0.058)
    block(p, "Flag", (0, 0, -0.431), (0.991, 0.991, 0.138), radius=0.034)
    for i, (z, width) in enumerate(((0.376, 0.916), (0.419, 0.962))):
        block(p, ("Brass", "Calcite")[i], (0, 0, z), (width, width, 0.051), radius=0.023)
    for z, r, h, m in (
        (0.439, 0.401, 0.032, "Jade"),
        (0.463, 0.38, 0.015, "Brass"),
        (0.474, 0.348, 0.026, "Flag"),
    ):
        rod(p, m, (0, 0, z), (0, 0, z + h), r, 32)
    for i in range(4):
        angle = i * pi / 2

        def pos(x, y, z, a=angle):
            return (x * cos(a) - y * sin(a), x * sin(a) + y * cos(a), z)

        for d in (-1, 1):
            block(p, "Brass", pos(0.419, d * 0.387, -0.004), (0.042, 0.029, 0.72), yaw=90 * i)
        # Interlocking chipped edges, with a different fracture on each face.
        for d in (-1, 1):
            layers = []
            for t in steps((18, 10, 5)[p.lod]):
                split = 0.11 * cos(5.5 * t + i) + 0.029 * sin(32 * t + 2 * i)
                chip = 0.012 + 0.086 * max(0, sin(7 * t + i)) ** 7
                edge = split + d * chip
                z = 0.723 * t - 0.368
                layers.append(
                    [
                        pos(x, y, z)
                        for x, y in (
                            (0.413, d * 0.368),
                            (0.413, edge),
                            (0.447, edge + d * 0.008),
                            (0.471, edge + d * chip * 0.6),
                            (0.471, d * 0.351),
                            (0.455, d * 0.368),
                        )
                    ]
                )
            p.solid(layers, ["Jade", "Dust", "Flag", "Seep", "Calcite", "Jade"])
        if p.lod < 2:
            for j in range(3):
                y = 0.207 + 0.049 * j
                block(
                    p,
                    "Brass",
                    pos(0.471, y, 0.253 + j * 0.017),
                    (0.008, 0.011, 0.173 - 0.034 * j),
                    yaw=i * 90,
                )
        if not p.lod:
            for j in range(4):
                rod(
                    p,
                    "Oxide",
                    pos(0.412, 0, 0.071 * j - 0.148),
                    pos(0.427, 0, 0.071 * j - 0.148),
                    0.015,
                    7,
                )


def scar(p):
    # Dislodged limestone reveals ribs set into the darker wall, on both sides.
    p.box("Jade", (0, 0, 0), (0.77, 1.001, 1.002))
    for s in (-1, 1):
        for j in range(5):
            y = (j - 2) * 0.154
            p.box("Casting", (s * 0.39, y, 0), (0.032, 0.021, 0.946))
        for j in range((5, 3, 1)[p.lod]):
            line = [
                (s * 0.405, 0.09 * j - 0.18 + 0.046 * sin(8 * t + j), t * 0.86 - 0.43)
                for t in steps((16, 8, 4)[p.lod])
            ]
            pipe(p, "Oxide" if j % 2 else "Grease", line, 0.014 if j == 2 else 0.008, p.N + 1)
        for d in (-1, 1):
            layers = []
            for t in steps((32, 16, 8)[p.lod]):
                gap = 0.037 + 0.202 * sin(t * pi) ** 4
                edge = d * gap + 0.075 * cos(t * 9) + 0.017 * sin(57 * t + d)
                cut = 0.014 + 0.017 * sin(36 * t + d) ** 2
                layers.append(
                    [
                        (s * x, y, t * 0.974 - 0.487)
                        for x, y in (
                            (0.38, d * 0.47),
                            (0.38, edge),
                            (0.435, edge),
                            (0.459, edge + d * cut),
                            (0.459, d * 0.448),
                            (0.432, d * 0.47),
                        )
                    ]
                )
            p.solid(layers, ["Jade", "Dust", "Flag", "Seep", "Calcite", "Jade"])
            block(p, "Jade", (s * 0.45, d * 0.47, 0), (0.096, 0.055, 0.999))
            p.box("Brass", (s * 0.454, d * 0.436, 0), (0.027, 0.006, 0.983))
        block(p, "Flag", (s * 0.45, 0, -0.452), (0.097, 0.931, 0.092))


def leaves(p):
    # Curled, folded leaf litter trapped by the foot of the rail.
    rng = Random(471)
    for i in range((22, 13, 6)[p.lod]):
        a = rng.uniform(-pi, pi)
        x, y = rng.uniform(-0.74, 0.74), rng.uniform(-0.073, 0.073)
        h = rng.uniform(0.067, 0.13)
        rows = []
        for t in steps((6, 4, 2)[p.lod]):
            u = (t - 0.5) * h
            width = h * (0.012 + 0.205 * sin(pi * t) ** 0.78)
            z = 0.002 + 0.007 * (2 * t - 1) ** 2 + 0.003 * (i % 3)
            rows.append(
                [
                    (x + u * cos(a) - v * sin(a), y + u * sin(a) + v * cos(a), z + dz)
                    for v, dz in ((-width, 0.004), (0, 0), (width, 0.006), (0, -0.0015))
                ]
            )
        p.solid(rows, ("Dust", "Duck", "Burnt", "Oxide", "Lint")[i % 5])


def case(p):
    # Strapped service case, only 27 cm deep across the path.
    block(p, D, (0, 0, 0.154), (0.826, 0.25, 0.296), radius=0.021)
    block(p, A, (0, 0, 0.31), (0.844, 0.26, 0.068), radius=0.018)
    for s in (-1, 1):
        for z in (0.044, 0.206):
            p.box(A, (0, s * 0.124, z), (0.792, 0.014, 0.024))
        block(p, Y, (s * 0.272, 0, 0.175), (0.059, 0.278, 0.35), radius=0.007)
        if p.lod < 2:
            block(p, U, (0, s * 0.126, 0.162), (0.197, 0.013, 0.082))
            block(p, Z, (0, s * 0.137, 0.174), (0.137, 0.013, 0.025))
            for d in (-1, 1):
                p.box(Z, (d * 0.272, s * 0.14, 0.27), (0.065, 0.012, 0.054))
    if not p.lod:
        for i in range(7):
            p.box(D, ((i - 3) * 0.057, 0, 0.342), (0.026, 0.18, 0.014))


def beacon(p):
    # Upright post on the 11:31 incline. The pennant streams outboard.
    block(p, A, (0, 0, 0.044), (0.467, 0.289, 0.097), pitch=19.5367)
    for z, r, h, m in (
        (0.025, 0.12, 0.41, D),
        (0.38, 0.077, 1.92, A),
        (0.42, 0.096, 0.095, Y),
        (1.11, 0.082, 0.38, R),
        (1.5, 0.082, 0.14, W),
        (2.21, 0.138, 0.136, Y),
        (2.34, 0.112, 0.266, L),
        (2.598, 0.141, 0.058, D),
    ):
        rod(p, m, (0, 0, z), (0, 0, z + h), r, 16)
    if p.lod < 2:
        for a in range(4):
            x, y = 0.119 * cos(pi * a / 2), 0.119 * sin(pi * a / 2)
            rod(p, D, (x, y, 2.336), (x, y, 2.613), 0.01, 6)
    for band, (lo, hi) in enumerate(((0, 0.22), (0.22, 0.32), (0.32, 1))):
        rows = []
        for f in steps((12, 7, 3)[p.lod]):
            t = lo + (hi - lo) * f
            x = 0.098 * sin(t * 9) + 0.041 * sin(t * 17)
            z = 1.936 - 0.19 * t + 0.041 * sin(11 * t)
            r = 0.246 - 0.198 * t
            rows.append([(x + dx, 1.46 * t, z + dz) for dx, dz in chamfer(0.008, r, 0.003)])
        p.solid(rows, W if band == 1 else R)


def pendant(p):
    # Pivot at the underside of the ceiling. Open reflector around a luminous lens.
    rod(p, A, (0, 0, -0.058), (0, 0, 0.015), 0.143, 16)
    rod(p, U, (0, 0, -2.36), (0, 0, -0.05), 0.014, 8)
    rod(p, D, (0, 0, -2.419), (0, 0, -2.305), 0.071, 16)
    for z in (-2.337, -2.383):
        rod(p, "Brass", (0, 0, z), (0, 0, z + 0.017), 0.076, 16)
    profile = [
        (0.064, -2.402),
        (0.119, -2.434),
        (0.267, -2.548),
        (0.274, -2.579),
        (0.251, -2.579),
        (0.243, -2.553),
        (0.095, -2.446),
        (0.063, -2.436),
    ]
    p.lathe([D, D, R, Y, W, W, W, D], profile, 0, 360, 3 * p.N)
    rod(p, A, (0, 0, -2.555), (0, 0, -2.429), 0.09, 16)
    rod(p, L, (0, 0, -2.605), (0, 0, -2.55), 0.108, 24)
