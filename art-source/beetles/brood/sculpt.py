"""Seidenmantis 03. X faces the player. All dimensions in centimetres."""

import numpy as np
from meshkit import interp

bones = {}
panels = []
study = False
module = "Head"
ivory, horn, skin, amber, cornea, pupil, resin = range(7)


def norm(p):
    return p / np.maximum(np.linalg.norm(p, axis=-1, keepdims=True), 1e-8)


def wedge(p):
    q = p.copy()
    z = q[..., 2]
    q[..., 1] *= np.interp(z, [315, 400, 448, 496, 541], [0.69, 0.61, 0.66, 0.77, 0.78])
    q[..., 0] += np.interp(z, [315, 389, 439, 498, 541], [31, 22, 10, -10, -37])
    q[..., 2] = 454 + 1.13 * (z - 454)
    return q


def bone(name, parent, p):
    p = np.array(p, float)
    if (
        module == "Head"
        and name not in ("root", "skull")
        and not name.startswith(("antenna", "whip", "palp"))
    ):
        p = wedge(p)
    bones[name] = (p, parent)
    return name


def add(owner, mat, p, mask=None):
    if mask is None:
        mask = np.ones((*p.shape[:2], 4))
    if module == "Head" and owner == "skull" and mat in (ivory, horn, skin, cornea):
        # Socket clearance around the complete swept lid, including its buried return.
        for sign in (-1, 1):
            center = np.array([64, sign * 29, 427.0])
            d = p - center
            r = np.linalg.norm(d, axis=-1, keepdims=True)
            p = center + norm(d) * np.maximum(17.4, r)
    if module == "Head" and owner.startswith("inner"):
        p[..., 0] += 12 * np.clip((400 - p[..., 2]) / 10, 0, 1)
    if module == "Head" and owner.startswith("jaw"):
        p[..., 0] += 16 * np.clip((404 - p[..., 2]) / 23, 0, 1)
    if module == "Head" and not owner.startswith(("antenna", "whip", "palp")):
        p = wedge(p)
    if study and module == "Head" and owner == "skull":
        for sign in (-1, 1):
            c, _, axis = eye_fit(sign)
            d = p - c
            axial = (d @ axis)[..., None] * axis
            distance = np.linalg.norm(
                axial / 1.49 + (d - axial) / 0.61, axis=-1, keepdims=True
            )
            p = c + d * np.maximum(1, 11.65 / np.maximum(0.01, distance))
    panels.append(("Head" if module == "Eye" else module, owner, mat, p, mask))


def sweep(owner, mat, rows, normal=(1, 0, 0), n=18, m=16, flute=0.0, fold=0):
    # A transported frame avoids twisting the vanes around tight hooks.
    t = np.linspace(0, 1, n + 1)
    q = interp(rows, t)
    c = q[:, :3]
    v = norm(np.gradient(c, axis=0))
    side = norm(np.cross(v, normal))
    for j in range(len(side)):
        if np.linalg.norm(side[j]) < 0.01:
            side[j] = side[j - 1] if j else norm(np.cross(v[j], (0, 0, 1)))
        if j and side[j] @ side[j - 1] < 0:
            side[j] *= -1
    front = np.cross(side, v)
    theta = np.linspace(0, 2 * np.pi, m + 1)[None, :]
    u = t[:, None]
    a, b = np.cos(theta), np.sin(theta)
    profile = 1 + flute * (
        0.55 * np.cos(5 * theta + u * 1.7) + 0.33 * np.cos(9 * theta - u * 1.5)
    )
    profile += (
        fold * np.sin(16 * np.pi * u + 0.8 * np.sin(3 * theta)) * np.sin(np.pi * u)
    )
    r = np.maximum(q[:, 3:5], 0.022)
    width = a * profile * r[:, :1]
    depth = b * profile * r[:, 1:2]
    ridge = np.exp(-((a / 0.19) ** 2)) * np.maximum(0, b)
    if mat == ivory and module == "Head":
        depth *= 0.52
    if mat in (ivory, horn):
        depth += r[:, 1:2] * (
            0.245 * ridge
            + 0.17 * np.exp(-(((abs(a) - 0.76) / 0.065) ** 2)) * np.maximum(0, b)
        )
    p = (
        c[:, None]
        + width[..., None] * side[:, None]
        + depth[..., None] * front[:, None]
    )
    # R: local valley shadow, G: thin edge, B: worn keel, A: longitudinal growth.
    mask = np.empty((*p.shape[:2], 4))
    mask[..., 0] = np.clip(
        0.97
        - 0.33 * np.power(abs(a), 4)
        - 0.27 * np.exp(-(((abs(a) - 0.32) / 0.14) ** 2)) * np.maximum(b, 0)
        - 0.36 * np.exp(-u * 12),
        0.1,
        1,
    )
    mask[..., 1] = np.maximum(abs(a) ** 7, u**6)
    mask[..., 2] = ridge
    mask[..., 3] = u
    add(owner, mat, p, mask)
    return p


