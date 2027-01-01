"""Portable refectory furniture. Dimensions, origin and gameplay boxes match the old set."""

from math import cos, sin, tau

from forms import steps
from metal import A, O, R, S, T, U, block, nut, pipe

WOOD, CUP, BLUE = "Bohle", "Emaille", "Blauemaille"

COLORS = {
    WOOD: ((0.22, 0.11, 0.057), 0.75, 0, 0),
    CUP: ((0.74, 0.61, 0.41), 0.54, 0, 0),
    BLUE: ((0.032, 0.137, 0.16), 0.58, 0, 0),
    "Leder": ((0.14, 0.056, 0.021), 0.74, 0, 0),
    "Leinen": ((0.56, 0.46, 0.32), 0.86, 0, 0),
}


def vessel(p, x, y, profile, material, n):
    # Closed bottom and recessed well. Colour the rolled rim separately.
    start = len(p.slots)
    p.solid(
        [[(x + r * cos(tau * i / n), y + r * sin(tau * i / n), z) for i in range(n)] for r, z in profile],
        material,
    )
    for i, (_, z) in enumerate(profile[:-1]):
        if min(z, profile[i + 1][1]) >= max(h for _, h in profile) - 0.006:
            p.slots[start + i * n : start + (i + 1) * n] = [BLUE if material == CUP else CUP] * n


def setting(p, side, row):
    t = row * 3 + side
    x = side * (0.291 + 0.018 * cos(7 * t))
    y = row * 0.714 + 0.018 * sin(2.42 * t)
    n = (32, 16, 9)[p.lod]
    if not p.lod:
        plate = [
            (0.086, 0.925),
            (0.094, 0.925),
            (0.097, 0.931),
            (0.121, 0.935),
            (0.151, 0.949),
            (0.176, 0.963),
            (0.178, 0.969),
            (0.176, 0.974),
            (0.17, 0.975),
            (0.165, 0.969),
            (0.146, 0.956),
            (0.112, 0.943),
            (0.081, 0.942),
        ]
    else:
        plate = [(0.092, 0.925), (0.175, 0.961), (0.176, 0.973), (0.167, 0.973), (0.098, 0.942)]
    vessel(p, x, y, plate, CUP, n)
    if not p.lod and t in (-4, -1, 2):
        for offset in (0, 0.033):
            theta = t * 1.4 + offset
            pipe(
                p,
                S,
                [
                    (x + 0.174 * cos(theta), y + 0.174 * sin(theta), 0.972),
                    (x + 0.174 * cos(theta), y + 0.174 * sin(theta), 0.9753),
                ],
                0.0046 if not offset else 0.0027,
                6,
            )
    # A thin fired stripe follows the slope inside the well.
    if not p.lod:
        p.solid(
            [
                [
                    (x + r * cos(tau * i / n), y + r * sin(tau * i / n), z)
                    for r, z in ((0.129, 0.949), (0.135, 0.951), (0.135, 0.9527), (0.129, 0.9504))
                ]
                for i in range(n + 1)
            ],
            BLUE,
        )
    cx = 0.116 * side + 0.009 * cos(t)
    cy = row * 0.714 + side * (0.208 + 0.011 * sin(t))
    h = 1.09 - 0.008 * (row + 1)
    cup = [
        (0.047, 0.925),
        (0.058, 0.935),
        (0.061, h - 0.012),
        (0.064, h - 0.005),
        (0.063, h),
        (0.057, h),
        (0.056, h - 0.008),
        (0.052, 0.943),
    ]
    vessel(p, cx, cy, cup, BLUE if row == 0 or t == -4 else CUP, n)
    if p.lod == 2:
        return
    angle = side * 1.35 + 0.47 * sin(2 * t)
    pipe(
        p,
        BLUE if row == 0 or t == -4 else CUP,
        [
            (cx + r * cos(angle), cy + r * sin(angle), h - d)
            for theta in [(-0.274 + t * 0.548) * tau for t in steps(18 if not p.lod else 6)]
            for r, d in [(0.062 + 0.048 * cos(theta), 0.067 + 0.045 * sin(theta))]
        ],
        0.0085,
        10 if not p.lod else 6,
    )
    if t in (-1, 4):
        pipe(p, O, [(cx, cy, h - 0.038), (cx, cy, h - 0.036)], 0.056, n)
    if p.lod:
        return
    # Interrupted dry drink rings on the boards, not a generic repeating stain.
    if t in (-4, 1, 2):
        sx, sy = cx - 0.072 * side, cy - 0.072 * side
        for start, end in ((0.04, 0.49), (0.55, 0.79), (0.83, 0.945)):
            p.solid(
                [
                    [
                        (sx + r * cos(tau * f), sy + r * sin(tau * f), z)
                        for r, z in ((0.049, 0.924), (0.053, 0.924), (0.053, 0.9254), (0.05, 0.9254))
                    ]
                    for f in [start + (end - start) * u for u in steps(9)]
                ],
                "Leder",
            )
    if t in (-2, 1, 4):
        for j in range(7):
            px = x + 0.044 * sin(j * 11 + t)
            py = y + 0.063 * cos(j * 9 - t)
            pipe(p, WOOD if j % 3 else T, [(px, py, 0.942), (px + 0.001, py, 0.947)], 0.002 + j * 0.00048, 5)
    # A folded napkin and spoon on the right, with a forged bowl and a tapered neck.
    a = x
    b = y - side * 0.231
    block(p, "Leinen", (a, b, 0.928), (0.273, 0.091, 0.006), radius=0.002)
    for offset in (-0.033, -0.027):
        p.box("Rotstoff", (a, b + offset, 0.9314), (0.267, 0.003, 0.0007))
    path = [(0.121, 0.011, 0.936), (0.113, 0.016, 0.936), (-0.029, 0.007, 0.938), (-0.053, 0.008, 0.941)]
    p.solid(
        [
            [
                (a + side * u, b + j * w, z + d)
                for j, d in ((-1, -0.002), (1, -0.002), (1, 0.002), (-1, 0.002))
            ]
            for u, w, z in path
        ],
        A,
    )
    p.solid(
        [
            [
                (a + side * (0.045 * cos(tau * i / 18) - 0.094) * r, b + 0.029 * sin(tau * i / 18) * r, z)
                for i in range(18)
            ]
            for r, z in [(1, 0.94), (1, 0.944), (0.945, 0.944), (0.78, 0.936)]
        ],
        A,
    )


