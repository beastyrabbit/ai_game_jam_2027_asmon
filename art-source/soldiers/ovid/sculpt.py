"""An aged hand holding the twin chains. Local modelling in the workshop pose."""

import bpy, numpy as np
from mathutils import Vector as V
from math import sin, cos, tau, pi
from study import grid, apply, high


def hand(transform, mat, nail):
    pieces = []

    def volume(rows):
        p = np.array(
            [
                [(x + a * cos(t), y + b * sin(t), z) for t in np.arange(32) * tau / 32]
                for x, y, z, a, b in rows
            ]
        )
        n = 32
        faces = [
            (i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j)
            for i in range(len(rows) - 1)
            for j in range(n)
        ]
        faces.extend(
            [tuple(reversed(range(n))), tuple(range(p.size // 3 - n, p.size // 3))]
        )
        me = bpy.data.meshes.new("Muscle")
        me.from_pydata(p.reshape(-1, 3).tolist(), [], faces)
        o = bpy.data.objects.new("Muscle", me)
        bpy.context.scene.collection.objects.link(o)
        pieces.append(o)

    def oval(c, r):
        x, y, z = c
        a, b, d = r
        volume(
            [
                (x, y, z + d * sin(t), a * cos(t), b * cos(t))
                for t in np.linspace(-1.56, 1.56, 19)
            ]
        )

    volume(
        [
            (13.5, -30, 98.5, 2.1, 1.25),
            (13.7, -30, 99.36, 4.35, 1.87),
            (13.5, -30.27, 100.63, 4.65, 2.04),
            (12.51, -30.45, 102.8, 4.22, 2.2),
            (11.3, -30.55, 104.9, 3.54, 2.33),
            (10.4, -30.58, 106.34, 3.27, 2.26),
            (9.63, -30.6, 107.65, 3.47, 2.43),
            (7.7, -30.7, 112, 3.82, 3.13),
        ]
    )
    oval((15.59, -29.65, 102.22), (2.28, 2.14, 2.89))
    oval((9.93, -31.49, 105.6), (1.54, 1.42, 1.59))
    for j in range(4):
        x = 17.31 - j * 2.355
        z = 99.45 + [0.25, 0, 0.37, 1.09][j]
        y = -30.66 + [0.45, -0.08, -0.05, 0.34][j]
        w = [1.11, 1.12, 1.04, 0.93][j]
        oval((x - 0.3, y - 0.29, z + 0.61), (w * 1.13, 1.297, 1.54))
        # Taper before each joint, with the fingertip folded back into the palm.
        off = [0.48, 0.06, -0.18, -0.34][j]
        volume(
            [
                (x + off, y + 1.3, z - 4.92, 0.56, 0.63),
                (x + off, y + 0.96, z - 4.55, 0.91 * w, 1.11),
                (x + off, y + 0.52, z - 3.78, w, 1.21),
                (x + off * 0.84, y + 0.31, z - 3.36, 0.98 * w, 1.11),
                (x + off * 0.65, y + 0.09, z - 2.55, 0.91 * w, 1.03),
                (x + off * 0.45, y, z - 1, w, 1.12),
                (x, y, z + 0.59, w * 1.03, 1.19),
            ]
        )
        oval((x + off, y + 1.93, z - 4.19), (w * 0.95, 1.72, 1.02))
        oval((x + off - 0.14, y + 3.46, z - 3.21), (w * 0.86, 1.04, 1.73))
        oval((x + off - 0.29, y + 3.32, z - 1.86), (w * 0.81, 0.82, 0.97))
    volume(
        [
            (18.75, -28.43, 96.62, 0.39, 0.39),
            (18.86, -28.45, 96.96, 0.97, 0.85),
            (19.02, -28.35, 97.75, 1.23, 1.09),
            (18.94, -28.49, 98.6, 1.17, 1.16),
            (18.61, -28.79, 99.64, 1.36, 1.36),
            (18.04, -29.1, 100.53, 1.34, 1.44),
            (16.89, -29.42, 102.52, 1.66, 1.66),
            (15.61, -29.81, 103.75, 1.42, 1.1),
            (14.6, -30.15, 104.24, 0.42, 0.49),
        ]
    )
    bpy.ops.object.select_all(action="DESELECT")
    for p in pieces:
        p.select_set(True)
    o = pieces[0]
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.join()
    o.name = "Right_hand"
    o.data.remesh_voxel_size = 0.076
    bpy.ops.object.voxel_remesh()
    smooth = o.modifiers.new("Fascia", "SMOOTH")
    smooth.factor = 0.78
    smooth.iterations = 13
    apply(o)
    me = o.data
    me.materials.append(mat)
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    p = np.zeros((len(me.vertices), 3), "f")
    me.vertices.foreach_get("co", p.ravel())
    normals = p.copy()
    me.vertices.foreach_get("normal", normals.ravel())
    x, y, z = p.T

    def bell(d, r):
        return np.exp(-np.square(d / r))

    ridge = 0
    veins = 0
    crease = 0
    for j in range(4):
        t = np.clip((z - 99.65) / 7.6, 0, 1)
        dx = x - ((17.05 - 2.355 * j) * (1 - t) + (12.36 - 1.52 * j) * t)
        ridge += (0.16 * bell(dx, 0.35) + 0.10 * bell(dx, 0.85)) * bell(
            z - 102.82, 3.07
        )
        dz = z - 95.88 - [0.25, 0, 0.37, 1.09][j] + 0.155 * np.sin(x * 3.1)
        crease += (
            bell(dz, 0.062)
            + 0.6 * bell(dz - 0.27, 0.072)
            + 0.38 * bell(dz + 0.24, 0.055)
        ) * bell(x - 17.31 + j * 2.355, 0.84)
    for u, v in [(11.9, -0.185), (15.4, -0.54), (9.6, 0.02)]:
        dx = (
            x
            - u
            - (z - 100) * v
            - 0.22 * np.sin(z * 1.31 + u)
            - 0.12 * np.sin(z * 2.32 + v)
        )
        veins += bell(dx, 0.155) * bell(z - 103.8, 3.43)
    amount = (ridge + 0.091 * veins - 0.068 * crease) * np.clip(-normals[:, 1], 0, 1)
    amount -= (
        0.042 * bell(z - 99.35 + 0.32 * np.sin(3 * y), 0.061) * bell(x - 19.43, 0.88)
    )
    # Oblique creases break up the large plane of the knuckles.
    for j in range(4):
        dx = x - 17.12 + 2.35 * j
        for i in range(5):
            stripe = (
                z
                - 99.8
                - 0.16 * i
                - 0.31 * np.sin(x * 1.6 + j)
                - 0.06 * np.cos(8 * x + i)
            )
            amount -= (
                0.034
                * bell(stripe, 0.057)
                * bell(dx, 0.73)
                * np.maximum(0, -normals[:, 1])
            )
    amount += 0.002 * np.sin(15 * x + np.sin(4 * y)) * np.sin(16 * z + 5 * x)
    p += amount[:, None] * normals
    me.vertices.foreach_set("co", p.ravel())
    me.update()
    wash = me.color_attributes.new(name="Contact", type="FLOAT_COLOR", domain="POINT")
    oil = np.clip((99.4 - z) * 0.21, 0, 0.89) * (
        0.62 + 0.23 * np.sin(2.5 * x + y) + 0.15 * np.cos(z * 4 + y)
    )
    wash.data.foreach_set(
        "color",
        np.stack(
            [
                oil,
                np.clip(veins, 0, 1),
                np.clip(crease + bell(z - 99.5, 1.12), 0, 1),
                np.ones(len(x)),
            ],
            1,
        )
        .astype("f")
        .ravel(),
    )
    o.matrix_world = transform
    high(o, 1)
    # Convex nail with a slightly skewed free edge and recessed cuticle.
    pts = []
    for t in np.linspace(0, 1, 16):
        row = []
        for a in np.linspace(-1, 1, 17):
            z = 98.86 - 1.79 * t - 0.22 * a * a * (1 - 2 * t)
            q = V((18.94 + 0.08 * t, -28.42, z))
            w = 0.78 * (0.95 + 0.09 * sin(pi * t))
            n = V((0.86, -0.51, 0))
            q += (
                n * (1.207 - 0.31 * a * a - 0.253 * (2 * t - 1) ** 2)
                + V((0.51, 0.86, 0)) * w * a
            )
            row.append(q)
        pts.append(row)
    u = grid("Thumbnail", np.array(pts), nail, True)
    high(u, 1, 0.065)
    u.matrix_world = transform
