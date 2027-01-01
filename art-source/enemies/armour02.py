"""Formed lamellae, load bearing harness and greaves for the crouched marsh folk."""

import numpy as np
from math import sin, cos, pi
from workshop import X, Y, Z, A, parts, unit, grid, sweep, oval, rod, interp

B = "Brass"
P = "Plate"
C = "Copper"
F = "Fold"
L = "Hide"
T = "chest"
rnd = np.random.default_rng(6925)


def stud(k, c, r=0.45, mat=B):
    oval(k, mat, c, [r] * 3, 6, 4, rnd.uniform(0.75, 1.21))


def rim(k, mat, c, axis, profile, m=18, tone=1, guide=Y):
    if abs(axis @ guide) > 0.895:
        guide = Z if abs(axis[2]) < 0.9 else X
    side = unit(np.cross(axis, guide))
    front = np.cross(side, axis)
    a = np.linspace(0, 2 * pi, m + 1)[:, None]
    p = np.stack(
        [c + axis * z + (side * np.cos(a) + front * np.sin(a)) * r for z, r in profile]
    )
    grid(k, mat, p, tone)


def open_ends():
    k, mat, p, fs, uv, colors = parts[-1]
    parts[-1] = k, mat, p, fs[:-2], uv[: -len(fs[-1]) - len(fs[-2])], colors


def hoop(k, mat, c, axis, r, width, m=18, shade=1):
    rim(
        k,
        mat,
        c,
        axis,
        [
            (-width * 0.47, r - 0.91),
            (-width * 0.5, r - 0.37),
            (-width * 0.39, r),
            (width * 0.39, r),
            (width * 0.5, r - 0.26),
            (width * 0.48, r - 0.91),
        ],
        m,
        shade,
    )
    open_ends()


def spline(k, mat, points, r, n=13, m=8, guide=Y, tone=1, rough=0):
    sweep(k, mat, [(*p, r) for p in points], m, n, guide, tone, rough=rough)


def strap(k, mat, line, width, depth, guide, tone=1):
    q = interp(line, np.linspace(0, 1, len(line) * 2))
    t = unit(np.gradient(q, axis=0))
    n = unit(np.cross(t, guide))
    across = np.cross(n, t)
    contour = [
        (-0.91, -1),
        (-1, -0.53),
        (-1, 0.52),
        (-0.91, 1),
        (0.91, 1),
        (1, 0.54),
        (1, -0.56),
        (0.91, -1),
        (-0.91, -1),
    ]
    p = np.stack(
        [q + width * 0.5 * u * across + depth * 0.5 * v * n for u, v in contour], 1
    )
    grid(k, mat, p, tone)
    return q, n, across


def buckle(k, c, u, v, thick=0.49):
    for s in (-1, 1):
        for a, b in [(u * s, v), (v * s, u)]:
            rod(k, B, c + a - b, c + a + b, thick, 7)
    rod(k, B, c - u, c + 0.32 * u, 0.73 * thick, 6)
    stud(k, c + 0.3 * u, thick)


def lamella(k, point, low, high, a, b, material=P, rivet=True, shade=1):
    # The lower edge kicks out, the upper edge tucks under the next scale.
    lip = rnd.uniform(0.76, 1.55)
    drop = rnd.uniform(-0.75, 0.52)
    rows = []
    for f, width, depth in [
        (0.016, 0.68, 0.77),
        (0.09, 0.93, 1),
        (0.81, 0.985, 0.74),
        (0.99, 0.88, 0.12),
    ]:
        row = []
        for x, y in [
            (-1, 0),
            (-0.84, 0.85),
            (0, 1),
            (0.84, 0.85),
            (1, 0),
            (0.72, -0.51),
            (-0.72, -0.51),
            (-1, 0),
        ]:
            angle = (a + b) * 0.5 + (b - a) * width * 0.5 * x
            z = low + (high - low) * f + (drop + 0.34 * x * x) * (1 - f) ** 2
            row.append(point(z, angle, (0.56 * depth + 0.52 * y) * lip))
        rows.append(row)
    shade *= rnd.uniform(0.73, 1.16)
    grid(
        k,
        material,
        A(rows),
        shade
        * A([[0.74], [1.13], [0.93], [0.44]])
        * A([[0.61, 0.91, 1, 0.95, 0.58, 0.36, 0.32, 0.61]]),
    )
    if rivet:
        stud(k, point(low + (high - low) * 0.25, (a + b) * 0.5, lip * 1.12), 0.475)


