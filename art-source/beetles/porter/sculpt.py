"""Porter, frontal study. Dimensions are centimetres in the first Porter's bind pose."""

import numpy as np
from meshkit import interp
from math import pi
import forms_drone as metal

parts = []
compact = False
rng = np.random.default_rng(763)
stone, cuticle, fold, eye, glow, moss, iron, rust, paint, shadow = range(10)


def norm(p):
    return p / np.maximum(np.linalg.norm(p, axis=-1, keepdims=True), 1e-8)


def panel(owner, mat, p, shade=None, cap=True):
    # Tubular grids get welded seams, separate loop UVs and closed ends.
    n, m = p.shape[:2]
    if compact:
        if n > 7 or m > 14:
            res = 0.46 if owner.startswith(("front_", "mid_", "rear_")) else 0.56
            if "_toe" in owner and mat == stone:
                res = 0.69
            if n == 13 and m == 29 and mat == stone:
                res = 0.89
            if not cap:
                res = 0.44
            rows = np.linspace(0, n - 1, max(4, round(n * res))).round().astype(int)
            cols = (
                np.linspace(0, m - 1, max(7, round((m - 1) * res / 2) * 2 + 1))
                .round()
                .astype(int)
            )
            if n == 16 and m == 87:
                edge = np.linspace(0, 42, 19).round().astype(int)
                cols = np.r_[edge, 85 - edge[::-1], 86]
            p = p[rows][:, cols]
            if shade is not None:
                shade = shade[rows][:, cols]
            n, m = p.shape[:2]
    w = m - 1 if cap else m
    ids = np.arange(n * w).reshape(n, w)
    if cap:
        ids = np.column_stack([ids, ids[:, 0]])

    def cell(a):
        return np.stack((a[:-1, :-1], a[:-1, 1:], a[1:, 1:], a[1:, :-1]), axis=2)

    fs = cell(ids).reshape(-1, 4).tolist()
    length = np.linalg.norm(np.diff(p, axis=0), axis=-1).mean(axis=1)
    circum = np.linalg.norm(np.diff(p, axis=1), axis=-1).sum(axis=1).max()
    size = {stone: 228, fold: 34, cuticle: 57, moss: 41}.get(mat, 54)
    a = np.linspace(0, max(1, round(circum / size)), m)
    b = np.cumsum(np.r_[0, length]) / size
    uv = np.stack(np.meshgrid(a, b), axis=-1)
    angle = rng.uniform(-0.48, 0.48) if mat == stone else 0
    uv = uv @ np.array(
        [[np.cos(angle), np.sin(angle)], [-np.sin(angle), np.cos(angle)]]
    ) + rng.random(2)
    tex = cell(uv).reshape(-1, 2).tolist()
    if cap:
        for i in [0, -1]:
            fs.append(ids[i, :w].tolist())
            phi = np.arange(w) * 2 * pi / w
            tex.extend(np.stack([np.cos(phi), np.sin(phi)], 1) * 0.025 + 0.4)
    if shade is None:
        shade = np.ones((n, m))
    parts.append((owner, mat, p[:, :w].reshape(-1, 3), fs, tex, shade[:, :w].ravel()))


