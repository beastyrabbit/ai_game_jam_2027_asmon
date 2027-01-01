"""A1. Positive X is travel direction. Local pivots are in metres."""

import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from math import sin, cos, pi
import random
from build_graybox import FACES
import bpy
import common
import cult
import kit
import finish
import fixtures
from forms import Part, steps, chamfer
from metal import block, pipe, nut, panel, weld, S, R, U, A, O
from preview_kit import light, render
from mathutils import Vector

NAME = "raeumer"
P = "Altweiss"
PALETTE = {
    **cult.PALETTE,
    "Erde": kit.PALETTE["Erde"],
    "Glas": kit.PALETTE["Glas"],
    "Glut": ((1, 0.52, 0.157), 0.41, 0.03, 8),
}


def motor(p):
    block(p, S, (0, 0, 0.19), (3.48, 3.54, 0.38), radius=0.087, collision=True)
    block(p, O, (0, 0, 0.83), (3.16, 2.51, 1.22), radius=0.082, collision=True)
    block(p, R, (0, 0, 1.41), (3.29, 1.78, 0.53), radius=0.119)
    block(p, S, (0, 0, 1.68), (3.04, 1.45, 0.14), radius=0.051)
    for i in range(13):
        block(p, O, (-1.32 + i * 0.22, 0, 1.759), (0.131, 1.23, 0.046), radius=0.018)
    n = (16, 9, 6)[p.lod]
    for s in (-1, 1):
        for i in range(5):
            x = -1.24 + 0.613 * i

            def pos(h):
                return (x, s * (1.17 + 0.278 * h), h)

            pipe(p, S, [pos(0.37), pos(1.43)], 0.251, n)
            for z, h, r, mat in (
                (0.42, 0.16, 0.295, R),
                (0.66, 0.34, 0.25, A),
                (1.05, 0.34, 0.28, S),
                (1.37, 0.17, 0.291, P),
                (1.54, 0.039, 0.2, O),
            ):
                pipe(p, mat, [pos(z), pos(z + h)], r, n)
            if p.lod < 2:
                for j in range(6):
                    z = 1.03 + 0.048 * j
                    pipe(p, A if j == 3 else O, [pos(z), pos(z + 0.018)], 0.293, n)
            pipe(
                p,
                R,
                [
                    pos(1.56),
                    (x, 1.55 * s, 1.79),
                    (x, 1.45 * s, 1.92),
                    (x, 1.23 * s, 1.95),
                    (x, 0.87 * s, 1.79),
                    (x, 0.81 * s, 1.42),
                ],
                0.117,
                n,
            )
            if p.lod < 2:
                pipe(p, A, [(x, s * 1.526, 1.68), (x, s * 1.536, 1.73)], 0.131, n)
                pipe(
                    p,
                    U,
                    [
                        (x - 0.21, s * 1.04, 1.29),
                        (x - 0.24, s * 1.21, 1.9),
                        (x - 0.14, s * 1.36, 2.04),
                        (x + 0.09, s * 1.53, 1.97),
                        (x + 0.16, s * 1.63, 1.51),
                    ],
                    0.028,
                    7,
                )
                pipe(
                    p,
                    U,
                    [
                        (x + 0.12, s * 1.41, 0.44),
                        (x + 0.26, s * 1.52, 0.62),
                        (x + 0.28, s * 1.61, 1.07),
                        (x + 0.16, s * 1.61, 1.19),
                    ],
                    0.031,
                    6,
                )
            nut(p, (x, s * 1.73, 1.25), (0, s, 0), 0.059)
        pipe(p, S, [(-1.62, s * 1.71, 0.56), (1.59, s * 1.71, 0.56)], 0.106, n)
        for x in (-1.43, -0.35, 0.59, 1.37):
            pipe(p, R, [(x - 0.061, s * 1.71, 0.56), (x + 0.061, s * 1.71, 0.56)], 0.129, n)
            block(p, S, (x, s * 1.69, 0.418), (0.111, 0.117, 0.23))
        x = -1.43
        y = s * 0.89
        pipe(p, U, [(x, y, 1.15), (x, y, 2.67), (x - 0.16, y, 2.81), (x - 0.41, y, 2.81)], 0.178, n)
        pipe(p, O, [(x - 0.411, y, 2.81), (x - 0.425, y, 2.81)], 0.142, n)
        for z, r, h, mat in (
            (1.41, 0.287, 0.98, S),
            (1.46, 0.311, 0.114, R),
            (2.21, 0.313, 0.12, P),
            (2.42, 0.203, 0.09, A),
        ):
            pipe(p, mat, [(x, y, z), (x, y, z + h)], r, n)
        for i in range((9, 4, 0)[p.lod]):
            a = i * 2 * pi / (9, 4, 1)[p.lod]
            pipe(p, U, [(x + 0.284 * cos(a), y + 0.284 * sin(a), h) for h in (1.62, 2.17)], 0.032, 5)
    block(p, S, (-1.68, 0, 0.945), (0.23, 2.4, 1.32), radius=0.081, collision=True)
    for x in (-1.81, -1.85):
        for j in range(13):
            y = (j - 6) * 0.164
            block(p, S if x < -1.84 else O, (x, y, 0.93), (0.084, 0.072, 1.06))
    for z in (0.38, 1.53):
        block(p, R, (-1.88, 0, z), (0.15, 2.62, 0.137))
        for j in range(-4, 5):
            nut(p, (-1.964, j * 0.29, z), (-1, 0, 0), 0.042)
    for s in (-1, 1):
        block(p, P, (-1.84, s * 1.19, 0.953), (0.122, 0.193, 1.086))
        for j in range(3):
            y = s * (1.15 + 0.088 * j)
            pipe(
                p,
                U,
                [
                    (-1.81, y, 1.39),
                    (-1.96, y, 1.08),
                    (-1.87, y, 0.51),
                    (-1.5, s * 1.73, 0.27),
                    (-0.58, s * 1.72, 0.59),
                ],
                0.038,
                6,
            )
    weld(p, (-1.963, -0.92, 0.441), (-1.963, -0.37, 0.441), 0.017)


