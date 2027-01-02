"""Third study. Centimetre airframes with separate drive, sensor and load groups."""

from itertools import pairwise
from math import cos, pi, sin, tau

from forms_drone import B, C, L, P, R, S, block, link, loft, pin, turn
from mathutils import Matrix as M
from mathutils import Vector as V
from modules import bar, box, disc, hull, polar, ring, sides

D = "Graphite"
T = "BlueSteel"
O = "Ochre"
I = "Ion"
G = "Optics"
E = "Rim"


def plate(mat, outline, z, h, b=0.17):
    loft(
        mat, [[(x, y, z + dz) for x, y in outline] for dz in (-h * 0.5, h * 0.5)], bev=b
    )


def flank(mat, outline, y, w, b=0.13):
    loft(
        mat, [[(x, y + dy, z) for x, z in outline] for dy in (-w * 0.5, w * 0.5)], bev=b
    )


def cap(mat, x, y, z, r, h, axis="Z", n=12):
    pin(mat, (x, y, z), r, h, axis, n, lip=0)


def pipe(mat, pts, r, n=7):
    path = list(map(V, pts))
    rows = []
    ref = V((0, 1, 0))
    for j, c in enumerate(path):
        tangent = (path[min(j + 1, len(path) - 1)] - path[max(0, j - 1)]).normalized()
        if abs(tangent.dot(ref)) > 0.995:
            ref = V((1, 0, 0))
        v = tangent.cross(ref).normalized()
        ref = v.cross(tangent).normalized()
        rows.append(
            [c + r * (cos(i * tau / n) * ref + sin(i * tau / n) * v) for i in range(n)]
        )
    loft(mat, rows)


def patch(x, y, z, k=1):
    for side in sides:
        yy = y + side * 1.07 * k
        shape = [
            (-2, -0.89),
            (1.34, -0.89),
            (2, -0.29),
            (2, 0.31),
            (1.34, 0.89),
            (-2, 0.89),
        ]
        plate(B, [(x + a * k, yy + b * k) for a, b in shape], z, 0.2 * k, 0)
        if side > 0:
            bar(
                R,
                (x - 0.7 * k, yy - 0.85 * k, z + 0.1 * k),
                (x + 0.65 * k, yy + 0.85 * k, z + 0.1 * k),
                0.35 * k,
                0.12 * k,
            )
        cap(R, x + k, yy, z + 0.12 * k, 0.185 * k, 0.05 * k, n=8)


def gills(x, y, z, count, dy, step=1.5):
    box(R, (x, y, z), (count * step + 0.8, dy + 0.5, 0.77), 0.16)
    for i in range(count):
        block(
            S,
            (x + (i - (count - 1) * 0.5) * step, y, z + 0.48),
            (step * 0.48, dy, 0.56),
            0,
            M.Rotation(0.37, 3, "Y"),
        )


