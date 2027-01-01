"""Rescue craft I6. Stationary shrouds, variable-pitch blade sections and rear service bay."""

from math import sin, cos, pi
import numpy as np
from mathutils import Matrix as M, Vector as V
import forms_drone as geo
from forms_drone import link, loft, block, rod, turn, pin, hoop, C, S, B, R, P, G, A, L

rotors = {}


def fan(x, y):
    side = 1 if y > 0 else -1
    link("chassis", None)
    center = V((x, y, 11.75))
    # Cast duct with removable ceramic tiles and two red alignment inserts.
    turn(
        S,
        center,
        [(8.55, -2.61), (9.5, -2.61), (9.75, -1.4), (9.75, 1.98), (8.55, 2.1)],
        "Z",
        48,
        (0.002, 2 * pi - 0.002),
    )
    section = [
        (8.63, 1.88),
        (8.64, 2.23),
        (8.86, 2.43),
        (9.84, 2.36),
        (10.23, 1.98),
        (10.48, 0.67),
        (10.45, -0.75),
        (10.13, -1.95),
        (9.72, -2.28),
        (9.46, -2.28),
        (9.41, 1.78),
    ]
    for k in range(2):
        for a, b, n, mat in [
            (-0.14, 0.14, 3, P),
            (0.14, 1.04, 8, C),
            (1.04, 2.10, 9, C),
            (2.10, pi - 0.14, 8, C),
        ]:
            turn(mat, center, section, "Z", n, (k * pi + a + 0.006, k * pi + b - 0.006))
    for phase in np.arange(4) * pi / 2 + 0.63:
        d = V((cos(phase), sin(phase), 0))
        rod(
            S,
            center + d * 1.6 - V((0, 0, 2.19)),
            center + d * 8.92 - V((0, 0, 2.19)),
            0.73,
            0.63,
        )
        pin(S, (x + d.x * 9.38, y + d.y * 9.38, 14.13), 0.178, 0.09, n=8, lip=0)
    pin(R, (x, y, 9.37), 2.33, 1.1, n=20)
    pin(B, (x, y, 10.41), 1.68, 1.15, n=20)
    pin(S, (x, y, 9.02), 2.12, 1.27, n=20)
    block(S, (x, side * 10.88, 11.65), (6.16, 4.1, 3.8), 0.6)
    block(B, (x, side * 11.41, 13.58), (2.62, 1.26, 0.23), 0.1)
    for offset in (-0.68, 0.68):
        pin(R, (x + offset, side * 11.42, 13.72), 0.21, 0.095, n=8, lip=0)
    for dx in [-2.32, 2.32]:
        block(R, (x + dx, side * 10.93, 11.67), (0.58, 4.33, 3.96), 0.15)
        pin(B, (x + dx, side * 11.97, 13.69), 0.23, 0.12, n=8)
    key = "rotor_" + ("front" if x > 0 else "back") + ("_L" if y > 0 else "_R")
    spin = 1 if x * y > 0 else -1
    rotors[key] = spin
    link(key, tuple(center))
    turn(
        S,
        center,
        [
            (1.52, -0.72),
            (2.06, -0.55),
            (2.11, -0.19),
            (2.05, 0.55),
            (1.85, 0.78),
            (1.85, 1.4),
            (1.67, 1.55),
        ],
        n=32,
    )
    pin(B, (x, y, 12.59), 1.98, 0.49, n=32)
    pin(B, (x, y, 13.34), 0.6, 0.145, n=18)
    pin(R, (x, y, 13.43), 0.36, 0.06, n=16, lip=0)
    for blade in range(5):
        rot = M.Rotation(2 * pi * blade / 5, 3, "Z")
        rows = []
        for r, dy, w, pitch in [
            (1.74, 0, 0.4, 0.19),
            (3, 0.22, 0.85, 0.39),
            (5, 0.21, 1.24, 0.38),
            (7.7, -0.66, 1.01, 0.22),
            (8.1, -0.84, 0.77, 0.17),
        ]:
            rows.append(
                [
                    center + rot @ V((r, (dy + j * w) * spin, j * pitch + z))
                    for j, z in [
                        (-1, 0),
                        (-0.28, 0.19),
                        (1, 0.05),
                        (1, -0.08),
                        (-0.23, -0.025),
                        (-1, -0.16),
                    ]
                ]
            )
        loft(S, rows if geo.lod == 0 else rows[::2])


