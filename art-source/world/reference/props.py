"""Repair bay, stores, cave scatter and silhouettes at the edge of the map."""

import random
from math import cos, pi, sin, tau

import common
import outlook
from corekit import Layout, meters, read
from forms import polar, rect, steps
from mathutils import Vector
from metal import block, pipe
from service import A, D, L, R, U, W, Z, bolts, rod, strap

NAME = "props"
MILL = True


def weld(p):
    block(p, A, (0, 0, 0.419), (0.873, 0.566, 0.594), radius=0.059, collision=True)
    block(p, R, (0, 0, 0.476), (0.896, 0.588, 0.408), radius=0.034)
    block(p, D, (0.46, 0, 0.466), (0.041, 0.537, 0.395))
    strap(p, 0, 0, 0.705, 0.186)
    for s in (-1, 1):
        for x in (-0.318, 0.318):
            rod(p, U, (x, 0.216 * s, 0.134), (x, 0.309 * s, 0.134), 0.135, 24)
            rod(p, Z, (x, 0.306 * s, 0.134), (x, 0.321 * s, 0.134), 0.083)
        for z in (0.378, 0.534):
            rod(p, "Brass", (0.472, s * 0.141, z), (0.528, s * 0.141, z), 0.055)
            rod(p, U, (0.509, s * 0.141, z), (0.542, s * 0.141, z), 0.039)
        for j in range(7):
            block(
                p,
                D,
                (-0.273 + 0.09 * j, s * 0.3, 0.485),
                (0.046, 0.026, 0.267),
                pitch=-14,
            )
    # Current dial, lead terminals and separate ground clamp.
    for i in range(2):
        rod(
            p,
            A,
            (0.475, 0.102 * i - 0.205, 0.61),
            (0.501, 0.102 * i - 0.205, 0.61),
            0.043,
            20,
        )
        rod(
            p,
            Z,
            (0.501, 0.102 * i - 0.205, 0.61),
            (0.515, 0.102 * i - 0.205, 0.61),
            0.031,
            20,
        )
    block(p, "Badge", (0.46, 0, 0.61), (0.041, 0.172, 0.074))
    bolts(p, 0.486, 0, 0.463, 0.233, 0.159)


def hood(p):
    for s in (-1, 1):
        block(p, "Locker", (-0.056, 0.118 * s, 0.149), (0.175, 0.025, 0.243), pitch=12)
        rod(p, "Brass", (-0.031, s * 0.118, 0.181), (-0.031, s * 0.149, 0.181), 0.028)
    block(p, "Locker", (0.06, 0, 0.149), (0.071, 0.257, 0.293), pitch=9, radius=0.032)
    block(p, D, (0.104, 0, 0.181), (0.041, 0.226, 0.139), pitch=9)
    block(p, "Grease", (0.127, 0, 0.185), (0.013, 0.201, 0.101), pitch=9)
    for i in range(5):
        p.box(U, (0.081, -0.048 + i * 0.024, 0.061), (0.017, 0.011, 0.036))
    bolts(p, 0.119, 0, 0.186, 0.103, 0.057, 0.006)


def hose(p):
    path = [
        (0.542, 0.141, 0.378),
        (0.676, 0.141, 0.313),
        (0.727, 0.014, 0.112),
        (0.776, -0.261, 0.037),
    ]
    path.extend(
        [
            (
                0.88 + 0.416 * sin(3 * t * tau),
                -0.731 + 0.373 * cos(3 * t * tau),
                0.035 + 0.065 * t,
            )
            for t in steps(p.N * 5)
        ]
    )
    path.extend(
        [
            (1.57, -0.186, 0.035),
            (1.86, 0.519, 0.03),
            (2.36, 0.986, 0.036),
            (2.61, 1.236, 0.051),
        ]
    )
    pipe(p, U, path, 0.024, p.N + 1)
    rod(p, R, path[-1], (2.94, 1.406, 0.066), 0.057)
    rod(p, "Brass", (2.93, 1.4, 0.066), (3.126, 1.53, 0.145), 0.032)


def patch(p):
    block(p, "Locker", (0, 0, 0), (0.115, 3.8, 3.94), radius=0.04)
    for s in (-1, 1):
        block(p, D, (-0.07, 1.8 * s, 0), (0.062, 0.103, 3.868))
        for j in range(9):
            rod(
                p,
                Z,
                (-0.095, 1.8 * s, -1.76 + 0.438 * j),
                (-0.127, 1.8 * s, -1.76 + 0.438 * j),
                0.035,
                6,
            )
        for j in range(4):
            block(
                p,
                "Parker",
                (-0.06, 0.857 * s, 0.923 * j - 1.397),
                (0.049, 1.621, 0.875),
            )
    block(p, "Badge", (-0.103, 0.913, 0.42), (0.039, 0.457, 0.294))