def drone_fan(index, pos, r, variant, spin):
    # A segmented lift cartridge, serviced from above. Drums share a radial clearance.
    x, y, z = pos
    c = V(pos)
    tag = f"Drive_{index}"
    link(tag, pos, "root")

    def rim(mat, section, a=0, b=tau, n=20):
        turn(
            mat, c, [(u * r, v * r) for u, v in section], "Z", n, (a + 0.001, b - 0.001)
        )

    rim(
        D,
        [
            (0.712, -0.25),
            (0.87, -0.25),
            (0.946, -0.14),
            (0.946, 0.15),
            (0.747, 0.21),
            (0.712, 0.16),
        ],
    )
    rim(B, [(0.72, 0.123), (0.741, 0.16), (0.741, 0.202), (0.72, 0.155)])
    rim(
        I if variant == "survey" else L,
        [(0.731, 0.182), (0.764, 0.182), (0.764, 0.213), (0.731, 0.213)],
    )
    if variant == "guard":
        # Interlocking octagonal cowls and inlet tabs, leaving a round steel inner lip.
        for j in range(8):
            a = tau * (j + 0.5) / 8
            rows = []
            for t in (a - 0.38, a + 0.38):
                rows.append(
                    [
                        c + polar(rad * r, t, r * h)
                        for rad, h in [
                            (0.834, 0.136),
                            (0.846, 0.254),
                            (1.024, 0.254),
                            (1.099, 0.116),
                            (1.099, -0.145),
                            (0.963, -0.24),
                            (0.89, -0.14),
                        ]
                    ]
                )
            loft(C if j in (0, 7) else P if j == 3 else T, rows)
            if j in (1, 2, 5, 6):
                cap(
                    E,
                    *tuple(c + polar(0.881 * r, a, 0.26 * r)),
                    0.029 * r,
                    0.025 * r,
                    n=6,
                )
        for side in sides:
            block(
                R, c + V((0, side * 0.95 * r, 0)), (r * 0.54, r * 0.136, r * 0.17), 0.18
            )
            block(
                L, c + V((0, side * 1.028 * r, 0)), (r * 0.29, r * 0.022, r * 0.047), 0
            )
    elif variant == "cargo":
        rim(
            T,
            [
                (0.79, 0.15),
                (0.826, 0.238),
                (0.9, 0.238),
                (0.97, 0.104),
                (0.97, -0.24),
                (0.86, -0.25),
            ],
        )
        for k in range(4):
            a = k * pi / 2
            rim(
                O,
                [
                    (0.844, 0.231),
                    (0.89, 0.29),
                    (0.997, 0.28),
                    (1.033, 0.11),
                    (1.033, -0.2),
                    (0.97, -0.21),
                ],
                a + 0.05,
                a + 1.18,
                5,
            )
            cap(
                D,
                *tuple(c + polar(0.91 * r, a + 0.72, 0.293 * r)),
                0.062 * r,
                0.144 * r,
                n=8,
            )
            bar(
                S,
                c + polar(0.91 * r, a + 0.72, 0.34 * r),
                c + polar(0.91 * r, a + 0.72 + pi / 2, 0.34 * r),
                0.055 * r,
                0.051 * r,
            )
            for u in (-1, 0, 1):
                bar(
                    T,
                    c
                    + polar(0.64 * r, a + 0.72 + pi / 4, 0.34 * r)
                    + polar(u * 0.166 * r, a + 0.72 - pi / 4),
                    c
                    + polar(0.958 * r, a + 0.72 + pi / 4, 0.265 * r)
                    + polar(u * 0.166 * r, a + 0.72 - pi / 4),
                    0.117 * r,
                    0.03 * r,
                )
    else:
        for j in range(4):
            a = tau * j / 4 + 0.2
            b = tau * (j + 1) / 4 + 0.2
            profile = [
                (0.802, 0.142),
                (0.826, 0.244),
                (0.94, 0.24),
                (1, 0.151),
                (1, -0.114),
                (0.923, -0.188),
                (0.916, 0.119),
            ]
            rim(C, profile, a + 0.048, b - 0.14, 6)
            rim(B, profile, b - 0.125, b - 0.006, 2)
            p = c + polar(0.88 * r, a + 0.16, 0.246 * r)
            cap(R, *p, 0.035 * r, 0.014 * r, n=6)
        rim(B, [(0.934, -0.19), (0.95, -0.17), (0.95, -0.13), (0.934, -0.12)])
        for i in range(7):
            a = i * tau / 7
            bar(
                B,
                c + polar(0.135 * r, a, 0.31 * r),
                c + polar(0.906 * r, a + 0.37, 0.26 * r),
                0.035 * r,
                0.033 * r,
            )
        cap(B, x, y, z + 0.275 * r, 0.193 * r, 0.116 * r, n=16)
        cap(T, x, y, z + 0.343 * r, 0.148 * r, 0.049 * r, n=16)
        cap(I, x, y, z + 0.38 * r, 0.068 * r, 0.03 * r)
    for j in range(3):
        a = tau * j / 3 + 0.5
        bar(
            S,
            c + V((0, 0, -0.17 * r)),
            c + polar(0.769 * r, a, -0.17 * r),
            0.075 * r,
            0.061 * r,
        )
    cap(S, x, y, z - 0.18 * r, 0.178 * r, 0.19 * r)
    link(tag + "_spin_" + str(spin), pos, tag)
    turn(
        S,
        c,
        [
            (r * u, r * v)
            for u, v in [
                (0.156, -0.072),
                (0.196, 0.043),
                (0.136, 0.134),
                (0.093, 0.155),
            ]
        ],
        n=12,
    )
    cap(B, x, y, z + 0.152 * r, r * 0.098, 0.029 * r, n=10)
    cap(R, x, y, z + 0.17 * r, r * 0.055, 0.022 * r, n=8)
    blades = {"guard": 5, "survey": 7, "cargo": 4}[variant]
    for j in range(blades):
        rot = M.Rotation(j * tau / blades + index * 0.8, 3, "Z")
        rows = []
        for rad, offset, w in [
            (0.145, 0, 0.048),
            (0.39, 0.052, 0.095),
            (0.64, -0.085, 0.06),
        ]:
            rows.append(
                [
                    c
                    + rot
                    @ V((r * rad, r * spin * (offset + t * w), r * (t * 0.026 + dz)))
                    for t, dz in [(-1, -0.009), (1, -0.009), (1, 0.009), (-1, 0.009)]
                ]
            )
        loft(S, rows)
    link("chassis", (0, 0, 0), "root")


def blade_fin(x, y, z, h, side):
    rows = []
    for dx, dy, dz, w, hwidth in [
        (0, 0, 0, 10, 1.22),
        (-4, 1, h * 0.5, 7, 0.82),
        (-h * 0.66, 3, h, 3, 0.43),
    ]:
        rows.append(
            [
                (x + dx + u * w, y + side * (dy + v * hwidth), z + dz)
                for u, v in [
                    (-0.56, -0.5),
                    (0.34, -1),
                    (0.5, 0),
                    (0.34, 1),
                    (-0.56, 0.5),
                ]
            ]
        )
    loft(T, rows, bev=0.125)
    bar(B, (x + 4.4, y, z), (x - 2.1, y + side, z + h * 0.5), 0.66)
    bar(
        P,
        (x - h * 0.66 - 1.6, y + 3 * side, z + h),
        (x - h * 0.66 + 1.12, y + 3 * side, z + h),
        0.88,
        0.8,
    )


