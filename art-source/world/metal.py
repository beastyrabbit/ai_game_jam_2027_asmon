"""Formed steel, fasteners, dented sheet stock, hoses and deposit welds."""

from math import sin, cos, pi, radians
import random
from mathutils import Vector, Matrix
from forms import rect, steps, chamfer, polar
from build_graybox import FACES, corners

S, R, T, U, W, P = "Panzerstahl", "Rostblech", "Segeltuch", "Gummi", "Wachs", "Papier"
A, O, F = "Blank", "Oel", "Flicken"


def block(p, mat, center, size, yaw=0, pitch=0, radius=0.016, collision=False):
    x, y, z = [s * 0.5 for s in size]
    r = min(radius, x * 0.47, y * 0.47, z * 0.47)
    if p.lod == 2:
        p.box(mat, center, size, yaw, pitch, collision)
        return
    m = (
        Matrix.Translation(center)
        @ Matrix.Rotation(radians(yaw), 4, "Z")
        @ Matrix.Rotation(-radians(pitch), 4, "Y")
    )
    rows = []
    for h, cut in ((-z, r), (-z + r * 0.32, r * 0.23), (-z + r, 0), (z - r, 0), (z - r * 0.32, r * 0.23), (z, r)):
        row = []
        for i, (cx, cy) in enumerate(((x - r, y - r), (-x + r, y - r), (-x + r, -y + r), (x - r, -y + r))):
            for t in steps(3 if not p.lod else 1):
                a = (i + t) * pi / 2
                row.append(m @ Vector((cx + (r - cut * 0.92) * cos(a), cy + (r - cut * 0.92) * sin(a), h)))
        rows.append(row)
    p.solid(rows, mat)
    if collision:
        p.hulls.append((corners(dict(center=center, size=size, yaw=yaw, pitch=pitch)), FACES))


def pipe(p, mat, path, r, n=10):
    pts = [Vector(v) for v in path]
    u = None
    rows = []
    for i, v in enumerate(pts):
        d = (pts[min(len(pts) - 1, i + 1)] - pts[max(i - 1, 0)]).normalized()
        u = d.orthogonal().normalized() if u is None else (u - u.dot(d) * d).normalized()
        w = d.cross(u)
        radius = r[i] if isinstance(r, list) else r
        rows.append([v + radius * (u * cos(a) + w * sin(a)) for a in (2 * pi * k / n for k in range(n))])
    p.solid(rows, mat)


def nut(p, pos, direction, r):
    if p.lod == 2:
        return
    v = Vector(pos)
    d = Vector(direction).normalized()
    if not p.lod:
        pipe(p, O, [v - d * 0.1 * r, v + d * 0.18 * r], r * 1.35, 12)
        pipe(p, A, [v + d * 0.18 * r, v + d * 0.24 * r], r * 1.2, 12)
    pipe(p, A if p.lod else S, [v, v + d * r * 0.75, v + d * r * 0.88], [r, r, r * 0.75], 6)
    if not p.lod:
        pipe(p, U, [v + d * r * 0.88, v + d * r * 0.91], r * 0.43, 6)


def weld(p, a, b, r=0.007):
    if p.lod:
        return
    rng = random.Random(44)
    a, b = Vector(a), Vector(b)
    n = max(3, int((a - b).length / (r * 1.42)))
    path = [a.lerp(b, t) for t in steps(n * 2)]
    pipe(p, A, path, [r * rng.uniform(0.9, 1.22) * (0.64 if i % 2 else 1) for i in range(len(path))], 6)