def tools(p):
    block(p, "Locker", (0, 0, 0), (0.093, 1.935, 1.013))
    block(p, A, (0.207, 0, 0.49), (0.51, 1.81, 0.06))
    block(p, L, (0.361, 0, 0.44), (0.114, 1.55, 0.058))
    block(p, R, (0.45, 0, 0.466), (0.041, 1.81, 0.122))
    # A cantilever carries a second strip beyond the rack to the bench edge.
    for sign in (-1, 1):
        block(p, A, (0.77, sign * 0.68, 0.498), (0.96, 0.065, 0.058))
        rod(p, Z, (0.218, sign * 0.68, 0.517), (0.407, sign * 0.68, 0.517), 0.041)
    block(p, D, (1.18, 0, 0.462), (0.207, 1.58, 0.072))
    block(p, L, (1.18, 0, 0.417), (0.129, 1.455, 0.026))
    block(p, R, (1.27, 0, 0.442), (0.032, 1.596, 0.111))
    for j in range(8):
        y = -0.786 + 0.225 * j
        z = -0.12 - 0.031 * j
        rod(p, A, (0.035, y, 0.30), (0.175, y, 0.30), 0.017)
        rod(p, Z, (0.139, y, z), (0.139, y, 0.30), 0.027)
        rod(p, "Brass", (0.108, y, 0.30), (0.161, y, 0.30), 0.057, 16)
        rod(p, U, (0.158, y, 0.30), (0.166, y, 0.30), 0.028, 16)
        if j < 4:
            rod(p, R if j % 2 else D, (0.139, y, z), (0.139, y, z + 0.158), 0.039)
            rod(p, Z, (0.139, y, z - 0.087), (0.139, y, z), 0.015)
        else:
            for d in (-1, 1):
                pipe(
                    p,
                    Z,
                    [
                        (0.139, y, z + 0.061),
                        (0.139, y + d * 0.052, z),
                        (0.139, y + d * 0.064, z - 0.058),
                    ],
                    0.024,
                    p.N + 2,
                )
    bolts(p, 0.05, 0, 0, 0.91, 0.46)


def aid(p):
    block(p, "Locker", (0, 0, 0.169), (0.51, 0.317, 0.338), radius=0.033)
    block(p, W, (0, 0, 0.309), (0.525, 0.329, 0.065))
    strap(p, 0, 0, 0.339, 0.087)
    block(p, "Tag", (0.258, 0, 0.153), (0.009, 0.17, 0.184))
    for s in (-1, 1):
        block(p, A, (0.257, s * 0.126, 0.247), (0.031, 0.041, 0.134))


def stand(p):
    for s in (-1, 1):
        y = s * 1.024
        block(p, A, (0, y, 0.036), (0.512, 0.069, 0.072))
        rod(p, D, (0, y, 0.04), (0, y, 2.218), 0.026)
        rod(p, Z, (0, y, 2.163), (0, y, 2.233), 0.041)


def shard(p):
    # Torn membrane. The varying rim and radial splits persist at a distance.
    p.smooth_angle = 53
    for j, (start, span, drop) in enumerate(
        [(0, 141, 1), (151, 64, 0.35), (248, 94, 0.65)]
    ):
        rows = []
        for t in steps(2 * p.N):
            a = start + span * t
            h = (
                0.198
                + 0.058 * cos(13 * t + j)
                + 0.046 * sin(37 * t)
                - 0.113 * (abs(2 * t - 1) ** 3)
            ) * drop
            h = max(0.038, h)
            r = 0.246 + 0.026 * sin(a * 0.089)
            rows.append(
                [
                    polar(r * 0.55, a, -0.012),
                    polar(r * 0.93, a, 0.39 * h),
                    polar(r, a, h),
                    polar(r - 0.018, a, h + 0.009),
                    polar(0.82 * r, a, 0.41 * h),
                    polar(r * 0.41, a, 0.001),
                ]
            )
        p.solid(rows, ["Shell", "Shell", "Chitin", "Chitin", "Chitin", "Shell"])
    for j in range((9, 6, 3)[p.lod]):
        a = j * 137
        pipe(
            p,
            "Chitin",
            [
                polar(0.065, a, 0.01),
                polar(0.198, a + 28, 0.03),
                polar(0.27 + 0.099 * cos(j), a + 42, 0.008),
            ],
            [0.024, 0.016, 0.004],
            5,
        )