def watchbill(drive=None, *, flight=False):
    link("chassis", (0, 0, 0), "root")
    hull(
        D,
        [
            (-69, 0, 0, 10, 6),
            (-58, 0, 0, 18, 11),
            (-21, 0, 1, 20, 13),
            (34, 0, 0, 16, 11),
            (64, 0, -2, 9, 7),
        ],
        0.85,
    )
    hull(
        S,
        [
            (-48, 0, -8, 12, 4),
            (-15, 0, -11, 15, 5),
            (21, 0, -12, 14, 4),
            (43, 0, -6, 9, 4),
        ],
        0.58,
    )
    # Armoured nose with a deep, unbroken optical recess.
    link("brow", (59, 0, 0), "chassis")
    hull(R, [(54, 0, -1, 13, 9), (66, 0, -2, 11, 7), (70, 0, -3, 8.5, 4.4)], 0.48)
    hull(G, [(65, 0, -2, 11.3, 4), (70.9, 0, -3, 8.34, 3.8)], 0.12)
    box(L, (71, 0, -2.62), (0.31, 10.7, 0.76), 0)
    for s in sides:
        for i in range(2):
            box(L, (70.98, s * (6.32 + i * 1.15), -2.62), (0.33, 0.56, 0.69), 0)
        bar(B, (64, 11.8 * s, -3), (71, 8.6 * s, -4.5), 0.7)
        hull(
            C,
            [
                (23, 10 * s, 8, 7.6, 6),
                (48, 9 * s, 7.1, 7.8, 5.2),
                (68, 6 * s, 3.2, 6.47, 3),
                (74, 4 * s, 1.25, 4.1, 1.13),
            ],
            0.4,
        )
        hull(P, [(18, 10 * s, 8, 7.6, 6.25), (22, 10 * s, 8, 7.62, 6.25)], 0.15)
        hull(
            T,
            [
                (29, 13 * s, -7, 4.1, 5),
                (55, 12 * s, -8, 4, 3.86),
                (69, 7 * s, -8, 3.2, 1.5),
            ],
            0.32,
        )
        bar(S, (34, 17 * s, 0.4), (56, 15 * s, -1), 3.7, 2.1)
        for i in range(4):
            flank(
                R,
                [(31 + i * 4, 2), (34 + i * 4, 2), (31 + i * 4, 7), (28 + i * 4, 7)],
                s * (17.59 - 0.14 * i),
                0.6,
                0,
            )
    link("chassis", None)
    hull(
        T,
        [
            (-57, 0, 10, 9, 1),
            (-38, 0, 14, 14, 5),
            (13, 0, 14, 12, 4.2),
            (31, 0, 11, 6, 2),
        ],
        0.5,
    )
    plate(D, [(-34, -6), (15, -6), (26, 0), (15, 6), (-34, 6), (-40, 0)], 18, 1.2)
    gills(-19, 0, 18.75, 9, 8, 2.2)
    patch(10, 0, 18.72, 1.75)
    for s in sides:
        hull(
            T,
            [
                (-68, s * 14, 0, 5, 7),
                (-53, s * 19, 2, 9, 10),
                (-27, s * 18, 3, 8, 11),
                (13, s * 13, 5, 6.1, 8),
            ],
            0.49,
        )
        hull(
            C,
            [
                (-61, s * 17, 8, 6, 2),
                (-50, s * 19, 11, 7.3, 2.2),
                (-28, s * 18, 12, 6.9, 2.3),
                (-17, s * 17, 12, 5, 1.42),
            ],
            0.32,
        )
        gills(-38, s * 18, 14.18, 6, 7.4, 1.96)
        if flight:
            link(f"antenna_{s}", (-48, 14 * s, 12), "chassis")
        blade_fin(-48, 14 * s, 12, 23, s)
        link("chassis", None)
        for j in (0, 1):
            pipe(
                B if j else S,
                [
                    (-52, 22 * s, -4 - j * 2),
                    (-43, 27 * s, -8 - j * 2),
                    (-21, 26 * s, -9 - j * 2),
                    (-3, 19 * s, -7 - j * 2),
                ],
                0.81,
            )
        if drive:
            drive(s)
        else:
            for j, (x, y, z) in enumerate(
                [(-56, 70.7, 6), (-20, 60.7, 4), (16, 49, 2), (52, 40, 0)]
            ):
                y *= s
                anchor = (x * 0.8, s * 11, z - 2)
                bar(T, anchor, (x, y - s * 15, z - 2), 12, 5.3)
                bar(
                    S,
                    (x - 3, 14 * s, z + 0.2),
                    (x - 3, y - s * 15, z - 0.86),
                    1.58,
                    1.38,
                )
                bar(C, (x, 18 * s, z + 1), (x, y - s * 16, z + 1), 7.6, 1.64)
                drone_fan(j * 2 + int(s > 0), (x, y, z), 16.7, "guard", s * (-1) ** j)
        if flight:
            continue
        for x in (-48, 38):
            bar(D, (x, s * 14, -7), (x - 9, s * 19, -15), 3.3, 4.1)
            bar(B, (x - 9, s * 19, -15), (x - 18, s * 18, -14), 1.3, 1.34)
    for side in sides:
        for j in range(3):
            block(
                R,
                (42 + 3 * j, side * 8, 12.79 - j * 0.34),
                (1.42, 8, 0.28),
                0,
                M.Rotation(0.12, 3, "Y"),
            )
        for x in (-35, -30, -25, -20):
            bar(B, (x, side * 15, 14.2), (x + 3.1, side * 15, 14.2), 0.42, 0.84)
        hull(D, [(-66, 14 * side, 1, 5, 4), (-74, 14 * side, 1, 5, 4)], 0.24)
        for z in (-1, 1, 3):
            box(L, (-74.1, 14 * side, z), (0.32, 6, 0.47), 0)
        flank(C, [(-32, 2), (-14, 2), (-8, 8), (-32, 10)], side * 25.71, 0.68, 0.18)
    if flight:
        link("brow", None)
    box(D, (34, 17.95, 6), (13, 0.74, 8.5), 0.39)
    stencil("06", 34, 18.34, 6, 1.52, C)
    for s in sides:
        for i in range(3):
            block(
                B,
                (61 + i * 1.52, s * 7, 8.31 - i * 0.305),
                (0.62, 6, 0.58),
                0.061,
                M.Rotation(0.19, 3, "Y"),
            )
        if drive:
            continue
        for x, y, z in [(16, 49, 2), (-56, 70.7, 6)]:
            for j in range(3):
                bar(
                    O,
                    (x - 3 + j * 2.85, s * (y - 25), z + 1.87),
                    (x - 1 + j * 2.85, s * (y - 21), z + 1.87),
                    1.42,
                    0.52,
                )
    cradle(flight)


