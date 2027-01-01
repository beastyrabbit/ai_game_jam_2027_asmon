"""Full Porter. Keep the approved baseline and the frontal study independently buildable."""

from math import pi
import numpy as np
import sculpt as sc
import motion

# Front guard coordinates are the local space for all six legs. Orient the middle
# feet outwards and the hind claws back, to give the three pairs separate lanes.
placements = {
    "front": ((186, 164, 0), 0, 1.0, (69, 86, 91)),
    "mid": ((-4, 156, 0), 72, 0.83, (-22, 70, 95)),
    "rear": ((-187, 141, 0), 156, 0.93, (-116, 61, 97)),
}


def place(row, s):
    center, deg, scale, _ = placements[row]
    r = motion.ypr(deg)[:3, :3]
    return lambda p: (
        (((np.asarray(p) - [186, 168, 0]) @ r.T) * [scale, scale, 1] + center)
        * [1, s, 1]
    )


def shell_point(x, a, s):
    # A vault, broad at the shoulder and cut away above the six articulated knees.
    width = np.interp(
        x, [-254, -225, -180, -100, 0, 92, 155], [108, 148, 179, 187, 190, 185, 158]
    )
    top = np.interp(
        x, [-254, -230, -180, -70, 0, 95, 155], [54, 97, 125, 140, 142, 128, 92]
    )
    return np.stack(
        (x, s * (23 + (width - 23) * np.sin(a)), 141 + top * np.cos(a)), axis=-1
    )


def tile(key, s, c, w, a0, a1, lean):
    # A lenticular section swept down the vault. The root and both lateral
    # wings sit below the next scute, with a raised keel and a rolled lip.
    t, b = np.meshgrid(np.linspace(0, 1, 13), np.linspace(0, 2 * pi, 29), indexing="ij")
    u = np.cos(b)
    v = np.sin(b)
    k = sc.rng.uniform(-0.75, 0.75)
    nick = np.exp(-(((u - k) / 0.115) ** 2)) * t**6
    radius = 0.85 + 0.15 * np.sin(pi * t) - 0.19 * t**5
    x = c + lean * (t - 0.4) + w * radius * u + 3.1 * np.sin(7 * t + u * 3 + c)
    a = a0 + (a1 - a0) * t - (0.142 * u**2 + 0.056 * abs(u)) * t**2
    a += t**6 * (0.021 * np.sin(u * 11 + c) + 0.018 * np.sin(u * 23 + k) - 0.064 * nick)
    a += 0.048 * u * np.sin(c)
    a = np.maximum(a, 0.004)
    base = shell_point(x, a, s)
    normal = sc.norm(
        np.stack([np.clip(x / 460, -0.39, 0.33), s * np.sin(a), np.cos(a)], 2)
    )
    edge = np.exp(-(((t - 0.91) / 0.065) ** 2))
    spine = np.exp(-((u / 0.21) ** 2))
    h = -8 + 19 * t + 7 * np.sin(t * pi) - 13 * u**2 + 4 * spine + edge * 2.7
    h += (
        v * (7 - 4 * t**6)
        + 1.4 * np.sin(u * 8 + 3 * t + k)
        + 1.9 * np.sin(t * 7 + c)
        - 2 * nick
    )
    if key.startswith("vane"):
        h -= np.clip((x + 120) / 54, 0, 1) * 37
    else:
        h += np.clip((-x - 35) / 38, 0, 1) * 14
    p = base + normal * h[..., None]
    if key.startswith("vane"):
        p[..., 1] = s * np.maximum(
            abs(p[..., 1]), 24 + 22 * np.clip((-p[..., 0] - 165) / 44, 0, 1)
        )
    else:
        p[..., 0] = np.where(p[..., 0] < -64, -64 + (p[..., 0] + 64) * 0.22, p[..., 0])
        p[..., 2] += np.maximum(0, 142 - p[..., 2]) * 0.69
    shade = (
        0.33
        + 0.43 * t
        + 0.11 * spine
        + 0.25 * edge
        + 0.08 * v
        - 0.18 * nick
        + 0.048 * np.cos(u * 7 + c)
    )
    sc.panel(key, sc.stone, p, shade)