def fossil(p):
    for j in range(7):
        u = (j - 3) / 3
        r = 0.064 - 0.032 * u * u
        rod(p, "Shell", (0.033 * j, 0, r), (0.033 * j + 0.041, 0, r), r, 12)
        if p.lod < 2:
            for s in (-1, 1):
                pipe(
                    p,
                    "Chitin",
                    [
                        (0.033 * j, s * r * 0.55, r),
                        (0.033 * j - 0.014, s * r * 1.35, 0.025),
                        (0.033 * j + 0.02, s * r * 1.62, 0.007),
                    ],
                    0.006,
                    5,
                )


def cushion(p):
    p.smooth_angle = 61
    for i in range(7 if not p.lod else 4):
        x, y = 0.19 * cos(i * 2.4), 0.19 * sin(i * 2.4)
        pipe(
            p,
            "Cushion",
            [
                (x, y, -0.021),
                (x, y, 0.04),
                (x, y, 0.078),
                (x, y, 0.091 + 0.04 * cos(i)),
            ],
            [0.107, 0.145, 0.116, 0.026],
            p.N + 3,
        )


def fibre(p):
    for i in range((23, 13, 6)[p.lod]):
        a = tau * i * 0.3819
        r = 0.157 + 0.064 * sin(i)
        pipe(
            p,
            "Fibre",
            [
                (0, 0, -0.013),
                (0.32 * r * cos(a), 0.32 * r * sin(a), 0.198),
                (r * cos(a), r * sin(a), 0.368 + 0.078 * sin(i * 3)),
            ],
            [0.019, 0.011, 0.005],
            5,
        )


def cliff(p):
    for i in range(5):
        h = 45 + 8.8 * sin(1.43 * i)
        p.solid(
            [
                [
                    (x + 10 * j + sin(i + z) * 1.32, y + 2 * sin(z + i), z)
                    for x, y in rect(-6, 6, -6.5, 6.5)
                ]
                for j, z in [(i, 0), (i, 11), (i, 25), (i, h - 3), (i, h)]
            ],
            "Stone",
        )


def bluff(p):
    rng = random.Random(236)
    for j in range(8):
        x = j * 6.37
        h = rng.uniform(14, 19)
        p.solid(
            [
                [
                    (x + dx + off, y + sin(x + z) * 1.41, z + 0.24 * cos(x + y))
                    for dx, y in rect(-5, 5, -11, 11)
                ]
                for z, off in [(-26, 0), (2, -2), (h - 4, 1), (h - 1, 2.1), (h, 1.52)]
            ],
            "Stone",
        )


def river(p):
    p.box("Water", (0, 0, -0.096), (26, 62, 0.19))
    for j in range(6):
        p.box(
            "Foam",
            (11.86 * (-1) ** j, 9.43 * j - 24, 0.017),
            (0.67, 7.42, 0.041),
            yaw=4 * sin(j),
        )


def pier(p):
    for s in (-1, 1):
        block(p, "Stone", (s * 7, 0, 42), (4.5, 7.4, 84), radius=0.71)
        for i in range(6):
            p.beam(A, (-s * 7, 0, 8 + i * 12), (s * 7, 0, 19 + i * 12), 1.08)
        for z in (4, 26, 47, 72, 81):
            block(p, D, (7 * s, 0, z), (5.15, 8.2, 2))
    block(p, "Stone", (0, 0, 1.3), (25, 13, 2.6))
    block(p, "Stone", (0, 0, 82.4), (21, 8.2, 2.4))
    for j in range(3):
        for s in (-1, 1):
            p.beam(A, (s * 7, -3, 81.7), (s * (13 + 2 * j), -3, 73 + 2 * j), 0.49)
            block(p, R, (s * 7, 0, 74 + j * 1.7), (4.97, 7.94, 0.97))
    for k in range(7):
        x = -9 + k * 2.7
        rod(p, D, (x, 0, 83), (x + 0.65 * sin(k), 0.5, 84 + 1.23 * sin(k)), 0.13)