def jacket():
    # The belly fills the fronts of the scales. Each profile is centre X, depth and half-width.
    c = A(
        [
            [67, -9, 21.6, 26],
            [77, -7, 22, 25],
            [84, -3, 24, 26],
            [91, 0, 25.9, 27],
            [99, 4, 26.8, 29.3],
            [107, 6, 26.5, 31],
            [115, 6, 26, 32],
            [122, 6, 23, 29],
            [129, 6, 17, 22],
            [135, 6, 6, 9],
        ]
    )

    def point(z, a, d):
        x, r, b = (np.interp(z, c[:, 0], c[:, i]) for i in [1, 2, 3])
        return A([x + (r + d) * cos(a), (b + d) * sin(a), z])

    def band(lo, hi, mat, extra):
        rows = [
            np.stack([point(z, a, depth + extra) for a in np.linspace(0, 2 * pi, 41)])
            for z, depth in [
                (lo, -0.42),
                (lo + 0.41, 0.22),
                (hi - 0.41, 0.27),
                (hi, -0.37),
            ]
        ]
        grid(T, mat, A(rows))
        if lo < 120:
            open_ends()

    rows = [
        np.stack([point(z, a, -0.7) for a in np.linspace(0, 2 * pi, 41)])
        for z in np.linspace(69, 130, 20)
    ]
    grid(T, L, A(rows), 0.46)
    open_ends()

    # Low back flap over the haunches, with a folded leather hem.
    def back(z, a, d):
        v = (74 - z) / 23
        d -= max(0, z - 67) * 0.63
        return A(
            [
                -9 - (21.4 + d + 3.9 * v) * cos(a),
                (26 + 6.7 * v + d) * sin(a),
                z + 4.41 * v * a * a,
            ]
        )

    rows = [
        np.stack(
            [back(z, a, -0.75) for a in np.linspace(-1.32, 1.32, 22)]
            + [back(z, a, -1.89) for a in np.linspace(1.32, -1.32, 22)]
            + [back(z, -1.32, -0.75)]
        )
        for z in [50, 52, 61, 72, 74]
    ]
    grid(T, L, A(rows))
    for j in range(3):
        for i in range(-5, 5):
            lamella(T, back, 51 + j * 7.32, 58.8 + j * 7.32, i * 0.252, (i + 1) * 0.252)
    for z in [50.52, 53.35]:
        spline(
            T, C, [back(z, a, 1) for a in np.linspace(-1.31, 1.31, 17)], 0.54, 24, 7, Z
        )
    for j in range(8):
        n = 27 if j < 6 else 23
        for i in range(n):
            a = (i - 0.46 + 0.22 * (j % 2)) * 2 * pi / n
            mid = a + pi / n
            z = 74.5 + j * 7.19 + 0.45 * cos(mid * 3) - 1.5 * cos(mid)
            if j > 6 and cos(mid) > 0.64:
                continue
            if j > 5 and abs(sin(mid)) > 0.9:
                continue
            lamella(T, point, z, z + 7.61, a, a + 2 * pi / n, rivet=cos(mid) > 0.26)
    # The two shoulder yokes climb to a shallow saddle behind the head.
    for sign in (-1, 1):
        for j in range(3):
            path = [
                (18 - j * 5, sign * 26, 121),
                (15 - j * 5, sign * 21, 128),
                (13 - j * 5, sign * 15, 131),
                (9 - j * 5, sign * 8, 132),
                (6 - j * 5, sign * 1, 130.3),
            ]
            strap(T, P, path, 6.8, 1.63, X, 0.86 + 0.13 * j)
            spline(T, B, A(path) + [2.94, 0, 0.59], 0.41, 12, 6, X)
            for i in [1, 3]:
                stud(T, A(path[i]) + Z * 0.98, 0.68)
        path = [
            (19, sign * 23, 120),
            (16, sign * 19, 129),
            (11, sign * 14, 132.16),
            (5, sign * 10, 133.7),
            (-3, sign * 7, 133),
            (-11, sign * 5, 129),
            (-17, sign * 6, 124),
        ]
        strap(T, L, path, 4.35, 1.78, Y)
        for q in path[1:-1]:
            stud(T, A(q) + Z * 1.05, 0.81)
    for s in (-1, 1):
        brace = [
            (24, s * 21, 96),
            (27, s * 21, 104),
            (26, s * 22, 111),
            (21, s * 22, 121),
            (12, s * 21, 129),
            (3, s * 19, 132),
            (-10, s * 16, 126),
        ]
        strap(T, L, brace, 5.9, 1.74, Y)
        strap(T, C, A(brace) + [1, 0, 0.91], 2.99, 1.08, Y)
        for k in (1, 2, 3, 4, 5):
            stud(T, A(brace[k]) + [1.45, 0, 1.31], 0.74, B)
    band(70.4, 79.7, L, 1.67)
    for z in [70.3, 78.85]:
        band(z, z + 1.02, C, 1.99)
    for a in np.arange(-3, 3, 0.18):
        stud(T, point(73, a, 2.1), 0.385)
    buckle(T, A([17, 0, 75]), Y * 5, Z * 3.93 + X * 1.5, 0.75)
    for s in [-1, 1]:
        a = s * 0.62
        p = point(74.8, a, 2.35)
        strap(T, L, [p + [1, 0, -5], p + X * 1.8, p + [2, 0, 5]], 3.8, 1.21, Y)
        stud(T, p + [2.61, 0, 1.75], 0.61)
    # Diagonal belt, rolled edges, buckle and adjusting holes.
    line = [
        (11, -15, 75),
        (19.8, -11, 84),
        (27.1, -6, 91),
        (31.85, 0.4, 97),
        (32.4, 7, 103),
        (31, 14, 109),
        (25, 22, 115),
        (13, 24, 125),
        (4, 21, 130),
        (-9, 18, 126),
        (-21, 10, 117),
        (-25.61, 1, 99),
        (-28, -9, 81),
    ]
    q, n, v = strap(T, L, line, 5.27, 1.5, A([0, 1, -1]))
    for s in (-1, 1):
        spline(T, C, q + s * v * 2.36 - n * 0.61, 0.159, 25, 5, A([0, 1, -1]), 0.71)
    buckle(T, A([33.2, 2.4, 99]), A([-0.14, 2.85, 2.67]), A([-0.12, 2.45, -2.62]), 0.54)
    for a in [2, 3, 4, 5, 9, 10, 11]:
        stud(T, q[a] - n[a] * 0.83, 0.43, B if a > 6 else F)

    # Hanging apron. Riveted borders run down either side.
    def apron(z, a, d):
        return A([21 - (z - 43) * 0.294 + d - 1.6 * a * a, 9.78 * a, z + 1.1 * a * a])

    for i in range(5):
        for j in range(5):
            lamella(
                "apron",
                apron,
                42 + i * 5.79,
                48 + i * 5.79,
                -1 + 0.4 * j,
                -0.6 + 0.4 * j,
                rivet=i % 2 == 0,
            )
    spline(
        "apron",
        C,
        [apron(42.32, a, 1.24) for a in np.linspace(-1, 1, 7)],
        0.58,
        10,
        7,
        Z,
    )
    for s in (-1, 1):
        line = [apron(z, s, 1.06) for z in [43, 52, 61, 72]]
        strap("apron", C, line, 1.74, 1.46, Y)
        for z in range(44, 71, 5):
            stud("apron", apron(z, s, 1.84), 0.59)
    for s in (-1, 1):
        c = A([7 if s > 0 else -6, 29 * s, 77.0])
        oval(T, L, c, [7, 5.7, 9], 12, 8, power=0.36)
        oval(
            T, L, c + [0.51, 0.91 * s, 3.54], [7.16, 5.93, 4.7], 12, 7, 1.46, power=0.36
        )
        strap(
            T,
            L,
            [
                c + [6, 6 * s, 5],
                c + [7.45, 3 * s, 4],
                c + [7.79, 1 * s, 1],
                c + [7.6, 1 * s, -7],
            ],
            3.1,
            0.89,
            Y,
        )
        # Stitched, turned flap and stud on the outside of each belt pouch.
        lip = [
            c + [x, y * s, z]
            for x, y, z in [
                (7, 2, 1),
                (6.2, 5.9, 0.61),
                (0, 7, -0.85),
                (-5.4, 6.1, 0.29),
                (-7, 3, 1),
            ]
        ]
        spline(T, C, lip, 0.36, 13, 6, Z)
        strap(
            T,
            L,
            [
                c + [0, 5 * s, 7.44],
                c + [0, 7.38 * s, 4],
                c + [0, 6.92 * s, -0.6],
                c + [0, 6.1 * s, -5.7],
            ],
            3.71,
            0.98,
            X,
        )
        stud(T, c + [0, 7.59 * s, -0.61], 1.13)
        buckle(T, c + [8.28, 1 * s, -2], Z * 1.86, Y * 1.98, 0.31)