def cradle(flight=False):
    # Four separate collar and yoke surfaces on a shared underbody pivot.
    link("swivel", (0, 0, -15), "chassis")
    for radius, z, h, mat in [
        (12, -15.8, 3.6, S),
        (10.6, -18, 0.9, B),
        (9.9, -19.44, 2.36, D),
    ]:
        disc(mat, (0, 0, z), radius, h, n=20)
    for s in sides:
        flank(
            T,
            [(-10, -19), (6, -19), (11, -24), (7, -33), (-3, -34), (-12, -27)],
            s * 7.7,
            4,
            0.65,
        )
        for r, y, m in [(5.43, 9.8, S), (3.8, 10.5, B), (2.65, 11.2, R)]:
            cap(m, 2, s * y, -28, r, 1.04, "Y", 16)
        cap(E, 2, s * 11.85, -28, 1.34, 0.33, "Y", 6)
    link("shoe", (2, 0, -28), "swivel")
    if flight:
        # Keep the payload socket fixed. The raised bridge clears the service sight.
        hull(S, [(-9, 0, -28, 6, 2), (1, 0, -27, 8, 4), (12, 0, -28, 5, 2)], 0.47)
        box(D, (1, 0, -30.31), (16, 10, 4.1), 0.38)
        for side in sides:
            box(B, (1, side * 5.05, -30.3), (13, 0.65, 1.3), 0.16)
            pipe(
                R,
                [
                    (-23, side * 7, -12),
                    (-20, side * 9, -21),
                    (-11, side * 9, -25),
                    (-7, side * 6, -27),
                ],
                1.5,
                8,
            )
        return
    hull(S, [(-9, 0, -32, 7, 2), (0, 0, -30, 8, 5), (13, 0, -31, 6, 3)], 0.48)
    # Segmented flexible supply trunk, a visual prop only.
    for side in sides:
        pts = [
            (-25, 7 * side, -12),
            (-28, 9 * side, -19),
            (-28, 10 * side, -27),
            (-24, 10 * side, -35),
            (-17, 9 * side, -40),
            (-10, 6 * side, -41),
        ]
        pipe(R, pts, 2, 8)
        for a, b in pairwise(pts):
            bar(
                B if a == pts[0] else S,
                V(a).lerp(V(b), 0.12),
                V(a).lerp(V(b), 0.8),
                4.4,
                4.4,
            )


