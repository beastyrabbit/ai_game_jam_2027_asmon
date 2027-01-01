"""High density clay volumes, folds, webbing, formed brows and directional skin colour."""

import numpy as np
import bpy
import stance as st, folk, workshop as w, hide02 as hide
from workshop import X, Z, A, unit, parts
import delivery

grip = A([69.0, 48.0, 70.0])


def hands(wrist, d, s):
    if s > 0:
        c = grip
        st.mass(c + [-4, 4, -0.6], [7.2, 5.4, 9.42], 0.84)
        for i in range(3):
            z = (1 - i) * 5.61 - 0.4

            def offset(x, y, dz=0):
                return c + [x, y, z + dz]

            st.arc(
                [
                    (*offset(-4, 5), 3.7),
                    (*offset(2, 5.7), 3.19),
                    (*offset(5.77, 3.8), 2.88),
                    (*offset(6, 0.3), 2.55),
                    (*offset(4.5, -3.3), 2.49),
                    (*offset(1.7, -5.7, 0.26), 2.61),
                ],
                Z,
            )
            st.mass(offset(5.67, 2.1), [3.24, 2.98, 2.83])
            st.mass(offset(1.4, -5.49, 0.18), [3.05, 2.8, 2.84])
        st.arc(
            [
                (*(c + [-6, 4, 0]), 4.1),
                (*(c + [-7, -1, 5]), 3.89),
                (*(c + [-4, -5.8, 7.8]), 3.05),
                (*(c + [0, -7.76, 6]), 2.52),
            ],
            Z,
        )
        st.mass(c + [0.58, -7.36, 6.32], [3.22, 2.68, 2.88])
        return
    c = wrist + [7, 1, -5.3]
    st.mass(c, [6.81, 10.46, 7.4], 0.83)
    for i in [-1, 0, 1]:
        a = c + [2, 5.3 * i, -1]
        b = a + [4, i * 2.52, -5.82]
        q = b + [2.42, i * 2.98, -5.6 + i * i * 1.28]
        tip = q + [-1.45, i * 1.86, -4.24]
        st.arc([(*a, 3.04), (*b, 2.7), (*q, 2.13), (*tip, 2.38)])
        st.mass(b, [3.17, 2.95, 3.48])
        st.mass(tip, [2.93, 3.67, 3.25], 0.89)
        if i:
            st.arc(
                [
                    (*(c + [3, i * 2.86, -2]), 2.3, 4.41),
                    (*(b + [0, -i * 3.84, 0]), 1.61, 4.62),
                    (*(q + [-0.42, -i * 5.48, 0.29]), 1.2, 5.4),
                ]
            )
    st.arc(
        [
            (*(c + [0, 5, 0]), 4.22),
            (*(c + [3, 10, -1]), 3.56),
            (*(c + [6, 12.52, -4]), 2.98),
            (*(c + [7, 12.76, -7]), 2.53),
        ]
    )
    st.mass(c + [6.6, 12.86, -7], [3.47, 3.19, 3.28])


def face():
    folk.face()
    skin = []
    for k, m, p, fs, uv, colors in parts:
        if k == "throat" or m != "Skin" or len(p) == 24 or k.startswith("lid"):
            continue
        x, y, z = p.T.copy()
        p[:] = (p - [20.5, 0, 124]) * [1.105, 1.127, 0.944] + [31, 1, 117]
        # Shift the outer socket corners and carry the malar ridge around the cheek.
        p[:, 1] += (
            0.76
            * np.sign(y)
            * np.exp(-(((abs(y) - 10) / 5) ** 2) - ((z - 125) / 4.3) ** 2)
        )
        p[:, 2] -= (
            1.08
            * np.exp(
                -(((p[:, 2] - 112) / 3.62) ** 2) - ((abs(p[:, 1] - 1) - 11) / 5) ** 2
            )
            * np.clip((p[:, 0] - 34) / 9, 0, 1)
        )
        skin.append((k, m, p, fs, uv, colors))
    parts[:] = skin
    for s in (-1, 1):

        def row(data):
            st.arc([(x, 1 + y * s, z, r) for x, y, z, r in data], Z)

        row(
            [
                (52, 3.8, 119, 0.81),
                (51.4, 8.4, 120.4, 2.37),
                (48, 13.2, 122.25, 3.25),
                (43, 17.4, 122.72, 3.6),
                (34, 21, 121.6, 1.66),
                (23, 19.5, 119, 0.81),
            ]
        )
        row(
            [
                (49, 6.1, 117.7, 0.77),
                (50, 10, 115.33, 1.05),
                (48.82, 14.4, 115.76, 1.26),
                (43.48, 18.64, 117.73, 1.11),
                (37, 21, 119, 0.49),
            ]
        )
        st.mass([49.1, 1 + s * 4.65, 116.64], [3.6, 3.51, 2.21])
    return st.cast("Head02", voxel=0.198, smooth=6)


def lip(t):
    return (
        112.47
        - 4.1 * t * t
        - 0.92 * np.exp(-(((abs(t) - 0.7) / 0.34) ** 2))
        + 0.073 * np.sin(10 * t + 0.48)
    )


