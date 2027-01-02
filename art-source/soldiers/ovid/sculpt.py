"""An aged hand holding the twin chains. Local modelling in the workshop pose."""

import bpy, numpy as np
from math import sin, cos, tau
from study import apply, high


def hand(transform, mat):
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
        x = 17.16 - j * 2.241
        z = 99.45 + [0.34, -0.07, 0.45, 1.48][j]
        y = -30.66 + [0.45, -0.08, -0.05, 0.34][j]
        w = [0.973, 1.077, 0.952, 0.8][j]
        oval((x - 0.48, y - 0.12, z + 0.83), (w * 1.13, 1.116, 1.81))
        # Taper before each joint, with the fingertip folded back into the palm.
        off = [0.22, -0.04, -0.22, -0.38][j]
        volume(
            [
                (x + off, y + 1.3, z - 5.013, 0.27 * w, 0.32 * w),
                (x + off, y + 0.96, z - 4.64, 0.79 * w, 0.87 * w),
                (x + off, y + 0.45, z - 4.12, 0.954 * w, 0.98 * w),
                (x + off * 0.84, y + 0.23, z - 3.46, 1.034 * w, 1.04 * w),
                (x + off * 0.65, y + 0.09, z - 2.55, 0.916 * w, 0.934 * w),
                (x + off * 0.45, y, z - 1, w * 0.956, 1.02 * w),
                (x, y, z + 0.59, w * 1.02, 1.14 * w),
            ]
        )
        oval((x + off, y + 1.93, z - 4.19), (w * 0.916, 1.72, 0.983 * w))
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
    o.data.remesh_voxel_size = 0.072
    bpy.ops.object.voxel_remesh()
    smooth = o.modifiers.new("Fascia", "SMOOTH")
    smooth.factor = 0.78
    smooth.iterations = 34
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
        dx = x - ((16.96 - 2.241 * j) * (1 - t) + (12.36 - 1.52 * j) * t)
        ridge += (0.092 * bell(dx, 0.35) + 0.085 * bell(dx, 0.85)) * bell(
            z - 102.82, 3.07
        )
        dz = (
            z - 95.88 - [0.34, -0.07, 0.45, 1.48][j] + 0.104 * np.sin(x * 3.1 + 1.2 * j)
        )
        crease += (
            bell(dz, 0.062)
            + 0.6 * bell(dz - 0.27, 0.072)
            + 0.38 * bell(dz + 0.24, 0.055)
        ) * bell(x - 17.16 + j * 2.241, 0.84)
    for u, v in [(11.9, -0.185), (15.4, -0.54), (9.6, 0.02)]:
        dx = (
            x
            - u
            - (z - 100) * v
            - 0.22 * np.sin(z * 1.31 + u)
            - 0.12 * np.sin(z * 2.32 + v)
        )
        veins += bell(dx, 0.155) * bell(z - 103.8, 3.43)
    amount = (ridge + 0.068 * veins - 0.041 * crease) * np.clip(-normals[:, 1], 0, 1)
    amount -= (
        0.042 * bell(z - 99.35 + 0.32 * np.sin(3 * y), 0.061) * bell(x - 19.43, 0.88)
    )
    # Oblique creases break up the large plane of the knuckles.
    for j in range(4):
        dx = x - 16.96 + 2.241 * j
        for i in range(5):
            stripe = (
                z
                - 99.8
                - 0.16 * i
                - 0.17 * np.sin(x * 1.6 + j)
                - 0.038 * np.cos(6 * x + i)
            )
            amount -= (
                0.019
                * bell(stripe, 0.061)
                * bell(dx, 0.73)
                * np.maximum(0, -normals[:, 1])
            )
    amount += 0.002 * np.sin(15 * x + np.sin(4 * y)) * np.sin(16 * z + 5 * x)
    # The nail bed, cuticle and side folds are one manifold with the thumb.
    depth = (x - 19.0) * 0.86 - (y + 28.42) * 0.51
    u = ((x - 19.0) * 0.51 + (y + 28.42) * 0.86 - 0.055 * (z - 98)) / 0.73
    v = (z - 97.926 + 0.074 * u) / 0.82
    radius = (abs(u) ** 3.0 + abs(v) ** 3.0) ** (1 / 3)
    front = np.clip((depth - 0.42) * 3, 0, 1)
    nail = np.clip((1.01 - radius) * 15, 0, 1) * front
    groove = bell(radius - 1.026, 0.061) * front
    rim = bell(radius - 1.133, 0.118) * front
    edge = nail * np.clip((-v - 0.79) * 8, 0, 1)
    amount += 0.043 * rim - 0.061 * groove - 0.032 * nail + 0.044 * edge
    p += amount[:, None] * normals
    p[:, 0] += 0.86 * nail * (1.106 - 0.225 * u**2 - 0.138 * v**2 - depth) * 0.61
    p[:, 1] -= 0.51 * nail * (1.106 - 0.225 * u**2 - 0.138 * v**2 - depth) * 0.61
    palm = np.clip((y + 30.2) * 0.54, 0, 1) * np.maximum(0, normals[:, 1])
    nail_attr = me.color_attributes.new(
        name="NailBed", type="FLOAT_COLOR", domain="POINT"
    )
    nail_attr.data.foreach_set(
        "color", np.stack([nail, edge, palm, groove], 1).astype("f").ravel()
    )
    me.vertices.foreach_set("co", p.ravel())
    me.update()
    wash = me.color_attributes.new(name="Contact", type="FLOAT_COLOR", domain="POINT")
    oil = np.clip((99.4 - z) * 0.21, 0, 0.89) * (
        0.62 + 0.23 * np.sin(2.5 * x + y) + 0.15 * np.cos(z * 4 + y)
    )
    oil = np.clip(
        0.54 * oil
        + 0.37 * groove
        + 0.54 * crease
        + 0.2 * bell(z - 96.9, 0.26) * bell(y + 28, 1.3),
        0,
        1,
    ) * (1 - nail)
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