def sextant(drive=None):
    link("chassis", (0, 0, 0), "root")
    turn(
        D,
        (0, 0, 0),
        [(12, -17), (20, -10), (24, -5), (24, 4), (17, 11), (12, 13)],
        n=12,
    )
    ring(B, (0, 0, 7), 21, 2.9, 1.6, n=24)
    ring(S, (0, 0, -10), 20, 3.2, 1.5, n=24)
    ring(I, (0, 0, -11.2), 18.6, 1.1, 0.64)
    for j in range(6):
        angle = (j + 0.5) * pi / 3
        v = polar(1, angle)
        if drive:
            drive(j, angle)
        else:
            c = v * 48
            bar(S, v * 17 + V((0, 0, -3)), v * 32 + V((0, 0, -2.5)), 8.8, 4.7)
            for side in sides:
                d = polar(3.84 * side, angle + pi / 2)
                bar(B, v * 18 + d, v * 32 + d, 1.47)
            drone_fan(j, c, 18.6, "survey", (-1) ** j)
        a = angle - 0.4
        turn(
            C,
            (0, 0, 0),
            [(19, -4), (24, -3), (25.8, 3), (22.7, 9), (17, 11), (16, 7)],
            "Z",
            6,
            (a, angle + 0.4),
        )
        bar(P, v * 23 + V((0, 0, 8.5)), v * 26 + V((0, 0, 2.66)), 1.63, 0.8)
    # Three arched flux vanes form an open crown over the survey head.
    link("instrument", (0, 0, 11), "chassis")
    for rad, z, h, m in [
        (15, 11.5, 3, S),
        (13, 13.3, 1.6, B),
        (11.3, 14.7, 2.1, D),
        (10, 16, 1.1, L),
    ]:
        disc(m, (0, 0, z), rad, h)
    turn(G, (0, 0, 17), [(10, -1), (10, 1), (8, 6), (6, 9), (2, 10)], n=24)
    for j in range(3):
        a = tau * j / 3 + 0.41
        axis = polar(1, a)
        pipe(
            B,
            [
                axis * 10 + V((0, 0, 16)),
                axis * 9 + V((0, 0, 22)),
                axis * 5.4 + V((0, 0, 26)),
                V((0, 0, 27)),
            ],
            0.62,
        )
    for rad, z in [(29, 15.2), (25.7, 19.5)]:
        ring(B, (0, 0, z), rad, 1.48, 1.6, n=60)
        ring(I, (0, 0, z + 0.1), rad + 0.1, 0.51, 0.51, n=60)
        for i in range(3):
            a = tau * i / 3 + 0.14
            bar(T, polar(13, a, 12), polar(rad, a, z), 1.86, 1.63)
            cap(B, *polar(rad - 0.5, a, z + 0.79), 1.71, 1.05, n=8)
    for i in range(24):
        a = tau * i / 24
        bar(
            C,
            polar(25.2, a, 19.9),
            polar(27.1 if i % 3 else 28.9, a, 20.23),
            0.51,
            0.83,
        )
    # Inclined astrolabe arches over the dark glass instrument dome.
    for j in range(2):
        rot = M.Rotation(0.86 if j else -0.48, 3, "Z") @ M.Rotation(
            0.19 if j else -0.22, 3, "X"
        )
        arc = [
            V((0, 0, 13)) + rot @ V((0, rad * cos(a), rad * sin(a)))
            for rad in (25 if j else 29,)
            for a in [pi * i / 24 for i in range(25)]
        ]
        pipe(B, arc, 0.82, 8)
        for v in (arc[0], arc[-1]):
            base = V((v.x * 0.84, v.y * 0.84, 6))
            bar(T, base, v, 1.9)
            cap(B, *v, 1.75, 2.4, "X", 10)
        for k in range(3, 23, 3):
            cap(C, *arc[k], 1.27, 1.56, "X", 10)
    for s in sides:
        for i in range(2):
            loft(
                P if i == 0 else C,
                [
                    [
                        (x, y + w, z)
                        for w, x in [
                            (-1.28, x - 0.18),
                            (1.28, x - 0.18),
                            (1.28, x + 0.18),
                            (-1.28, x + 0.18),
                        ]
                    ]
                    for x, y, z in [
                        (0, s * (14 + 4 * i), -8),
                        (-1, s * (15 + 4 * i), -18),
                        (-5, s * (15 + 5 * i), -27),
                        (-12, s * (17 + 4 * i), -32 - 3 * i),
                    ]
                ],
            )
        bar(B, (0, s * 13, -10), (0, s * 19, -10), 1.25)
    link("sensor", (23, 0, 0), "chassis")
    hull(S, [(19, 0, 0.4, 10, 5.6), (26, 0, 0, 8, 5.5), (29, 0, -2, 6, 3)], 0.29)
    for s in sides:
        bar(L, (29, 1.1 * s, -1), (28, 6.4 * s, 1), 0.85)
        hull(
            C,
            [(18, s * 6, 7, 4, 3.3), (25, s * 6, 5, 4, 2.4), (31, s * 3, 2, 3, 1)],
            0.24,
        )
    for j in range(3):
        a = j * tau / 3 + pi
        v = polar(1, a)
        bar(S, v * 10 + V((0, 0, -13)), v * 16 + V((0, 0, -23)), 2, 2)
        bar(B, v * 16 + V((0, 0, -23)), v * 18 + V((0, 0, -27)), 1.4)
    disc(S, (0, 0, -18), 7, 6)
    turn(B, (0, 0, -22), [(7, 2), (7, -1), (4, -4), (2, -6)])
    disc(L, (0, 0, -28), 2.6, 1.85)