def carapace():
    sc.orb("chest", sc.fold, (-31, 0, 151), (182, 118, 87), 25, 42, 0.031)
    sc.orb("chest", sc.fold, (-151, 0, 156), (66, 105, 73), 21, 30, 0.054)
    # Flexible underwing, filling the arch between front and rear covers.
    sc.tube(
        "chest",
        sc.fold,
        [
            (-220, 0, 164, 22, 32),
            (-171, 0, 177, 128, 59),
            (-96, 0, 184, 158, 80),
            (-40, 0, 189, 175, 88),
            (32, 0, 184, 161, 80),
            (109, 0, 163, 126, 69),
            (163, 0, 154, 56, 32),
        ],
        32,
        46,
        (0, 0, 1),
        0.027,
    )
    for s, side in [(1, "l"), (-1, "r")]:
        # Scutes fan away from the crown. The rear assembly opens at impact.
        for j, (start, end, panels) in enumerate(
            [
                (0.94, 1.654, [(-216, 68), (-139, 72), (-35, 70), (47, 71), (118, 54)]),
                (0.57, 1.334, [(-201, 74), (-121, 59), (-24, 91), (66, 73), (132, 50)]),
                (0.18, 1.01, [(-218, 61), (-143, 84), (-37, 72), (44, 89), (115, 56)]),
                (0.002, 0.64, [(-186, 82), (-108, 56), (-24, 88), (73, 78)]),
            ]
        ):
            for x, width in panels:
                rear = x < -80
                tile(
                    "vane_" + side if rear else "chest",
                    s,
                    x,
                    width,
                    start,
                    end + 0.045 * np.sin(x * 0.078),
                    (-21 if rear else 23) + 12 * np.cos(x * 0.054),
                )
        for j in range(4):
            x = -119 - j * 32
            sc.leaf(
                "vane_" + side,
                [
                    (x + 6, 32 * s, 255 - j * 3, 2, 1),
                    (x - 22, 34 * s, 275 - j * 3, 18, 8),
                    (x - 43, 30 * s, 277 - j * 5, 13, 9),
                    (x - 76, 24 * s, 293 - j * 7, 0.1, 0.1),
                ],
                (0, 0.29 * s, 1),
                12,
                16,
            )
        # Domed backing under each mobile half of the rear shell.
        x, a = np.meshgrid(
            np.linspace(-250, -68, 14), np.linspace(0.026, 1.51, 25), indexing="ij"
        )
        normal = np.stack([0 * x, s * np.sin(a), np.cos(a)], axis=-1)
        outer = shell_point(x, a, s) - normal * 3.1
        inner = outer - normal * 19
        sc.panel(
            "vane_" + side,
            sc.fold,
            np.concatenate([outer, inner[:, ::-1], outer[:, :1]], 1),
        )
        # Short ribbed joint between shields, below the mobile lips.
        for j in range(5):
            a = 0.155 + j * 0.31
            normal = np.array([0, s * np.sin(a), np.cos(a)])
            c = shell_point(np.array(-52.0), np.array(a), s)
            sc.leaf(
                "chest",
                [
                    (x, *(c[1:] + normal[1:] * rise), w, h)
                    for x, w, h, rise in [
                        (-31, 16, 5, -12),
                        (-43, 30, 7, -5),
                        (-57, 31, 6, -3),
                        (-68, 21, 6, -6),
                        (-75, 0.1, 0.1, -11),
                    ]
                ],
                tuple(normal),
                10,
                16,
                sc.fold,
            )
        # Rear points around the light well.
        for j in range(4):
            z = 236 - 29 * j
            sc.leaf(
                "vane_" + side,
                [
                    (-207, 119 * s, z + 11, 1, 1),
                    (-234, 95 * s, z + 3, 28, 12),
                    (-249, 68 * s, z - 7, 25, 11),
                    (-253, 48 * s, z - 19, 18, 7),
                    (-259, 36 * s, z - 41, 0.1, 0.1),
                ],
                (-1, s * 0.25, 0.3),
                15,
                20,
            )
        for j in range(4):
            x = 161 - j * 21
            sc.leaf(
                "chest",
                [
                    (x - 24, 63 * s, 249, 1, 0.4),
                    (x, 91 * s, 237, 17, 8),
                    (x + 18, 121 * s, 219 - j * 4, 24, 10),
                    (x + 24, 148 * s, 188 - j * 2, 15, 7),
                    (x + 29, 165 * s, 162 - j * 2, 0.1, 0.1),
                ],
                (0.74, s * 0.44, 0.65),
                14,
                20,
            )
    # Cradle is organic, recessed below two independently hinged shields.
    sc.orb("organ", sc.cuticle, (-207, 0, 162), (38, 42, 72), 19, 28, 0.04)
    sc.orb("organ", sc.glow, (-219, 0, 168), (34, 31, 58), 19, 28, 0.055)
    for sign in (-1, 1):
        for j in range(5):
            z = 117 + 20 * j
            sc.tube(
                "organ",
                sc.eye,
                [
                    (-223, 33 * sign, z + 12, 1, 1),
                    (-243, 24 * sign, z + 6, 3, 3),
                    (-251, 13 * sign, z - 6, 1.9, 1.4),
                    (-252, 4 * sign, z - 18, 0.1, 0.1),
                ],
                9,
                9,
                (-1, 0, 0),
            )
        sc.leaf(
            "organ",
            [
                (-239, 5 * sign, 112, 0.3, 0.2),
                (-251, 9 * sign, 155, 4, 4),
                (-249, 8 * sign, 189, 4, 3),
                (-235, 2 * sign, 219, 0.2, 0.1),
            ],
            (-1, 0, 0),
            15,
            14,
            sc.eye,
        )
    for j in range(3):
        x = -56 - 34 * j
        sc.leaf(
            "chest",
            [
                (x + 33, 0, 236, 1, 0.2),
                (x + 18, 0, 260 - j * 3, 18, 9),
                (x - 15, 0, 259 - j * 4, 19, 10),
                (x - 32, 0, 234 - j * 4, 1, 0.3),
            ],
            (0, 0, 1),
            11,
            16,
        )