def tube(owner, mat, rows, n=12, m=16, guide=(1, 0, 0), rib=0, plate=False):
    """Sweep a bent section. The outer half of each scale has a keel and a rolled edge."""
    t = np.linspace(0, 1, n + 1)
    q = interp(rows, t)
    c = q[:, :3]
    tangent = norm(np.gradient(c, axis=0))
    side = norm(np.cross(tangent, guide))
    for j in range(len(side)):
        if np.linalg.norm(side[j]) < 0.001:
            side[j] = side[j - 1] if j else norm(np.cross(tangent[j], [0, 0, 1]))
        if j and side[j] @ side[j - 1] < 0:
            side[j] *= -1
    face = np.cross(side, tangent)
    u = t[:, None]
    theta = np.linspace(0, 2 * pi, m + 1)[None, :]
    a, b = np.cos(theta), np.sin(theta)
    r = np.maximum(q[:, 3:5], 0.055)
    wav = (
        1
        + rib * np.cos(u * 14 * pi + 1.9 * a) * np.sin(pi * u)
        + 0.021 * np.sin(7 * theta + u * 2)
    )
    w = r[:, :1] * a * wav
    d = r[:, 1:] * b * wav
    shade = 0.92 + 0.08 * b + u * 0
    if plate:
        # Convex shell section with a sharp centre line and two raised ledges.
        edge = np.exp(-(((abs(a) - 0.87) / 0.087) ** 2))
        crest = np.exp(-((a / 0.14) ** 2))
        d = r[:, 1:] * (
            0.37 * b
            - 0.95 * abs(a) ** 1.35
            + 0.63
            + np.maximum(0, b) * (0.49 * crest + 0.26 * edge)
        )
        d += r[:, 1:] * (
            0.024 * np.cos(theta * 9 + u * 6) + 0.015 * np.sin(theta * 13 - u * 17)
        )
        shade = (
            0.35
            + 0.45 * np.maximum(b, 0)
            + 0.34 * edge
            + 0.38 * crest
            - 0.23 * np.exp(-u * 8)
        )
        # Unique fracture routes per plate. Depress the surface along each route.
        for j in range(2 if n > 15 else 1):
            pos = rng.uniform(0.25, 0.87)
            crack = (
                u
                - pos
                - rng.uniform(-0.32, 0.32) * a
                - 0.041 * np.sin(a * 7 + pos * 9)
                - 0.014 * np.cos(a * 21 + pos)
            )
            mask = (
                np.exp(-((crack / 0.033) ** 2))
                * np.clip(0.24 + (-1) ** j * 1.6 * a, 0, 1)
                * np.maximum(0, b)
            )
            d -= mask * np.minimum(1.37, r[:, 1:] * 0.138)
            shade -= mask * 0.42
    p = c[:, None] + side[:, None] * w[..., None] + face[:, None] * d[..., None]
    panel(owner, mat, p, shade)
    return p


def orb(key, mat, c, r, n=13, m=20, rib=0):
    x, y, z = c
    return tube(
        key,
        mat,
        [
            (x, y, z - r[2] * np.cos(t), r[1] * np.sin(t), r[0] * np.sin(t))
            for t in np.linspace(0.003, pi - 0.003, 16)
        ],
        n,
        m,
        rib=rib,
    )


def leaf(key, rows, guide=(1, 0, 0), n=18, m=24, mat=stone):
    return tube(key, mat, rows, n, m, guide, plate=True)


def colony(key, c, r, clusters):
    # Low, broken mats of moss and denser cushions above the seams.
    support = np.concatenate([p for k, m, p, *_ in parts if k == key and m != moss])
    for i in range(clusters):
        q = c + rng.uniform(-1, 1, 3) * r
        q = support[np.square(support - q).sum(1).argmin()]
        w = rng.uniform(2.4, 4.8)
        orb(key, moss, q, (w * 1.35, w * 1.3, w * 0.83), 5, 9, 0.24)
        parts[-1][2][:] += rng.uniform(-1.04, 1.04, parts[-1][2].shape)


