"""Newly hatched anatomy in the adult rest coordinates. All lengths are in cm."""

import numpy as np
from carapace02 import bk, mk, delivery
import runner


def build(name, lod, materials):
    pieces = []
    paint = {}
    bones = runner.skeleton()
    milk = [0.94, 0.671, 0.35]

    yolk = [0.95, 0.253, 0.023]

    def add(c, bone, color):
        p = c.P
        x, y, z = p.transpose(2, 0, 1)
        rgb = np.array(color) * np.ones_like(p)
        if c.name == "head":
            w = np.clip((z - 42) / 35, 0, 1)
            rgb[:] = (
                np.array([0.56, 0.237, 0.066])
                + (np.array([0.98, 0.67, 0.308]) - [0.56, 0.237, 0.066]) * w[..., None]
            )
            freckles = (
                np.maximum(
                    0, np.cos(0.32 * x + 0.045 * y) * np.cos(0.43 * y - 0.172 * z)
                )
                ** 4
            )
            rgb *= 1 - 0.56 * freckles[..., None]
            rgb *= (
                0.39
                + 0.61 * (0.5 + 0.5 * np.cos(0.36 * x + 0.188 * y + 0.15 * z)) ** 0.35
            )[..., None]
        if c.name == "leg":
            phase = np.linspace(0, 1, len(x))[:, None]
            joint = np.exp(-(((phase - 0.4375) / 0.09) ** 2)) + 0.55 * np.exp(
                -(((phase - 0.81) / 0.10) ** 2)
            )
            band = 0.72 + 0.27 * np.cos(phase * 27 + 0.24 * np.sin(y * 0.42))
            rgb[:] = 0.76 * band[..., None] * np.array([0.54, 0.305, 0.132]) + joint[
                ..., None
            ] * [0.74, 0.22, 0.004]
        if c.name in ("skin", "yolk"):
            u = (x + 42) / 49
            v = (z - 66) / 32
            w = np.clip(1 - abs(y) / 54, 0, 1)
            q = np.hypot(u + 0.12, v - 0.11)
            larva = np.exp(-(((q - 0.54) / 0.225) ** 2)) * np.clip(
                0.6 + 0.96 * (v - u), 0, 1
            )
            head = np.exp(-((u + 0.58) ** 2 + (v + 0.15) ** 2) / 0.115)
            amber = np.exp(-((u - 0.04) ** 2 + (v - 0.01) ** 2) / 0.17)
            rgb[:] = np.array([0.61, 0.156, 0.016]) + amber[..., None] * [
                0.51,
                0.49,
                0.092,
            ]
            rgb *= 1 - 0.88 * np.maximum(head, larva)[..., None]
            stripe = np.sin(0.132 * x + 0.058 * z + np.sin(0.12 * y)) ** 12
            rgb *= 1 - 0.34 * stripe[..., None]
            rgb *= 1 - 0.37 * w[..., None]
            vein = (
                np.cos(0.152 * x + 0.077 * z + 0.93 * np.sin(0.22 * y + 0.12 * x)) ** 12
            )
            rgb *= 1 - 0.56 * vein[..., None]
            if c.name == "yolk":
                rgb *= 0.75
        if c.name == "film":
            vein = np.cos(0.19 * x + 0.12 * y + 0.42 * np.sin(0.36 * z)) ** 12
            rgb *= (
                0.86
                - 0.65 * vein[..., None]
                + 0.14 * np.cos(0.36 * y - 0.127 * z)[..., None]
            )
        rgb *= np.clip(0.6 + z[..., None] / 94, 0.55, 1.08)
        for v, rgb1 in zip(p.reshape(-1, 3), rgb.reshape(-1, 3)):
            paint[tuple(v.astype("f"))] = rgb1
        pieces.append(mk.Piece(c, p, {bone: np.ones(p.shape[:2])}))

    def oval(k, bone, center, r, ab, color, slot=0):
        axes = np.asarray(r)
        if axes.ndim == 1:
            axes = np.diag(r)
        add(mk.ellipsoid(k, center, axes, *ab, slot), bone, color)

    def strand(k, bone, points, r, ab, color, slot=0):
        c = mk.tube(k, points, r, *ab, slot, close=(False, False))
        c.P[0] = points[0]
        c.P[-1] = points[-1]
        add(c, bone, color)

    # Shoulder mantle sinks into a wide yielding abdomen, with a luminous dorsal yolk.
    mantle = mk.tube(
        "skin",
        [
            (-104, 0, 68),
            (-72, 0, 62),
            (-43, 0, 64),
            (-12, 0, 64),
            (17, 0, 60),
            (34, 0, 58),
            (51, 0, 59),
            (68, 0, 59),
        ],
        [(0, 0), (38, 34), (45, 37), (38, 32), (35, 26), (35, 24), (25, 16), (0, 0)],
        26,
        20,
        0,
        close=(False, False),
    )
    mantle.P[0] = [-104, 0, 68]
    mantle.P[-1] = [68, 0, 59]
    x, y, z = mantle.P.transpose(2, 0, 1)
    y *= 1 - 0.067 * np.cos(0.22 * x + 0.052 * z + 0.45 * np.sin(0.075 * y)) ** 8
    add(mantle, "body", milk)
    pieces[-1].weights = runner.body_weights(mantle.P)
    oval("yolk", "organ", [-18, 0, 87], [42, 26, 22], (10, 14), yolk, 1)
    strand(
        "head",
        "head",
        [
            (36, 0, 61),
            (52, 0, 63),
            (68, 0, 58),
            (90, 0, 48),
            (106, 0, 40),
            (120, 0, 32),
        ],
        [(0, 0), (26, 16), (27, 17), (19, 12), (12, 7), (0, 0)],
        (15, 16),
        milk,
    )
    strand(
        "ridge",
        "head",
        [(43, 0, 72), (58, 0, 78), (77, 0, 72), (96, 0, 57), (115, 0, 38)],
        [(0, 0), (7, 3), (6, 2.4), (4, 1.8), (0, 0)],
        (9, 6),
        [0.88, 0.674, 0.384],
    )
    oval("mouth", "jaw", [88, 0, 37], [25, 13, 6], (8, 10), [0.245, 0.073, 0.018])
    for side, s in [("l", 1), ("r", -1)]:
        lid = "lid_" + side
        eye, tip = bones[lid][:2]
        axis = (tip - eye) / np.linalg.norm(tip - eye)
        normal = np.cross([0, 0, s], axis)
        normal /= np.linalg.norm(normal)
        top = np.cross(axis, normal) * s
        oval(
            "eye",
            "head",
            eye,
            [axis * 9.1, normal * 6.7, top * 6.5],
            (10, 14),
            [0.47, 0.426, 0.31],
        )
        u, v = np.meshgrid(
            np.linspace(-1.48, 1.48, 10), np.linspace(0.16, 3.6, 8), indexing="ij"
        )
        hood = (
            eye
            + 9.8 * np.sin(u)[..., None] * axis
            + 7.64
            * np.cos(u)[..., None]
            * (np.cos(v)[..., None] * normal + np.sin(v)[..., None] * top)
        )
        add(mk.Chart("hood", hood, 0, 1, flip=s == 1), lid, milk)
        strand(
            "milktooth",
            "tusk_" + side,
            [
                (91, 16 * s, 40),
                (104, 20 * s, 35),
                (110, 19 * s, 29),
                (116, 17 * s, 22),
                (121, 11 * s, 16),
            ],
            [0, 5, 3.8, 2.1, 0],
            (7, 8),
            [1, 0.789, 0.463],
        )
        strand(
            "feel",
            "fan_" + side,
            [
                (67, 13 * s, 64),
                (67, 22 * s, 76),
                (62, 36 * s, 81),
                (54, 50 * s, 80),
                (50, 56 * s, 77),
            ],
            [0, 2.7, 2.1, 1.4, 0],
            (9, 6),
            milk,
        )
        for t in range(3):
            strand(
                "comb",
                "fan_" + side,
                [
                    (64 - t * 3, (31 + 5 * t) * s, 80),
                    (69 - t * 3, (34 + 5 * t) * s, 81),
                    (78 - t * 5, (36 + 6 * t) * s, 78),
                ],
                [0, 1.4, 0],
                (4, 4),
                milk,
            )
        # Loose, torn wing membranes with raised folds and strings of resin.
        u, v = np.meshgrid(np.linspace(0, 1, 16), np.linspace(0, 1, 8), indexing="ij")
        rag = np.sin(23 * u + 1.6 * s) + 0.58 * np.cos(45 * u + s)
        veil = np.stack(
            [
                9 - 90 * u + v**4 * rag * 5,
                s * (10 + v * (22 + 4 * np.sin(u * 4)) + 0.97 * np.sin(21 * u + 5 * v)),
                93
                + 14 * np.sin(u * 2.7)
                + 14 * u
                - v**2 * (10 + rag * 6)
                + 1.85 * np.sin(22 * u + 5 * v),
            ],
            -1,
        )
        veil[:, :, 2] -= 16 * (1 - v) ** 3 + 3 * u
        add(mk.Chart("film", veil, 0, 1, flip=s == 1), "vane_" + side, [1, 0.806, 0.49])
        for j in [] if lod else [3, 7, 11, 14]:
            a = veil[j, -1]
            b = veil[j - 2, -1]
            strand(
                "silk",
                "vane_" + side,
                [a, (a + b) * 0.5 - [0, 0, 9 + j * 0.45], b],
                [0.22, 0.47, 0.23],
                (6, 4),
                [0.98, 0.58, 0.21],
            )
        for leg, l in runner.LEGS.items():

            def key(t):
                return leg + "_" + t + "_" + side

            hip, knee, ankle = [l[k] * [1, s, 1] for k in ("hip", "knee", "ankle")]
            toe = l["toe"] * [1, s, 1]
            toe /= np.linalg.norm(toe)
            outer = np.cross([0, 0, s], toe)
            base = ankle.copy()
            base[2] = 8.6
            path = [
                hip - 0.27 * (knee - hip),
                hip,
                hip + 0.48 * (knee - hip),
                hip + 0.86 * (knee - hip),
                knee,
                knee + 0.16 * (ankle - knee),
                knee + 0.64 * (ankle - knee),
                ankle,
                base + toe * 7,
                base + toe * 17 - [0, 0, 4],
            ]
            limb = mk.tube(
                "leg",
                path,
                [0.1, 8.3, 6.4, 5.3, 7.1, 5.43, 4.27, 5.88, 5.8, 0.12],
                19,
                8,
                0,
                up=(1, 0, 0.29),
                close=(False, False),
                ridge=lambda a: 0.098 * np.cos(3 * a),
            )
            limb.P[0] = path[0]
            limb.P[-1] = path[-1]
            add(limb, key("femur"), milk)
            t = np.linspace(0, 9, len(limb.P))[:, None] * np.ones(limb.P.shape[:2])
            femur = np.clip(4.5 - t, 0, 1)
            foot = np.clip(t - 6.5, 0, 1)
            pieces[-1].weights = {
                key("femur"): femur,
                key("tibia"): 1 - femur - foot,
                key("foot"): foot,
            }
            for index in range(3):
                center = (
                    base
                    + toe * (19 if index == 1 else 15)
                    + outer * ((1 - index) * 4.35)
                )
                center[2] = 3.72
                oval(
                    "digit",
                    key("toe" + str(index)),
                    center,
                    [toe * 9.4 - [0, 0, 1.7], outer * 2.35, [0, 0, 3.3]],
                    (5, 6),
                    milk,
                )
    ob = bk.to_object(name, pieces, materials, angle=95)
    data = ob.data
    cols = np.ones((len(data.vertices), 4), "f")
    for v in data.vertices:
        cols[v.index, :3] = paint[tuple(v.co)]
        x, y, z = v.co
        cols[v.index, 3] = (
            0.16
            + 0.48
            * (0.5 + 0.5 * np.sin(0.135 * x + 0.076 * z + 0.18 * y + np.sin(0.25 * z)))
            ** 2
        )
    data.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", np.clip(cols, 0, 1).ravel())
    data.uv_layers[0].name = "Stock"
    data.update()
    delivery.decimate(ob, [4340, 1330][lod])
    delivery.limit_weights(ob)
    for vert in data.vertices:
        vert.co.z = max(0.26, vert.co.z - (0.91 if lod and vert.co.z < 4 else 0))
    data.validate()
    data.set_sharp_from_angle(angle=1.63)
    data.update()
    return ob