def skim(drive=None):
    link("chassis", (0, 0, 0), "root")
    hull(
        D,
        [
            (-94, 0, 1, 14, 6),
            (-70, 0, 0, 28, 12),
            (0, 0, 0, 29, 15),
            (59, 0, -1, 22, 10),
            (119, 0, -6, 6, 3),
        ],
        0.83,
    )
    hull(
        T,
        [
            (-79, 0, 8, 15, 2),
            (-52, 0, 12, 15, 6),
            (26, 0, 12, 11, 7),
            (76, 0, 4, 8, 4),
            (118, 0, -3, 6, 1),
        ],
        0.65,
    )
    hull(
        G,
        [(14, 0, 15, 10, 3), (33, 0, 14, 12, 6), (53, 0, 11, 11, 6), (99, 0, 0, 7, 3)],
        0.41,
    )
    hull(
        C,
        [(-76, 0, 13, 9, 1), (-41, 0, 17, 13, 4), (7, 0, 18, 14, 5), (21, 0, 20, 7, 2)],
        0.46,
    )
    gills(-28, 0, 22, 8, 13, 3.54)
    patch(4, 0, 23.07, 2.1)
    link("snout", (95, 0, -4), "chassis")
    hull(R, [(76, 0, -6, 17, 5), (105, 0, -6, 11, 6), (122, 0, -7, 7, 3)], 0.43)
    hull(G, [(96, 0, -7, 14, 4), (122.6, 0, -7, 7, 2)], 0.31)
    box(I, (122.95, 0, -7), (0.7, 10, 1.3))
    for side in sides:
        s = side
        bar(I, (122, s * 6.8, -7), (99, s * 13.8, -5.7), 0.97, 0.94)
        hull(
            C,
            [
                (46, s * 17, 4, 7, 5),
                (74, s * 14, 2, 6, 4),
                (99, s * 9, -1, 6, 3),
                (128, s * 3, -4, 3.3, 1.4),
            ],
            0.44,
        )
        hull(
            T,
            [(43, s * 18, -6, 6, 6), (77, s * 15, -8, 6, 5), (116, s * 7, -11, 5, 2)],
            0.51,
        )
        link(f"wing_{s}", (0, s * 21, 0), "chassis")

        def panel(m, outline, z, h, b=0.46, s=s):
            plate(m, [(x, s * y) for x, y in outline], z, h, b)

        # Broken trailing edges, visible gaps between the wing plate and the forward spar.
        panel(
            D,
            [
                (73, 15),
                (60, 34),
                (-57, 153),
                (-104, 158),
                (-76, 122),
                (-78, 90),
                (-58, 61),
                (-72, 49),
                (-70, 14),
            ],
            0,
            5.9,
        )
        panel(
            T,
            [(55, 33), (-50, 145), (-94, 151), (-70, 117), (-75, 91), (-48, 59)],
            4,
            4.6,
        )
        panel(
            C,
            [
                (69, 23),
                (59, 38),
                (-38, 141),
                (-68, 145),
                (-34, 105),
                (-23, 77),
                (26, 32),
            ],
            5.4,
            4.8,
        )
        panel(P, [(-47, 120), (-26, 120), (-34, 129), (-54, 129)], 7.89, 0.59, 0.07)
        panel(B, [(-43, 115), (-21, 115), (-23, 117), (-45, 117)], 7.88, 0.43, 0.06)
        panel(
            C,
            [(-43, 73), (-59, 87), (-72, 111), (-69, 119), (-39, 95), (-22, 69)],
            6.4,
            3.1,
        )
        for x, y in [(-52, 99), (-61, 105), (-54, 90)]:
            cap(E, x, y * s, 8.04, 1.28, 0.47, n=6)
        for i in range(4):
            bar(
                R,
                (-12 + i * 4.8, s * (94 - i * 5), 7.88),
                (-22 + i * 4.8, s * (94 - i * 5), 7.88),
                1.55,
                0.61,
            )
        panel(S, [(29, 37), (51, 33), (-38, 131), (-48, 134), (-9, 82)], 8, 0.71, 0.18)
        bar(I, (33, 44 * s, 8.48), (-20, 103 * s, 8.48), 1.2, 0.65)
        if drive:
            drive(s)
        else:
            hull(
                T,
                [
                    (-112, s * 157, 3, 2, 1.3),
                    (-78, s * 152, 3, 6, 5),
                    (-55, s * 150, 4, 4, 3),
                    (-36, s * 148, 6, 1, 1),
                ],
                0.33,
            )
            bar(L, (-94, s * 157, 4), (-67, s * 156, 6), 1.4, 0.95)
        # A slotted engine nacelle with two nested luminous field rails.
        link(f"jet_{s}", (-52, 41 * s, 0), "chassis")
        hull(
            T,
            [
                (-100, s * 45, 3, 10, 6),
                (-65, s * 44, 6, 17, 12),
                (-20, s * 42, 8, 17, 14),
                (21, s * 35, 6, 13, 11),
                (45, s * 30, 3, 7, 6),
            ],
            0.76,
        )
        if drive:
            hull(D, [(-114, 45 * s, 4, 1, 1), (-99, 45 * s, 3, 10, 6)], 0.41)
        else:
            hull(R, [(-110, 45 * s, 3, 10, 5), (-98, s * 45, 3, 11, 6)], 0.38)
            for z in (1, 4.5):
                box(I, (-110.18, 45 * s, z), (0.66, 15, 1.46))
        hull(
            S,
            [
                (-73, s * 45, 14, 9, 2),
                (-52, s * 45, 16, 12, 5),
                (-15, s * 43, 18, 11, 6),
                (18, s * 34, 16, 10, 4),
                (33, s * 32, 10, 6, 1.5),
            ],
            0.51,
        )
        for i in range(6):
            x = -59 + 5.23 * i
            block(
                B if i == 0 else D,
                (x, s * 44, 20.6 + 0.063 * (x + 55)),
                (2.94, 18, 3),
                0.32,
                M.Rotation(-0.063, 3, "Y"),
            )
        for dy in (-1, 1):
            bar(I, (-66, s * (44 + dy * 11), 18), (-17, s * (43 + dy * 10), 21), 1.34)
        hull(
            C,
            [
                (-27, s * 43, 20, 13, 2),
                (-8, s * 41, 21, 14, 5),
                (13, s * 35, 19, 12, 4),
                (23, s * 32, 16, 8, 1),
            ],
            0.55,
        )
        for i in range(3):
            block(
                R,
                (-18 + i * 4, s * (42 - i * 0.74), 24.05 + i * 0.76),
                (2.3, 15, 0.74),
                0.16,
                M.Rotation(-0.14, 3, "Y"),
            )
        hull(P, [(-32, s * 43, 20, 12, 2), (-28, s * 43, 20, 13, 2)], 0.24)
        hull(R, [(24, s * 33, 12, 10, 4), (38, s * 31, 8, 8, 3)], 0.29)
        for j in range(3):
            bar(
                I,
                (38 - 1.6 * j, s * 22, 7 + 2 * j),
                (38 - 1.6 * j, s * 41, 7 + 2 * j),
                1.04,
            )
        # Outward canted rudder with a recessed two-tone leading edge.
        link(f"keel_{s}", (-70, s * 41, 14), "chassis")

        def vane(m, poly, dy, thick, s=s):
            loft(
                m,
                [
                    [(x, s * (35 + z * 0.51 + dy + w), z) for x, z in poly]
                    for w in (-thick, thick)
                ],
                bev=0.31,
            )

        vane(T, [(-94, 8), (-44, 14), (-86, 53), (-105, 53), (-99, 31)], 0, 2.5)
        vane(C, [(-92, 18), (-56, 18), (-86, 48), (-101, 48)], 2.4, 0.88)
        vane(P, [(-103, 44), (-82, 44), (-88, 50), (-104, 50)], 3.33, 0.27)
        vane(B, [(-80, 31), (-70, 31), (-74, 34), (-84, 34)], 3.38, 0.26)
        bar(E, (-57, s * 44, 22), (-87, s * 62, 52), 1.3)
        link("snout", None)