def end(p):
    for j in range(6):
        n = 27.2 + 2.81 * sin(j * 4)
        x = (j - 2.5) * 3
        block(p, "Stone", (x, n / 2, -1), (2.998, n, 2.03), radius=0.083)
        p.box(A, (x, n / 2, -2.36), (0.81, n + 1.79, 1.08))
        for t in range(3):
            rod(
                p,
                A,
                (x - 0.86 + 0.81 * t, n, -0.46),
                (
                    x - 0.86 + 0.81 * t,
                    n + 1.58 + 0.63 * sin(t + j),
                    -1.58 - 0.82 * sin(j),
                ),
                0.115,
                8,
            )
    for s in (-1, 1):
        block(p, D, (s * 8.76, 13.4, 0.529), (0.442, 26.8, 1.09))


def smoke(p):
    block(p, A, (0, 0, 1.6), (4, 4, 3.2))
    rod(p, "Burnt", (0, 0, 2.8), (0, 0, 6.24), 1.42)
    rod(p, D, (0, 0, 6.2), (0, 0, 6.66), 1.68)


def spark(p):
    rod(p, L, (0, 0, 0), (0.157, 0, 0), 0.081)
    pipe(p, L, [(0.127, 0, 0), (1.2, 0, 0), (2, 0, 0)], [0.071, 0.041, 0.005], 7)


def materials(bank, specs, root):
    import brood
    import finish
    import kit

    source = kit.materials(brood.PALETTE)
    finish.apply(source)
    for k, n in [
        ("Shell", "Elfenbein"),
        ("Chitin", "Rinde"),
        ("Fibre", "Faser"),
        ("Cushion", "Polster"),
    ]:
        bank[k] = source[n]
    specs.update(read("brut/material.json"))
    for name, color, rough in [
        ("Water", (0.038, 0.081, 0.099), 0.41),
        ("Foam", (0.181, 0.271, 0.306), 0.79),
    ]:
        key = "Ref_" + name
        bank[name] = common.material(key, color, rough)
        specs[key] = {
            "colorLinear": list(color),
            "roughness": rough,
            "metallic": 0,
            "emission": 0,
        }


KIT = {
    "Schweissgeraet": weld,
    "Maske": hood,
    "Schlauch": hose,
    "Reparatur": patch,
    "Brett": tools,
    "Sanitaet": aid,
    "Stange": stand,
    "Bruchschale": shard,
    "Panzertier": fossil,
    "Polster": cushion,
    "Fasern": fibre,
    "Steilwand": cliff,
    "Rand": bluff,
    "Fluss": river,
    "Pfeiler": pier,
    "Abriss": end,
    "Rauchfang": smoke,
    "Spur": spark,
}