def pauldron(s):
    k = T
    c = A([13, 30, 109]) if s > 0 else A([4, -29, 117])

    def dome(t, a, d):
        rad = 18.82 + d
        return c + A(
            [
                cos(a) * rad * sin(t),
                sin(a) * rad * sin(t),
                rad * 0.91 * cos(t) + 2 * cos(a) * sin(t) - s * sin(a) * 2.1,
            ]
        )

    for j in range(3):
        lo = 0.04 + j * 0.492
        hi = lo + 0.59
        z = [
            (lo, -0.3),
            (lo, 0.35),
            (lo + 0.17, 0.52),
            (hi - 0.04, 0.25),
            (hi, -0.23),
            (hi - 0.06, -1.7),
            (lo, -1.47),
        ]
        grid(
            k,
            P,
            A(
                [
                    [dome(t, a, off - j * 0.52) for a in np.linspace(0, 2 * pi, 33)]
                    for t, off in z
                ]
            ),
        )
        for i in range(15):
            a = i * 2 * pi / 15 + 0.07 * j
            spline(
                k,
                F,
                [
                    dome(t, a, 0.41 - j * 0.52)
                    for t in (lo + 0.07, lo + 0.22, hi - 0.07)
                ],
                0.165,
                5,
                5,
                A([sin(a), -cos(a), 0]),
            )
        spline(
            k,
            B,
            [dome(hi - 0.045, a, 0.36 - j * 0.52) for a in np.linspace(0, 2 * pi, 33)],
            0.52,
            33,
            7,
            Z,
        )
        for i in range(9):
            stud(k, dome(hi - 0.13, i * 0.68, 0.48 - j * 0.52), 0.45)
    # Copper braces go over each dome and turn down at the front.
    for a in [0.5 * s, 1.03 * s]:
        line = [dome(t, a, 1.06 - 0.7 * t) for t in np.linspace(-1.04, 1.49, 10)]
        strap(k, C, line, 4.03, 1.34, A([-sin(a), cos(a), 0]))
        for t in [-0.88, 0.11, 0.62, 1.35]:
            stud(k, dome(t, a, 1.64 - 0.65 * t), 0.78)


