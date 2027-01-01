"""Queen in centimetres, +X towards the entrance before world placement."""

import numpy as np
import sculpt as sc
from glaze import veil, capsule, larva, silk, core
from sculpt import sweep, ivory, horn, skin, norm
from math import pi

joints = {}
mounts = {}
limbs = {}
sides = [("L", 1), ("R", -1)]
center = np.array([-817.0, 0, 284.0])
radii = np.array([623.0, 341.0, 241.0])
eggs = []
shift = np.array([178.0, 0, 0])


def joint(name, p, parent="root"):
    joints[name] = (np.array(p, dtype=float), parent)
    return name


def tube(key, mat, rows, axis=(0, 0, 1), n=14, m=14, flute=0.1, fold=0):
    return sweep(key, mat, rows, normal=axis, n=n, m=m, flute=flute, fold=fold)


def ell(key, mat, c, r, n=10, m=14):
    u = np.linspace(0.001, pi - 0.001, n + 1)[:, None]
    t = np.linspace(0, 2 * pi, m + 1)[None, :]
    d = np.stack(
        [np.sin(u) * np.sin(t), np.sin(u) * np.cos(t), -np.cos(u) + 0 * t], axis=2
    )
    p = c + d * r
    mask = np.ones((*p.shape[:2], 4))
    mask[..., 1:3] = 0
    mask[..., 3] = 0.025 + 0.83 * np.clip((0.55 - d[:, :, 2]) * 0.81, 0, 1) ** 1.5
    sc.add(key, mat, p, mask)
    return p


def inherited():
    sc.study = True
    sc.face()
    joint("root", (0, 0, 0), None)
    joint("chest", (-207, 0, 346))
    joint("brood", center)
    for k, (p, parent) in sc.bones.items():
        if k != "root":
            joint(k, p + shift, "chest" if parent == "root" else parent)
    for _, _, _, p, _ in sc.panels:
        p += shift
    first = len(sc.panels)
    sc.claw()
    original = sc.panels[first:]
    del sc.panels[first:]
    for side, s in sides:

        def stretched(p):
            q = p.copy()
            q[..., 1] += np.maximum(0, p[..., 1] - 364) * 0.90
            q[..., 2] += np.maximum(0, p[..., 1] - 364) * 0.091
            return q + np.array([105.0, -4, 0])

        for k in ("upper_arm", "forearm", "sickle"):
            p, par = sc.bones[k]
            joint(
                k + "_" + side,
                stretched(p) * [1, s, 1],
                "chest" if par == "root" else par + "_" + side,
            )
        for _, k, mat, p, mask in original:
            q = stretched(p) * [1, s, 1]
            sc.panels.append(
                ("Claw", k + "_" + side, mat, q[:, ::s].copy(), mask[:, ::s].copy())
            )
    sc.module = "Body"


def sack(t, a, h=0):
    return center + (radii + h) * np.array(
        [np.sin(t), np.cos(t) * np.sin(a), np.cos(t) * np.cos(a)]
    )


def bridge(
    key, mat, a, b, width, bend=(0, 0, 0), axis=(0, 0, 1), profile=None, **kwargs
):
    if profile is None:
        profile = [(0, 0.82), (0.18, 1), (0.62, 0.67), (0.88, 0.52), (1, 0.73)]
    rows = []
    for f, w in profile:
        p = a * (1 - f) + b * f + np.sin(f * pi) * np.array(bend)
        rows.append((*p, width * w, width * w * 0.82))
    return tube(key, mat, rows, axis, **kwargs)


def neck():
    spine = [
        (-455, 0, 339, 124, 94),
        (-327, 0, 326, 113, 84),
        (-245, 0, 324, 84, 65),
        (-157, 0, 357, 71, 62),
        (-55, 0, 415, 88, 68),
        (26, 0, 448, 118, 74),
        (82, 0, 458, 101, 64),
        (153, 0, 459, 44, 37),
    ]
    tube("chest", horn, spine, n=38, m=32, flute=0.19, fold=0.043)
    for j in range(10):
        x = 126 - j * 54
        z = np.interp(
            x, [-400, -320, -208, -110, 10, 135], [471, 431, 398, 456, 526, 510]
        )
        width = np.interp(x, [-400, -200, -75, 25, 135], [90, 52, 79, 107, 48])
        for side, s in sides:
            for k in range(2):
                w = width * (0.72 if k else 0.95)
                y = s * w * (0.26 + 0.54 * k)
                dz = -32 * k
                tube(
                    "chest",
                    ivory if not k else horn,
                    [
                        (x + 51, y * 0.34, z - 44 + dz, 8, 7),
                        (x - 1, y * 0.86, z - 18 + dz, w * 0.58, 23),
                        (x - 47, y, z + dz, w * 0.49, 16),
                        (x - 99, y * 0.86, z + dz + 8, w * 0.20, 6),
                        (x - 142, y * 0.69, z + dz + 27, 0.01, 0.01),
                    ],
                    n=12,
                    m=12,
                    flute=0.17,
                )
    for side, s in sides:
        for i in range(4):
            rows = [
                (x, (r - 6) * s, z - 0.58 * d + i * 13, 14, 9)
                for x, _, z, r, d in spine
            ]
            tube("chest", horn, rows, axis=(0, s, 0.1), n=24, m=10, flute=0.15)