def prayer(p):
    # The upper rivet stays fixed while the torn tail can swing away from the grille.
    rng = random.Random(437)

    def paper(t, u):
        return Vector(
            (
                -0.041 - 0.118 * t * t + 0.029 * sin(10 * t + u) * t,
                0.131 * u + 0.027 * sin(6 * t),
                -0.784 * t + 0.023 * t**8 * sin(u * 8),
            )
        )

    p.solid(
        [
            [
                paper(t, u) + Vector((off, 0, 0))
                for off, seq in ((0, range(9)), (0.009, reversed(range(9))))
                for u in [j * 0.25 - 1 for j in seq]
            ]
            for t in steps(p.N)
        ],
        "Papier",
    )
    if p.lod < 2:
        for i in range(12):
            t = 0.23 + i * 0.056
            for j in range(rng.randrange(2, 5)):
                u = -0.78 + j * 0.39
                stroke = [
                    paper(t + v, u + w) - Vector((0.008, 0, 0)) for v, w in ((0, 0), (-0.012, 0.11), (0.008, 0.24))
                ]
                pipe(p, O, stroke, 0.004, 4)
        for side in (-0.88, 0.88):
            pipe(p, R, [paper(t, side) - Vector((0.007, 0, 0)) for t in steps(p.N)], 0.006, 5)
    pipe(p, R, [(-0.013, 0, -0.074), (-0.079, 0, -0.074)], 0.076, 12)
    nut(p, (-0.082, 0, -0.074), (-1, 0, 0), 0.034)
    cult.hull(p, (-0.07, -0.12, -0.72), (-0.02, 0.12, 0))