def sleeve(k, start, end, r0, r1, steps):
    d = unit(end - start)
    length = np.linalg.norm(end - start)
    u = unit(np.cross(d, Y))
    v = np.cross(u, d)

    def point(z, a, off):
        r = r0 + (r1 - r0) * (z / length)
        return start + z * d + (r + off) * (cos(a) * u + sin(a) * v)

    # Hollow lining with turned lips leaves the joint openings clear.
    rim(
        k,
        L,
        start,
        d,
        [
            (0.45, r0 - 1.42),
            (0, r0 - 1.21),
            (0, r0 - 0.27),
            (length, r1 - 0.27),
            (length, r1 - 1.21),
            (length - 0.41, r1 - 1.42),
        ],
        20,
        0.53,
    )
    open_ends()
    for j in range(steps):
        for i in range(13):
            a = (i + 0.25 * (j % 2)) * 2 * pi / 13
            lo = j * length / steps
            lamella(
                k,
                point,
                lo,
                lo + length / steps + 0.31,
                a,
                a + 2 * pi / 13,
                rivet=i % 2 == 0,
            )
    for t in (0.03, 0.52, 0.964):
        p = start + (end - start) * t
        r = r0 * (1 - t) + r1 * t
        hoop(k, C if t != 0.52 else L, p, d, r + 1.39, 2.08)
        for sign in (-1, 1):
            hoop(k, B, p + d * sign * 0.93, d, r + 1.56, 0.53, 18)
        for a in np.arange(0, 6, 0.86):
            stud(k, point(length * t, a, 1.47), 0.39)