def clutch():
    # Ellipsoidal membrane and three-dimensional sphere packing, with a clear
    # shell margin and a corridor under each leg socket.
    u = np.linspace(-pi / 2 + 0.0001, pi / 2 - 0.0001, 55)
    a = np.linspace(0, 2 * pi, 81)
    p = np.array([[sack(t, k) for k in a] for t in u])
    sc.add("brood", veil, p)
    rng = np.random.default_rng(551)
    roots = np.array([v[0] for v in mounts.values()])
    # Check containment against support planes over a subdivided sphere.
    axes = np.array(
        [
            [np.sin(t), np.cos(t) * np.sin(a), np.cos(t) * np.cos(a)]
            for t in np.linspace(-pi / 2, pi / 2, 19)
            for a in np.linspace(0, 2 * pi, 38)
        ]
    )
    bounds = np.linalg.norm(axes * radii, axis=1)
    centres = np.zeros((178, 3))
    sizes = np.zeros(len(centres))
    for j in range(13000):
        if len(eggs) == len(centres):
            break
        r = rng.uniform(47, 76) if j < 1300 else rng.uniform(27, 52)
        d = norm(rng.normal(size=3)) * rng.uniform(0.24, 0.90)
        c = center + d * radii
        if np.max(axes @ (c - center) + r * 1.04 - bounds) > -5:
            continue
        if np.min(np.linalg.norm(c - roots, axis=1)) < r + 54:
            continue
        i = len(eggs)
        if i and np.any(
            np.linalg.norm(centres[:i] - c, axis=1) < (r + sizes[:i]) * 1.025
        ):
            continue
        centres[i] = c
        sizes[i] = r
        eggs.append((c, r))
    for i, (c, r) in enumerate(eggs):
        ell("brood", capsule, c, r * np.array([1.0, 0.95, 1.02]), 12, 16)
        # Curled body against an off-centre, luminous yolk.
        angle = rng.uniform(-1.3, 1.3)
        sign = 1 if c[1] > 0 else -1

        def inside(x, y, z):
            return c + r * np.array(
                [
                    np.cos(angle) * x + np.sin(angle) * z,
                    y * sign,
                    np.cos(angle) * z - np.sin(angle) * x,
                ]
            )

        ell(
            "brood",
            core,
            inside(0, -0.17, -0.16),
            r * np.array([0.49, 0.45, 0.48]),
            7,
            10,
        )
        if r > 35:
            tube(
                "brood",
                larva,
                [
                    (*inside(x, y, z), r * w, r * w * 0.8)
                    for x, y, z, w in [
                        (-0.28, 0.26, 0.23, 0.02),
                        (-0.21, 0.35, 0.23, 0.32),
                        (0.11, 0.42, 0.33, 0.23),
                        (0.39, 0.4, 0.06, 0.12),
                        (0.32, 0.43, -0.28, 0.10),
                        (-0.09, 0.39, -0.48, 0.01),
                    ]
                ],
                axis=(0, 1, 0),
                n=12,
                m=8,
                flute=0.13,
            )
    for side, s in sides:
        for i in range(19):
            rows = []
            for t in np.linspace(-1.42, 1.42, 42):
                a = (
                    0.32
                    + i * 0.133
                    + 0.18 * np.sin(t * 5 + i * 2.7)
                    + 0.21 * np.cos(t * 2.7 + i)
                )
                for root in roots[roots[:, 1] > 0]:
                    x = sack(t, a)[0]
                    w = np.exp(-(((x - root[0]) / 148) ** 4))
                    edge = (0.73 + 0.02 * i) if i < 10 else (2.12 + 0.023 * (i - 11))
                    a = (1 - w) * a + w * (edge + 0.056 * np.sin(10 * t + i))
                q = sack(t, s * a, 5 + 2 * np.sin(t * 13 + i))
                rows.append((*q, 0.56 + 0.27 * np.sin(t * 24 + i), 0.64))
            tube("brood", silk, rows, n=54, m=5, flute=0)