def panel(p, center, width, height, mat, seed):
    """Folded front shield in the YZ plane. Cut notches through both edges."""
    rng = random.Random(seed)
    y, z = width / 2, height / 2
    border = []
    for a, b in zip(chamfer(y, z, 0.038), chamfer(y, z, 0.038)[1:] + [chamfer(y, z, 0.038)[0]]):
        start, end = Vector(a), Vector(b)
        border.append(start)
        if (end - start).length < 0.19 or p.lod:
            continue
        for t in (0.15, 0.45, 0.79):
            center_t = t + rng.uniform(-0.07, 0.06)
            depth = rng.uniform(0.004, 0.035)
            for shift, loss in ((-0.034, 0), (-0.012, depth), (0.01, depth * 0.69), (0.036, 0)):
                v = start.lerp(end, center_t + shift)
                border.append(v * (1 - loss))
    rows = [
        [Vector(center) + Vector((x, a * k, b * k)) for a, b in border]
        for x, k in ((-0.023, 1), (0.009, 1), (0.015, 0.988))
    ]
    if not p.lod and mat in (R, "Altweiss"):
        # Recess the sheet around an off-centre impact, keeping the rear skin intact.
        for k, depth in ((0.42, 0), (0.25, 0.002), (0.16, 0.011), (0.065, 0.014)):
            rows.append(
                [
                    Vector(center) + Vector((0.015 - depth, a * k - 0.395 * (1 - k), b * k - 0.127 * (1 - k)))
                    for a, b in border
                ]
            )
    p.solid(rows, mat)


def case(p, energy=False):
    block(p, U, (0, 0, 0.4), (0.85, 1.18, 0.74), radius=0.062)
    p.hulls.append((corners(dict(center=(0, 0, 0.43), size=(0.96, 1.25, 0.86), yaw=0, pitch=0)), FACES))
    for s in (-1, 1):
        block(p, U, (0, s * 0.508, 0.037), (0.928, 0.175, 0.074))
    for x, w, z, h, mat in ((0.42, 1.12, 0.398, 0.574, S), (0.437, 1.05, 0.403, 0.492, "Altweiss" if not energy else R)):
        panel(p, (x, 0, z), w, h, mat, 41)
    block(p, S, (0, 0, 0.735), (0.92, 1.23, 0.155), radius=0.042)
    block(p, T if energy else S, (0, 0, 0.814), (0.68, 0.92, 0.029))
    for s in (-1, 1):
        block(p, S, (0, s * 0.591, 0.40), (0.844, 0.055, 0.59), radius=0.022)
        block(p, "Altweiss", (0, s * 0.617, 0.40), (0.68, 0.035, 0.43))
        for t in (-1, 1):
            block(p, S, (t * 0.402, s * 0.548, 0.425), (0.143, 0.171, 0.77), radius=0.036)
            for z in (0.097, 0.724):
                block(p, A, (t * 0.41, s * 0.55, z), (0.165, 0.198, 0.136), radius=0.033)
                nut(p, (t * 0.494, s * 0.55, z), (t, 0, 0), 0.02)
            block(p, S, (t * 0.446, s * 0.292, 0.429), (0.078, 0.106, 0.735), radius=0.018)
            block(p, O, (t * 0.494, s * 0.292, 0.617), (0.043, 0.154, 0.242))
            block(p, A, (t * 0.531, s * 0.292, 0.63), (0.039, 0.102, 0.164))
            pipe(p, U, [(t * 0.55, s * 0.292 - 0.066, 0.677), (t * 0.55, s * 0.292 + 0.066, 0.677)], 0.018)
            nut(p, (t * 0.55, s * 0.292, 0.577), (t, 0, 0), 0.017)
        block(p, U, (0, s * 0.298, 0.828), (0.896, 0.11, 0.053))
        block(p, R, (0, s * 0.298, 0.855), (0.44, 0.082, 0.009))
        for z in (0.17, 0.27, 0.54, 0.64):
            block(p, S, (0, s * 0.636, z), (0.565, 0.033, 0.039))
        pipe(
            p,
            U,
            [
                (-0.18, s * 0.655, 0.475),
                (-0.18, s * 0.693, 0.39),
                (-0.13, s * 0.72, 0.369),
                (0.13, s * 0.72, 0.369),
                (0.18, s * 0.693, 0.39),
                (0.18, s * 0.655, 0.475),
            ],
            0.028,
        )
        for t in (-1, 1):
            nut(p, (t * 0.18, s * 0.652, 0.48), (0, s, 0), 0.026)
    for z in (0.063, 0.143, 0.678):
        block(p, S, (0, 0, z), (0.942, 1.227, 0.061), radius=0.022)
    block(p, S, (0.463, 0, 0.42), (0.052, 0.411, 0.27))
    weld(p, (0.483, -0.19, 0.556), (0.483, 0.19, 0.556))
    for s in (-1, 1):
        for t in (-1, 1):
            nut(p, (0.491, s * 0.167, 0.42 + t * 0.104), (1, 0, 0), 0.013)
    if not p.lod:
        for i in range(13):
            p.box(
                "Altweiss",
                (0.493, -0.123 + i * 0.019, 0.394),
                (0.008, 0.009 if i % 3 else 0.015, 0.076 if i % 4 else 0.099),
            )
        for j in range(5):
            p.box(A, (0.494, -0.129 + j * 0.042, 0.483), (0.01, 0.032, 0.009))
        for i in range(7):
            block(p, U, (0.016 * i - 0.048, 0, 0.833), (0.008, 0.34, 0.012))