def fit_cuff(mark, start, end, base, normal, twist):
    # Set the cuff square to the boot or belt, and incline the far lip towards the knee.
    axis = unit(end - start)
    length = np.linalg.norm(end - start)

    def frame(n):
        u = unit(np.cross(n, Y))
        return A([u, np.cross(u, n), n])

    origin = frame(axis)
    lower = frame(normal)
    upper = frame(unit(axis * twist + normal * (1 - twist)))
    for _, _, p, *_ in parts[mark:]:
        local = (p - start) @ origin.T
        f = local[:, 2:] / length
        p[:] = (1 - f) * (base + local[:, :2] @ lower[:2]) + f * (
            end + local[:, :2] @ upper[:2]
        )


def boot(s):
    ankle = A([-4 if s < 0 else -17, s * 33, 13])
    knee = A([15 if s < 0 else 5, s * 26, 41])
    tag = "l" if s < 0 else "r"
    k = "foot_" + tag
    lower = "shin_" + tag
    mark = len(parts)
    sleeve(
        lower,
        ankle + unit(knee - ankle) * 0.74,
        knee - unit(knee - ankle) * 9.2,
        10.69,
        10.06,
        4,
    )
    fit_cuff(
        mark,
        ankle + unit(knee - ankle) * 0.74,
        knee - unit(knee - ankle) * 9.2,
        ankle + [4.1, -s * 1.6, 8.92],
        Z,
        0.42,
    )
    t = s * 0.31
    start = len(parts)
    # Rising leather shaft and welt. Carry the upper edge towards the knee.
    root = A([3.62, -1.11 * s, 13])
    rim(
        k,
        L,
        root,
        Z,
        [(-6, 11.02), (1, 12.41), (4, 12.13), (6.1, 11.21), (7.2, 10.8)],
        20,
    )
    # Flexible boot tongue bridging the ankle seam under the lower cuff.
    rim(
        k,
        L,
        root + [0.24, 0, 0],
        Z,
        [(3, 10.4), (6, 10.82), (7.7, 11.41), (8.28, 11.42)],
        20,
        0.76,
    )
    hoop(k, C, root + Z * 5.82, Z, 12.38, 1.97)
    hoop(k, B, root + Z * 6.66, Z, 12.57, 0.79)
    for a in np.arange(0, 6, 0.47):
        stud(k, root + [12.48 * cos(a), 12.48 * sin(a), 5.66], 0.48)
    for h, r in [(8, 13.2), (12, 13.13)]:
        hoop(k, C, A([0, 0, h]), Z, r, 2.96)
        hoop(k, B, A([0, 0, h + 0.76]), Z, r + 0.33, 0.63)
        for a in np.arange(1.45, 4.92, 0.47):
            stud(k, [r * cos(a), r * sin(a), h - 0.23], 0.61)
    oval(k, L, [0, 0, 10.1], [12.68, 12.11, 9.22], 15, 9, power=0.65)
    oval(k, F, [2.8, 0, 2.33], [17.71, 14.61, 2.32], 16, 8, power=0.46)
    oval(k, C, [2.8, 0, 4.24], [17.85, 14.5, 1.15], 16, 6, power=0.44)
    for i in range(3):
        x = 3 + 5 * i
        oval(
            k,
            P,
            [x, 0, 8.13 - 0.84 * i],
            [9.3, 13.89, 8.93 - 1.51 * i],
            14,
            8,
            power=0.77,
        )
        spline(
            k,
            B,
            [
                (x + 4.2, 13.91 * sin(a), 8.13 - 0.84 * i + (7.92 - 1.41 * i) * cos(a))
                for a in np.linspace(-1.63, 1.63, 8)
            ],
            0.57,
            13,
            7,
            X,
        )
    for j in (-1, 0, 1):
        p = A([19.84 - abs(j) * 1.8, j * 9.62, 5.54])
        oval(k, F, p, [10.4, 5.14, 5.47], 11, 8, power=0.71)
        oval(k, P, p + [0.31, 0, 1.26], [10.78, 4.84, 5.28], 12, 7, power=0.82)
        oval(k, C, p + [7.58, 0, 0.81], [3.22, 4.77, 4.96], 12, 7, power=0.78)
        oval(k, L, p + [9.44, 0, 0.38], [2.35, 3.45, 2.88], 11, 6, power=0.78)
        for offset in (-3.85, 0.92, 5.14):
            spline(
                k,
                B if offset > 4 else F,
                [
                    p
                    + [
                        offset,
                        5.24 * sin(a),
                        1.10 + 5.85 * cos(a) * (1 - 0.0024 * offset**2),
                    ]
                    for a in np.linspace(-1.6, 1.6, 11)
                ],
                0.48,
                11,
                6,
                X,
            )
        oval(k, L, p + [0.64, 0, -4.01], [10.88, 5.07, 1.45], 12, 6, power=0.61)
    for _, _, p, *_ in parts[start:]:
        p[:] = p @ A([[cos(t), sin(t), 0], [-sin(t), cos(t), 0], [0, 0, 1]]) + [
            ankle[0],
            ankle[1],
            0,
        ]
        p[:, 2] = np.maximum(0, p[:, 2])