def table(p):
    p.smooth_angle = 37
    # The five boards and folded apron occupy the original slab's collision volume.
    from cult import hull

    hull(p, (-0.555, -1.11, 0.795), (0.555, 1.11, 0.925))
    if p.lod == 2:
        p.box(WOOD, (0, 0, 0.874), (1.11, 2.22, 0.102))
    else:
        for i in range(-2, 3):
            block(p, WOOD, (i * 0.215, 0, 0.894), (0.211, 2.163, 0.062), radius=0.006)
        for side in (-1, 1):
            block(p, S, (side * 0.54, 0, 0.881), (0.03, 2.22, 0.084), radius=0.006)
            block(p, R, (0, side * 1.095, 0.875), (1.065, 0.03, 0.095), radius=0.005)
            block(p, S, (side * 0.454, 0, 0.825), (0.049, 2.136, 0.06), radius=0.007)
            for y in (-0.89, 0.89):
                block(p, R, (side * 0.539, y, 0.866), (0.032, 0.178, 0.11), radius=0.006)
                for dy in (-0.053, 0.053):
                    nut(p, (side * 0.55, y + dy, 0.862), (side, 0, 0), 0.014)
            for x in (-0.43, -0.215, 0, 0.215, 0.43):
                pipe(p, A, [(x, side * 1.035, 0.922), (x, side * 1.035, 0.9255)], 0.011, 9)
    for sy in (-1, 1):
        for sx in (-1, 1):
            x, y = sx * 0.41, sy * 0.89
            block(p, S, (x, y, 0.423), (0.088, 0.09, 0.844), radius=0.013)
            if p.lod == 2:
                continue
            block(p, U, (x, y, 0.027), (0.11, 0.108, 0.054), radius=0.011)
            block(p, R, (x, y, 0.757), (0.119, 0.121, 0.112), radius=0.012)
            nut(p, (x + sx * 0.059, y, 0.746), (sx, 0, 0), 0.021)
            p.beam(S, (x, y, 0.52), (x, y - sy * 0.29, 0.812), 0.046)
        if p.lod < 2:
            block(p, S, (0, y, 0.815), (0.955, 0.093, 0.092), radius=0.009)
            pipe(p, S, [(-0.41, y, 0.204), (0.41, y, 0.204)], 0.028, 10)
    for row in (-1, 0, 1):
        for side in (-1, 1):
            setting(p, side, row)


def bench(p):
    from build_graybox import FACES, corners

    for pos, dims in [((0, 0, 0.52), (0.53, 2, 0.13))] + [
        ((0, y, 0.25), (0.44, 0.16, 0.5)) for y in (-0.79, 0.79)
    ]:
        p.hulls.append((corners({"center": pos, "size": dims, "yaw": 0, "pitch": 0}), FACES))
    for sign in (-1, 1):
        block(p, WOOD, (sign * 0.134, 0, 0.546), (0.262, 2, 0.078), radius=0.009)
        y = 0.79 * sign
        block(p, S, (0, y, 0.46), (0.501, 0.136, 0.092), radius=0.01)
        block(p, U, (0, y, 0.027), (0.44, 0.16, 0.054), radius=0.01)
        for sx in (-1, 1):
            p.beam(S, (sx * 0.172, y, 0.035), (sx * 0.113, y, 0.46), 0.08, 0.097)
            nut(p, (sx * 0.134, y, 0.58), (0, 0, 1), 0.012)
            if not p.lod:
                block(p, R, (sx * 0.24, y, 0.474), (0.042, 0.143, 0.087), radius=0.006)
                nut(p, (sx * 0.26, y, 0.474), (sx, 0, 0), 0.013)
    pipe(p, S, [(0, -0.8, 0.47), (0, 0.8, 0.47)], 0.034, p.N + 3)