def ring(p, mat, inner, outer, z, h, n=None):
    r = min(h * 0.24, (outer - inner) * 0.26, 0.035)
    # At a distance the rolled lip is narrower than a pixel.
    if p.lod:
        count = (36 if outer > 1.6 else 24) if p.lod == 1 else (24 if outer > .7 else 12)
        p.arc(mat, inner, outer, z, z + h, 0, 360, count)
        return
    p.lathe(
        mat,
        [
            (inner, z),
            (outer - r, z),
            (outer, z + r),
            (outer, z + h - r),
            (outer - r, z + h),
            (inner + r, z + h),
            (inner, z + h - r),
        ],
        0,
        360,
        n or (96 if outer > 1.6 else 60 if outer > .68 else 36),
    )


def dial(p):
    # Load-bearing casing and recessed, independently replaceable face panels.
    for values in (
        (S, 0.06, 3.5, -0.32, 0.32),
        (U, 0.08, 3.36, -0.01, 0.035),
        (S, 3.12, 3.43, 0, 0.24),
        (A, 3.04, 3.15, 0, 0.15),
        (U, 2.95, 3.06, 0, 0.105),
        (S, 0.06, 0.65, 0.02, 0.08),
        (A, 0.075, 0.39, 0.09, 0.13),
        (O, 0.04, 0.22, 0.21, 0.17),
        (S, 0.025, 0.184, 0.365, 0.155),
    ):
        ring(p, *values)
    for i in range(12):
        a = i * 30
        p.arc(S, 0.48, 2.98, 0.019, 0.053, a + 0.18, a + 29.82, p.N)
        p.arc(R if i in (0, 7) else S, 3.17, 3.41, 0.227, 0.259, a + 0.39, a + 29.61, p.N)
        if p.lod < 2:
            for d in (2, 28):
                nut(p, polar(3.28, a + d, 0.259), (0, 0, 1), 0.064)
            nut(p, polar(0.506, a, 0.103), (0, 0, 1), 0.048)
            if not p.lod:
                for d in (5, 25):
                    nut(p, polar(2.42, a + d, 0.053), (0, 0, 1), 0.034)
        block(p, "Altweiss", polar(2.7, a, 0.091), (0.48, 0.145, 0.076), a)
        if i % 3 == 0:
            block(p, R, polar(2.73, a, 0.133), (0.269, 0.078, 0.016), a)
        if p.lod == 2:
            continue
        for d in (6, 12, 18, 24):
            p.box("Altweiss", polar(2.846, a + d, 0.075), (0.17, 0.041, 0.045), a + d)
        # Riveted Roman indices cut from salvaged enamel strip.
        glyph = ("III", "II", "I", "XII", "XI", "X", "IX", "VIII", "VII", "VI", "V", "IV")[i]
        widths = [0.156 if c == "I" else 0.34 for c in glyph]
        cursor = -sum(widths) * 0.5
        for letter, width in zip(glyph[::-1], widths[::-1]):
            y = cursor + width / 2
            cursor += width
            for sign in [0] if letter == "I" else [-1, 1]:
                p.beam(
                    "Altweiss",
                    polar(1.76, a, 0.085, y + (0.0 if letter == "V" else sign * 0.113)),
                    polar(2.27, a, 0.085, y - sign * 0.113),
                    0.068,
                    0.068,
                )
    if p.lod < 2:
        for r in (1.58, 2.36):
            ring(p, A, r, r + 0.032, 0.045, 0.036)
        for i in range(36):
            p.box(A, polar(0.79, i * 10, 0.072), (0.205, 0.063, 0.041), i * 10)
        for a in range(0, 360, 90):
            block(p, S, polar(3.313, a, 0.255), (0.352, 0.446, 0.113), a, radius=0.035)
            for s in (-1, 1):
                nut(p, polar(3.31, a, 0.31, s * 0.114), (0, 0, 1), 0.052)
        nut(p, (0, 0, 0.519), (0, 0, 1), 0.115)
    p.hulls.append((corners(dict(center=(0, 0, -0.07), size=(6.6, 6.6, 0.50), yaw=0, pitch=0)), FACES))