def face():
    start = len(sc.parts)
    sc.face()
    for s in (-1, 1):
        for i in range(3):
            sc.leaf(
                "head",
                [
                    (163, 35 * s, 85, 1, 0.5),
                    (180, 42 * s, 82 - i * 5, 11, 8),
                    (201, (43 - i * 4) * s, 77 - i * 3, 10, 7),
                    (210, (35 - i * 2) * s, 65 - i * 1.6, 6, 4),
                    (218, (27 - i * 3) * s, 57 - i, 0.15, 0.12),
                ],
                (1, 0.5 * s, 0.13),
                13,
                18,
            )
        for j in range(5):
            y = (9 + j * 4.2) * s
            x = 219 - j * 2.4
            z = 55 + j * 1.94
            sc.tube(
                "head",
                sc.stone,
                [
                    (x - 3, y, z + 6, 1.5, 1.5),
                    (x, y, z, 1.2, 1.25),
                    (x + 1, y - s, z - 3, 0.07, 0.07),
                ],
                5,
                8,
            )
    for key, mat, p, *_ in sc.parts[start:]:
        p[:] = (p - [165, 0, 99]) * [1.14, 1.265, 1.132] + [170, 0, 98]
        if key == "jaw":
            p[:, 2] += np.maximum(0, 52 - p[:, 2]) * 0.14
    for k, (eye, axis) in sc.eye_frames.items():
        sc.eye_frames[k] = (
            (eye - [165, 0, 99]) * [1.14, 1.265, 1.132] + [170, 0, 98],
            sc.norm(axis * [1.14, 1.265, 1.132]),
        )


def leg_set():
    i = len(sc.parts)
    sc.leg()
    proto = sc.parts[i:]
    del sc.parts[i:]
    for row in placements:
        for s, side in [(1, "l"), (-1, "r")]:
            transform = place(row, s)
            hip = np.array(placements[row][3]) * [1, s, 1]
            knee = transform([137, 167, 89])
            mid = hip * 0.39 + knee * 0.61
            sc.tube(
                row + "_femur_" + side,
                sc.fold,
                [
                    (*hip, 17, 15),
                    (*mid, 31, 27),
                    (*knee, 26, 22),
                    (*(knee + (knee - mid) * 0.38), 10, 13),
                ],
                15,
                19,
                (0, 0, 1),
                0.072,
            )
            sc.orb(
                row + "_femur_" + side,
                sc.fold,
                transform([135, 162, 100]),
                (40, 38, 33),
                17,
                22,
                0.046,
            )
            # Rounded, ribbed joint lining, carried by the upper leg.
            for j in range(3):
                z = 117 - j * 8
                sc.tube(
                    row + "_femur_" + side,
                    sc.fold,
                    [
                        (*transform([135, 162, z + 8]), 29 + j * 3, 32 + j * 3),
                        (*transform([135, 162, z + 2]), 36 + j * 3, 40 + j * 3),
                        (*transform([135, 162, z - 4]), 37 + j * 3, 41 + j * 3),
                        (*transform([135, 162, z - 9]), 31 + j * 3, 36 + j * 3),
                    ],
                    8,
                    28,
                    (1, 0, 0),
                    0.042,
                )
            for key, mat, p, fs, uv, shade in proto:
                if "femur" in key:
                    continue
                q = p.copy()
                if "tibia" in key and mat == sc.stone:
                    # Roll both wings of the greave to wrap the calf.
                    a = (q[:, 1] - 168) / 55
                    q[:, 0] -= 13 * a * a + 6
                    q[:, 1] = 168 + 50 * np.sin(1.37 * a)
                    q[:, 2] += 4 * np.sin(np.abs(a) * pi) - 4 * a * a
                name = row + "_" + key.split("_")[1] + "_" + side
                sc.parts.append((name, mat, transform(q), fs, uv, shade))