def engine_group():
    yield "Motor", (0, 0, 0), (0, 0, 0)
    for y, angle in ((-0.86, 7), (-0.5, -4), (0.05, 11), (0.73, -8)):
        yield "Gebet", (-1.955, y, 1.57), (angle, 0, 0)


def studio(scene, focus, eye, lens):
    scene.world = bpy.data.worlds.new("Morgen")
    scene.world.color = (0.24, 0.32, 0.41)
    origin = Vector(focus)
    distance = (Vector(eye) - origin).length
    for direction, color, power, size in (
        ((-0.41, -0.47, 0.76), (1, 0.78, 0.54), 21, 0.53),
        ((0.19, 0.58, 0.52), (0.53, 0.73, 1), 24, 0.49),
        ((0.72, -0.3, 0.16), (1, 0.86, 0.63), 9, 0.4),
    ):
        light("AREA", origin + Vector(direction) * distance, focus, color, power * distance**2, distance * size)
    common.camera(scene, eye, focus, lens)


def closeup(out):
    scene = common.reset()
    mats = kit.materials(PALETTE)
    finish.apply(mats)
    kit.place(kit.create({"Motor": motor, "Gebet": prayer}, mats), engine_group())
    ground = Part(0)
    ground.box("Erde", (0, 0, -0.1), (140, 140, 0.19))
    ground.object("Boden", mats)
    studio(scene, (-0.26, 0, 1.27), (-5.96, -5.24, 3.19), 36)
    render(scene, out, 1280, 16)


# Top run, forward idler, bottom run, rear sprocket. Distance is measured on the pitch line.
REAR, FRONT, RADIUS, H = -3.81, 1.71, 0.924, 1.064
SPAN = FRONT - REAR
LOOP = 2 * (SPAN + pi * RADIUS)
COUNT = 44
PIVOT = 0.12
ARM = 3.71


def track(d):
    turn, dist = divmod(d, LOOP)
    a = turn * 2 * pi
    if dist < SPAN:
        return REAR + dist, H + RADIUS, a
    dist -= SPAN
    if dist < pi * RADIUS:
        t = dist / RADIUS
        return FRONT + RADIUS * sin(t), H + RADIUS * cos(t), a + t
    dist -= pi * RADIUS
    if dist < SPAN:
        return FRONT - dist, H - RADIUS, a + pi
    t = (dist - SPAN) / RADIUS
    return REAR - RADIUS * sin(t), H - RADIUS * cos(t), a + pi + t


def link(p):
    # The grouser is the contact surface, 14 cm beyond the pitch line.
    block(p, S, (0, 0, 0), (0.349, 1.29, 0.156), radius=0.036, collision=True)
    p.box(A, (0, 0, 0.109), (0.088, 1.31, 0.062))
    for side in (-1, 1):
        p.box(O, (0.136, side * 0.466, -0.056), (0.167, 0.227, 0.164))
        pipe(p, S, [(0.189, side * y, -0.051) for y in (0.38, 0.662)], 0.079, 8)
        pipe(p, A, [(0.189, side * y, -0.051) for y in (0.662, 0.679)], 0.047, 6)
        if not p.lod:
            for x in (-0.11, 0.115):
                pipe(p, O, [(x, side * 0.47, z) for z in (0.078, 0.102)], 0.043, 6)