def gate():
    metal.pieces.clear()
    metal.link("chassis", None)

    def box(mat, c, size, b=0.87):
        metal.block(mat, c, size, b)

    # Back frame, twin leaves and diagonal warning paint. Coordinates before the impact.
    box(shadow, (180, 0, 158), (19, 218, 108), 3)
    for s in (-1, 1):
        box(iron, (192, s * 37.28, 159), (10, 73.6, 88), 2.1)
        box(paint, (197.83, s * 37.28, 158), (2.2, 73.2, 81), 0.84)
        box(iron, (199, 77 * s, 157), (14, 10, 110), 1.2)
        box(rust, (191, 107 * s, 159), (13, 8, 90), 1.18)
        for z in [111, 205]:
            if s == 1:
                box(iron, (202, 0, z), (15, 167, 10), 1.36)
                box(iron, (211, 0, z), (7, 22, 17), 1.12)
            box(iron, (211, 77 * s, z), (8, 18, 19), 1.13)
            for y in [6, 25, 48, 70, 81]:
                metal.pin(
                    rust,
                    (216 if y in (6, 70, 81) else 210, y * s, z),
                    2.05,
                    3.8,
                    "X",
                    8,
                    0.46,
                )
                metal.pin(
                    iron,
                    (218 if y in (6, 70, 81) else 212, y * s, z),
                    1.44,
                    2,
                    "X",
                    6,
                    0.22,
                )
        box(shadow, (196, 94 * s, 158), (10, 21, 92), 1.2)
        metal.pin(iron, (208, s * 95, 159), 5.31, 81, n=18, lip=0.81)
        for z in (123, 185):
            box(iron, (208, s * 95, z), (23, 22, 22), 2.35)
            for a in [-1, 1]:
                metal.pin(rust, (220, s * 95 + 6 * a, z), 1.66, 2, "X", 8, 0.39)
            metal.pin(
                rust,
                (208, s * 95, z + (-13 if z > 150 else 13)),
                7.8,
                4,
                n=16,
                lip=0.61,
            )
        # Raised weather lips, retainers and oil-stained ferrules.
        for z in (113, 202):
            box(rust, (209, 41 * s, z), (1.2, 54, 1.1), 0.23)
            box(iron, (210, 41 * s, z + 0.8), (1.5, 54, 0.85), 0.18)
        for y in (73, 81):
            box(rust, (205.9, y * s, 158), (0.68, 1.12, 78), 0.16)
        for z in (141, 166):
            metal.pin(iron, (208, s * 95, z), 6.2, 3, n=12, lip=0.4)
            metal.pin(rust, (208, s * 95, z + 2), 6.35, 1.4, n=12, lip=0.26)
        for z in [131, 148, 169, 186]:
            metal.pin(rust, (206, s * 77, z), 1.66, 2.4, "X", 8, 0.39)
        for z in [126, 189]:
            box(iron, (200, s * 36.7, z), (4, 73, 4), 0.66)
    # Split long spans before bending. Shared vertices keep the battered door watertight.
    import bmesh

    for _, mat, vs, fs in metal.pieces:
        bm = bmesh.new()
        verts = [bm.verts.new(p) for p in vs]
        for f in fs:
            bm.faces.new([verts[j] for j in f])
        for j in range(4):
            edges = [e for e in bm.edges if e.calc_length() > 13]
            if not edges:
                break
            bmesh.ops.subdivide_edges(bm, edges=edges, cuts=1, use_grid_fill=True)
        bm.verts.index_update()
        p = np.array([tuple(v.co) for v in bm.verts])
        fs = [[v.index for v in f.verts] for f in bm.faces]
        bm.free()
        x, y, z = p.T.copy()
        p[:, 0] += (
            0.105 * (z - 155)
            - 0.0006 * y * y
            - 8.2 * np.exp(-(((y - 28) / 34) ** 2) - ((z - 149) / 36) ** 2)
            + 1.2 * np.sin(0.079 * y + 0.02 * z)
        )
        p[:, 2] += 2.63 * np.sin(y * 0.038 + 0.45) - 0.035 * y
        uv = []
        for f in fs:
            axes = [1, 2] if mat == paint else np.argsort(np.ptp(p[f], 0))[1:]
            uv.extend(
                (
                    np.stack((y[f] / 152 + 0.5, (z[f] - 159) / 86 + 0.5), 1)
                    if mat == paint
                    else p[f][:, axes] / 55
                ).tolist()
            )
        shade = np.clip(
            0.83 + 0.23 * np.sin(x * 0.31 + z * 0.16) - 0.13 * (np.abs(y) > 88), 0.34, 1
        )
        if mat == iron:
            # Exposed rolled edges catch light where the oxide has worn away.
            dist = np.minimum(p - p.min(0), p.max(0) - p)
            polish = np.sort(dist, axis=1)[:, 1] < 1.6
            shade = np.where(polish, 1.72 + 0.65 * np.sin(y + z * 0.75), shade)
        parts.append(("chest", mat, p, fs, uv, shade))