def hand(p, length):
    w = 0.148 if length < 2 else 0.108
    for z, scale, mat in ((0, 1.35, U), (0.031, 1, "Altweiss")):
        p.solid(
            [
                [(x, y, h) for y, h in rect(-r * scale, r * scale, z, z + 0.048)]
                for x, r in (
                    (-0.69, w * 1.12),
                    (-0.38, w),
                    (0, w * 1.34),
                    (length - 0.41, w * 0.73),
                    (length, 0.018),
                )
            ],
            mat,
        )
    block(p, R, (-0.53, 0, 0.053), (0.32, 0.33, 0.06))
    if p.lod < 2:
        block(p, R, (length * 0.54, 0, 0.081), (length * 0.57, 0.056, 0.009))
        for s in (-1, 1):
            nut(p, (-0.524, 0.083 * s, 0.083), (0, 0, 1), 0.016)
    p.hulls.append(
        (
            corners(
                dict(center=((length - 0.69) * 0.5, 0, 0.05), size=(length + 0.69, w * 2.7, 0.1), yaw=0, pitch=0)
            ),
            FACES,
        )
    )


def fabric(p, mat, point, nu, nv, normal):
    # Closed shell with hem. Offset along an axis that never lies in the cloth.
    edge = [(v, -0.009) for v in steps(nv)] + [(v, 0.009) for v in steps(nv)[::-1]]
    p.solid([[point(u, v) + normal * d for v, d in edge] for u in steps(nu)], mat)