def layout():
    w = Layout(NAME)
    w.sockets = {
        "Brett": [((0.363, 0, 0.387), 20, 214, 44), ((1.18, 0, 0.354), 96, 238, 71)],
        "Spur": [((0.09, 0, 0), 48, 239, 15)],
    }
    w.zone = "aussen_hof"
    repair = w.put("Schweissgeraet", (62.27, 44.82, 0), state="a2_gear", useUCX=True)
    w.put("SM_Lager_Feldlicht", (62.97, 45.68, 0), state="a2_gear")
    w.child(repair, "Schlauch", (0, 0, 0), state="a2_gear")
    for s in (-1, 1):
        w.child(repair, "Maske", (s * 0.247, 0, 0.717), s * 24, state="a2_gear")
    w.put("Reparatur", (65.846, 46.25, 2), state="a2_plate", visible=False)
    w.pair("a2_welded", "a2_gear", "a2_plate")
    w.zone = "raum4_innenhof"
    kw = {"state": "stores", "visible": False}
    w.put("Brett", (13.62, -7.18, 1.78), 152, **kw)
    for j in range(6):
        w.put(
            "Sanitaet",
            (13.16 - 0.175 * (j % 3), 6.75 + 0.316 * (j % 3), 0.373 * (j // 3)),
            209,
            **kw,
        )
    w.put("SM_Lager_Feldlicht", (12.25, 7.37, 0), **kw)
    for s in (-1, 1):
        centre = (14.79 - 0.513 * s, 7.99 + 0.927 * s, 0)
        w.put("SM_Quartier_Vorhang", centre, 29, (0.33, 0.428, 0.852), **kw)
        w.put("Stange", centre, 29, **kw)
    for a in range(0, 360, 15):
        if a in (0, 60, 75, 180, 270, 285, 315):
            continue
        w.put("SM_Landing_Bodenlicht", polar(21.22, a, 0), a, **kw)
    w.data["phases"] = {"fertig": {"show": ["stores"], "hide": []}}
    w.zone = "nest6_hoehle"
    nests = [
        meters(r["cm"])
        for r in read("brut/hoehle.json")["instances"]
        if r["mesh"] == "SM_Brut_Eigruppe"
    ]
    for i, c in enumerate(nests):
        key = "shell_" + str(i)
        for j in range(5 if i < 2 else 4):
            q = polar(0.972, 72 * j + i * 137, 0.006)
            k = (0.76, 1.15, 0.51, 0.86, 1.08)[j]
            w.put(
                "Bruchschale",
                c + Vector(q),
                j * 73,
                (k, k, k * (0.72 + 0.35 * cos(i * 3 + j))),
                state=key,
                visible=False,
            )
        w.data["events"]["egg_group_" + str(i)] = {"show": [key], "hide": []}
    rng = random.Random(317)
    for key, n in [("Panzertier", 28), ("Polster", 54), ("Fasern", 35)]:
        for i in range(n):
            angle = rng.choice([31, 54, 93, 135, 212, 257, 309, 332]) + rng.uniform(
                -13, 13
            )
            p = Vector((-22, -18, -26)) + Vector(
                polar(rng.uniform(14, 18.43), angle, 0.012)
            )
            w.put(key, p, rng.randrange(360))
    w.zone = "ferne"
    w.put("Rand", (-350, 646, 8), 0, (1.12, 2.4, 1))
    w.put("Pfeiler", (-320, 670, 26))
    w.put("Abriss", (-320, 641, 26))
    w.put("Abriss", (-320, 740, 26), 180)
    for j in range(30):
        w.put(
            "Steilwand",
            (-721 + 8 * sin(j), -750 + 50 * j, -9),
            90,
            (1.06, 1, rng.uniform(1, 1.59)),
        )
        if j in (8, 9):
            w.put("Rand", (-350 + 50 * (j - 8), 740, 8), 0, (1.06, 1.56, 1))
        if j != 9:
            w.put("Rand", (-750 + 50 * j, 670 + 3 * sin(j), 8), 0, (1.06, 1, 1))
    for j in range(38):
        if j < 17:
            x, y, a = 685 + 21 * sin(j * 0.44), 608 - 59 * j, 0
        elif j < 25:
            g = (j - 16) * pi / 16
            x, y, a = 415 + 270 * cos(g), -336 - 270 * sin(g), -g * 180 / pi
        else:
            x, y, a = 415 - 59 * (j - 24), -606 + 18 * sin(j * 0.53), 90
        w.put("Fluss", (x, y, -22), a, (1, 1.1, 1))
    for j in range(2):
        outlook.park(w, (-324 + j * 8, 651 + j * 6, 26), 90, minLOD=2)
        w.put(
            "Spur",
            (-64 + j * 117, 344, 135 + j * 36),
            -67,
            pitch=-14,
            state="streaks",
            visible=False,
        )
    w.put("Rauchfang", (380, 64, 62))
    w.data["events"]["overflight"] = {"show": ["streaks"], "hide": []}
    w.data["effects"] = {
        "smoke": {
            "baseCm": [38000, -6400, 6866],
            "topCm": [38000, -6400, 14000],
            "radiusCm": 200,
        },
        "streaks": {"speedCmS": 22000, "durationSec": 2},
    }
    return w


views = {
    "shell": (
        (-13.27, -8.6, -24.39),
        (-10.23, -6.49, -25.72),
        34,
        ["shell_0"],
        "nest6_hoehle",
    ),
    "weld": ((63.31, 42.39, 1.49), (62.68, 44.91, 0.47), 38, [], "aussen_hof"),
    "welded": (
        (61.06, 47.87, 1.48),
        (65.89, 46.26, 1.85),
        24,
        ["a2_gear", "a2_plate"],
        "aussen_hof",
    ),
    "span": ((42, 12, 57.65), (-320, 670, 62), 120, [], "ferne"),
    "stock": (
        (11.63, 6.19, 1.48),
        (13.19, 7.19, 0.53),
        27,
        ["stores"],
        "raum4_innenhof",
    ),
    "bench": (
        (10.73, -5.64, 1.83),
        (13.51, -7.23, 1.73),
        35,
        ["stores"],
        "raum4_innenhof",
    ),
}


tune = outlook.tune


def preview_objects(bank, site, layout):
    import field_stock
    from corekit import root
    from forms import Part

    outlook.materials(bank, {}, root)
    objects = {}
    for key, fn in [(outlook.TRUCK, outlook.truck), (outlook.RIM, outlook.wheel)]:
        p = Part(2)
        field_stock.capture(p)
        fn(p)
        o = p.object(key, bank)
        field_stock.project(p, o.data)
        o.hide_render = True
        objects[key] = o
    return objects