def cuirass():
    # A thin keeled blade wrapped onto the ellipsoid, widening at its root.
    for j, t in enumerate(np.linspace(-1.32, 1.26, 9)):
        for side, s in sides:
            for rank in [0, 1]:
                span = (1.79 + 0.27 * np.sin(2.6 * j)) if not rank else 1.17
                u = np.linspace(0, 1, 25)[:, None]
                theta = np.linspace(0, 2 * pi, 17)[None, :]
                width = (
                    (0.14 if not rank else 0.056)
                    * (1 - u**1.3)
                    * (0.72 + 0.28 * np.sin(pi * u))
                )
                x = (
                    t
                    + 0.115
                    - 0.345 * u
                    - 0.052 * np.sin(4 * u)
                    + width * np.cos(theta)
                    + rank * 0.093
                )
                a = (0.001 + span * u) + 0 * theta
                ridge = np.exp(-((np.cos(theta) / 0.20) ** 2))
                h = (
                    12
                    + rank * 6
                    + 19 * np.sin(u * pi)
                    + (1 - u**2) * (11 + ridge * 13) * np.sin(theta)
                )
                p = center + (radii + h[..., None]) * np.stack(
                    [np.sin(x), s * np.cos(x) * np.sin(a), np.cos(x) * np.cos(a)],
                    axis=2,
                )
                mask = np.ones((*p.shape[:2], 4))
                mask[..., 0] = 0.72 + 0.22 * np.sin(theta) - 0.12 * np.cos(5 * theta)
                mask[..., 1] = np.abs(np.cos(theta)) ** 11
                mask[..., 2] = ridge
                sc.add("brood", ivory if not rank else horn, p[:, ::s], mask[:, ::s])
    for t in np.linspace(-1.33, 1.23, 14):
        tube(
            "brood",
            ivory,
            [
                (*sack(t + dx, 0, h), w, d)
                for dx, h, w, d in [
                    (0.15, -3, 19, 7),
                    (0.03, 27, 51, 17),
                    (-0.09, 36, 32, 12),
                    (-0.23, 43, 0.01, 0.01),
                ]
            ],
            n=12,
            flute=0.20,
        )
    for i in range(4):
        tube(
            "brood",
            ivory if i < 3 else horn,
            [
                (-1370 - i * 30, 0, 300 - i * 6, 83 - i * 9, 53 - i * 6),
                (-1432 - i * 27, 0, 293 - i * 6, 64 - i * 11, 45 - i * 8),
                (-1504 - i * 23, 0, 271 - i * 8, 0.05, 0.05),
            ],
            flute=0.21,
        )


def segment(key, a, b, r, s):
    d = norm(b - a)
    outer = norm(np.array([0, s, 0.38]) - d * (d @ [0, s, 0.38]))
    cross = np.cross(outer, d)
    axis = tuple(outer)
    pull = r * 0.23 * outer
    bridge(
        key,
        horn,
        a - d * r * 0.28,
        b + d * r * 0.28,
        r,
        pull,
        axis,
        [(0, 0.55), (0.12, 1), (0.41, 0.70), (0.75, 0.49), (0.91, 0.55), (1, 0.45)],
        n=18,
        m=16,
        flute=0.22,
        fold=0.026,
    )
    for j in (-1, 0, 1):
        v = outer * (0.76 - 0.30 * abs(j)) + cross * 0.49 * j
        rows = []
        for f, w, h in [
            (-0.075, 0.07, 0.29),
            (0.016, 0.44, 0.62),
            (0.13, 0.74, 0.96),
            (0.43, 0.48, 0.87),
            (0.77, 0.21, 0.56),
            (0.91, 0.012, 0.39),
        ]:
            p = a + (b - a) * f + v * r * h
            rows.append((*p, r * w * (0.92 if not j else 0.57), r * w * 0.42))
        tube(key, ivory if j == 0 else horn, rows, axis, n=14, m=12, flute=0.24)
    for j in [-1, 1]:
        bridge(
            key,
            skin,
            a + cross * j * 0.47 * r,
            b + cross * j * 0.37 * r,
            r * 0.13,
            -outer * r * 0.62,
            axis,
            n=9,
            m=7,
            fold=0.055,
        )
    bridge(
        key,
        horn,
        b - d * r * 0.49,
        b + d * r * 0.29,
        r * 0.68,
        axis=axis,
        profile=[(0, 0.66), (0.32, 1.04), (0.85, 0.91), (1, 0.57)],
        n=8,
        m=12,
        flute=0.26,
        fold=0.076,
    )