def carriage(p):
    block(p, S, (-1.05, 0, 1.06), (6.37, 1.02, 1.27), collision=True, radius=0.15)
    for x, r, z in [(REAR, 0.804, H), (FRONT, 0.804, H)] + [(-2.87 + i * 0.912, 0.434, 0.688) for i in range(5)]:
        n = (24, 12, 8)[p.lod]
        pipe(p, O, [(x, y, z) for y in (-0.54, 0.54)], r, n)
        for s in (-1, 1):
            for d, rad, mat in (
                (0.565, 0.89, S),
                (0.58, 0.68, R),
                (0.602, 0.49, O),
                (0.63, 0.36, A),
                (0.65, 0.27, S),
            ):
                pipe(p, mat, [(x, s * y, z) for y in (d - 0.032, d)], rad * r, n)
            if p.lod < 2:
                for i in range(8):
                    a = i * pi / 4
                    pipe(
                        p,
                        A,
                        [(x + 0.57 * r * cos(a), s * y, z + 0.57 * r * sin(a)) for y in (0.58, 0.61)],
                        r * 0.052,
                        6,
                    )
            if not p.lod:
                # A rolled lip and stepped grease cap at each hub.
                for d, rad, mat in ((.615, .413, S),(.627,.379,A),(.661,.186,O),(.671,.149,R)):
                    pipe(p,mat,[(x,s*y,z) for y in (d-.023,d)],r*rad,18)
                for i in range(6):
                    a=i*pi/3
                    pipe(p,A,[(x+r*.23*cos(a),s*y,z+r*.23*sin(a)) for y in (.646,.665)],.024*r,6)
            if r > 0.5 and not p.lod:
                for i in range(16):
                    a = i * pi / 8
                    p.box(S, (x + 0.781 * sin(a), s * 0.26, z + 0.781 * cos(a)), (0.112, 0.22, 0.11), 0, -i * 22.5)
            if x == REAR or x == FRONT:
                cult.hull(p, (x - 0.71, -0.58, z - 0.8), (x + 0.71, 0.58, z + 0.8))
    block(p, R, (-1.07, 0, 1.44), (4.33, 1.21, 0.34), radius=0.057)
    for s in (-1, 1):
        for i in range(5):
            block(p, P if i % 2 else S, (-2.81 + i * 0.87, 0.63 * s, 1.44), (0.832, 0.062, 0.28))
            for j in (-1, 1):
                nut(p, (-2.81 + i * 0.87 + j * 0.31, 0.664 * s, 1.44), (0, s, 0), 0.052)


def frame(p):
    block(p, S, (-1, 0, 1.19), (7.81, 2.95, 1.43), radius=0.23, collision=True)
    block(p, R, (-1, 0, 1.91), (7.62, 3.54, 0.2), radius=0.068, collision=True)
    block(p, O, (-4.81, 0, 0.91), (0.38, 3.09, 0.92), radius=0.126, collision=True)
    block(p, S, (1.17, 0, 2.14), (3.86, 3.75, 0.39), radius=0.078, collision=True)
    for s in (-1, 1):
        block(p, S, (-1.03, s * 2.19, 2.24), (7.66, 1.41, 0.2), radius=0.074, collision=True)
        for i in range(7):
            x = -4.15 + 1.031 * i
            block(p, P if i in (0, 1, 3, 6) else R, (x, s * 2.896, 2.21), (0.987, 0.051, 0.257), radius=0.016)
            for dx in (-0.37, 0.37):
                nut(p, (x + dx, s * 2.929, 2.21), (0, s, 0), 0.049)
            if not p.lod:
                for j in range(7):
                    p.box(A, (x - 0.42 + j * 0.139, s * 2.18, 2.35), (0.042, 1.18, 0.023))
        for x in (-4.65, -2.61, -0.87, 1.9):
            pipe(p, S, [(x, s * 2.72, 2.31), (x, s * 2.72, 3.04)], 0.044, 8)
        pipe(p, R, [(-4.65, s * 2.72, 3.04), (1.9, s * 2.72, 3.04)], 0.049, 8)
        for x in (-2.23, -1.47):
            pipe(p, R, [(x, s * 2.939, 0.42), (x, s * 2.939, 2.4), (x, s * 2.74, 2.56)], 0.063, 8)
        for i in range(6):
            p.box(A, (-1.85, s * 2.944, 0.49 + i * 0.325), (0.761, 0.127, 0.067))
        for i in range(2):
            x = -3.73 + 0.99 * i
            block(p, R, (x, s * 2.17, 2.73), (0.91, 0.67, 0.73), radius=0.086)
            for dx in (-0.29, 0.29):
                block(p, S, (x + dx, s * 2.17, 2.74), (0.073, 0.696, 0.783))
        pipe(p, S, [(PIVOT, s * y, 1.3) for y in (1.39, 3.16)], 0.252, 12)
        block(p, S, (2.75, s * 1.52, 2.65), (0.49, 0.59, 0.63), radius=0.098)
        for z in (2.53, 2.76):
            block(p, "Glut", (3.01, s * 1.52, z), (0.041, 0.44, 0.144))
    for i in range(17):
        block(p, S, (2.961, -1.255 + i * 0.157, 1.68), (0.114, 0.077, 1.014))
    for i in (-1, 1):
        panel(p, (3.12, 0.69 * i, 2.126), 1.31, 0.36, P, 37 + i)