def stencil(value, x, y, z, k, mat):
    # Small broken strokes leave bridges like a reusable paint mask.
    for i, code in enumerate(value):
        for j, (u, v, w, h) in enumerate(
            [
                (0, 2, 1.66, 0.47),
                (1, 1, 0.48, 1.62),
                (1, -1, 0.48, 1.62),
                (0, -2, 1.66, 0.47),
                (-1, -1, 0.48, 1.62),
                (-1, 1, 0.48, 1.62),
                (0, 0, 1.66, 0.47),
            ]
        ):
            if str(j) in {"0": "012345", "6": "023456", "9": "012356"}[code]:
                box(
                    mat,
                    (x + (1.68 - i * 3.36 - u) * k, y, z + v * k),
                    (w * k, 0.08 * k, h * k),
                    0,
                )


def towline(drive=None, *, flight=False):
    link("chassis", (0, 0, 0), "root")
    # Two long side girders with an open centre for the lift drum.
    for s in sides:
        hull(
            D,
            [
                (-143, s * 52, 0, 9, 10),
                (-126, s * 52, 0, 18, 18),
                (110, s * 52, 0, 18, 18),
                (149, s * 52, -3, 14, 12),
            ],
            1.8,
        )
        hull(
            C,
            [
                (-136, s * 52, 9, 11, 7),
                (-115, s * 52, 13, 16, 10),
                (-57, s * 52, 13, 16, 10),
                (-36, s * 52, 13, 14, 4),
            ],
            1,
        )
        gills(-91, 52 * s, 23.1, 10, 19, 4)
        for x in (-119, -56):
            box(P, (x, s * 52, 23.1), (8, 22, 1), 0.2)
        if drive:
            drive(s)
        else:
            for i, x in enumerate((-108, 0, 108)):
                y = s * 128
                box(T, (x, 73 * s, 0), (41, 28, 21), 2.3)
                for dx in (-15, 15):
                    bar(S, (x + dx, 58 * s, 9), (x + dx, 87 * s, 9), 5.5)
                drone_fan(2 * i + int(s > 0), (x, y, 1), 49, "cargo", s * (-1) ** i)
                cap(E, x, 70 * s, 11.1, 4, 2, n=8)
            for x in (-54, 54):
                box(D, (x, 128 * s, -1), (21, 33, 12), 2)
                box(C, (x, 128 * s, 6), (15, 26, 3))
                box(P, (x, 128 * s, 7.8), (6, 26, 0.8))
                bar(S, (x, 63 * s, 3), (x, 121 * s, 2), 9, 7)
        for x in (-108, 103):
            box(T, (x, 0, 0), (37, 105, 24), 2.25)
            bar(B, (x + 7, 47 * s, 13), (x + 7, 0, 13), 4)
            # Deep angled portal legs bracketing the load.
            flank(
                T,
                [
                    (x - 16, 3),
                    (x + 18, 3),
                    (x + 8, -47),
                    (x + 8, -79),
                    (x - 9, -79),
                    (x - 16, -35),
                ],
                s * 56,
                21,
                1,
            )
            flank(
                C,
                [(x - 17, -14), (x + 14, -14), (x + 8, -46), (x, -62), (x - 13, -51)],
                s * 66,
                4,
                0.83,
            )
            cap(S, x, s * 69, -30, 10, 3, "Y")
            cap(B, x, s * 71, -30, 6.6, 2, "Y", 8)
            box(D, (x, 56 * s, -85), (37, 23, 13), 2)
            box(L, (x, 67.8 * s, -84), (17, 1, 3))
        # Buttresses rising above a brass winch with a lifting eye.
        flank(
            O,
            [
                (-68, 15),
                (-40, 16),
                (-16, 50),
                (20, 50),
                (39, 10),
                (60, 14),
                (33, 68),
                (-29, 68),
            ],
            s * 48,
            20,
            1.36,
        )
        for x in (-1, 1):
            bar(S, (x * 55, 61 * s, 9), (x * 28, 61 * s, 56), 6, 4)
        cap(D, 0, s * 53, 36, 23, 18, "Y", 16)
        cap(E, 0, s * 63, 36, 19, 5, "Y", 16)
        cap(R, 0, s * 66, 36, 16, 3, "Y", 16)
        ring(L, (0, s * 68, 36), 14, 1.4, 1, "Y", 24)
        cap(B, 0, s * 69, 36, 8, 3, "Y", 8)
        pipe(
            S,
            [(-96, s * 33, 3), (-78, s * 33, 17), (-53, s * 34, 17), (-23, s * 36, 49)],
            3,
        )
        if flight:
            link(f"antenna_{s}", (-112, 49 * s, 23), "chassis")
        blade_fin(-112, 49 * s, 23, 37, s)
        link("chassis", None)
        hull(
            C,
            [
                (49, 52 * s, 9, 16, 6),
                (75, 52 * s, 14, 17, 11),
                (131, 52 * s, 12, 17, 11),
                (153, 52 * s, 6, 14, 5),
            ],
            1,
        )
        gills(89, 52 * s, 24.6, 6, 18, 4)
        hull(P, [(112, 52 * s, 12.9, 17, 11.4), (124, 52 * s, 12.6, 17, 11.4)], 0.4)
        for dz in (-6, 0, 6):
            box(L, (149.2, 52 * s, dz - 3), (1.2, 17, 2.1))
    cap(S, 0, 0, 36, 22, 94, "Y", 24)
    for i in range(-5, 6):
        cap(B if i % 2 else D, 0, 6 * i, 36, 24, 5.9, "Y", 24)
    box(T, (0, 0, 66), (54, 118, 9), 1)
    box(C, (0, 0, 71), (41, 78, 4))
    patch(0, 0, 73.2, 6)
    for s in sides:
        box(R, (0, 48 * s, 71), (36, 12, 3))
        for x in range(-12, 16, 8):
            bar(O, (x - 3, 48 * s - 6, 73), (x + 3, 48 * s + 6, 73), 4, 1)
    link("tug_head", (116, 0, 2), "chassis")
    hull(
        T,
        [
            (69, 0, 5, 21, 10),
            (104, 0, 6, 33, 19),
            (143, 0, 0, 34, 19),
            (159, 0, -6, 26, 13),
        ],
        1.65,
    )
    hull(
        C,
        [
            (85, 0, 17, 14, 5),
            (113, 0, 20, 30, 9),
            (149, 0, 15, 34, 8),
            (165, 0, 9, 25, 4),
        ],
        1.4,
    )
    hull(R, [(150, 0, -1, 32, 12), (165, 0, -3, 24, 9)], 0.67)
    for s in sides:
        for i in range(3):
            box(L, (165.4, s * (6 + i * 5), -2), (1, 2.55, 9 - i * 2), 0.2)
        bar(B, (160, 26 * s, -9), (165, 18 * s, -15), 3)
        box(S, (163, 13 * s, -16), (8, 28, 5))
    # Twin ropes and the separate, removable ore skip.
    link("sling", (0, 0, 36), "chassis")
    for s in sides:
        for j in sides:
            a = (s * 21, j * 26, 28)
            b = (s * 64, j * 39, -93)
            pipe(E, [a, b], 1.6)
            bar(B, V(a).lerp(V(b), 0.8), b, 5)
            box(S, b, (18, 15, 13), 1.2)
        box(T, (s * 64, 0, -98), (14, 112, 10), 1)
    link("cargo", (0, 0, -100), "sling")
    box(D, (0, 0, -144), (164, 100, 86), 5)
    for s in sides:
        box(T, (0, 0, -144 + 41 * s), (180, 111, 10), 2)
        box(O, (0, 49 * s, -144), (151, 5, 67), 1)
        box(R, (0, 52 * s, -144), (53, 2, 36), 0.7)
        if s > 0:
            stencil("09", 0, 53.15, -144, 6.42, C)
        for x in (-71, -50, -33, 33, 50, 71):
            box(S, (x, 54 * s, -144), (6, 6, 74), 0.7)
            for z in (-174, -114):
                cap(E, x, s * 57, z, 2.04, 1.55, "Y", 8)
        for x in (-60, 60):
            box(R, (x, 54 * s, -144), (9, 9, 89))
            box(B, (x, 59 * s, -133), (13, 4, 13))
            box(S, (x, 61 * s, -133), (7, 1, 7))
        for x in (-80, 80):
            box(T, (x, s * 49, -144), (13, 14, 93), 1)
            box(C, (x, s * 56, -144), (12, 3, 41))
        box(T, (s * 81, 0, -144), (7, 86, 66), 1.5)
        for y in range(-33, 34, 11):
            bar(S, (86 * s, y, -121), (86 * s, y, -166), 4)
        for z in (-173, -115):
            box(R, (s * 86, 0, z), (4, 84, 11))
            for y in range(-35, 36, 12):
                bar(O, (s * 88.5, y - 3, z - 5), (s * 88.5, y + 3, z + 5), 5, 1.4)