def features(head):
    for s in (-1, 1):
        center = A([48.17, 1 + 12.43 * s, 118.12])
        w.oval("head", "Fold", center - X * 0.76, [3.12, 3.98, 3.23], 15, 8, 0.35)
        w.oval("head", "Eye", center, [3.05, 3.31, 2.87], 18, 9)
        w.oval(
            "head",
            "Eye",
            center + [2.61, 0.62 * s, -0.08],
            [0.52, 1.92, 1.64],
            14,
            7,
            tint=(0.113, 0.049, 0.016),
        )
        w.oval(
            "head",
            "Eye",
            center + [2.92, 0.62 * s, -0.08],
            [0.4, 1.56, 1.27],
            14,
            6,
            tint=(0.004, 0.003, 0.001),
        )
        w.oval(
            "head", "Fold", [52.51, 1 + s * 4.9, 116.93], [0.39, 0.68, 0.41], 9, 5, 0.34
        )
    line = []
    for t in np.linspace(-1, 1, 39):
        y = 1 + 15.2 * t
        z = lip(t)
        hit, pt, _, _ = head.ray_cast((66, y, z), (-1, 0, 0))
        assert hit
        line.append((pt.x - 0.07, y, z, 0.29 * max(0.29, 1 - 0.75 * t * t)))
    w.sweep("head", "Fold", line, 6, guide=Z, shade=0.15)