def shell():
    link("chassis", None)
    block(R, (0, 0, 12.48), (38.0, 15.0, 1.66), 0.51)
    block(S, (0, 0, 4.2), (39, 15.2, 1.36), 0.54)
    block(R, (13.5, 0, 8.5), (11.8, 14.7, 7.8), 0.9)
    for s in (-1, 1):
        block(S, (0.1, s * 7.07, 8.29), (37.32, 3.34, 7.36), 0.76)
        block(S, (-19.1, s * 6.92, 8.17), (1.48, 2.77, 6.83), 0.37)
        for z in (5.86, 10.36):
            pin(B, (-19.92, s * 6.92, z), 0.465, 0.26, "X", 16)
            pin(R, (-20.09, s * 6.92, z), 0.263, 0.12, "X", 12, 0)
        block(B, (-19.95, s * 6.92, 8.15), (0.18, 1.17, 2.81), 0.06)
        block(R, (0.1, s * 8.43, 9.85), (31.91, 1.83, 3.8), 0.46)
        for i in range(6):
            block(
                S,
                (-4 + i * 1.6, s * 9.79, 9.39),
                (0.8, 0.33, 3.13),
                0.08,
                M.Rotation(0.23, 3, "Y"),
            )
        # A continuous sole gives a flat contact patch even during touchdown.
        block(R, (0, s * 7.36, 0.27), (31, 1.11, 0.54), 0.18)
        block(S, (0, s * 7.36, 0.81), (36, 1.51, 0.85), 0.23)
        for a in (-1, 1):
            rod(
                S,
                (a * 17.64, s * 7.36, 0.86),
                (a * 20.8, s * 7.36, 2.24),
                1.53,
                0.91,
                0.21,
            )
            rod(
                S, (a * 15.3, s * 7.36, 1.15), (a * 12.7, s * 8, 6.83), 1.47, 1.16, 0.19
            )
            rod(
                B,
                (a * 15.46, s * 7.36, 1.21),
                (a * 13.9, s * 7.67, 4.13),
                1.57,
                1.28,
                0.13,
            )
            pin(B, (a * 20.06, s * 7.36, 2.46), 0.42, 0.22, n=10)
            pin(S, (a * 12.8, s * 8.94, 6.24), 1.11, 1.18, "Y")
            pin(B, (a * 12.8, s * 9.55, 6.24), 0.69, 0.2, "Y", 8)
        for a in (-1, 1):
            block(B, (a * 6.92, s * 9.27, 8.06), (1.2, 0.58, 5.63), 0.19)
            pin(R, (a * 6.92, s * 9.62, 7.27), 0.34, 0.16, "Y", 8)

    # Tapered cross sections follow the rotor cut-outs, widening between the two ducts.
    def sample(x, t):
        w = np.interp(
            abs(x), [0, 4, 8, 13, 17, 20.35], [13.62, 12.73, 11.02, 10.15, 9.75, 8.24]
        )
        z = np.interp(
            abs(x),
            [0, 6, 13, 17, 19, 20.35],
            [17.93, 17.82, 17.07, 16.04, 15.26, 13.89],
        )
        u = abs(t)
        return w * np.interp(
            t,
            [-1, -0.93, -0.78, -0.57, 0, 0.57, 0.78, 0.93, 1],
            [-1, -0.96, -0.85, -0.63, 0, 0.63, 0.85, 0.96, 1],
        ), z - np.interp(
            u, [0, 0.36, 0.57, 0.78, 0.93, 1], [0, 0.13, 0.51, 1.22, 2.82, 4.45]
        )

    def panel(x0, x1, a, b, mat, delta=0):
        rows = []
        for x in np.linspace(x0, x1, 5 - geo.lod):
            row = []
            for t in np.linspace(a, b, 5 - geo.lod):
                y, z = sample(x, t)
                row.append((x, y, z + delta))
            rows.append(row + [(x, y, z - 0.89) for x, y, z in row[::-1]])
        loft(mat, rows, bev=0.064 if mat != R else 0)

    for x0, x1 in [(-20.3, -12.1), (-11.93, -0.16), (0.03, 11.92), (12.09, 20.3)]:
        for i, j, mat in [
            (-1, -0.58, C),
            (-0.57, -0.364, P),
            (-0.354, 0.354, C),
            (0.364, 0.57, P),
            (0.58, 1, C),
        ]:
            panel(x0, x1, i, j, mat)
    for a, b in [(-20.15, -12), (-12, 0), (0, 12), (12, 20.15)]:
        for t in (-1, 1):
            panel(a, b, 0, 0.972 * t, R, -0.51)
    # Seat the inspection plugs on the actual curved panels at each LOD.
    from mathutils.bvhtree import BVHTree

    for side in (-1, 1):
        _, _, points, faces = next(
            v
            for v in geo.pieces
            if v[1] == C
            and max(q[0] for q in v[2]) < -11
            and min(q[1] * side for q in v[2]) > 4
        )
        panel_mesh = BVHTree.FromPolygons(points, faces)
        normal = V((-0.44, 0.74 * side, 0.56)).normalized()
        center = V((-18.77, side * 7.85, 13.43))
        rotation = V((0, 0, 1)).rotation_difference(normal)
        rings = []
        n = (24, 14, 9)[geo.lod]
        for r, h in (
            (0.46, 0.052),
            (0.46, 0.13),
            (0.53, 0.158),
            (0.61, 0.055),
            (0.61, -0.075),
            (0.46, -0.075),
        ):
            row = []
            for phi in np.arange(n) * 2 * pi / n:
                q = center + rotation @ V((r * cos(phi), r * sin(phi), 0))
                hit = panel_mesh.ray_cast(q + normal * 2, -normal, 4)[0]
                assert hit is not None
                row.append(hit + h * normal)
            rings.append(row)
        loft(S, list(zip(*rings)), loop=True)
        loft(R, [rings[0], [v - normal * 0.11 for v in rings[0]]])
    for x in (-16.8, -13.58, -10.51, -1.34, 1.25, 10.51, 13.58, 16.8):
        for side in (-1, 1):
            y, z = sample(x, 0.68 * side)
            pin(S, (x, y, z + 0.022), 0.211, 0.165, n=12, lip=0)
            pin(B, (x, y, z + 0.115), 0.106, 0.054, n=10, lip=0)
    # Forward ranging unit.
    block(S, (19.47, 0, 8.97), (1.36, 13, 6.6), 0.54)
    block(R, (20.22, 0, 9.17), (0.61, 10.6, 4.63), 0.29)
    for y in (-3.15, 3.15):
        pin(B, (20.63, y, 9.17), 1.8, 0.59, "X", 18)
        pin(R, (20.95, y, 9.17), 1.49, 0.38, "X", 18)
        pin(L, (21.17, y, 9.17), 0.88, 0.17, "X", 18)
        pin(G, (21.28, y, 9.17), 1.24, 0.19, "X", 18)
    for j in range(4):
        block(S, (20.59, 0, 7.92 + j * 0.81), (0.25, 2.12, 0.34), 0.079)