def cabin(p):
    # Tapered armoured windscreen with offset blast shutters and a patched roof.
    for z, lo, hi in ((0.01, -1.51, 1.42), (0.76, -1.51, 1.42)):
        block(p, R, ((lo + hi) / 2, 0, z + 0.189), (hi - lo, 3.22, 0.378), radius=0.096, collision=True)
    block(p, S, (0, 0, 0.595), (2.93, 3.1, 0.55), radius=0.062)
    p.solid(
        [[(x, y, z) for x, y in chamfer(rx, ry, 0.29)] for z, rx, ry in ((0.99, 1.39, 1.53), (2.32, 1.17, 1.45))],
        "Glas",
    )
    cult.hull(p, (-1.29, -1.48, 0.24), (1.29, 1.48, 2.45))
    for s in (-1, 1):
        for y in (-1.24, 0, 1.24):
            p.beam(S, (s * 1.409, y, 1.01), (s * 1.19, y * 0.966, 2.37), 0.14)
        for i in range(4):
            block(p, S, (s * (1.412 - i * 0.047), 0, 1.23 + i * 0.304), (0.089, 2.56, 0.055), radius=0.018)
        for x in (-1.12, -0.79, 0.93, 1.1):
            p.beam(S, (x, s * 1.54, 1.02), (x * 0.87, s * 1.48, 2.36), 0.127)
        for i in range(2):
            block(p, P, (-0.63 + i * 1.32, s * 1.609, 0.658), (1.26, 0.085, 0.77), radius=0.029)
            for x in (-1.13, -0.11):
                for z in (0.39, 0.926):
                    nut(p, (x + i * 1.32, s * 1.656, z), (0, s, 0), 0.051)
        for j in range(5):
            block(p, S, (-0.59 + j * 0.221, s * 1.664, 0.71), (0.124, 0.032, 0.362), pitch=15)
        pipe(p, A, [(x, s * y, 1.87) for x, y in ((0.78, 1.46), (0.88, 1.82), (0.935, 1.84))], 0.04, 7)
        block(p, S, (0.955, s * 1.873, 1.87), (0.156, 0.296, 0.495), radius=0.051)
        block(p, A, (0.864, s * 1.873, 1.87), (0.036, 0.246, 0.43))
        panel(p, (1.44, 0.719 * s, 0.73), 1.29, 0.61, P, 51 + s)
    block(p, S, (0, 0, 2.357), (3.22, 3.57, 0.196), radius=0.061)
    block(p, P, (0, 0, 2.467), (3, 3.41, 0.068))
    for i in (-1, 1):
        block(p, R, (-0.21, i * 0.89, 2.549), (1.48, 1.16, 0.093), radius=0.027)
        pipe(
            p,
            S,
            [(0.29, i * 0.88, 2.59), (0.29, i * 0.88, 2.67), (-0.14, i * 0.88, 2.67), (-0.14, i * 0.88, 2.59)],
            0.03,
            7,
        )
        for j in range(3):
            y = (0.42 + j * 0.367) * i
            pipe(p, S, [(x, y, 2.37) for x in (1.52, 1.739)], 0.157, 12)
            pipe(p, "Glut", [(x, y, 2.37) for x in (1.74, 1.76)], 0.115, 12)
    if not p.lod:
        for i in range(4):
            block(p, R, (1.471, -1.1 + 0.2 * i, 0.697), (0.042, 0.083, 0.32), pitch=3)
        weld(p, (1.472, 0.54, 0.433), (1.472, 1.24, 0.433), 0.016)