def oval(owner, mat, c, r, fold=0):
    x, y, z = c
    a, b, d = r
    u = np.linspace(0.001, np.pi - 0.001, 19)
    return sweep(
        owner,
        mat,
        [(x, y, z - d * np.cos(t), b * np.sin(t), a * np.sin(t)) for t in u],
        n=24,
        m=32,
        fold=fold,
    )


def spine(owner, mat, rows, n=22, m=22):
    return sweep(owner, mat, rows, n=n, m=m, flute=0.125)


def eye_fit(s):
    center = wedge(np.array([64.0, s * 29, 427.0])) + np.array([4.3, 1.8 * s, 0.75])
    normal = norm(np.array([1.0, 0.41 * s, -0.69]))
    across = norm(np.array([-0.10, s, 0.64]))
    return center, normal, norm(across - normal * (normal @ across))


def eyes(s, label):
    # The lids slide around the same sphere as the eye. Nested radii keep the surfaces apart.
    center = np.array([64, s * 29, 427.0])
    normal = norm(np.array([1.0, s * 0.48, -0.17]))
    across = norm(np.array([-0.48, s, 0.46]))
    across = norm(across - normal * (normal @ across))
    up = np.cross(normal, across) * s

    def patch(owner, mat, r, w, z, az=0, el=0, tilt=False):
        a, b = np.meshgrid(np.linspace(-w, w, 41), np.linspace(-z, z, 15))
        if tilt:
            b *= np.sqrt(np.maximum(0.001, 1 - (a / w) ** 2))
        a += az
        b += el
        p = center + 0.65 * r * (
            (np.cos(a) * np.cos(b))[..., None] * normal
            + (np.sin(a) * np.cos(b))[..., None] * across
            + np.sin(b)[..., None] * up
        )
        if s < 0:
            p = p[:, ::-1]
        add(owner, mat, p)

    # Generate the spherical eye outside the nonuniform head fit.
    global module
    module = "Eye"
    center = wedge(center)
    first = len(panels)
    if study:
        center, normal, across = eye_fit(s)
        up = np.cross(normal, across) * s
    oval("skull", pupil, center, (9.1, 9.1, 9.1))
    # A recessed dark limbus underneath the sliding upper and lower shields.
    patch("skull", pupil, 14.05, 1.42, 1.26)
    patch("skull", cornea, 14.18, 1.35, 0.96, tilt=True)
    patch("skull", amber, 14.3, 1.17 if study else 0.78, 0.20, tilt=True)
    patch("skull", pupil, 14.45, 0.048, 0.24, tilt=True)
    for sign, tag in [(1, "upper"), (-1, "lower")]:
        key = bone(tag + "_lid_" + label, "skull", center)
        lid_axes[key] = across * s
        patch(key, horn, 14.97 if sign > 0 else 14.76, 1.36, 0.59, el=sign * 0.746)
        patch(key, ivory, 15.10 if sign > 0 else 14.86, 1.34, 0.53, el=sign * 0.782)

    if study:
        # Stretch parallel to the hinge. This commutes with the blink rotation.
        for _, _, _, p, _ in panels[first:]:
            rel = p - center
            p[:] = center + 0.61 * rel + 0.88 * (rel @ across)[..., None] * across
    module = "Head"


lid_axes = {}