def build():
    sc.build()
    sc.parts[:] = [p for p in sc.parts if p[0] == "chest" and p[1] != sc.moss]
    # The underside ends in a soft joint seat at the shoulder.
    for key, mat, p, fs, uv, shade in sc.parts:
        if mat == sc.stone:
            x, y, z = p.T
            p[:, 2] += (
                np.clip((abs(y) - 100) / 31, 0, 1) * np.maximum(0, 151 - z) * 0.37
            )
        if mat == sc.cuticle and np.max(np.abs(p[:, 1])) < 109 and p[:, 2].mean() < 110:
            p[:, 1] *= 1.12 + 0.08 * np.clip((91 - abs(p[:, 1])) / 23, 0, 1)
        if mat == sc.iron:
            x, y, z = p.T
            p[:, 0] -= 0.75 * np.sin(y * 0.47 + z * 0.37) * np.cos(z * 0.54)
            shade[:] = np.clip(
                0.77 * shade + 0.16 * sc.rng.standard_normal(len(shade)), 0.22, 1.55
            )
    for key, mat, p, *_ in sc.parts:
        if mat == sc.stone:
            p[:, 0] = np.where(p[:, 0] < -24, -24 + (p[:, 0] + 24) * 0.27, p[:, 0])
    carapace()
    for key, mat, p, *_ in sc.parts:
        if key.startswith("vane_"):
            p[:, 0] = np.where(p[:, 0] > -89, -89 + (p[:, 0] + 89) * 0.27, p[:, 0])
        elif key == "chest" and mat == sc.stone:
            p[:, 2] += (
                np.clip((abs(p[:, 1]) - 117) / 25, 0, 1)
                * np.maximum(0, 139 - p[:, 2])
                * 0.52
            )
    # Tapered free lips extend past the mobile edge. Leave room beneath each
    # scale for the rear assembly to slide outwards as the back opens.
    for sign in (-1, 1):
        for j in range(5):
            t, b = np.meshgrid(
                np.linspace(0, 1, 13), np.linspace(0, 2 * pi, 29), indexing="ij"
            )
            u, v = np.cos(b), np.sin(b)
            f = 0.69 + 0.38 * np.sin(pi * t) - 0.61 * t**4
            x = (
                (-14 + 5 * np.sin(j))
                - (92 + 8 * np.sin(j * 3.7)) * t
                + 12 * u * np.sin(3 * t + j)
                - 6 * (1 - u * u) * t**3
            )
            a = 0.21 + j * 0.297 + 0.226 * u * f - 0.169 * t + 0.172 * np.sin(pi * t)
            a += 0.02 * np.sin(u * 6 + j * 4) * t**3
            a = np.maximum(a, 0.011)
            level = np.clip((t - 0.05) / 0.58, 0, 1)
            h = (
                -7
                + 38 * level
                + 4 * v * f
                + (4.2 * np.exp(-((u / 0.22) ** 2)) - 9 * u**2) * f
            )
            h += np.sin(6 * u - 3 * t + j) * 1.5 + 3 * np.sin(pi * t)
            p = (
                shell_point(x, a, sign)
                + np.stack([0 * x, sign * np.sin(a), np.cos(a)], axis=-1) * h[..., None]
            )
            shade = (
                0.57
                + 0.19 * t
                + 0.12 * v
                + 0.14 * (abs(u) > 0.76)
                - 0.12 * np.cos(5 * u + t)
            )
            sc.panel("chest", sc.stone, p, shade)
    face()
    leg_set()
    # Sparse velvet along broken lips. Place only on the outward-facing layer.
    for side, s in (("l", 1), ("r", -1)):
        for bone in ["chest", "vane_" + side]:
            pts = np.concatenate(
                [p for k, m, p, *_ in sc.parts if k == bone and m == sc.stone]
            )
            pts = pts[
                (pts[:, 1] * s > 27) & (pts[:, 2] > 211) & (abs(pts[:, 0] + 51) > 37)
            ]
            for j in range(14):
                x = 42 + 8 * j if bone == "chest" else -136 - 6 * j
                y = s * (54 + 37 * np.sin(j * 0.19) + 7 * np.cos(j * 0.88))
                t = np.array([x, y, 299 - 0.18 * abs(x)])
                best = pts[np.sum((pts - t) ** 2, axis=1).argmin()]
                for i in range(4):
                    w = sc.rng.uniform(1.45, 3.8)
                    sc.orb(
                        bone,
                        sc.moss,
                        best + sc.rng.normal(0, [3, 2, 1.0]),
                        (1.65 * w, 1.19 * w, 0.85 * w),
                        4,
                        7,
                        0.22,
                    )