def tarp(p):
    import folds

    def roof(u, v):
        x, y = u * 2 - 1, v * 2 - 1
        e = 1 - x * x
        f = 1 - y * y
        tension = sin(21 * y + 7 * x + 1.85 * sin(x * 3 - y)) + sin(32 * y - 13 * x + 2.9 * sin(y * 4 + x))
        ripple = 0.021 * tension + 0.012 * sin(47 * x * y + 5 * y)
        h = 0.953 * (1 - abs(x)) - 0.177 * e - 0.373 * f - 0.13 * abs(sin(pi * x)) + 0.058 * x * y
        return Vector((x * 2 - 0.07 * e * f, y * 2.5 + 0.063 * e * sin(x * 6), h + ripple * (e + f) * 0.7))

    up = Vector((0, 0, 1))
    fabric(p, T, roof, (36, 16, 10)[p.lod], (52, 23, 12)[p.lod], up)
    if p.lod < 2:
        # A strip of faded replacement canvas runs over the ridge.
        fabric(p, "Rotstoff", lambda u, v: roof(0.348 + 0.278 * u, v) + up * 0.025, p.N, p.N * 4, up)
    for u in (0, 1):
        s = u * 2 - 1
        for v in (0, 1):
            top = roof(u, v)
            foot = Vector((top.x, top.y, -3))
            pipe(p, S, [foot, top + 0.128 * up], 0.052, p.N + 3)
            block(p, S, foot + up * 0.061, (0.225, 0.222, 0.122))
            p.hulls.append(
                (corners(dict(center=(top.x, top.y, -1.5), size=(0.129, 0.129, 3), yaw=0, pitch=0)), FACES)
            )
            if p.lod < 2:
                for z in (-2.74, -1.9, -0.35):
                    base = Vector((top.x, top.y, z))
                    pipe(p, A, [base, base + 0.075 * up], 0.066)
                pipe(p, A, [top - 0.083 * up, top + 0.07 * up], 0.077)
                for i in range(5 if not p.lod else 1):
                    pipe(
                        p,
                        F,
                        [
                            top + Vector((0.082 * cos(a), 0.082 * sin(a), 0.019 * i - 0.072))
                            for a in (2 * pi * t for t in steps(16))
                        ],
                        0.012,
                        5,
                    )
                pipe(
                    p,
                    U,
                    [top, top + Vector((0.126 * s, 0.1, -0.23)), top + Vector((0.16 * s, 0.06, -0.53 - 0.15 * v))],
                    0.016,
                )

        # One corner is tied up. The neighbouring bay hangs lower.
        def curtain(a, b):
            t = a * 2 - 1
            q = roof(u, a)
            fold = folds.hang(a,b)
            depth = 0.16 + 0.72 * (1 - t * t) + 0.18 * sin(9 * a) + (0.28 if s < 0 else 0)
            rag = 0.042 * sin(35 * a) + 0.026 * sin(116 * a) + 0.019 * cos(83 * a)
            return q + Vector(
                (
                    s * (0.026 + b * (fold * 1.55 + 0.035) + 0.145 * sin(b * pi) * sin(11 * a)),
                    0.103 * b * sin(14 * a),
                    -b * (depth + rag),
                )
            )

        side = Vector((s, 0, 0))
        fabric(p, T, curtain, (96, 42, 18)[p.lod], (8, 5, 3)[p.lod], side)
        if p.lod < 2:
            for a, b in ((0.09, 0.31), (0.6, 0.81)):

                def patch(x, y):
                    return curtain(a + x * (b - a), 0.18 + 0.63 * y + 0.046 * x) + 0.023 * side

                fabric(p, F, patch, (16, 8)[p.lod], (7, 4)[p.lod], side)
                if not p.lod:
                    for y in (0.072, 0.933):
                        for i in range(19):
                            pipe(p, "Leinen", [patch((i + j) / 19, y) + 0.012 * side for j in (0.14, 0.75)], 0.004, 4)
            pipe(p, F, [curtain(t, 0.98) + side * 0.012 for t in steps(96 if not p.lod else 36)], 0.017, 6)
            pipe(p, U, [roof(u, t) - 0.025 * up for t in steps(48 if not p.lod else 18)], 0.024, 6)
            for i in range(1, 10):
                q = curtain(i * 0.1, 0.093) + 0.018 * side
                pipe(
                    p,
                    A,
                    [q + Vector((0, 0.039 * sin(2 * pi * t), 0.039 * cos(2 * pi * t))) for t in steps(12 if not p.lod else 6)],
                    0.011,
                    6,
                )
                pipe(p, U, [q, q + 0.014 * side], 0.025)
    for v in (0, 1):
        for u in (0, 1):
            pipe(p, S, [roof(u + (0.5 - u) * t, v) - 0.077 * up for t in steps(p.N * 2)], 0.042)
        pipe(p, F, [roof(t, v) for t in steps(p.N * 5)], 0.024, 6)
    if p.lod < 2:
        for u in (0.19, 0.348, 0.626, 0.77):
            pipe(p, F, [roof(u, t) + 0.029 * up for t in steps(64 if not p.lod else 20)], 0.012, 6)
        for a, b, w, h in ((0.62, 0.26, 0.185, 0.21), (0.13, 0.7, 0.18, 0.195), (0.19, 0.048, 0.125, 0.23)):
            fabric(p, F, lambda u, v: roof(a + w * u, b + h * v + 0.039 * u) + up * 0.025, 10 if not p.lod else 4, 12 if not p.lod else 5, up)