def build():
    jacket()
    for s, tag in [(1, "r"), (-1, "l")]:
        pauldron(s)
        a, b = (
            (A([33, 37, 93]), A([58, 43, 69]))
            if s > 0
            else (A([5, -44, 99]), A([34, -41, 84]))
        )
        d = unit(b - a)
        sleeve("wrist_" + tag, a + 9 * d, b - d * 2.92, 14.09, 11.31, 4)
        hip = A([-10, 18.5 * s, 64])
        knee = A([15 if s < 0 else 5, s * 26, 41])
        d = unit(knee - hip)
        mark = len(parts)
        sleeve("thigh_" + tag, hip + d * 0.41, knee - d * 11.6, 15.73, 14.42, 3)
        fit_cuff(
            mark, hip + d * 0.41, knee - d * 11.6, hip + [2.7, s * 1.5, 1.95], -Z, 0.65
        )
        boot(s)
    for k, _, p, *_ in parts:
        if k == "chest":
            p[:, 2] -= (
                np.clip((23 - abs(p[:, 1])) * 0.06, 0, 1)
                * np.maximum(0, p[:, 2] - 124)
                * 0.53
            )
        if k == "wrist_l":
            p[:, 1] -= 2.51
        if k.startswith("thigh_"):
            blend = np.clip((-p[:, 0] - 6) * 0.12, 0, 1) * np.clip(
                (p[:, 2] - 49) * 0.13, 0, 1
            )
            p[:, 1] *= 1 - 0.255 * blend
            p[:, 0] += 8.9 * blend
        if k == "apron":
            p[:, 0] += np.clip((71 - p[:, 2]) * 0.37, 0, 5.1)