def face():
    bone("root", None, (0, 0, 0))
    bone("skull", "root", (-31, 0, 454))
    oval("skull", skin, (1, 0, 459), (55, 66, 50), 0.048)
    oval("skull", horn, (23, 0, 446), (41, 54, 41))
    # Rolled lips and a hollow funnel. The emitting organ is behind the outer lip.
    t = np.linspace(2 * np.pi, 0, 73)[None, :]
    u = np.linspace(0, 1, 39)[:, None]
    r = 1 - 0.91 * u
    f = np.sin(13 * np.pi * u + 0.33 * np.cos(t * 7))
    radius = r * (1 + 0.095 * f + 0.043 * np.cos(9 * t))
    x = 65 - 32 * u + 1.2 * f
    y = radius * np.cos(t) * 26 * (1 + 0.31 * np.sin(t))
    z = 377 + radius * np.sin(t) * 40 + 6 * u
    cavity = np.stack([x, y, z], -1)
    add("skull", skin, cavity)
    oval("skull", amber, (51, 0, 375), (8, 12, 22))
    for side in (-1, 1):
        for i in range(6):
            zz = 397 - i * 9
            half = (
                22 * np.sqrt(1 - ((zz - 377) / 40) ** 2) * (1 + 0.31 * (zz - 377) / 40)
            )
            spine(
                "skull",
                horn,
                [
                    (64, side * half, zz, 3, 3),
                    (61, side * half * 0.72, zz - 2, 2, 2),
                    (58, side * half * 0.54, zz - 4, 0.06, 0.06),
                ],
                9,
                12,
            )
        spine(
            "skull",
            cornea,
            [
                (76, side * 17, 400, 3, 3),
                (64, side * 22, 392, 4, 3),
                (62, side * 19, 358, 4, 4),
                (61, side * 3, 339, 0.08, 0.08),
            ],
            27,
            16,
        )
        spine(
            "skull",
            horn,
            [
                (42, side * 42, 427, 12, 10),
                (38, side * 38, 404, 16, 10),
                (47, side * 25, 369, 10, 7),
                (54, side * 4, 329, 0.07, 0.07),
            ],
            26,
            20,
        )
    # Central forehead blade and overlapping crown leaves.
    spine(
        "skull",
        ivory,
        [
            (91, 0, 387, 0.06, 0.12),
            (83, 0, 414, 10, 5),
            (77, 0, 439, 18, 11),
            (64, 0, 468, 26, 13),
            (44, 0, 489, 22, 11),
            (14, 0, 517, 0.2, 0.1),
        ],
        36,
        36,
    )
    for i in range(2):
        spine(
            "skull",
            ivory,
            [
                (97 - i * 8, 0, 411 + i * 24, 0.1, 0.1),
                (96 - i * 9, 0, 447 + i * 21, 10, 5),
                (77 - i * 14, 0, 469 + i * 22, 13, 6),
                (41 - i * 13, 0, 510 + i * 27, 0.1, 0.1),
            ],
            26,
            20,
        )
    for s, label in [(-1, "R"), (1, "L")]:

        def leaf(rows, mat=ivory):
            return spine(
                "skull", mat, [(x, s * y, z, w, h) for x, y, z, w, h in rows], 26, 26
            )

        for i in range(5):
            leaf(
                [
                    (51 - 12 * i, 25 + i * 5, 445 + i * 7, 3, 2),
                    (39 - i * 14, 46, 471 + i * 7, 22, 14),
                    (24 - i * 17, 64 - i * 4, 493 + i * 4, 16, 8),
                    (-12 - i * 21, 96 - i * 5, 522 - i * 3, 0.05, 0.05),
                ]
            )
        leaf(
            [
                (91, 9, 400, 0.18, 0.1),
                (80, 17, 432, 8, 5),
                (73, 36, 451, 11, 7),
                (55, 56, 467, 13, 9),
                (17, 96, 490, 0.1, 0.1),
            ]
        )
        leaf(
            [
                (70, 40, 427, 2, 2),
                (58, 53, 440, 9, 7),
                (48, 66, 451, 13, 9),
                (16, 87, 461, 0.13, 0.1),
            ]
        )
        leaf(
            [
                (68, 14, 395, 0.05, 0.05),
                (65, 34, 410, 7, 5),
                (53, 53, 425, 9, 5),
                (35, 73, 444, 0.12, 0.1),
            ],
            horn,
        )
        leaf(
            [
                (56, 14, 383, 0.1, 0.1),
                (50, 40, 403, 12, 9),
                (34, 61, 420, 14, 8),
                (10, 77, 444, 0.2, 0.1),
            ]
        )
        leaf(
            [
                (91, 7, 417, 0.08, 0.08),
                (89, 15, 448, 6, 5),
                (76, 27, 471, 12, 7),
                (60, 44, 489, 11, 7),
                (35, 73, 511, 0.08, 0.08),
            ]
        )
        leaf(
            [
                (82, 19, 429, 0.08, 0.08),
                (75, 29, 446, 3, 1.6),
                (61, 51, 456, 4, 2),
                (43, 68, 466, 0.08, 0.08),
            ],
            horn,
        )
        leaf(
            [
                (72, 13, 392, 0.1, 0.1),
                (72, 26, 405, 4, 3),
                (65, 45, 414, 5, 3),
                (57, 58, 428, 0.08, 0.08),
            ]
        )
        leaf(
            [
                (91, 6, 391, 0.06, 0.05),
                (85, 12, 420, 3, 2),
                (80, 20, 446, 4, 2),
                (63, 48, 475, 0.1, 0.1),
            ],
            horn,
        )
        # Slim secondary crest above the side plates.
        leaf(
            [
                (72, 27, 457, 0.08, 0.08),
                (65, 42, 480, 6, 4),
                (43, 64, 495, 8, 4),
                (19, 89, 502, 0.08, 0.08),
            ]
        )
        # A narrow, polished lower rim on the eye socket.
        leaf(
            [
                (76, 14, 406, 0.1, 0.1),
                (77, 22, 409, 2, 2),
                (74, 34, 411, 2.4, 1.9),
                (65, 47, 422, 0.08, 0.08),
            ],
            cornea,
        )
        for i in range(5):
            # Layered lance-shaped feathers turn aft into the comb.
            leaf(
                [
                    (91 - i * 7, 8 + i * 7, 406 + i * 11, 0.05, 0.05),
                    (85 - i * 9, 16 + i * 7, 434 + i * 10, 5.9, 3.8),
                    (71 - i * 12, 32 + i * 8, 465 + i * 8, 9, 4.7),
                    (38 - i * 15, 55 + i * 7, 498 + i * 4, 6, 3),
                    (-17 - i * 19, 67 + i * 8, 527 - i * 2, 0.05, 0.05),
                ]
            )
        for i in range(3):
            leaf(
                [
                    (84 - i * 5, 12 + i * 4, 388 + i * 7, 0.1, 0.1),
                    (71 - i * 4, 36 + i * 4, 405 + i * 4, 5, 3),
                    (53 - i * 6, 60 + i * 6, 429 + i * 6, 7, 4),
                    (9 - i * 18, 82 + i * 4, 460 + i * 9, 0.08, 0.08),
                ]
            )
        eyes(s, label)
        # Outer jaw, second blade and maxillary feeler have separate hinges.
        key = bone("jaw_" + label, "skull", (47, 43 * s, 404))
        oval(key, skin, (49, 43 * s, 401), (11, 11, 13), 0.125)
        spine(
            key,
            horn,
            [
                (43, s * 43, 409, 5, 4),
                (53, s * 44, 397, 11, 10),
                (65, s * 37, 381, 9, 8),
                (74, s * 26, 353, 7, 6),
                (85, s * 8, 317, 0.04, 0.03),
            ],
            30,
            26,
        )
        spine(
            key,
            ivory,
            [
                (57, s * 46, 403, 3, 3),
                (64, s * 44, 391, 8, 4),
                (73, s * 36, 375, 5, 3),
                (80, s * 26, 354, 0.14, 0.12),
            ],
            22,
            18,
        )
        for i in range(5):
            z = 383 - 9 * i
            x = 65 + i * 2.83
            y = (38 - i * 3.3) * s
            spine(
                key,
                horn,
                [
                    (x, y, z, 4, 3),
                    (x + 2, y - 5 * s, z - 6, 2.5, 2),
                    (x + 3, y - 10 * s, z - 8, 0.1, 0.1),
                ],
                10,
                12,
            )
        key = bone("inner_" + label, "skull", (77, s * 18, 399))
        spine(
            key,
            horn,
            [
                (75, s * 17, 401, 3, 3),
                (84, s * 19, 388, 7, 6),
                (90, s * 16, 369, 5, 4),
                (96, s * 5, 339, 0.1, 0.1),
            ],
        )
        for i in range(3):
            y = (16 - i * 1.5) * s
            z = 385 - 8 * i
            spine(
                key,
                horn,
                [
                    (86 + i * 2, y, z, 2.8, 2.2),
                    (87 + i * 2, y - s * 4, z - 4, 2, 1.4),
                    (91 + i * 2, y - s * 7, z - 2, 0.1, 0.1),
                ],
                9,
                10,
            )
        oval("skull", skin, (21, s * 39, 412), (15, 12, 15), 0.08)
        key = bone("palp_" + label, "skull", (32, 24 * s, 406))
        spine(
            key,
            skin,
            [
                (32, s * 24, 406, 8, 6),
                (40, s * 64, 396, 7, 6),
                (57, s * 70, 376, 5, 4),
                (73, s * 70, 366, 3, 3),
            ],
        )
        spine(
            key,
            ivory,
            [
                (41, s * 40, 402, 4, 3),
                (44, s * 66, 394, 7, 6),
                (60, s * 71, 378, 4, 4),
                (73, s * 71, 365, 0.1, 0.1),
            ],
        )
        tip = bone("palp_tip_" + label, key, (73, s * 70, 366))
        oval(tip, skin, (73, s * 70, 366), (4, 4, 4))
        spine(
            tip,
            horn,
            [
                (73, s * 70, 366, 3, 2),
                (84, s * 61, 359, 3.8, 3),
                (99, s * 54, 362, 1.9, 1.6),
                (107, s * 47, 371, 0.08, 0.08),
            ],
        )
        key = bone("antenna_" + label, "skull", (41, s * 45, 494))
        oval(key, skin, (41, s * 45, 494), (7, 7, 8), 0.05)
        spine(
            key,
            horn,
            [
                (41, s * 45, 494, 4, 3),
                (65, s * 79, 510, 3, 2.4),
                (62, s * 107, 524, 1.85, 1.65),
                (56, s * 131, 533, 1.56, 1.3),
            ],
        )
        tip = bone("whip_" + label, key, (56, s * 131, 533))
        sweep(
            tip,
            horn,
            [
                (56, s * 131, 533, 1.6, 1.4),
                (55, s * 150, 538, 1.26, 1.17),
                (48, s * 181, 541, 0.84, 0.83),
                (41, s * 212, 532, 0.08, 0.08),
            ],
            n=26,
            m=10,
        )