def legs():
    # Hip, knee and ankle. Femur and shank are also the two links for ceiling IK.
    for side, s in sides:
        for i, (base, knee, foot) in enumerate(
            [
                ((-51, 104, 412), (69, 298, 246), (218, 380, 43)),
                ((-353, 256, 328), (-431, 439, 235), (-335, 563, 43)),
                ((-793, 375, 323), (-916, 532, 220), (-1042, 624, 43)),
                ((-1230, 282, 312), (-1347, 428, 210), (-1477, 503, 43)),
            ]
        ):
            code = str(i + 1) + "_" + side
            a, b, c = [np.array(p, float) * [1, s, 1] for p in (base, knee, foot)]
            sign = 1 if i < 2 else -1
            if s < 0:
                c[0] -= 78 * sign
                b[0] -= 29 * sign
            parent = "chest" if i == 0 else "brood"
            k = joint("thigh_" + code, a, parent)
            sh = joint("shin_" + code, b, k)
            toe = joint("foot_" + code, c, sh)
            mounts[code] = (a, b, c)
            # The flared saddle starts inside the thorax or the wall of the egg sac.
            start = (
                a + np.array([-53, -s * 83, -9])
                if i == 0
                else a + np.array([12, -s * 85, -4])
            )
            bridge(
                parent,
                horn,
                start,
                a + [0, s * 18, -19],
                58,
                (0, 0, 17),
                profile=[(0, 0.75), (0.33, 1.16), (0.74, 0.97), (1, 0.38)],
                flute=0.23,
                fold=0.042,
            )
            for j in [-1, 0, 1]:
                p = start + [j * 36, 0, 55]
                q = a + [j * 24, 53 * s, -9]
                bridge(
                    parent,
                    ivory if j in (0, -1) else horn,
                    p,
                    q,
                    38,
                    (0, 0, 29),
                    profile=[(0, 0.22), (0.27, 1.08), (0.64, 0.92), (1, 0.025)],
                    flute=0.19,
                )
            segment(k, a, b, 40, s)
            segment(sh, b, c, 31, s)
            for j in [-1, 1]:
                y = j * 13
                tube(
                    toe,
                    horn,
                    [
                        (*(c + v), w, h)
                        for v, w, h in [
                            ([-sign * 22, 0, 13], 14, 16),
                            ([0, y * 0.42, 0], 18, 19),
                            ([sign * 26, y, 6], 14, 15),
                            ([sign * 55, y * 1.38, -9], 9, 10),
                            ([sign * 76, y * 1.56, -43], 0.04, 0.04),
                        ]
                    ],
                    n=13,
                    m=12,
                    flute=0.18,
                )
                bridge(
                    toe,
                    ivory,
                    c + [0, y * 0.54, 9],
                    c + [sign * 39, y * 1.13, 8],
                    12,
                    (0, 0, 10),
                    profile=[(0, 0.15), (0.54, 1), (1, 0.02)],
                    n=8,
                    m=8,
                )
        a, b, c = [
            np.array(p, float) * [1, s, 1]
            for p in [(21, 48, 407), (125, 112, 278), (254, 67, 234)]
        ]
        k = joint("nurse_" + side, a, "chest")
        hand = joint("palm_" + side, b, k)
        segment(k, a, b, 19, s)
        segment(hand, b, c, 14, s)
        for j in [-1, 1]:
            tube(
                hand,
                horn,
                [
                    (*c, 11, 10),
                    (280, s * 53, 222 + j * 9, 9, 7),
                    (293, s * 35, 214 + j * 15, 6, 6),
                    (313, s * 13, 214 + j * 8, 0.01, 0.01),
                ],
                n=12,
                m=10,
            )
    joint("offering", (311, 0, 242), "chest")
    ell("offering", capsule, np.array([311, 0, 242]), np.array([37, 37, 39]), 20, 28)
    ell("offering", core, np.array([311, 0, 239]), 23, 12, 16)


def assemble():
    inherited()
    neck()
    legs()
    clutch()
    cuirass()