def chest():
    orb("chest", fold, (89, 0, 151), (93, 123, 89), 26, 44, 0.037)
    orb("chest", cuticle, (148, 0, 208), (36, 92, 28), 16, 36, 0.036)
    for i in range(3):
        leaf(
            "chest",
            [
                (158 - i * 8, 0, 246 + i * 5, 1, 1),
                (182 - i * 7, 0, 233 + i * 5, 24 + i * 4, 7),
                (194 - i * 5, 0, 220 + i * 6, 39 + i * 8, 7),
                (199 - i * 4, 0, 211 + i * 7, 44 + i * 9, 0.8),
            ],
            (1, 0, 0.32),
        )
    for i in range(5):
        x = 145 - 27 * i
        leaf(
            "chest",
            [
                (x - 53, 0, 251 - i * 1.35, 1, 1),
                (x - 25, 0, 257 - i * 1.6, 26, 10),
                (x, 0, 246 - i, 38, 12),
                (x + 31, 0, 213 - i, 4, 0.8),
            ],
            (0.61, 0, 1),
        )
    for sign in (-1, 1):

        def side(q):
            return [(x, y * sign, z, w, h) for x, y, z, w, h in q]

        # The lower scutes overhang the shoulder. Each higher row laps over the last.
        for i in range(5):
            x = 154 - 30 * i
            leaf(
                "chest",
                side(
                    [
                        (x - 31, 72, 211, 4, 3),
                        (x - 4, 106, 210, 35, 13),
                        (x + 3, 141, 191, 41, 14),
                        (x + 6, 172, 159, 32, 12),
                        (x + 21, 191, 127 - i * 1.9, 0.4, 0.24),
                    ]
                ),
                (0.4, sign * 0.55, 1),
                20,
                26,
            )
            leaf(
                "chest",
                side(
                    [
                        (x - 44, 34, 234, 3, 1),
                        (x - 19, 61, 243, 29, 12),
                        (x - 7, 112, 222, 39, 13),
                        (x + 8, 137, 198, 23, 10),
                        (x + 31, 158, 168, 0.21, 0.21),
                    ]
                ),
                (0.55, sign * 0.46, 1),
                20,
                26,
            )
        # Wing-shield silhouette from A3, cut away around the old hinges.
        for i in range(3):
            x = 120 - i * 52
            leaf(
                "chest",
                side(
                    [
                        (x - 89, 19, 269 - i * 2, 0.1, 0.1),
                        (x - 43, 32, 269, 29, 12),
                        (x + 4, 55, 254, 36, 13),
                        (x + 47, 86, 232, 26, 13),
                        (x + 65, 106, 195, 0.17, 0.14),
                    ]
                ),
                (0.36, 0.43 * sign, 1),
                22,
                30,
            )
        leaf(
            "chest",
            side(
                [
                    (66, 22, 282, 0.3, 0.2),
                    (107, 33, 264, 16, 12),
                    (155, 47, 251, 29, 14),
                    (185, 60, 225, 24, 12),
                    (198, 77, 204, 0.16, 0.13),
                ]
            ),
            (0.75, sign * 0.1, 1),
            24,
            32,
        )
        leaf(
            "chest",
            side(
                [
                    (121, 73, 230, 1, 1),
                    (158, 108, 207, 36, 15),
                    (169, 137, 171, 35, 16),
                    (186, 151, 140, 27, 13),
                    (191, 173, 124, 0.17, 0.16),
                ]
            ),
            (0.89, sign * 0.55, 0.26),
            22,
            30,
        )
        leaf(
            "chest",
            side(
                [
                    (174, 94, 189, 0.5, 0.5),
                    (170, 118, 174, 27, 12),
                    (178, 134, 148, 30, 16),
                    (185, 125, 124, 23, 12),
                    (196, 104, 89, 0.1, 0.1),
                ]
            ),
            (1, sign * 0.2, 0),
            24,
            30,
        )
        for j in range(3):
            leaf(
                "chest",
                side(
                    [
                        (155, 91, 224 - j * 24, 2, 1),
                        (184, 118 + j * 3, 207 - j * 22, 17, 8),
                        (196, 139 + j * 2, 184 - j * 20, 24, 10),
                        (201, 151 - j * 5, 161 - j * 18, 16, 6),
                        (202, 158 - j * 17, 145 - j * 19, 0.18, 0.18),
                    ]
                ),
                (1, sign * 0.3, 0.26),
                22,
                28,
            )
        # Calcified scar lip curls in front of the metal, with small transverse stitches.
        tube(
            "chest",
            cuticle,
            side(
                [
                    (167, 61, 214, 11, 8),
                    (188, 99, 211, 16, 13),
                    (190, 113, 179, 11, 14),
                    (188, 116, 146, 14, 13),
                    (187, 108, 110, 14, 12),
                    (168, 78, 100, 3, 2),
                ]
            ),
            42,
            20,
            rib=0.18,
        )
        for i in range(9):
            z = 121 + i * 9.5
            y = 112 + 1.6 * np.cos(i * 1.77)
            tube(
                "chest",
                fold,
                side(
                    [
                        (196, y + 12, z + 8, 1, 0.6),
                        (201, y, z + 1, 2.4, 2.5),
                        (201, y - 7, z - 2, 0.32, 0.27),
                    ]
                ),
                7,
                8,
            )
        for i in range(6):
            x = 177 - i * 21
            colony(
                "chest", np.array([x, (81 - i * 9) * sign, 236 + i * 7]), [8, 5, 2], 8
            )
        for i in range(6):
            colony(
                "chest",
                np.array([198 + i * 1.4, (103 - i * 8) * sign, 213 + i * 0.7]),
                (4, 6, 3),
                9,
            )
        for c, r, k in [
            ((197, 84 * sign, 215), (10, 9, 3), 17),
            ((201, 113 * sign, 139), (2, 5, 8), 12),
            ((197, 106 * sign, 193), (3, 4, 6), 12),
            ((174, 131 * sign, 203), (6, 4, 4), 9),
        ]:
            colony("chest", np.array(c), r, k)
        # A dark seat for the neck, and pleated breast plates behind the cheeks.
        tube(
            "chest",
            fold,
            side(
                [
                    (77, 77, 135, 31, 37),
                    (127, 73, 112, 29, 32),
                    (154, 68, 85, 24, 22),
                    (146, 59, 64, 16, 17),
                    (130, 36, 60, 2, 2),
                ]
            ),
            20,
            20,
            rib=0.086,
        )
        for j in range(3):
            leaf(
                "chest",
                side(
                    [
                        (125, 74 + j * 9, 133, 2, 1),
                        (164, 78 + j * 8, 105, 14, 11),
                        (177 - j * 5, 69 + j * 6, 85 + j * 2, 11, 7),
                        (184, 59 + j * 5, 61 + j * 6, 0.15, 0.19),
                    ]
                ),
                (1, sign * 0.34, 0),
                15,
                18,
                cuticle,
            )