def finish_skin(obj, out, budget, head):
    data = obj.data

    def coords(prop):
        p = np.empty((len(data.vertices), 3), "f")
        data.vertices.foreach_get(prop, p.ravel())
        return p

    p = coords("co")
    n = coords("normal")
    x, y, z = p.T
    # Raised irregular glands and larger warts on brows, outer arms and the folded knees.
    mask = (
        np.clip((z - 118) / 6, 0, 1)
        if head
        else np.clip((abs(y) - 24) / 11, 0, 1) * np.clip((z - 31) / 16, 0, 1)
    )

    def nodules(scale, seed):
        q = p / scale
        q += 0.063 * np.sin(q[:, [2, 0, 1]] * 2.48 + 0.85)
        rnd = np.random.default_rng(seed)
        xy = rnd.uniform(0.07, 0.93, (17, 17, 17, 3)).astype("f")
        idx = q.astype("f")
        offset = np.floor(idx).astype(int)
        nearest = xy[tuple((offset % 17).T)]
        dist = ((idx - offset - nearest) ** 2).sum(1)
        return np.maximum(0, 1 - dist * 5.2) ** 2

    bulb = nodules(4.78, 87)
    wart = nodules(2.63, 428)
    relief = mask * (bulb * 0.94 + wart * 0.51)
    if head:
        t = (y - 1) / 15.2
        relief -= (
            0.55
            * np.exp(-(((z - lip(t)) / 0.396) ** 2))
            * np.clip((x - 40) * 0.16, 0, 1)
            * np.clip((1 - abs(t)) / 0.23, 0, 1)
        )
    if not head:
        # Loose bands of skin wrap around the elbow and patella.
        for center, axis, span in [
            ([5, -44, 99], [0.86, 0.1, -0.5], 13),
            ([33, 37, 93], [0.77, 0.16, -0.71], 14),
            ([15, -26, 41], [0.38, 0, 1], 14),
            ([5, 26, 41], [0.31, 0, 1], 14),
        ]:
            v = p - center
            d = v @ unit(A(axis)) + 0.35 * np.sin(y * 0.71) + 0.31 * np.cos(x * 0.94)
            crease = np.exp(-((np.sin(d * 1.17) / 0.46) ** 2))
            relief += np.exp(
                -((np.linalg.norm(v, axis=1) / span) ** 6) - (d / 8) ** 2
            ) * (0.29 - 0.89 * crease)
    p += n * relief[:, None]
    if not head:
        # Keep the trunk beneath the fitted brigandine. Preserve the exposed arm contour.
        blend = np.clip((30 - abs(y)) * 0.18, 0, 1) * np.clip((z - 76) * 0.1, 0, 1)
        p[:, 0] -= np.maximum(0, p[:, 0] + 4) * 0.26 * blend
        p[:, 2] -= np.maximum(0, p[:, 2] - 123) * 0.31 * blend
        p[:, 1] *= 1 - 0.12 * blend
        back = (
            np.clip((6 - x) * 0.12, 0, 1)
            * np.clip((z - 77) * 0.10, 0, 1)
            * np.clip((35 - abs(y)) * 0.17, 0, 1)
        )
        p[:, 0] += np.maximum(0, -p[:, 0] + 4) * 0.35 * back
        p[:, 1] *= 1 - 0.17 * back
        # Narrow the concealed hip core beneath the leather skirt.
        skirt = (
            np.clip((76 - z) * 0.11, 0, 1)
            * np.clip((z - 47) * 0.143, 0, 1)
            * np.clip((-x + 12) * 0.083, 0, 1)
            * np.clip((36 - abs(y)) * 0.14, 0, 1)
        )
        p[:, 0] += np.maximum(0, -p[:, 0] - 11) * 0.4 * skirt
        # Keep the covered shins and hip folds within the greaves.
        for s in (-1, 1):
            ankle = A([-4 if s < 0 else -17, s * 33, 13])
            knee = A([15 if s < 0 else 5, s * 26, 41])
            hip = A([-10, s * 18.5, 64])
            for a, b, radius, m in [
                (ankle, knee, 8.35, np.clip((38 - z) / 9, 0, 1)),
                (
                    knee,
                    hip,
                    12.21,
                    np.clip((z - 46) / 8, 0, 1)
                    * np.clip((72 - z) / 6, 0, 1)
                    * np.clip((31 - x) / 10, 0, 1),
                ),
            ]:
                axis = b - a
                closest = (
                    a + np.clip((p - a) @ axis / (axis @ axis), 0, 1)[:, None] * axis
                )
                delta = p - closest
                m = m * np.clip(s * y * 0.28, 0, 1)
                p -= (
                    unit(delta)
                    * (np.maximum(0, np.linalg.norm(delta, axis=1) - radius) * m)[
                        :, None
                    ]
                )
        # Follow the inset rear edge of each thigh plate.
        hem = (
            np.clip((z - 44) / 8, 0, 1)
            * np.clip((73 - z) / 7, 0, 1)
            * np.clip((25 - x) / 12, 0, 1)
        )
        p[:, 0] += np.maximum(0, -p[:, 0] + 0.5) * 0.62 * hem
        p[:, 1] -= np.sign(y) * np.maximum(0, abs(y) - 17) * 0.41 * hem
    data.vertices.foreach_set("co", p.astype("f").ravel())
    data.update()
    bpy.context.view_layer.objects.active = obj
    mod = obj.modifiers.new("Round glands", "SMOOTH")
    mod.factor = 0.62
    mod.iterations = 2
    bpy.ops.object.modifier_apply(modifier=mod.name)
    delivery.decimate(obj, budget)
    data = obj.data
    data.materials.clear()
    data.materials.append(hide.finish("Skin", out))
    p = coords("co")
    norm = coords("normal")
    x, y, z = p.T
    # Curvature controls the damp recesses, keeping the broad planes dry.
    edges = np.empty((len(data.edges), 2), "i")
    data.edges.foreach_get("vertices", edges.ravel())
    i, j = np.vstack([edges, edges[:, ::-1]]).T
    bend = np.sum(unit(p[j] - p[i]) * norm[i], axis=1)
    concave = np.bincount(i, bend, minlength=len(p)) / np.maximum(
        np.bincount(i, minlength=len(p)), 1
    )
    crease = np.clip(concave * 4.4, 0, 1)
    patch = np.sin(0.93 * x + 1.91 * np.cos(0.66 * y) + 0.78 * z) * np.cos(
        1.21 * y - 0.23 * z
    )
    mottled = (
        0.87
        + 0.127 * patch
        + 0.105 * np.cos(0.34 * y + 0.34 * z + 0.83 * np.sin(x * 0.31))
        + 0.105 * np.sin(x * 2.18 + y * 1.64)
    )
    light = (
        np.clip((118 - z) * 0.073 + 0.25, 0, 1)
        if head
        else np.clip((norm[:, 0] + 0.5) * 0.49 + (92 - z) * 0.007, 0, 1)
    )
    tint = (
        A([0.204, 0.082, 0.046])
        + (A([0.407, 0.184, 0.078]) - A([0.204, 0.082, 0.046])) * light[:, None]
    )
    mask = np.ones((len(p), 4), "f")
    mask[:, :3] = np.clip(tint * (mottled * (1 - 0.64 * crease))[:, None], 0, 1)
    mask[:, 3] = 1 - 0.58 * crease
    data.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", mask.ravel())
    data.calc_loop_triangles()
    faces = np.array([f.vertices[:] for f in data.polygons])
    # Choose the least distorted planar chart per triangle and preserve physical density.
    axis = np.argmax(abs(norm[faces].mean(1)), axis=1)
    if head:
        axis[np.abs(norm[faces].mean(1)[:, 0]) > 0.43] = 0
    uv = np.take_along_axis(p[faces], ((axis[:, None, None] + [1, 2]) % 3), 2) / 39
    data.uv_layers.new(name="Stock").data.foreach_set("uv", uv.astype("f").ravel())
    if not head:
        # Leather under-suit at the top of each boot and under the tassets.
        data.materials.append(hide.finish("Hide", out))
        cx, cy, cz = p[faces].mean(1).T
        cloth = (cz < 26) | ((cz > 53) & (cz < 75) & (cx < 30))
        data.polygons.foreach_set("material_index", cloth.astype("i"))
        mask[(z < 29) | ((z > 51) & (z < 77) & (x < 31)), :3] *= [0.285, 0.31, 0.36]
        data.color_attributes["Wear"].data.foreach_set("color", mask.ravel())
    data.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    data.update()