def arm(p):
    block(p, S, (1.84, 0, 0), (3.86, 0.42, 0.41), radius=0.076, collision=True)
    block(p, R, (1.81, 0, 0.15), (2.94, 0.45, 0.21), radius=0.049)
    for x in (0, ARM):
        pipe(p, S, [(x, y, 0) for y in (-0.318, 0.318)], 0.384, 18)
        for s in (-1, 1):
            pipe(p, A, [(x, y * s, 0) for y in (0.318, 0.368)], 0.23, 16)
            nut(p, (x, 0.368 * s, 0), (0, s, 0), 0.126)
            for j in range(8):
                a = j * pi / 4
                pipe(p, A, [(x + 0.296 * cos(a), s * y, 0.296 * sin(a)) for y in (0.313, 0.339)], 0.031, 6)
    for x in (0.79, 1.63, 2.57):
        for s in (-1, 1):
            block(p, P, (x, s * 0.231, 0.016), (0.74, 0.036, 0.217), radius=0.018)
    pipe(p, R, [(0.49, 0, 0.35), (1.95, 0, 0.42)], 0.138, 14)
    pipe(p, A, [(1.94, 0, 0.42), (3.21, 0, 0.22)], 0.086, 14)
    for x, z in ((0.49, 0.35), (3.21, 0.22)):
        block(p, S, (x, 0, z / 2), (0.215, 0.32, z + 0.17))
    pipe(p, U, [(0.12, 0.127, 0.16), (0.32, 0.147, 0.48), (0.44, 0.147, 0.57), (1.71, 0.127, 0.48)], 0.039, 6)