def face():
    orb("head", fold, (170, 0, 74), (37, 46, 26), 18, 28, 0.034)
    orb("head", shadow, (200, 0, 63), (18, 31, 19))
    for j in range(3):
        leaf(
            "head",
            [
                (183 - j * 6, 0, 93, 1, 0.4),
                (201 - j * 5, 0, 91, 16 + j * 4, 7),
                (214 - j * 4, 0, 77 - j * 3, 13 + j * 3, 6),
                (226 - j * 6, 0, 53 - j * 2, 0.06, 0.06),
            ],
            (1, 0, 0.4),
        )
    for sign, label in [(-1, "r"), (1, "l")]:

        def side(rows):
            return [(x, y * sign, z, w, h) for x, y, z, w, h in rows]

        for j in range(2):
            leaf(
                "head",
                side(
                    [
                        (194, 8, 78, 1, 0.5),
                        (194, 34, 88 - j * 3, 14, 10),
                        (181, 39, 86 - j * 4, 10, 7),
                        (161 - j * 4, 43 + j * 2, 91, 0.11, 0.08),
                    ]
                ),
                (0.67, sign * 0.36, 0.8),
            )
        leaf(
            "head",
            side(
                [
                    (186, 48, 88, 2, 1),
                    (196, 39, 75, 11, 8),
                    (210, 23, 62, 7, 5),
                    (222, 3, 54, 0.13, 0.11),
                ]
            ),
            (1, sign * 0.3, 0.14),
        )
        # Almond lens and a separate sliding upper shutter. Both rotate about the same centre.
        center = np.array((206, sign * 23, 78))
        outside = norm(np.array([1.0, sign * 0.28, 0.14]))
        along = norm(np.array([-0.35, sign, 0.47]))
        along = norm(along - outside * (along @ outside))
        vertical = np.cross(outside, along) * sign
        eye_frames[label] = (center, along * sign)

        def iris(key, mat, r, width, h, offset=0):
            a, b = np.meshgrid(np.linspace(-width, width, 25), np.linspace(-h, h, 11))
            if key == "head":
                b *= np.sqrt(np.maximum(0.001, 1 - (a / width) ** 2))
            b += offset
            p = center + r * (
                (np.cos(a) * np.cos(b))[..., None] * outside
                + (np.sin(a) * np.cos(b))[..., None] * along
                + np.sin(b)[..., None] * vertical
            )
            panel(key, mat, p if sign > 0 else p[:, ::-1], cap=False)

        iris("head", shadow, 11.38, 1.14, 0.43)
        iris("head", eye, 11.62, 0.98, 0.31)
        iris("head", glow, 11.85, 0.74, 0.141)
        iris("head", shadow, 12.05, 0.037, 0.19)
        iris("lid_" + label, cuticle, 12.39, 1.13, 0.37, 0.61)
        iris("lid_" + label, stone, 12.55, 1.11, 0.29, 0.69)
        for j in range(4):
            y = 7 + j * 5.2
            x = 220 - j * 2.7
            z = 58 + j * 1.44
            tube(
                "head",
                stone,
                side(
                    [
                        (x - 3, y, z + 5, 2.3, 1.91),
                        (x, y, z, 1.67, 1.55),
                        (x + 1, y - 1.42, z - 4.1, 0.07, 0.06),
                    ]
                ),
                8,
                10,
            )
        jaw = "tusk_" + label
        tube(
            jaw,
            cuticle,
            side(
                [
                    (183, 34, 61, 6, 6),
                    (194, 29, 53, 9, 8),
                    (207, 22, 43, 6, 7),
                    (226, 9, 35, 0.12, 0.08),
                ]
            ),
            20,
            20,
        )
        leaf(
            jaw,
            side(
                [
                    (189, 36, 57, 3, 2),
                    (200, 30, 49, 7, 4),
                    (211, 22, 41, 5, 3),
                    (226.3, 9, 35, 0.08, 0.08),
                ]
            ),
            (1, sign * 0.5, 0),
            15,
            16,
        )
        for j in range(3):
            x, y, z = 205 + j * 3.1, 22.5 - j * 3, 44 - j * 2
            tube(
                jaw,
                stone,
                side(
                    [
                        (x, y, z, 2.27, 1.75),
                        (x + 3, y - 2, z + 4, 1.31, 1.22),
                        (x + 4, y - 5.3, z + 6, 0.1, 0.1),
                    ]
                ),
                7,
                9,
            )
    tube(
        "jaw",
        fold,
        [
            (136, 0, 70, 15, 11),
            (158, 0, 46, 26, 12),
            (176, 0, 37, 22, 8),
            (193, 0, 35, 14, 4),
            (201, 0, 37, 0.15, 0.13),
        ],
        18,
        24,
        (0, 0, 1),
        0.115,
    )