def tank():
    link("chassis", None)
    block(R, (0, 0, 18.05), (22.55, 8.94, 1.08), 0.46)
    for y in (-4.35, 4.35):
        block(B, (0, y, 18.74), (21, 0.51, 0.86), 0.18)
        for x in (-9.8, 0, 9.8):
            pin(S, (x, y, 19.18), 0.24, 0.12, n=8)
    for s in (-1, 1):
        if s < 0:
            block(S, (-10.53, 0, 19.15), (1.28, 5.03, 2.44), 0.27)
            pin(S, (-10.62, 0, 20.23), 1.49, 1.21, "X", 32)
            pin(B, (-11.39, 0, 20.23), 1.11, 0.36, "X", 28)
            pin(R, (-11.63, 0, 20.23), 0.72, 0.24, "X", 24)
            continue
        block(S, (10.53 * s, 0, 19.15), (1.28, 5.03, 2.44), 0.27)
        pin(S, (10.69 * s, 0, 22.83), 2.28, 1.43, "X", 20)
        pin(B, (11.43 * s, 0, 22.83), 1.39, 0.33, "X", 12)
        pin(R, (11.68 * s, 0, 22.83), 0.91, 0.25, "X", 8)
    link("ampoule", (0, 0, 22.83))
    turn(
        G,
        (0, 0, 22.83),
        [
            (2.92, -8.05),
            (3.43, -7.89),
            (3.54, -7.34),
            (3.54, 7.34),
            (3.43, 7.89),
            (2.92, 8.05),
        ],
        "X",
        40,
    )
    turn(
        A,
        (0, 0, 22.83),
        [(2.89, -7.72), (3.29, -7.53), (3.32, 7.53), (2.89, 7.72)],
        "X",
        36,
    )
    turn(
        L, (0, 0, 22.83), [(1.2, -7.3), (1.54, -6.8), (1.54, 6.8), (1.2, 7.3)], "X", 20
    )
    for s in (-1, 1):
        if s > 0:
            pin(S, (s * 8.95, 0, 22.83), 3.29, 1.73, "X", 32, 0.27)
            pin(B, (s * 8.32, 0, 22.83), 3.62, 0.49, "X", 32)
        else:
            hoop(B, (-7.84, 0, 22.83), 3.59, 0.48, 0.56)
            hoop(S, (-8.24, 0, 22.83), 3.49, 0.41, 0.42)
        hoop(S, (s * 6.98, 0, 22.83), 3.91, 0.34, 1.05)
        hoop(B, (s * 6.19, 0, 22.83), 3.699, 0.26, 0.23)
        # Side windows between the rails leave most of the liquid visible from above.
        for side in (-1, 1):
            block(B, (s * 7.69, side * 3.59, 22.83), (2.9, 0.68, 1.33), 0.16)
            pin(R, (s * 7.04, side * 3.98, 22.83), 0.35, 0.18, "Y", 8)
    for i in range(9):
        x = -4.8 + i * 1.2
        a = 0.49 if i % 4 == 0 else 0.22
        turn(
            B,
            (x, 0, 22.83),
            [(3.52, -0.044), (3.57, -0.044), (3.57, 0.044), (3.52, 0.044)],
            "X",
            4,
            (pi - 0.11, pi + a),
        )
    rng = np.random.default_rng(16)
    for i in range(26):
        t = rng.uniform(-1.32, 1.32)
        r = rng.uniform(0.089, 0.32)
        c = (rng.uniform(-5.83, 5.83), 3.19 * sin(t), 22.83 + 3.19 * cos(t))
        if i >= 18:
            c = (-7.54, rng.uniform(-1.83, 1.83), 22.83 + rng.uniform(-1.52, 1.98))
        turn(
            "Bubble",
            c,
            [
                (0.29 * r, -r),
                (0.86 * r, -0.5 * r),
                (r, 0),
                (0.86 * r, 0.5 * r),
                (0.29 * r, r),
            ],
            "Z",
            7,
        )