def mount(p):
    # Six hydraulic outriggers and a dry bearing seat for the weapon.
    for values in (
        (S, 0.18, 1.52, 0, 0.214),
        (O, 1.06, 1.445, 0.19, 0.085),
        (S, 0.42, 1.16, 0.192, 0.45),
        (A, 1.095, 1.2, 0.508, 0.106),
        (O, 0.22, 1.04, 0.615, 0.108),
        (S, 0.12, 1.26, 0.714, 0.132),
        (O, 0.74, 1.088, 0.84, 0.105),
        (S, 0.165, 1.013, 0.938, 0.168),
        (A, 0.12, 0.87, 1.088, 0.132),
    ):
        ring(p, *values)
    for a in range(0, 360, 60):

        def at(r, z, t=0):
            return Vector(polar(r, a, z, t))

        block(p, S, at(1.95, 0.208), (1.83, 0.56, 0.303), a, radius=0.054, collision=True)
        block(p, U, at(2.612, 0.077), (0.746, 0.876, 0.154), a, radius=0.047)
        block(p, S, at(2.577, 0.207), (0.76, 0.822, 0.196), a, radius=0.047)
        block(p, "Altweiss", at(2.714, 0.318), (0.287, 0.71, 0.055), a)
        for t in (-1, 1):
            # Paired pivot ears and reinforcement plates.
            block(p, S, at(2.4, 0.452, t * 0.211), (0.37, 0.101, 0.289), a, radius=0.035)
            block(p, "Altweiss", at(1.69, 0.404, t * 0.248), (0.94, 0.094, 0.291), a, -12, 0.027)
            if p.lod < 2:
                for r in (1.42, 1.94):
                    nut(p, at(r, 0.426 - (r - 1.69) * 0.21, t * 0.295), at(0, 0, t), 0.044)
                nut(p, at(2.393, 0.46, 0.263 * t), at(0, 0, t), 0.076)
                nut(p, at(2.725, 0.346, t * 0.245), (0, 0, 1), 0.064)
                weld(p, at(2.24, 0.311, 0.265 * t), at(2.568, 0.311, t * 0.265), 0.013)
        start, end = at(2.4, 0.464), at(0.91, 0.935)
        pipe(p, S, [at(2.4, 0.464, -0.246), at(2.4, 0.464, 0.246)], 0.089, p.N + 4)
        pipe(p, A, [start, end], 0.099, p.N + 4)
        pipe(p, S, [start.lerp(end, u) for u in (0.33, 0.37, 0.84, 0.92)], [0.156, 0.181, 0.181, 0.147], p.N + 4)
        if p.lod == 2:
            continue
        for offset, mat, r in (
            (0.21, O, 0.121),
            (0.31, A, 0.185),
            (0.39, S, 0.195),
            (0.76, S, 0.205),
            (0.85, A, 0.19),
        ):
            pipe(p, mat, [start.lerp(end, u) for u in (offset, offset + 0.051)], r, p.N + 4)
        for t in (-1, 1):
            pipe(p, A, [at(1.13, 0.778, 0.345 * t), at(1.227, 0.731, 0.385 * t)], 0.075, 6)
            pipe(p, A, [at(2.24, 0.367, t * 0.318), at(2.286, 0.414, t * 0.255)], 0.067, 6)
        for j in range(3):
            nut(p, polar(0.933, a + 10 + j * 19, 1.108), (0, 0, 1), 0.045)
        for j in range(5):
            angle = a + j * 8 + 14
            p.box(S, polar(1.139, angle, 0.375), (0.21, 0.086, 0.26), angle, -16)
        if not p.lod:
            for t in (-1, 1):
                pipe(
                    p,
                    U,
                    [
                        at(1.1, 0.808, 0.341 * t),
                        at(1.314, 0.708, t * 0.433),
                        at(1.55, 0.484, t * 0.489),
                        at(1.9, 0.311, t * 0.47),
                        at(2.22, 0.336, t * 0.36),
                        at(2.29, 0.425, 0.232 * t),
                    ],
                    0.038,
                )
                for r in (1.33, 1.89):
                    weld(p, at(r - 0.08, 0.353, 0.296 * t), at(r + 0.08, 0.353, 0.296 * t), 0.011)
            for i in range(4):
                p.box(U, at(2.72, 0.35, (i - 1.5) * 0.084), (0.169, 0.047, 0.015), a)
    p.hulls.append((corners(dict(center=(0, 0, 0.61), size=(2.33, 2.33, 1.22), yaw=0, pitch=0)), FACES))
