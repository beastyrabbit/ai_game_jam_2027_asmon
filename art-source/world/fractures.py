"""Fractured porcelain over a braced metal core in the Porter's hall."""

import itertools
from math import cos, pi, sin
from random import Random

import cult
from forms import chamfer, polar, rect, steps
from hoch import B, C, D, G, L, M
from metal import pipe

CORE = "Bruchkern"
BRONZE = "Altmetall"
STEEL = "Panzerstahl"


def plate(p, a, seed):
    # Traverse the perimeter of the intact panel. Each surviving shard spans
    # a section of that perimeter and the corresponding edge of the crater.
    rng = Random(seed)
    cy, cz = rng.uniform(-0.19, 0.19), rng.uniform(1.47, 1.77)
    border = [(-0.88, 0.47), (0.88, 0.47), (0.88, 2.92), (-0.88, 2.92)]
    rim = []
    n = (19, 9, 5)[p.lod]
    for i, (y, z) in enumerate(border):
        dy, dz = border[(i + 1) % 4]
        for j in range(n):
            t = (j + (rng.uniform(-0.27, 0.27) if j else 0)) / n
            u, v = y + (dy - y) * t - cy, z + (dz - z) * t - cz
            angle = (i + t) * pi * 0.5
            width, height = {
                0: (0.39, 0.81),
                90: (0.215, 0.32),
                180: (0.62, 0.49),
                270: (0.24, 0.59),
            }[a]
            radius = (1 + 0.148 * sin(3 * angle + seed) + 0.092 * cos(7 * angle + seed)) * rng.uniform(
                0.88, 1.11
            )
            k = min(
                0.78,
                radius / ((u / width) ** 2 + ((v - u * 0.49) / height) ** 2) ** 0.5,
            )
            rim.append((u, v, k, rng.uniform(0.025, 0.105), rng.uniform(0.009, 0.095)))
    # Separate islands, recessed core, unglazed jagged fracture, then a bevel.
    breaks = sorted({0, 4 * n, n // 2, n + 1, 2 * n - 1, 2 * n + n // 2, 3 * n + 1, 4 * n - 2})
    for start, end in itertools.pairwise(breaks):
        rows = []
        tilt = rng.uniform(-0.035, 0.018)
        for j in range(start, end + 1):
            u, v, k, chip, depth = rim[j % len(rim)]
            if j in (start, end):
                other = rim[(j + (1 if j == start else -1)) % len(rim)]
                u += (other[0] - u) * 0.074
                v += (other[1] - v) * 0.074

            def pt(x, t, u=u, v=v):
                return polar(x, a, cz + v * t, cy + u * t)

            # Shared crooked fault lines through the outer face, thinning at the rim.
            fault = []
            if not p.lod:
                for h in (0.18, 0.39, 0.54, 0.65, 0.81, 0.9):
                    t = (k + chip) * (1 - h) + 0.98 * h
                    off = sin(j * 3.1 + h * 26) * 0.021 if j in (start, end) else 0
                    fault.append(
                        polar(
                            1.226 + (0.011 + tilt) * (1 - h),
                            a,
                            cz + v * t + off * u,
                            cy + u * t - off * v,
                        )
                    )
            rows.append(
                [
                    pt(1.036, 1),
                    pt(1.036, k + 0.021),
                    pt(1.14 - depth, k * 0.91),
                    pt(1.218 - depth + tilt, k),
                    pt(1.237 + tilt, k + chip),
                    *fault,
                    pt(1.226, 0.98),
                    pt(1.197, 1),
                ]
            )
        p.solid(rows, [CORE, M, CORE, CORE, *(["Splitterschale"] * (2 + len(fault))), CORE])
    # Broken ribs buckle inward on impact. The bars sit behind the torn shell.
    for j in range(-2, 3):
        y = j * 0.252
        path = [
            polar(
                1.007 - 0.058 * sin(t * pi),
                a,
                0.55 + 2.25 * t,
                y + 0.053 * sin(t * pi) * sin(8 * t + j + seed),
            )
            for t in steps(7)
        ]
        pipe(
            p,
            BRONZE if j % 2 else STEEL,
            path,
            0.034 if j % 2 else 0.041,
            (8, 5, 4)[p.lod],
        )
        if not p.lod:
            for i in range(1, 7):
                pipe(
                    p,
                    B,
                    [
                        path[i],
                        tuple(x * 0.92 + y * 0.08 for x, y in zip(path[i], path[i + 1])),
                    ],
                    0.045,
                    6,
                )
    for i in range(3):
        path = [
            polar(
                0.934,
                a,
                cz - 0.35 + i * 0.343 + 0.073 * sin(6 * t + i),
                -0.78 + t * 1.56,
            )
            for t in steps(6)
        ]
        pipe(p, STEEL, path, 0.042, 5)
    if not p.lod:
        for i in range(2):
            s = (-1) ** i
            pipe(
                p,
                BRONZE,
                [
                    polar(x, a, cz + v * s, cy + u * s)
                    for x, u, v in (
                        (1.01, 0.45, 0.32),
                        (1.045, 0.29, 0.22),
                        (1.103, 0.26, 0.15),
                        (1.153, 0.14, 0.19),
                    )
                ],
                [0.026, 0.033, 0.026, 0.013],
                7,
            )


def pier(p):
    cult.hull(p, (-1.25, -1.25, 0), (1.25, 1.25, 9))
    for z, h, r, mat in (
        (0, 9, 0.867, M),
        (0, 0.217, 1.25, D),
        (0.217, 0.042, 1.221, BRONZE),
        (0.259, 0.18, 1.196, C),
        (0.439, 0.028, 1.208, STEEL),
        (2.93, 0.113, 1.241, STEEL),
        (3.043, 0.057, 1.248, B),
        (8.44, 0.19, 1.2, B),
        (8.63, 0.37, 1.25, D),
    ):
        p.solid(
            [
                [(x, y, z + dz) for x, y in chamfer(r - cut, r - cut, 0.24)]
                for cut, dz in ((0.011, 0), (0, h * 0.48), (0.011, h))
            ],
            mat,
        )
    for a in range(0, 360, 90):
        plate(p, a, 19 + a)
        p.box(G, polar(1.011, a, 5.77), (0.256, 1.78, 5.35), a)
        for s in (-1, 1):
            for r, w, m, h, z in (
                (1.148, 0.095, BRONZE, 5.33, 5.77),
                (1.16, 0.041, L, 4.87, 5.94),
            ):
                p.box(m, polar(r, a, z, 0.179 * s), (0.029, w, h), a)
            # Deep corner spine and two arched porcelain wings.
            if s == 1:
                p.solid(
                    [
                        [polar(1.353 + x, a + 45, z, y) for x, y in chamfer(0.201, 0.169, 0.054)]
                        for z in (0.401, 8.48)
                    ],
                    D,
                )
            p.solid(
                [
                    [
                        polar(
                            1.122 + u + 0.047 * cos(t * 2 * pi),
                            a,
                            3.105 + 5.33 * t,
                            s * (0.555 + 0.172 * t**4) + v,
                        )
                        for u, v in chamfer(0.084, 0.278 - 0.101 * t**5, 0.045)
                    ]
                    for t in steps(p.N)
                ],
                C,
            )
            for x, y, w, m in (
                (1.14, 0.951, 0.123, STEEL),
                (1.212, 0.943, 0.045, BRONZE),
            ):
                p.box(m, polar(x, a, 4.451, s * y), (0.062, w, 7.99), a)
            if p.lod == 2:
                continue
            for z in (0.62, 2.77, 3.24, 8.21):
                p.box(BRONZE, polar(1.231, a, z, s * 0.904), (0.04, 0.184, 0.131), a)
                pipe(p, B, [polar(x, a, z, s * 0.899) for x in (1.243, 1.267)], 0.043, 6)
            for z in (0.34, 3.172, 8.28):
                p.box(BRONZE, polar(1.217, a, z, s * 0.609), (0.032, 0.535, 0.031), a)
        for z in (3.3, 8.17):
            p.box(B, polar(1.165, a, z), (0.054, 0.462, 0.066), a)
        if not p.lod:
            chips(p, a)


def chips(p, a):
    # Heavy pieces collect at the base. Only fines reach the end of the fan.
    rng = Random(961 + a)
    for j in range({0: 42, 90: 13, 180: 59, 270: 31}[a]):
        t = rng.random() ** 2
        r = (0.159 if j < 7 else 0.049) * (1 - 0.81 * t) * rng.uniform(0.56, 1.37)
        x = 1.27 + r + t * 0.91
        y = rng.uniform(-0.704, 0.704) * (0.7 + 0.4 * t)
        b = rng.random() * pi
        pts = [
            (
                x + r * cos(b + i * 1.257) * rng.uniform(0.64, 1.56),
                y + r * sin(b + i * 1.257) * rng.uniform(0.61, 1.17),
            )
            for i in range(5)
        ]
        p.solid(
            [
                [polar(x + (u - x) * k, a, z + (v - y) * s, v) for u, v in pts]
                for k, z, s in (
                    (1, -0.005, 0),
                    (0.93, r * 0.36, 0.24),
                    (0.71, r * 0.59, 0.29),
                )
            ],
            [CORE, C, CORE, D, C],
        )
        p.slots[-1] = C if j % 4 else CORE


def scrape(p):
    rng = Random(519)
    for i in range((9, 5, 2)[p.lod]):
        rows = []
        y = rng.uniform(-0.39, 0.39)
        end = rng.uniform(0.78, 3.18)
        r = rng.uniform(0.005, 0.023)
        for t in steps(p.N):
            x = 0.14 + t * end
            b = r * (1.025 - t) * rng.uniform(0.48, 1.19)
            rows.append(
                [
                    (x, y + u + 0.053 * t * t + 0.008 * sin(12 * t + i), z)
                    for u, z in rect(-b, b, -0.03, 0.001 + 0.00017 * i)
                ]
            )
        p.solid(rows, (M, D, CORE)[i % 3])
    cult.hull(p, (0.13, -0.78, -0.038), (4, 0.78, 0))


def damp(p):
    # The lithic floor varies by millimetres. Keep the thin, masked surface just above it.
    p.v.extend((x, y, 0.001) for x, y in rect(-2, 2, -2, 2))
    p.f.append((0, 1, 2, 3))
    p.slots.append("Wasser")
    cult.hull(p, (-1, -0.54, -0.038), (1, 0.54, 0))


def wet_recipe():
    return {
        "base": "../fotos/C_Beton.png",
        "control": "../fotos/H_Beton.png",
        "mask": "Seep.png",
        "maskUV": "frac(UV0 + 0.5)",
        "maskLinearRGB": ["opacity", "wet", "pool"],
        "tintLinear": [0.38, 0.39, 0.44],
        "repeatM": 2.9,
        "wetMultiplier": [0.33, 0.42, 0.45],
        "roughnessDryWetPool": [0.84, 0.49, 0.156],
        "metallic": 0,
        "bumpM": 0.004,
        "bumpStrength": 0.54,
    }


def water(material, root):
    import bpy

    spec = wet_recipe()
    tree = material.node_tree
    tree.nodes.clear()
    link = tree.links.new

    def add(kind):
        return tree.nodes.new("ShaderNode" + kind)

    def mix(factor, a, b):
        node = add("MixRGB")
        link(factor, node.inputs[0])
        for i, k in enumerate((a, b), 1):
            if isinstance(k, tuple):
                node.inputs[i].default_value = (*k, 1)
            else:
                link(k, node.inputs[i])
        return node.outputs[0]

    def scale(a, b):
        op = add("VectorMath")
        op.operation = "MULTIPLY"
        link(a, op.inputs[0])
        op.inputs[1].default_value = b
        return op.outputs[0]

    def image(name, coords):
        t = add("TexImage")
        t.image = bpy.data.images.load(str(root / "descent" / spec[name]), check_existing=True)
        if name == "mask":
            t.image.alpha_mode = "CHANNEL_PACKED"
        if name != "base":
            t.image.colorspace_settings.name = "Non-Color"
        link(coords, t.inputs[0])
        return t.outputs[0]

    uv = add("TexCoord").outputs["UV"]
    shift = add("VectorMath")
    shift.operation = "ADD"
    link(uv, shift.inputs[0])
    shift.inputs[1].default_value = (0.5, 0.5, 0)
    mask = add("SeparateColor")
    link(image("mask", shift.outputs[0]), mask.inputs[0])
    alpha, wet, pool = mask.outputs[:3]
    coords = scale(uv, (4 / spec["repeatM"],) * 3)
    dry = scale(image("base", coords), spec["tintLinear"])
    color = mix(wet, dry, scale(dry, spec["wetMultiplier"]))
    r, w, q = spec["roughnessDryWetPool"]
    bs = add("BsdfPrincipled")
    link(color, bs.inputs["Base Color"])
    link(mix(pool, mix(wet, (r,) * 3, (w,) * 3), (q,) * 3), bs.inputs["Roughness"])
    link(alpha, bs.inputs["Alpha"])
    bump = add("Bump")
    bump.inputs["Strength"].default_value = spec["bumpStrength"]
    bump.inputs["Distance"].default_value = spec["bumpM"]
    height = add("SeparateColor")
    link(image("control", coords), height.inputs[0])
    link(mix(pool, height.outputs[0], (0.5,) * 3), bump.inputs["Height"])
    link(bump.outputs[0], bs.inputs["Normal"])
    link(bs.outputs[0], add("OutputMaterial").inputs[0])


def bay(p, door=False):
    """One of sixteen facets. The jambs stay outside the five metre gate."""
    z = 4.6 if door else 0
    p.box(D, (0.5, 0, (9 + z) / 2), (1, 6.764, 9 - z), collision=True)
    for s in (-1, 1):
        if door:
            p.box(C, (0.5, 2.941 * s, 2.3), (1, 0.882, 4.6), collision=True)
        for y in (0.806, 2.397):
            for h, end in ((z, 6.54), (6.76, 8.99)):
                p.box(C, (-0.015, y * s, (h + end) / 2), (0.136, 1.56, end - h))
        # The deep sill carries a dark glazed inset separated from the stone
        # backing by bronze rails. Side leaves turn inward above the gate.
        for j in range(2 if p.lod < 2 else 1):
            rows = []
            for t in steps(p.N + 3):
                y = s * (2.965 - 0.245 * j) * (1 - t**4)
                x = -0.23 - 0.198 * t**6 + 0.061 * j
                h = 0.076 + (8.546 - j * 0.416) * t
                rows.append(
                    [(x + u, y + v, h) for u, v in chamfer(0.156 - 0.068 * j, 0.186 - 0.109 * j, 0.037)]
                )
            p.solid(rows, D if not j else BRONZE)
        for z0, h, d, w, m in (
            (0.26, 0.518, 0.49, 0.79, D),
            (0.556, 0.079, 0.53, 0.81, BRONZE),
            (0.694, 0.16, 0.383, 0.63, C),
            (4.36, 0.16, 0.383, 0.64, STEEL),
            (4.49, 0.089, 0.421, 0.67, B),
        ):
            p.box(m, (-d * 0.49, s * 2.941, z0), (d, w, h))
        if not door:
            for i in range(2):
                offset = 0.657 + 1.23 * i
                p.box(G, (-0.105, s * offset, 2.7), (0.067, 1.182, 4.43))
                # Tapered plates overlap the bottom of the window like scales.
                for j in range(3 if p.lod < 2 else 1):
                    h = 0.24 + j * 0.452
                    p.solid(
                        [
                            [
                                (
                                    -0.183 - 0.054 * j + x,
                                    s * (offset + u),
                                    h + v + 0.12 * (1 - abs(u) * 1.6),
                                )
                                for u, v in (
                                    (-0.569, 0),
                                    (0.569, 0),
                                    (0.569, 0.452),
                                    (0, 0.64),
                                    (-0.569, 0.452),
                                )
                            ]
                            for x in (-0.058, 0.061)
                        ],
                        C if j != 1 else D,
                    )
                for side in (-1, 1):
                    path = [
                        (
                            -0.211 - 0.046 * t,
                            s * (offset + side * 0.506 * (1 - t**5)),
                            1.54 + 3.256 * t,
                        )
                        for t in steps(p.N)
                    ]
                    pipe(p, BRONZE, path, 0.053, 6)
                    if p.lod < 2:
                        pipe(p, C, [(x - 0.042, y, h) for x, y, h in path], 0.025, 5)
                p.box(L, (-0.161, s * offset, 3.713), (0.023, 0.037, 1.145))
                if not p.lod:
                    for side in (-1, 1):
                        for h in (0.55, 1.47):
                            pipe(
                                p,
                                BRONZE,
                                [(x, s * (offset + 0.41 * side), h) for x in (-0.37, -0.249)],
                                0.054,
                                8,
                            )
            p.box(C, (-0.241, s * 1.268, 2.503), (0.367, 0.151, 4.24))
        # The lower arch carries a shadow line, keystone and a recessed light.
        for j in range(3 if p.lod < 2 else 1):
            rows = []
            for t in steps(p.N + 2):
                h = 4.802 + 0.178 * j + 1.394 * t
                y = s * (2.51 + 0.077 * j) * (1 - t**2.21)
                rows.append(
                    [
                        (-0.31 + u - 0.039 * j, y + v * (1 - t), h + v * t)
                        for u, v in rect(-0.094, 0.139, -0.075, 0.075)
                    ]
                )
            p.solid(rows, (BRONZE, C, D)[j])
        if p.lod < 2:
            for i in range(4):
                t = i * 0.217 + 0.05
                y = s * (2.604 - 2.604 * t**2.21)
                h = 4.963 + 1.394 * t
                pipe(p, B, [(-0.447, y, h), (-0.493, y, h)], 0.068, 7)
        for y in (1.05, 2.215):
            p.box(BRONZE, (-0.194, s * y, 7.777), (0.16, 0.091, 1.978))
    for h, d, w, height, m in (
        (0.19, 0.44, 5.48, 0.38, D),
        (0.399, 0.48, 5.32, 0.066, BRONZE),
        (4.688, 0.41, 5.268, 0.163, STEEL),
        (4.755, 0.437, 5.196, 0.028, L),
        (6.62, 0.35, 6.324, 0.251, D),
        (6.643, 0.372, 6.152, 0.049, L),
        (8.674, 0.41, 6.28, 0.448, M),
        (8.44, 0.433, 6.27, 0.065, B),
    ):
        if door and h < 4.6:
            continue
        p.box(m, (-d / 2, 0, h), (d, w, height))
    # Nested faceted boss through the centre of the vault.
    for depth, rad, m in (
        (0.194, 0.79, M),
        (0.26, 0.64, BRONZE),
        (0.317, 0.571, G),
        (0.351, 0.276, C),
        (0.38, 0.141, L),
    ):
        pipe(p, m, [(-depth + 0.093, 0, 5.617), (-depth, 0, 5.617)], rad, p.N + 4)


def shell_wear(mats, root):
    """Reuse the fourth mask channel for oxide bleed from the four bronze fasteners."""
    import bpy

    material = mats[C].copy()
    mats["Splitterschale"] = material
    material.name = "M_Splitterschale"
    tree = material.node_tree
    add = tree.nodes.new
    link = tree.links.new
    bs = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    coordinate = add("ShaderNodeVectorMath")
    coordinate.operation = "ADD"
    link(add("ShaderNodeTexCoord").outputs["UV"], coordinate.inputs[0])
    coordinate.inputs[1].default_value = (0.5, 0, 0)
    tex = add("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(root / "descent/Seep.png"), check_existing=True)
    tex.image.colorspace_settings.name = "Non-Color"
    tex.image.alpha_mode = "CHANNEL_PACKED"
    link(coordinate.outputs[0], tex.inputs[0])
    node = add("ShaderNodeMixRGB")
    node.blend_type = "MULTIPLY"
    link(tex.outputs["Alpha"], node.inputs[0])
    link(bs.inputs["Base Color"].links[0].from_socket, node.inputs[1])
    node.inputs[2].default_value = (0.28, 0.143, 0.062, 1)
    link(node.outputs[0], bs.inputs["Base Color"])