def claw():
    global module
    module = "Claw"
    arm = bone("upper_arm", "root", (-49, 115, 454))
    elbow = bone("forearm", arm, (7, 225, 314))
    blade = bone("sickle", elbow, (55, 364, 428))
    oval(arm, skin, (-49, 115, 454), (35, 33, 36), 0.12)
    for key, rows in [
        (
            arm,
            [
                (-49, 115, 454, 24, 25),
                (-35, 144, 419, 26, 21),
                (-20, 178, 379, 17, 15),
                (2, 207, 335, 15, 14),
                (7, 225, 314, 22, 16),
            ],
        ),
        (
            elbow,
            [
                (7, 225, 314, 21, 20),
                (11, 248, 316, 24, 20),
                (23, 287, 352, 17, 14),
                (39, 328, 400, 17, 16),
                (55, 364, 428, 24, 20),
            ],
        ),
    ]:
        sweep(key, horn, rows, n=38, m=28, flute=0.09)
        for sign in [-1, 1]:
            q = np.array(rows, float)
            q[:, 0] += q[:, 4] * 0.92
            q[:, 2] += q[:, 3] * 0.43 * sign
            q[:, 3:] *= np.array([0.61, 0.39])
            q[-1, 3:] = 0.06
            spine(key, ivory, q, 32, 20)
    oval(elbow, skin, (7, 225, 314), (23, 24, 23), 0.095)
    oval(blade, skin, (55, 364, 428), (24, 25, 25), 0.11)
    for key, p in [(elbow, (7, 225, 314)), (blade, (55, 364, 428))]:
        x, y, z = p
        spine(
            key,
            ivory,
            [
                (x + 8, y - 21, z + 15, 0.1, 0.1),
                (x + 18, y - 13, z + 9, 13, 7),
                (x + 26, y, z, 17, 6),
                (x + 18, y + 13, z - 8, 11, 5),
                (x + 9, y + 20, z - 17, 0.1, 0.1),
            ],
        )
    # Arch of the falx. The serrations follow its concave edge and hook back toward the wrist.
    curve = [
        (55, 364, 428, 19, 18),
        (66, 425, 415, 32, 21),
        (78, 502, 380, 34, 19),
        (96, 575, 324, 26, 15),
        (119, 634, 242, 14, 9),
        (136, 657, 170, 0.08, 0.08),
    ]
    sweep(blade, horn, curve, n=68, m=36, flute=0.05)

    def section(t):
        p = interp(curve, np.array([t]))[0]
        d = interp(curve, np.array([min(t + 0.005, 1), max(t - 0.005, 0)]))
        up = norm(np.cross((1, 0, 0), d[0, :3] - d[1, :3]))
        return p[:3], up, p[3], p[4]

    for i in range(15):
        t = 0.069 + i * 0.057
        c, up, w, d = section(t)
        along = np.cross(up, (1, 0, 0))
        length = 44 * (0.4 + 0.6 * np.sin((t + 0.1) * np.pi))
        pt = c - up * (0.72 * w)
        spine(
            blade,
            resin,
            [
                (*pt, 10, 8),
                (*(pt - up * length * 0.4), 8, 6),
                (*(pt - up * length * 0.77 - along * 3), 3.1, 2.4),
                (*(pt - up * length - along * 5), 0.05, 0.05),
            ],
            14,
            14,
        )
    for i in range(7):
        start = i * 0.106
        stop = min(1, start + 0.35)
        rows = []
        for f in np.linspace(0, 1, 7):
            c, up, w, d = section(start + f * (stop - start))
            pt = c + up * w * (0.80 - 1.64 * f) + [d * (1.01 + 0.31 * f), 0, 0]
            r = (0.04 if f == 1 else (0.39 + 0.75 * np.sin(f * np.pi))) * w
            rows.append((*pt, r * 0.50, r * 0.24))
        spine(blade, ivory, rows, 25, 24)
    for i in range(5):
        rows = []
        for f in np.linspace(0, 1, 6):
            c, up, w, d = section(i * 0.118 + f * 0.328)
            pt = c + up * (w * (0.75 + 0.32 * f) + 30 * f**3)
            r = (0.17 + 0.8 * np.sin(f * np.pi)) * (1 - f**3)
            rows.append((*pt, 14 * r + 0.05, 10 * r + 0.05))
        spine(blade, ivory, rows, 25, 20)
    for i in range(6):
        rows = []
        for f in np.linspace(0, 1, 6):
            c, up, w, d = section(0.004 + i * 0.108 + f * 0.23)
            pt = c + up * w * (0.57 - 1.28 * f) + [d * 1.36, 0, 0]
            rows.append(
                (*pt, 2.1 * np.sin(np.pi * f) + 0.09, 2.8 * np.sin(np.pi * f) + 0.09)
            )
        spine(blade, horn, rows, 18, 14)
    # Fine, swept tips along the gripping edge.
    for i in range(13):
        t = 0.089 + i * 0.059
        c, up, w, d = section(t)
        along = np.cross(up, (1, 0, 0))
        b = c - up * w * 0.75 + [d * 0.35, 0, 0]
        spine(
            blade,
            ivory,
            [
                (*b, 4, 3),
                (*(b + along * 8 - up * 2), 3.4, 2.7),
                (*(b + along * 18 - up * 7), 0.12, 0.1),
            ],
            10,
            12,
        )
    # Polished leading point.
    rows = []
    for f in np.linspace(0.59, 1, 11):
        c, up, w, d = section(f)
        rows.append((*(c + up * w * 0.54), w * 0.54, d * 0.93))
    spine(blade, ivory, rows, 28, 24)