def shield(p):
    # A rolled mouldboard, replaceable wear shoes, welded backing ribs and mismatched field repairs.
    def edge(t):
        return 0.244 + 0.69 * (2 * t - 1) ** 2 - 0.31 * t

    for j in range(7):
        y = j - 3
        q = steps(p.N)
        p.solid(
            [
                [
                    (edge(t) + x, y + v, 3 * t - 1.3)
                    for x, v in chamfer(0.092, 0.5 if j in (0, 6) else 0.498, 0.027)
                ]
                for t in q
            ],
            P if j in (0, 3, 6) else S,
        )
        for k in range(3):
            lo = k / 3
            hi = (k + 1) / 3

            p.hulls.append(
                (
                    [
                        (edge(t) + x, y + v, 3 * t - 1.3)
                        for t in (lo, hi)
                        for x, v in ((-0.09, -0.5), (0.09, -0.5), (0.09, 0.5), (-0.09, 0.5))
                    ],
                    FACES,
                )
            )
        for v in (-0.367, 0.367):
            p.solid(
                [[(edge(t) + x, y + v + w, 3 * t - 1.3) for x, w in chamfer(0.124, 0.046, 0.023)] for t in q],
                A if j % 2 else R,
            )
            if not p.lod:
                for t in (.26, .539, .786):
                    h = 3*t - 1.3
                    pipe(p,O,[(edge(t)+.123,y+v,h),(edge(t)+.129,y+v,h)],.031,12)
                    pipe(p,A,[(edge(t)+.13,y+v,h),(edge(t)+.143,y+v,h)],.021,6)
            for t in (0.1, 0.34, 0.65, 0.92):
                nut(p, (edge(t) + 0.124, y + v, 3 * t - 1.3), (1, 0, 0), 0.063)
        block(p, R, (0.579, y, 1.594), (0.302, 0.984, 0.187), radius=0.038)
        block(p, A if j != 4 else S, (0.981, y, -1.189), (0.25, 0.993, 0.222), radius=0.02)
        p.solid(
            [
                [(x, y + w, z) for x, z in ((0.89, -1.298), (1.17, -1.298), (1.109, -1.244), (0.89, -1.244))]
                for w in (-0.496, 0.496)
            ],
            A,
        )
        if not p.lod:
            rng = random.Random(632 + j)
            for i in range(13):
                v = rng.uniform(-0.44, 0.44)
                start = rng.uniform(0.077, 0.43)
                end = start + rng.uniform(0.028, 0.158)
                pipe(
                    p,
                    A if i % 4 else O,
                    [
                        (edge(t) + 0.093, y + v + 0.003 * sin(91 * t), 3 * t - 1.3)
                        for t in (start, (start + end) / 2, end)
                    ],
                    [0.001, 0.008, 0.001],
                    4,
                )
        for dy in (-0.31, 0, 0.31):
            nut(p, (1.106, y + dy, -1.174), (1, 0, 0), 0.069)
        p.solid(
            [
                [
                    (edge(t) - 0.08, y - 0.065, 3 * t - 1.3),
                    (edge(t) - 0.08, y + 0.065, 3 * t - 1.3),
                    (-0.242, y + 0.065, 3 * t - 1.3),
                    (-0.242, y - 0.065, 3 * t - 1.3),
                ]
                for t in q
            ],
            S,
        )
        if j in (1, 4, 5):
            for lo, hi in ((0.21, 0.44), (0.66, 0.8)):
                p.solid(
                    [
                        [(edge(t) + 0.105 + x, y + v, 3 * t - 1.3) for x, v in chamfer(0.029, 0.31, 0.013)]
                        for t in [lo + (hi - lo) * u for u in steps(p.N // 2)]
                    ],
                    "Rostblech" if j == 4 else P,
                )
                if not p.lod:
                    weld(
                        p,
                        (edge(hi) + 0.119, y - 0.28, 3 * hi - 1.3),
                        (edge(hi) + 0.119, y + 0.28, 3 * hi - 1.3),
                        0.013,
                    )


KIT = {
    "Motor": motor,
    "Gebet": prayer,
    "Laufwerk": carriage,
    "Kettenglied": link,
    "Rahmen": frame,
    "Kabine": cabin,
    "Hubarm": arm,
    "Schild": shield,
}


def layout():
    yield "Rahmen", (0, 0, 0), (0, 0, 0)
    yield "Kabine", (0.75, 0, 2.3), (0, 0, 0)
    for key, pos, ang in engine_group():
        yield key, (pos[0] - 2.69, pos[1], pos[2] + 2.01), ang
    for s in (-1, 1):
        yield "Laufwerk", (0, 2.054 * s, 0), (0, 0, 0)
        yield "Hubarm", (PIVOT, 3.01 * s, 1.3), (0, 0, 0)
        for j in range(COUNT):
            x, z, a = track(j * LOOP / COUNT)
            yield "Kettenglied", (x, 2.054 * s, z), (0, a * 180 / pi, 0)
    yield "Schild", (PIVOT + ARM, 0, 1.3), (0, 0, 0)


def assemble(scene, parts, layout, mats, folder):
    import json

    instances = json.loads((folder / "teile.json").read_text())
    scene.frame_start = 1
    scene.frame_end = COUNT * 3
    links = 0
    active = [o for o in scene.objects if o.name.split(".")[0] in KIT]
    for obj, row, (key, pos, _) in zip(active, instances, layout, strict=True):
        assert obj.name.split(".")[0] == key
        if key == "Kettenglied":
            j = links % COUNT
            links += 1
            row["startDistanceCm"] = round(j * LOOP / COUNT * 100, 5)
            obj.rotation_mode = "XYZ"
            for f in range(0, COUNT * 3 + 1):
                x, z, a = track((j + f / 3) * LOOP / COUNT)
                obj.location.x = x
                obj.location.z = z
                obj.rotation_euler.y = a
                obj.keyframe_insert("location", frame=1 + f)
                obj.keyframe_insert("rotation_euler", index=1, frame=1 + f)
        if key == "Gebet":
            row["phaseRad"] = pos[1]
            obj.driver_add("rotation_euler", 1).driver.expression = f".085+.082*sin((frame-1)*{pi / 11}+{pos[1]})"
        lift = f"(.104-.104*cos((frame-1)*{2 * pi / scene.frame_end}))"
        if key == "Hubarm":
            obj.driver_add("rotation_euler", 1).driver.expression = "-" + lift
        if key == "Schild":
            obj.driver_add("location", 0).driver.expression = f"{PIVOT}+{ARM}*cos({lift})"
            obj.driver_add("location", 2).driver.expression = f"1.3+{ARM}*sin({lift})"
    assert links == COUNT * 2
    data = dict(
        instances=instances,
        nonBlocking=["SM_Raeumer_Gebet", "SM_Raeumer_Kettenglied"],
        track=dict(
            rearXcm=REAR * 100,
            frontXcm=FRONT * 100,
            centerZcm=H * 100,
            radiusCm=RADIUS * 100,
            loopCm=LOOP * 100,
            linksPerSide=COUNT,
        ),
        lift=dict(pivotXcm=PIVOT * 100, pivotZcm=130, armLengthCm=ARM * 100, maxRad=0.208),
        paper=dict(axis="pitch", amplitudeRad=0.082, biasRad=0.085, periodSeconds=22 / 24),
        anchor="A1 Räumer",
    )
    fixtures.preview(fixtures.update(data))
    common.write_json(folder / "raeumer.json", data)
    recipe = json.loads((folder / "material.json").read_text())
    for k in ("Glas", "Glut"):
        color, rough, metal, glow = PALETTE[k]
        recipe["M_" + k] = dict(colorLinear=color, roughness=rough, metallic=metal, emission=glow)
    common.write_json(folder / "material.json", recipe)
    ground = Part(0)
    ground.box("Erde", (0, 0, -0.152), (2400, 2400, 0.3))
    ground.object("Boden", mats)
    studio(scene, (0, 0, 2.24), (10.7, -14.5, 6.73), 39)
    light("AREA", (1, -8, 2), (0, 0, 1), (0.89, 0.78, 0.62), 892, 4)
    scene.frame_set(1)


def verify(scene):
    extrema = []
    for f in (1, 18, 34, 67, 100, 133):
        scene.frame_set(f)
        links = 0
        for obj in scene.objects:
            key = obj.name.split(".")[0]
            if key not in KIT:
                continue
            if f == 1:
                extrema.extend(obj.matrix_world @ pt.co for pt in obj.data.vertices)
            if key == "Kettenglied":
                x, z, a = track((links % COUNT + (f - 1) / 3) * LOOP / COUNT)
                assert abs(obj.location.x - x) < 0.0001 and abs(obj.location.z - z) < 0.0001
                assert abs(obj.rotation_euler.y - a) < 0.0001
                links += 1
            if key == "Gebet":
                expected = 0.085 + 0.082 * sin((f - 1) * pi / 11 + obj.location.y)
                assert abs(obj.rotation_euler.y - expected) < 0.00001
            if key == "Hubarm":
                pin = obj.matrix_world @ Vector((ARM, 0, 0))
                blade = scene.objects["Schild"].location
                assert abs(pin.x - blade.x) + abs(pin.z - blade.z) < 0.0001
                assert 1.299 <= blade.z <= 2.067
        assert links == 2 * COUNT
    size = [max(v[i] for v in extrema) - min(v[i] for v in extrema) for i in range(3)]
    print("SIZE", size)
    assert all(abs(q - r) < 0.012 for q, r in zip(size, (10, 7, 5))), size
    scene.frame_set(1)


if __name__ == "__main__":
    closeup(sys.argv[-1])