eye_frames = {}


def greave(key, x, z, width, row):
    """Splayed guard. Wrap both edges around the shin, overlap the preceding row."""
    t, a = np.meshgrid(np.linspace(0, 1, 16), np.linspace(-1, 1, 43), indexing="ij")
    a = a * (0.78 + 0.22 * t)
    bevel = np.exp(-(((t - 0.927) / 0.046) ** 2))
    ridge = np.exp(-((a / 0.076) ** 2))
    ledge = np.exp(-(((abs(a) - 0.64) / 0.045) ** 2))
    notch = 1.5 * np.sin(a * 12 + row * 2.7) + 0.75 * np.cos(a * 31 - row)
    scallop = 10 * abs(a) ** 1.4 + 7 * ridge + 3 * ledge + notch
    crest = 6 * ridge + 3 * ledge + 2.3 * bevel
    px = x + 29 * t - 56 * abs(a) ** 2.1 + crest + 2 * np.sin(t * pi) + t * notch
    py = 168 + width * a * (0.86 + 0.14 * t)
    # Tuck the inner corner beneath the rim of the breast shield.
    py += np.clip(-a * 1.6, 0, 1) * np.clip(1 - row * 0.52, 0, 1) * 9
    pz = z - 24 * t - scallop * t + 5 * ridge - 6 * a * a + bevel
    value = 0.19 + 0.55 * t + 0.81 * bevel + 0.2 * ridge - 0.23 * ledge
    for _ in range(4):
        k = rng.uniform(-0.88, 0.88)
        delta = a - k + 0.14 * t + 0.023 * np.cos(17 * t + k * 35)
        crack = np.exp(-((delta / 0.022) ** 2)) * np.clip(2 * t - 0.76, 0, 1)
        px -= 1.7 * crack
        value -= 0.42 * crack
    front = np.stack([px, py, pz], 2)
    inner = front - np.stack([np.full_like(t, 6), 4 * a, 1 + t], 2)
    shell = np.concatenate([front, inner[:, ::-1], front[:, :1]], 1)
    shade = np.column_stack([value, value[:, ::-1] * 0.32, value[:, 0]])
    panel(key, stone, shell, shade)


