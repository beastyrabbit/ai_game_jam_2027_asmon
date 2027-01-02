"""Newly hatched anatomy in the adult rest coordinates. All lengths are in cm."""

import numpy as np
from carapace02 import bk, mk, delivery
import runner
from math import pi


def build(name, lod, materials):
    pieces = []
    paint = {}
    bones = runner.skeleton()
    milk = [0.94, 0.671, 0.35]
    apricot = [0.88, 0.337, 0.064]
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
        if c.name in ["pad", "shin", "thigh"]:
            w = np.linspace(0, 1, len(x))[:, None]
            rgb[:] = (
                np.array([0.6, 0.176, 0.016])
                + np.array([0.33, 0.401, 0.276]) * np.sin(w * pi)[..., None] ** 1.25
            )
        if c.name == "eye":
            rgb *= np.clip((z[..., None] - 33) / 17, 0.18, 1.42)
        if c.name == "skin":
            edge = np.linspace(0, 1, len(x))[:, None]
            rgb[:] = (
                np.array([0.68, 0.22, 0.022])
                + np.array([0.31, 0.38, 0.29]) * np.sin(edge * pi)[..., None]
            )
            rgb *= 1 - 0.15 * np.sin(0.18 * x + 0.09 * z)[..., None] ** 8
        if c.name == "film":
            rgb *= 0.72 + 0.28 * np.cos(0.36 * y - 0.127 * z)[..., None]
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
            (-98, 0, 61),
            (-72, 0, 62),
            (-43, 0, 64),
            (-12, 0, 64),
            (17, 0, 60),
            (34, 0, 58),
            (51, 0, 59),
            (68, 0, 59),
        ],
        [(0, 0), (35, 31), (42, 35), (44, 34), (41, 28), (39, 25), (31, 22), (0, 0)],
        26,
        20,
        0,
        close=(False, False),
    )
    mantle.P[0] = [-98, 0, 61]
    mantle.P[-1] = [68, 0, 59]
    add(mantle, "body", milk)
    pieces[-1].weights = runner.body_weights(mantle.P)
    oval("yolk", "organ", [-18, 0, 87], [42, 26, 22], (10, 14), yolk, 1)
    oval("head", "head", [78, 0, 58], [35, 33, 33], (16, 20), milk)
    oval("mouth", "jaw", [87, 0, 34], [23, 19, 10], (8, 10), [0.245, 0.073, 0.018])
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
            [axis * 16.1, normal * 15.3, top * 15.3],
            (10, 14),
            [0.027, 0.009, 0.003],
        )
        u, v = np.meshgrid(
            np.linspace(-1.48, 1.48, 10), np.linspace(0.89, 3.8, 8), indexing="ij"
        )
        hood = (
            eye
            + 16.9 * np.sin(u)[..., None] * axis
            + 16.2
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
                (112, 15 * s, 24),
                (110, 13 * s, 22),
            ],
            [0, 6.6, 4.7, 2.7, 0],
            (7, 8),
            [1, 0.789, 0.463],
        )
        strand(
            "feel",
            "fan_" + side,
            [
                (63, 14 * s, 77),
                (64, 22 * s, 90),
                (63, 29 * s, 99),
                (68, 36 * s, 103),
                (74, 39 * s, 102),
            ],
            [0, 4.8, 3, 2.1, 0],
            (8, 7),
            milk,
        )
        oval("bud", "fan_" + side, [72, 38 * s, 102], [5.3, 4.6, 5], (6, 8), yolk, 1)
        oval(
            "sheath",
            "vane_" + side,
            [-24, 21 * s, 98],
            [[-32, 0, 7], [0, 11 * s, 2], [2, 0, 12]],
            (10, 12),
            milk,
        )
        # A scalloped piece of the egg veil on the back of each developing wing.
        u, v = np.meshgrid(
            np.linspace(-1.16, 1.21, 12), np.linspace(-0.9, 1.35, 7), indexing="ij"
        )
        a = 1.3 * u + 0.19 * s
        r = 1.05 + 0.037 * np.sin(7 * a + 4 * v + s)
        fringe = np.clip((v - 0.59) / 0.76, 0, 1)
        veil = np.stack(
            [
                -24 - 33 * np.sin(u),
                s * (21 + 12 * r * np.cos(u) * np.sin(v) + fringe * 3),
                98
                + 7 * np.sin(u)
                + 13 * r * np.cos(u) * np.cos(v)
                - fringe * (6 + 4 * np.sin(11 * a)),
            ],
            -1,
        )
        add(
            mk.Chart("film", veil, 0, 1, flip=s == 1), "vane_" + side, [1, 0.846, 0.596]
        )
        for leg, l in runner.LEGS.items():

            def key(t):
                return leg + "_" + t + "_" + side

            hip, knee, ankle = [l[k] * [1, s, 1] for k in ("hip", "knee", "ankle")]
            toe = l["toe"] * [1, s, 1]
            toe /= np.linalg.norm(toe)
            outer = np.cross([0, 0, s], toe)
            for k, bone, p, q, r in [
                ("thigh", "femur", hip, knee, 14.4),
                ("shin", "tibia", knee, ankle, 12.6),
            ]:
                d = q - p
                strand(
                    k,
                    key(bone),
                    [
                        p - 0.18 * d,
                        p + 0.13 * d,
                        p + 0.53 * d,
                        p + 0.9 * d,
                        q + 0.14 * d,
                    ],
                    [0, r * 0.77, r, r * 0.79, 0],
                    (8, 9),
                    milk,
                )
            oval("joint", key("tibia"), knee, [9.8, 9.8, 9.8], (6, 8), apricot, 1)
            base = ankle.copy()
            base[2] = 9.55
            oval(
                "pad",
                key("foot"),
                base + toe * 3,
                [toe * 14, outer * 10.5, [0, 0, 9]],
                (8, 10),
                apricot,
            )
            for index in range(3):
                center = (
                    base
                    + toe * (13 if index == 1 else 11)
                    + outer * ((1 - index) * 6.5)
                )
                center[2] = 4.6
                oval(
                    "digit",
                    key("toe" + str(index)),
                    center,
                    [toe * 7.5, outer * 3.6, [0, 0, 4.2]],
                    (5, 6),
                    milk,
                )
    ob = bk.to_object(name, pieces, materials, angle=95)
    data = ob.data
    cols = np.ones((len(data.vertices), 4), "f")
    for v in data.vertices:
        cols[v.index, :3] = paint[tuple(v.co)]
    data.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", np.clip(cols, 0, 1).ravel())
    data.uv_layers[0].name = "Stock"
    data.update()
    delivery.decimate(ob, [4340, 1330][lod])
    delivery.limit_weights(ob)
    for vert in data.vertices:
        vert.co.z = max(0.26, vert.co.z)
    data.set_sharp_from_angle(angle=1.63)
    data.update()
    return ob