def bay():
    link("chassis", None)
    pin(S, (-20.37, 5.04, 8.28), 0.38, 7.36, n=12)
    block(R, (-19.89, 0, 12.41), (0.83, 9.06, 1.11), 0.18)
    # Two fixed outer rails hold the arm carriage. Space between them stays open.
    for s in (-1, 1):
        block(R, (-5, s * 4.04, 8.21), (26.53, 1.08, 4.14), 0.19)
        block(B, (-5, s * 3.59, 8.21), (25.96, 0.29, 1.55), 0.09)
    link("hatch", (-20.37, 5.04, 8.28))
    block(S, (-20.43, 0, 8.28), (1.04, 9.23, 6.83), 0.4)
    block(R, (-20.99, 0, 8.28), (0.32, 8.66, 5.37), 0.14)
    block(S, (-21.2, 0, 8.28), (0.35, 6.79, 3.8), 0.13)
    for s in (-1, 1):
        block(B, (-21.26, 3.83 * s, 8.28), (0.61, 1.32, 6.2), 0.23)
        block(S, (-21.3, 0, 8.28 + 2.55 * s), (0.62, 7.93, 0.84), 0.21)
        for t in (-1, 1):
            pin(S, (-21.6, 3.83 * s, 8.28 + 2.36 * t), 0.55, 0.42, "X", 18)
            pin(R, (-21.84, 3.83 * s, 8.28 + 2.36 * t), 0.27, 0.09, "X", 14, 0)
    for z in (7.77, 8.77):
        block(R, (-21.42, 0, z), (0.11, 4.93, 0.36), 0.035)
    link("carriage", (-11.82, 0, 8.21))
    for s in (-1, 1):
        block(S, (-3.48, s * 2.88, 8.21), (17.65, 0.86, 1.86), 0.21)
        block(B, (-3.42, s * 2.88, 9.15), (16, 0.53, 0.2), 0.06)
        pin(S, (-11.82, s * 2.81, 8.21), 1.27, 1.11, "Y", 16)
        pin(B, (-11.82, s * 3.15, 8.21), 0.78, 0.37, "Y", 10)
    block(R, (-3.8, 0, 8.21), (12.48, 4.78, 2.38), 0.49)
    link("gripper", (-11.82, 0, 8.21), "carriage")
    pin(B, (-11.82, 0, 8.21), 0.8, 4.45, "Y", 16)
    pin(S, (-12.72, 0, 8.21), 1.72, 1.14, "X", 20)
    for s in (-1, 1):
        block(B, (-15.27, 1.72 * s, 8.21), (4.38, 0.54, 1.08), 0.16)
        pin(S, (-16.94, s * 2.03, 8.21), 0.35, 0.17, "Y", 10)
    link("dose", (-13.33, 0, 8.21), "gripper")
    pin(G, (-15.49, 0, 8.21), 1.37, 4.13, "X", 20)
    pin(A, (-15.49, 0, 8.21), 1.23, 3.95, "X", 20)
    pin(B, (-17.56, 0, 8.21), 1.4, 0.51, "X", 20)
    pin(R, (-18.12, 0, 8.21), 1.04, 0.68, "X", 16)
    pin(L, (-18.55, 0, 8.21), 0.67, 0.35, "X", 16)


def assemble():
    shell()
    tank()
    bay()
    for x in (-12, 12):
        for y in (-21.6, 21.6):
            fan(x, y)