def hoof(key, y, sign):
    """Low, broad contact face, bevelled sole and a chipped horn ridge."""
    t, a = np.meshgrid(np.linspace(0, 1, 20), np.linspace(0, 2 * pi, 29), indexing="ij")
    u, v = np.cos(a), np.sin(a)
    w = 15.0 - abs(sign) * 1.0
    x = 224 - abs(sign) * 3.5
    k = np.maximum(0.02, 1 - 0.91 * t**2.5)
    ridge = np.exp(-((u / 0.17) ** 2)) * np.maximum(0, v)
    bevel = np.exp(-(((t - 0.104) / 0.05) ** 2))
    edge = np.exp(-(((abs(u) - 0.79) / 0.066) ** 2))
    n = rng.uniform(0, 4)
    split = np.exp(-(((u - 0.34 + 0.23 * t + 0.046 * np.sin(14 * t + n)) / 0.049) ** 2))
    y0 = y + sign * (2 - 2 * t)
    px = (
        x
        - 7 * t
        + k
        * (
            (21 + 4 * ridge + edge + bevel - 2 * split) * v
            + 2.7 * np.maximum(0, v) ** 3
        )
    )
    py = y0 + (w + 0.6 * bevel) * np.sign(u) * abs(u) ** 0.75 * k
    pz = t * (36 - abs(sign) * 5 + 2 * ridge) + 0.48 * np.sin(19 * u + 4 * t) * np.sin(
        pi * t
    )
    shade = (
        0.35
        + 0.38 * t
        + 0.54 * ridge
        + 0.24 * edge
        + 0.66 * bevel
        - 0.34 * split
        - 0.23 * (t < 0.04)
    )
    if compact:
        # Pale burnished edge above the soil band, dark inside the splits.
        shade = np.clip(
            shade + 0.39 * edge + 0.34 * ridge - 0.38 * split - 0.16, 0.08, 1.26
        )
        shade *= 0.47 + 0.53 * np.clip((t + 0.022 * np.cos(17 * u)) / 0.25, 0, 1)
    panel(key, stone, np.stack((px, py, pz), 2), shade)
    tube(
        key,
        cuticle,
        [
            (195, y, 20, 7, 9),
            (207, y, 20, 10, 13),
            (219, y, 16, 11, 14),
            (225, y, 15, 4, 6),
        ],
        10,
        16,
        (0, 0, 1),
        0.061,
    )


def leg():
    upper, shin, foot = "front_femur_l", "front_tibia_l", "front_foot_l"
    tube(
        upper,
        fold,
        [
            (74, 86, 94, 15, 17),
            (90, 122, 98, 27, 24),
            (118, 154, 96, 26, 23),
            (145, 170, 89, 20, 18),
            (158, 170, 87, 7, 8),
        ],
        24,
        26,
        (0, 0, 1),
        0.081,
    )
    orb(upper, fold, (109, 151, 100), (31, 35, 29), 20, 26, 0.045)
    tube(
        shin,
        fold,
        [
            (132, 167, 90, 12, 10),
            (151, 168, 86, 31, 19),
            (167, 168, 77, 32, 25),
            (182, 168, 52, 30, 19),
            (185, 168, 31, 17, 14),
        ],
        24,
        28,
        (1, 0, 0.25),
        0.054,
    )
    tube(
        shin,
        fold,
        [
            (169, 168, 62, 20, 16),
            (176, 168, 55, 35, 23),
            (179, 168, 45, 38, 21),
            (182, 168, 37, 35, 17),
            (185, 168, 29, 25, 11),
        ],
        16,
        24,
        (1, 0, 0),
        0.067,
    )
    for i in range(3):
        greave(shin, 192 + 9 * i, 103 - i * 12, 53 + i * 0.9, i)
    tube(
        foot,
        fold,
        [
            (158, 168, 18, 14, 9),
            (177, 168, 21, 34, 17),
            (194, 168, 21, 44, 18),
            (207, 168, 20, 40, 15),
        ],
        17,
        28,
        (0, 0, 1),
        0.041,
    )
    for j in range(3):
        hoof(f"front_toe{j}_l", 168 + (1 - j) * 31, 1 - j)


def build():
    chest()
    gate()
    # Leave an arch above the moving knee. Preserve the points on the door jamb.
    for owner, mat, p, *_ in parts:
        if mat != stone:
            continue
        x, y, z = p.T
        k = np.clip((abs(y) - 113) / 25, 0, 1) * np.exp(-(((abs(y) - 155) / 45) ** 2))
        p[:, 2] += (
            np.maximum(0, 160 - z) * k * 0.49
            + np.exp(-(((abs(y) - 169) / 15) ** 2)) * np.clip((160 - z) / 24, 0, 1) * 7
        )
    cover = np.concatenate([p for owner, mat, p, *_ in parts if mat == stone])
    for sign in (-1, 1):
        for j in range(2):
            leaf(
                "chest",
                [
                    (185, sign * 111, 198 - j * 13, 1, 1),
                    (190, sign * (133 - j * 6), 175 - j * 12, 19, 8),
                    (196, sign * (141 - j * 12), 153 - j * 12, 21, 10),
                    (201, sign * (124 - j * 8), 135 - j * 10, 11, 6),
                    (207, sign * (109 - j * 6), 104 - j * 11, 0.16, 0.13),
                ],
                (1, 0.31 * sign, 0.44),
                23,
                28,
            )
    # Root growth in vertices of the top plates, down both raised seams.
    for sign in (-1, 1):
        for i in range(37):
            x = 186 - 3.19 * i
            y = (
                93 - i * 1.77 + 9 * np.cos(i * 0.45 + sign) + rng.uniform(-7, 7)
            ) * sign
            q = cover[np.hypot(cover[:, 0] - x, cover[:, 1] - y) < 8]
            if not len(q):
                continue
            c = q[q[:, 2].argmax()]
            if c[2] < 205:
                continue
            w = 3.2 + 1.0 * np.sin(i * 1.35 + sign)
            tube(
                "chest",
                moss,
                [
                    (c[0], c[1], c[2] - 4, w * 0.54, w * 0.55),
                    (c[0], c[1], c[2] + 1, 1.68 * w, 1.61 * w),
                    (c[0], c[1], c[2] + w, 1, 1),
                ],
                5,
                11,
                rib=0.18,
            )
            for _ in range(4):
                t = c + rng.uniform([-w, -w, 0.1], [w, w, w * 0.64])
                orb("chest", moss, t, (2.3, 2.1, 2.4), 4, 6, 0.22)
    face()
    leg()
