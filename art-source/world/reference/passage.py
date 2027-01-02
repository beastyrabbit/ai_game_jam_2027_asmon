"""Interior links in Blender metres. Keep the traversable graybox intact."""

from math import ceil, cos, radians, sin, tau

import bpy
import common
import journey
import remnants
import vault
from corekit import Layout, cm, read
from forms import polar, steps
from mathutils import Matrix, Vector
from metal import block, pipe
from service import A, D, L, R, U, W, Y, Z, bolts, rod

NAME = "passage"
MILL = True
ROOM = "raum2_licht"
TUNNEL = "raum3_gang"
ALCOVE = "raum4_innenhof"
ART = "nest5_wandbild"
ROOF = "aussen_dach"
LIFT = "nest_aufzug"
APPROACH = [ROOM, TUNNEL, "raum4a_aufgang", "raum4b_durchgang"]
CABIN = [LIFT, "nest_einstieg", "nest_ausstieg", "nest_sperre"]
REGIONS = [*APPROACH, ALCOVE, ART, ROOF, *CABIN]


def roof_details(extra, pos, yaw, tilt, top):
    # The middle four metres are reserved for walking. Only flat patches cross them.
    for x in (-9.8, -8.88, 0.79, 7.68):
        extra.put("Gurtkiste", pos(x, 2.16, top), yaw, pitch=tilt)
    for x, y, size in (
        (-14, 2.16, 0.82), (-8.04, 2.16, 0.58), (-5.4, -2.14, 1),
        (-0.91, 2.16, 0.9), (5.4, -2.14, 0.76), (8.82, 2.16, 1), (12.3, 2.16, 0.61),
    ):
        extra.put("Laub", pos(x, y, top), yaw, (size, size, 1), pitch=tilt)
    extra.put("Wimpel", pos(0, 2.16, top), yaw)
    for x, y, sx, sy in (
        (-6.1, 1.24, 1.37, 0.6), (0.14, 1.14, 1.89, 0.9), (6.72, -1.27, 0.7, 0.69),
    ):
        extra.put("Flicken", pos(x, y, top), yaw, (sx, sy, 0.67), pitch=tilt)


def skins(w):
    # Append fittings after the old scene so owner and parent indices remain stable.
    extra = Layout(NAME)
    extra.zone = ROOF
    # All geometry, including the offset of a ramp's tread, is box-local.
    for zone, kind, c, d, a, t in journey.boxes(*REGIONS):
        if zone == ALCOVE and (a != 285 or c.xy.length <= 23):
            continue
        if zone == ROOF and kind == "rail" and d.x == 12:
            continue
        # The corridor collision floor overlaps the pocket slabs by a metre.
        # Trim the visible slab only, leaving the collision uninterrupted.
        if zone == TUNNEL and kind == "floor" and d.x == 3:
            c = c.copy()
            d = d.copy()
            c.y += 0.5 if c.y > 38 else -0.5
            d.y -= 1
        ceramic = zone in (*APPROACH, LIFT)
        w.zone = zone
        m = Matrix.Rotation(radians(a), 3, "Z") @ Matrix.Rotation(-radians(t), 3, "Y")

        def pos(x, y, z, c=c, m=m):
            return c + m @ Vector((x, y, z))

        if kind in ("floor", "ceiling", "ramp") or (zone == LIFT and d.z < 1):
            nx, ny = ceil(d.x / 4), ceil(d.y / 4)
            exposed = zone == ROOF and kind == "ramp" and d.x > 25
            paving = ceramic and (kind in ("floor", "ramp") or (zone == LIFT and c.z < -25))
            if exposed:
                roof_details(extra, pos, a, t, d.z / 2)
                for i in range(3):
                    w.put(
                        "Leitung",
                        pos((i - 1) * d.x / 3, -2.2, d.z / 2),
                        a,
                        (d.x / 33, 1, 1),
                        pitch=t,
                    )
                for i in (0, 3, 7):
                    w.put(
                        "Flicken",
                        pos(
                            (i + 0.6) * d.x / nx - d.x / 2,
                            0.83 if i != 3 else -0.97,
                            d.z / 2,
                        ),
                        a,
                        pitch=t,
                    )
                for i in (1, 5, 8):
                    w.put(
                        "SM_Landing_Bodenlicht",
                        pos((i + 0.2) * d.x / nx - d.x / 2, 2.14, d.z / 2),
                        a,
                        (1, 0.85, 1),
                        pitch=t,
                    )
            for i in range(nx):
                for j in range(ny):
                    p = pos(
                        d.x * ((i + 0.5) / nx - 0.5),
                        d.y * ((j + 0.5) / ny - 0.5),
                        d.z * 0.5,
                    )
                    w.put(
                        "Riss"
                        if exposed
                        and (i, j) in {(0, 1), (2, 0), (3, 0), (6, 1), (7, 1)}
                        else "Laufstein" if paving or exposed else "Feld",
                        p,
                        a,
                        (d.x / nx / 4, d.y / ny / 4, d.z / 0.3),
                        pitch=t,
                    )
        elif kind == "rail":
            b = a if d.x > d.y else a + 90
            span = max(d.x, d.y)
            n = ceil(span / 2.5)
            for i in range(n):
                u = span * ((i + 0.5) / n - 0.5)
                p = pos(u, 0, 0) if d.x > d.y else pos(0, u, 0)
                w.put("Holm", p, b, (span / n / 2.5, 1, 1), pitch=t)
        elif kind == "door":
            w.put(
                "Blatt",
                c,
                a if d.x < d.y else a + 90,
                (min(d.x, d.y), max(d.x, d.y) / 5, d.z / 4.6),
            )
        else:
            thickness, length = sorted((d.x, d.y))
            if d.x > d.y:
                a += 90
            n, k = ceil(length / 4.01), ceil(d.z / 4.01)
            for i in range(n):
                for j in range(k):
                    p = c + Vector(
                        polar(
                            0,
                            a,
                            d.z * ((j + 0.5) / k - 0.5),
                            length * ((i + 0.5) / n - 0.5),
                        )
                    )
                    skin = "Dunkel"
                    if ceramic and length / n > 1.3 and d.z / k > 1.8:
                        skin = "Wange" if j == 0 else "Schaft"
                        if j == k - 1 and k > 1:
                            tangled = zone == TUNNEL and (
                                (abs(p.y - 35) < 0.1 and (5 < p.x < 6 or 13 < p.x < 14))
                                or (abs(p.y - 41) < 0.1 and -7 < p.x < -6)
                            )
                            skin = "Ranke" if tangled else "Krone"
                    if zone == ROOM:
                        if abs(c.x + 18) < 0.01 and abs(c.y - 33.2) < 0.01:
                            skin = "Lampenstein"
                        elif k == 2 and length / n > 2:
                            # Ruined bays on either side leave a quiet field behind the lamp.
                            behind = p.y < 30 and (
                                (-23 < p.x < -21 and j == 0)
                                or (-16 < p.x < -13 and j == 1)
                            )
                            if behind or (p.y > 46 and i == 2 and j == 0):
                                skin = "Ausbruchwand"
                            elif j == 1 and (p.x < -26 or p.x > -10) and i == 0:
                                skin = "Ranke"
                    w.put(
                        skin,
                        p,
                        a,
                        (thickness, length / n, d.z / k),
                    )
    return extra.rows


def dark(p):
    p.box("Slate", (0, 0, 0), (0.944, 1.001, 1.002))
    block(p, "Slate", (0, 0, 0), (0.96, 1, 1), radius=0.025)
    for s in (-1, 1):
        block(p, "Ivory", (0.483 * s, 0, 0), (0.032, 0.965, 0.919))
        for t in (-1, 1):
            p.box("Inlay", (0.499 * s, 0.44 * t, 0), (0.002, 0.004, 0.894))
            if p.lod < 2:
                for k in range(3):
                    h = 0.13 - 0.027 * k
                    p.box(
                        "Inlay",
                        (0.5 * s, (0.416 - 0.016 * k) * t, -0.405 + h / 2),
                        (0.002, 0.006, h),
                    )
            p.box("Ivory", (0.49 * s, 0, 0.478 * t), (0.019, 0.969, 0.039))


def smooth_floor(p):
    block(p, "Slate", (0, 0, -0.15), (4, 4, 0.3), radius=0.031)
    for s in (-1, 1):
        p.box("Brass", (0, s * 1.918, -0.006), (3.86, 0.014, 0.013))
        p.box("Brass", (s * 1.918, 0, -0.006), (0.014, 3.83, 0.013))


def split(p):
    # A recessed substrate with two independent, chipped ceramic lips.
    p.box(U, (0, 0, -0.183), (3.986, 3.988, 0.234))
    from random import Random

    rng = Random(601)
    spine = []
    for j in range(33):
        t = j / 32
        x = 0.55 * sin(5 * t) + 0.18 * sin(16 * t) + rng.uniform(-0.135, 0.135)
        spine.append(
            (x, 3.986 * (t - 0.5), rng.uniform(0.011, 0.031), rng.uniform(0.011, 0.058))
        )
    for sign in (-1, 1):
        rows = []
        for x, y, gap, chip in spine[:: 2**p.lod]:
            edge = x + sign * gap
            row = [
                (sign * 1.993, y, -0.086),
                (edge, y, -0.086),
                (edge, y, -0.054),
                (edge + sign * chip, y, -0.017),
                (edge + sign * (chip + 0.013), y, -0.006),
                (edge + sign * (chip + 0.014 + chip * 0.48), y, 0),
                (sign * 1.993, y, 0),
            ]
            rows.append(row if sign == 1 else row[::-1])
        surfaces = ["Flag", U, "Burnt", "Silt", "Dust", "Flag"]
        p.solid(rows, (surfaces if sign == 1 else surfaces[::-1]) + ["Flag"])


def patch(p):
    block(p, A, (0, 0, 0.013), (0.94, 1.68, 0.026), radius=0.011)
    for s in (-1, 1):
        block(p, Y, (s * 0.401, 0, 0.026), (0.052, 1.64, 0.005))
        for j in range(6):
            y = (j - 2.5) * 0.291
            rod(p, Z, (s * 0.322, y, 0.021), (s * 0.322, y, 0.041), 0.029, 6)
    if p.lod < 2:
        for i in range(13):
            block(p, D, (0, 0.116 * (i - 6), 0.028), (0.44, 0.033, 0.011))


def leads(p):
    for j in range(2):
        pipe(
            p,
            (U, R)[j],
            [
                (
                    11 * (t - 0.5),
                    0.094 * j + 0.057 * sin(t * tau * 2),
                    0.042 + 0.012 * j,
                )
                for t in steps(4 * p.N)
            ],
            0.035 if not j else 0.023,
            p.N + 2,
        )
    for i in range(4):
        x = (i - 1.5) * 2.75
        block(p, D, (x, 0.051, 0.056), (0.112, 0.287, 0.113))
        block(p, Y, (x, 0.051, 0.109), (0.061, 0.272, 0.014))


def debris(p):
    for i in range(7):
        a = i * 2.39
        p.box(
            "Ivory",
            (0.337 * cos(a), 0.219 * sin(a), 0.046),
            (0.19 + 0.067 * sin(i), 0.123, 0.077),
            yaw=i * 77,
            pitch=i * 3,
        )
    if p.lod < 2:
        for i in range(3):
            pipe(
                p,
                "Oxide",
                [
                    (0.497 * cos(t * 3 + i), 0.35 * sin(t * 4 + i), 0.044 + 0.059 * t)
                    for t in steps(8)
                ],
                0.023,
                7,
            )
        p.box("Burnt", (0.116, 0.17, 0.077), (0.356, 0.156, 0.036), yaw=36, pitch=-14)


def strip(p):
    block(p, "Ivory", (0, 0, 0), (2.98, 0.37, 0.22))
    block(p, "Brass", (0, 0, -0.109), (2.85, 0.286, 0.043))
    block(p, "Ice", (0, 0, -0.146), (2.748, 0.174, 0.059))
    for j in (-1, 1):
        block(p, A, (1.406 * j, 0, -0.063), (0.088, 0.388, 0.246))


def visor(p):
    block(p, A, (0.159, 0, 0.03), (0.702, 0.994, 0.089))
    block(p, D, (0.526, 0, -0.014), (0.055, 0.988, 0.156))
    block(p, L, (0.422, 0, -0.033), (0.107, 0.77, 0.048))
    for s in (-1, 1):
        block(p, Y, (0.498, s * 0.385, -0.014), (0.127, 0.045, 0.157))


def locker(p):
    block(
        p, "Locker", (-0.195, 0, 1.1), (0.083, 0.96, 2.2), radius=0.026, collision=True
    )
    for s in (-1, 1):
        block(p, "Locker", (0, s * 0.457, 1.1), (0.46, 0.052, 2.198), collision=True)
        block(p, A, (0.219, s * 0.439, 1.1), (0.055, 0.058, 2.16))
        block(p, A, (0, 0, 1.1 + s * 1.04), (0.46, 0.92, 0.116))
        for z in (0.38, 1.08, 1.83):
            rod(p, "Brass", (0.26, -0.434, z - 0.084), (0.26, -0.434, z + 0.084), 0.029)
            block(p, D, (0.24, -0.43, z), (0.066, 0.075, 0.08))
        for z in (0.44, 1.16):
            block(p, D, (-0.11, 0, z), (0.127, 0.63, 0.084))
            block(p, U, (0.007, 0.095 * s, z), (0.215, 0.069, 0.076), yaw=s * 9)
            bolts(p, -0.04, 0, z, 0.238, 0.013, 0.009)
        for z in (0.17, 1.65):
            block(p, "Locker", (0, 0, z), (0.436, 0.862, 0.046))
            block(p, Y, (0.206, 0, z), (0.028, 0.864, 0.032))
        if not p.lod:
            for j in range(10):
                p.box(U, (-0.149, s * 0.353, 0.3 + j * 0.128), (0.011, 0.026, 0.057))
    block(p, "Number", (-0.14, 0, 1.411), (0.023, 0.34, 0.15))
    block(p, A, (0.007, 0, 0.209), (0.273, 0.23, 0.041))
    block(p, U, (0.009, 0, 0.238), (0.236, 0.187, 0.024))


def leaf(p):
    # Pivot along the left edge, local front +X.
    block(p, "Case", (0, 0.431, 1.1), (0.056, 0.838, 1.966), radius=0.021)
    for s in (-1, 1):
        block(p, D, (0.024, 0.431 + s * 0.378, 1.1), (0.025, 0.027, 1.92))
        block(p, "Case", (0.037, 0.431, 1.1 + s * 0.75), (0.04, 0.699, 0.343))
        for j in range(4):
            z = 1.1 + s * (0.652 + 0.059 * j)
            block(p, A, (0.061, 0.431, z), (0.034, 0.49, 0.032), pitch=-26)
            p.box(U, (0.076, 0.431, z - 0.012), (0.007, 0.449, 0.011))
        block(p, R, (0.03, 0.431, 1.1 + s * 0.481), (0.02, 0.821, 0.078))
    for z in (0.38, 1.08, 1.83):
        block(p, A, (0.052, 0.085, z), (0.032, 0.153, 0.102))
        bolts(p, 0.07, 0.092, z, 0.039, 0.028)
    block(p, "Number", (0.039, 0.405, 1.307), (0.023, 0.329, 0.173))
    block(p, "Ticket", (0.033, 0.36, 0.867), (0.01, 0.223, 0.087), radius=0.002)
    for z in (0.867, 1.307):
        for j in (-1, 1):
            y = (0.36 + 0.099 * j) if z < 1 else (0.405 + 0.148 * j)
            rod(p, Z, (0.032, y, z), (0.054, y, z), 0.006, 8)
    block(p, A, (0.057, 0.742, 1.08), (0.072, 0.097, 0.391))
    pipe(
        p,
        "Brass",
        [
            (0.089, 0.742, 0.96),
            (0.147, 0.742, 0.989),
            (0.147, 0.742, 1.17),
            (0.089, 0.742, 1.2),
        ],
        0.021,
        p.N + 4,
    )
    rod(p, U, (0.148, 0.742, 1.008), (0.148, 0.742, 1.151), 0.025)
    bolts(p, 0.095, 0.742, 1.08, 0.022, 0.16)


def breach(p, closed):
    # A broken outer lip remains at both sides. The opening is 2.26 m clear.
    for s in (-1, 1):
        block(p, "Ivory", (-0.114, s * 1.41, 1.5), (0.34, 0.18, 2.994), radius=0.042)
        block(p, "Brass", (0.043, s * 1.478, 1.5), (0.029, 0.023, 2.96))
        for j in range(7):
            z = 0.18 + j * 0.426
            p.box(
                "Ivory",
                (-0.084, s * (1.297 + 0.059 * sin(j * 6.8 + s)), z),
                (0.184, 0.227, 0.359),
                pitch=13 * sin(j + s),
            )
        if p.lod < 2:
            for j in range(4):
                pipe(
                    p,
                    "Oxide",
                    [
                        (-0.123, s * (1.2 + 0.08 * cos(i * 1.27 + j)), 3 - i * 0.246)
                        for i in range(5 + j * 2)
                    ],
                    0.021 + 0.012 * j,
                    8 - p.lod * 2,
                )
    if closed:
        block(p, "Ivory", (-0.203, 0, 1.49), (0.193, 2.7, 2.98), collision=True)
        for i in range(5):
            for j in range(4):
                y = (i - 2) * 0.516
                z = 0.378 + 0.744 * j
                block(
                    p,
                    "Ivory",
                    (-0.063 + 0.04 * cos(i + j * 3), y, z),
                    (0.145, 0.505, 0.732),
                    pitch=3 * sin(i * j + 2),
                    radius=0.025,
                )
        for j in range(3):
            pipe(
                p,
                "Oxide",
                [
                    (
                        0.052 + 0.035 * cos(i),
                        -1.29 + i * 0.231,
                        1.37 + 0.352 * j + 0.158 * sin(i * 0.94 + j),
                    )
                    for i in range(12)
                ],
                0.036,
                8 - p.lod * 2,
            )
    else:
        for i in range(10):
            y = (i - 4.5) * 0.255
            p.box(
                "Ivory",
                (-0.119, y, 2.962 - 0.103 * abs(sin(i * 2.7))),
                (0.193, 0.264, 0.204),
                yaw=i * 8,
                pitch=17,
            )
            if i < 2 or i > 7:
                p.box(
                    "Ivory",
                    (0.053, y, 0.076),
                    (0.28, 0.233, 0.107),
                    yaw=i * 13,
                    pitch=16,
                )


def reliquary(p):
    block(p, "Ivory", (0, 0, 0.4), (0.67, 1.29, 0.8), radius=0.06)
    block(p, "Ivory", (0, 0, 0.826), (0.735, 1.392, 0.083), radius=0.034)
    for s in (-1, 1):
        block(p, "Brass", (0.337, s * 0.585, 0.4), (0.014, 0.028, 0.71))
        block(p, "Brass", (0.337, 0, 0.4 + s * 0.336), (0.018, 1.17, 0.022))
    block(p, D, (0.344, 0, 0.411), (0.032, 0.864, 0.385))
    block(p, "Brass", (0.365, 0, 0.411), (0.018, 0.764, 0.301))
    block(p, "Locker", (0.378, 0, 0.411), (0.018, 0.724, 0.273))
    rod(p, "Brass", (0.388, 0, 0.411), (0.43, 0, 0.411), 0.053)
    # Three nested, unbroken petals on the polished little shelf.
    for i in range(3):
        path = [
            (
                0.062 * i - 0.057,
                (0.213 - i * 0.046) * sin(t * tau) * (0.77 + 0.23 * cos(t * tau)),
                0.903 + (0.263 - 0.062 * i) * (1 - cos(t * tau)),
            )
            for t in steps(4 * p.N)
        ]
        pipe(p, "Brass" if i != 1 else W, path, 0.013, p.N + 3)
    p.lathe(
        "Ivory",
        [(0.16, 0.862), (0.206, 0.893), (0.201, 0.92), (0.137, 0.946)],
        0,
        360,
        p.N * 3,
    )


def rail(p):
    for z in (-0.436, 0.033, 0.46):
        block(p, A, (0, 0, z), (2.5, 0.161, 0.075))
    for x in (-1.162, 1.162):
        block(p, D, (x, 0, 0), (0.108, 0.158, 0.967))
        block(p, Y, (x, 0, 0.335), (0.112, 0.164, 0.081))
    block(p, "Locker", (0, 0, -0.191), (2.296, 0.057, 0.376))
    if not p.lod:
        for s in (-1, 1):
            for i in range(7):
                rod(
                    p,
                    Z,
                    (-0.945 + 0.315 * i, 0.023 * s, -0.133),
                    (-0.945 + 0.315 * i, 0.038 * s, -0.133),
                    0.021,
                    6,
                )


def panel(p):
    # The recessed ceramic sits 85 mm behind the switch pivot.
    vault.mount(p)
    block(p, "Casting", (-0.066, 0, 0), (0.092, 0.418, 0.722), radius=0.027)
    block(p, "Brass", (-0.044, 0, 0), (0.028, 0.39, 0.672), radius=0.011)
    block(p, "Locker", (0, 0, 0), (0.103, 0.367, 0.634), radius=0.039)
    block(p, A, (0.038, 0, 0), (0.062, 0.319, 0.575))
    rod(p, "Brass", (0.046, 0, 0), (0.107, 0, 0), 0.118, 24)
    rod(p, U, (0.103, 0, 0), (0.119, 0, 0), 0.097, 24)
    rod(p, L, (0.116, 0, 0), (0.132, 0, 0), 0.068, 24)
    for s in (-1, 1):
        for j in range(3):
            p.box(Z, (0.075, s * 0.056, s * (0.166 + 0.027 * j)), (0.014, 0.087, 0.013))
    bolts(p, 0.071, 0, 0, 0.126, 0.257)


def mural(p):
    block(p, "Ivory", (0, 0.048, 0), (12.48, 0.135, 4.59), radius=0.066)
    p.box("Map", (0, -0.021, 0), (12, 0.022, 4.2))
    for s in (-1, 1):
        block(p, "Brass", (0, -0.059, 2.139 * s), (12.22, 0.115, 0.066))
        block(p, "Brass", (6.056 * s, -0.059, 0), (0.068, 0.115, 4.292))
        for i in range(-2, 3):
            block(p, A, (i * 2.7, -0.141, 2.217 * s), (1.976, 0.236, 0.134))
            p.box("Ice", (i * 2.7, -0.174, 2.151 * s), (1.817, 0.063, 0.029))


def materials(bank, specs, root):
    vault.materials(bank, specs, root / NAME)
    for key, color, rough, metal, glow in [
        ("Silt", (0.031, 0.025, 0.021), 0.96, 0, 0),
        ("Dust", (0.083, 0.082, 0.074), 0.92, 0, 0),
        ("Ivory", (0.58, 0.68, 0.67), 0.72, 0, 0),
        ("Slate", (0.15, 0.223, 0.261), 0.78, 0, 0),
        ("Inlay", (0.29, 0.375, 0.348), 0.55, 0.56, 0),
        ("Ice", (0.51, 0.89, 1), 0.43, 0, 6),
    ]:
        name = "Ref_" + key
        bank[key] = common.material(name, color, rough, metal, glow)
        specs[name] = {
            "colorLinear": color,
            "roughness": rough,
            "metallic": metal,
            "emission": glow,
        }
    name = "Ref_Case"
    mat = common.material(name, (0.19, 0.224, 0.24), 0.71, 0.13)
    for key in ("Case", "Number", "Ticket"):
        bank[key] = mat
    tree = mat.node_tree
    tex = tree.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(
        str(root / NAME / "Locker_C.png"), check_existing=True
    )
    tree.links.new(tex.outputs[0], tree.nodes["Principled BSDF"].inputs["Base Color"])
    specs[name] = {
        "base": "Locker_C.png",
        "colorLinear": [1, 1, 1],
        "roughness": 0.71,
        "metallic": 0.13,
        "emission": 0,
    }
    name = "Ref_Orisune"
    m = bank["Map"] = common.material(name, (0.4, 0.4, 0.4), 0.84)
    t = m.node_tree.nodes.new("ShaderNodeTexImage")
    t.image = bpy.data.images.load(
        str(root / NAME / "Orisune_C.png"), check_existing=True
    )
    bs = m.node_tree.nodes["Principled BSDF"]
    m.node_tree.links.new(t.outputs[0], bs.inputs["Base Color"])
    specs[name] = {
        "base": "Orisune_C.png",
        "colorLinear": [1, 1, 1],
        "roughness": 0.84,
        "metallic": 0,
        "emission": 0,
    }


def project(key, mesh):
    if key in ("Laufstein", "Wange", "Schaft", "Krone", "Ranke", "Blatt", "Taster"):
        limits = {
            "Laufstein": ((-2, -2, -0.3), (2, 2, 0.0005)),
            "Blatt": ((-0.5, -2.4975, -2.298), (0.5, 2.4975, 2.298)),
            "Taster": ((-0.112, -0.26, -0.88), (0.132, 0.26, 0.83)),
        }
        low, high = limits.get(key, ((-0.501, -0.5005, -0.501), (0.501, 0.5005, 0.501)))
        for v in mesh.vertices:
            assert all(
                lo - 1e-5 <= x <= hi + 1e-5
                for x, lo, hi in zip(v.co, low, high, strict=True)
            ), (key, v.co)
        vault.project(key, mesh)
    if key in ("Ausbruchwand", "Lampenstein", "Riss"):
        vault.project(key, mesh)
    if key in ("Schrank", "Schranktuer"):
        for face in mesh.polygons:
            if mesh.materials[face.material_index].name != "Ref_Case":
                continue
            for i in face.loop_indices:
                x, y, z = mesh.vertices[mesh.loops[i].vertex_index].co
                if key == "Schrank" or (0.0281 < x < 0.055 and 1.21 < z < 1.402):
                    cy, cz, dy, dz = (
                        (0, 1.411, 0.34, 0.15)
                        if key == "Schrank"
                        else (0.405, 1.307, 0.329, 0.173)
                    )
                    uv = (0.5 + 0.99 * (y - cy) / dy, 0.875 + 0.24 * (z - cz) / dz)
                elif 0.0281 < x < 0.04 and 0.82 < z < 0.915:
                    uv = (
                        0.5 + 0.99 * (y - 0.36) / 0.223,
                        0.625 + 0.24 * (z - 0.867) / 0.087,
                    )
                else:
                    uv = (
                        0.5 + 0.99 * (y - 0.431) / 0.838,
                        0.25 + 0.49 * (z - 1.1) / 1.966,
                    )
                mesh.uv_layers.active.data[i].uv = uv
    if key == "Wandbild":
        for f in mesh.polygons:
            if mesh.materials[f.material_index].name == "Ref_Orisune":
                for i in f.loop_indices:
                    x, _, z = mesh.vertices[mesh.loops[i].vertex_index].co
                    mesh.uv_layers.active.data[i].uv = (0.5 + x / 12, 0.5 + z / 4.2)


KIT = {
    "Riss": split,
    "Flicken": patch,
    "Leitung": leads,
    "Feld": smooth_floor,
    "Visier": visor,
    "Dunkel": dark,
    "Abfall": debris,
    "Leiste": strip,
    "Schrank": locker,
    "Schranktuer": leaf,
    "Nische": lambda p: breach(p, True),
    "Ausbruch": lambda p: breach(p, False),
    "Kleinod": reliquary,
    "Holm": rail,
    "Blatt": vault.gate,
    "Laufstein": vault.flags,
    "Wange": lambda p: vault.wall(p, False),
    "Schaft": lambda p: vault.wall(p, False, shaft=True),
    "Krone": lambda p: vault.wall(p, True),
    "Ranke": lambda p: vault.wall(p, True, True),
    "Taster": panel,
    "Wandbild": mural,
    "Lampenstein": remnants.plinth,
    "Ausbruchwand": remnants.scar,
    "Gurtkiste": remnants.case,
    "Laub": remnants.leaves,
    "Wimpel": remnants.beacon,
    "Pendelleuchte": remnants.pendant,
}


def layout():
    w = Layout(NAME)
    w.sockets = {
        "Pendelleuchte": [((0, 0, -2.635), 175, 315, 21)],
        "Wimpel": [((0, 0, 2.47), 48, 260, 20)],
        "Visier": [((0.434, 0, -0.097), 36, 290, 29)],
        "Leiste": [((0, 0, -0.242), 219, 586, 92)],
        "Blatt": [((s * 0.555, 0, 0.74), 38, 280, 14) for s in (-1, 1)],
        "Taster": [((0.159, 0, 0), 9, 95, 9)],
        "Wandbild": [
            ((2.7 * i, -0.202, 2.085 * s), 39, 342, 58)
            for i in range(-2, 3)
            for s in (-1, 1)
        ],
    }
    additions = skins(w)
    w.zone = ROOM
    w.put("SM_Hoch_Leuchte", (-18, 33.2, 1))
    for i, (x, y) in enumerate(
        [
            (-23, 32),
            (-19, 33),
            (-21, 31),
            (-12, 39),
            (-22, 41),
            (-19, 42.96),
            (-14, 44),
            (-12, 45),
            (-25, 40.86),
        ]
    ):
        w.put("Abfall", (x, y, 0), i * 132)
    w.zone = TUNNEL
    for i in range(16):
        w.put(
            "Abfall",
            (-8 + i * 2.12, 35.86 if i % 2 else 40.14, 0),
            i * 133,
            (0.63, 0.67, 0.67),
        )
    for x in (-7.3, -0.56, 6.45, 14.23, 22.72):
        w.put("Leiste", (x, 38, 4.389), 90)
    for a, z, zone in ((75, 4.4, APPROACH[2]), (60, 4.5, APPROACH[3])):
        w.zone = zone
        for r in (26.4, 31.8, 35):
            dz = (36.084 - r) * 0.505 if a == 75 else 0
            w.put("Leiste", polar(r, a, z + dz - 0.125), a + 90)
    w.zone = TUNNEL
    for i, (x, y, yaw) in enumerate(
        [(-4, 40.5, -90), (4, 40.5, -90), (16, 40.5, -90), (-5, 35.5, 90)]
    ):
        tag = "breach_" + str(i)
        # Skirting covers the open joint between the broken flags and the
        # collision boxes. Stay against the pocket, clear of the breach.
        depth = 1 if yaw < 0 else -1
        w.put("Dunkel", (x, y + 3.51 * depth, 0.03), 90, (0.177, 3.045, 0.287))
        for sign in (-1, 1):
            w.put(
                "Dunkel",
                (x + 1.489 * sign, y + 2.214 * depth, 0.033),
                0,
                (0.156, 2.619, 0.286),
            )
        w.put(
            "Leiste",
            (x, y + (-2.51 if yaw > 0 else 2.51), 2.907),
            scale=(0.44, 0.47, 0.68),
            state=tag + "_open",
            visible=False,
        )
        w.put("Nische", (x, y, 0), yaw, state=tag + "_sealed", useUCX=True)
        w.put("Ausbruch", (x, y, 0), yaw, state=tag + "_open", visible=False)
        w.pair(tag, tag + "_sealed", tag + "_open")
    case = w.put("Schrank", (-0.4, 35.75, 0), 90, useUCX=True)
    # Shielded work light outside the locker. The inner strip follows the door.
    w.child(case, "Visier", (0, 0, 2.214))
    for yaw, state in ((0, "locker_shut"), (-168, "locker_open")):
        w.child(
            case, "Schranktuer", (0.26, -0.434, 0), yaw, state=state, visible=not yaw
        )
    w.child(
        case,
        "Leiste",
        (0.074, 0, 1.59),
        90,
        scale=(0.24, 0.39, 0.39),
        state="locker_open",
        visible=False,
    )
    w.pair("open_locker", "locker_shut", "locker_open")
    w.data["attachments"]["shotgun"] = {
        "stockCm": cm(w.at(case, (0.025, 0, 0.25))),
        "pitch": 90,
        "yaw": -90,
        "showUntil": "take_shotgun",
        "pivotCm": cm(w.at(case, (0.26, -0.434, 0))),
        "openYawDelta": 168,
    }
    for x in (-7.6, 1.3, 12.7, 23.91):
        w.put("SM_Hoch_Leuchte", (x, 40.13, 0), scale=(0.74, 0.74, 1.15))
    w.zone = ALCOVE
    w.put("Leiste", polar(24.34, 285, 8.885), 15, (0.64, 0.78, 1))
    altar = w.put("Kleinod", polar(24.99, 285, 6), 105)
    w.child(
        altar,
        "SM_Service_Munition",
        (0.05, 0.42, 0.873),
        scale=(0.66, 0.66, 0.66),
        state="secret_ammo",
    )
    w.data["events"]["take_secret_ammo"] = {"show": [], "hide": ["secret_ammo"]}
    w.zone = ART
    for x in (-66, -61, -56, -51, -46):
        w.put("Leiste", (x, -18, -20.119), 90)
    w.put("Wandbild", (-57.4, -15.155, -23.1))
    w.put("SM_Bastion_Schrift", (-57.4, -15.19, -25.65), 180, (0.81, 0.85, 0.66))
    for x in (-67, -63, -48, -44):
        w.put("SM_Hoch_Leuchte", (x, -20.47, -26))
    w.zone = LIFT
    w.put("Leiste", (8, -18, -21.52))
    w.put("Taster", (10.44, -17, -24.68), 180)
    for y in (-16.14, -19.94):
        w.put("SM_Hoch_Leuchte", (10.12, y, -26), scale=(0.76, 0.76, 1))
    w.data["lift"] = dict(
        read("graybox/graybox.json")["lift"],
        controlCm=[1031, 1700, -2468],
        fixedBottom="nest_sperre",
    )
    w.zone = ROOF
    w.put("SM_Quartier_Funk", (4.72, -19.67, 24), 168)
    w.put("SM_Quartier_Fass", (4.57, -21.55, 24))
    w.put("SM_Quartier_Fass", (5.14, -22.38, 24))
    for pos, a in [
        ((35.18, -16.31, 13), 22),
        ((0.58, -13.21, 24), 17),
        ((1.85, -13.46, 24), -7),
        ((-4.88, -19.05, 24), 90),
    ]:
        box = w.put("SM_Service_Nachschub", pos, a)
        w.child(box, "SM_Service_Deckel", (-0.333, 0, 0.535))
    for pos, scale, a in [
        ((34.96, -13.71, 13), 0.44, 4),
        ((1.48, -16.47, 24), 0.54, 16),
        ((36.89, -25.5, 13), 0.91, -81),
    ]:
        w.put("SM_Bastion_Pfuetze", pos, a, (scale, scale, 1))
    w.put("SM_Quartier_Fass", (-0.49, -13.22, 24))
    w.put("SM_Quartier_Fass", (-1.38, -13.37, 24))
    w.put("SM_Lager_Feldlicht", (0.02, -13.91, 24))
    for x, y, z in (
        (28, -29.89, 13),
        (38, -23, 13),
        (37, -13.34, 13),
        (-2.2, -13.15, 24),
    ):
        w.put("SM_Hoch_Leuchte", (x, y, z))
    w.rows.extend(additions)
    w.zone = "raum6_quartier"
    w.put("Pendelleuchte", (-71.52, -5.15, 5))
    return w


def tune(data):
    for l in data["lights"]:
        if l.get("source") in {
            "SM_Passage_Leiste",
            "SM_Passage_Wandbild",
            "SM_Passage_Blatt",
        }:
            l.update(colorLinear=[0.54, 0.82, 1])
        if l.get("source") == "SM_Passage_Pendelleuchte":
            l.update(colorLinear=[1, 0.68, 0.38])
        if l.get("source") == "SM_Passage_Visier":
            l.update(colorLinear=[1, 0.72, 0.44])
        if l.get("source") == "SM_Passage_Leiste":
            if l.get("switch") == "locker_open":
                l.update(
                    intensityCd=9.7,
                    rangeCm=146,
                    diameterCm=14,
                    colorLinear=[0.64, 0.85, 1],
                )
            elif l.get("switch", "").startswith("breach_"):
                l.update(
                    intensityCd=67,
                    rangeCm=400,
                    diameterCm=24,
                    colorLinear=[0.28, 0.68, 0.64],
                )
        if (
            l.get("source") == "Standleuchte"
            and data["instances"][l["ownerIndex"]]["zone"] == ROOM
        ):
            l.update(rangeCm=1050, intensityCd=1150, diameterCm=43, maxDrawCm=3200)


views = {
    "fork": ((4.7, 39.52, 1.65), (10.46, 34.92, 1.94), 20, [], TUNNEL),
    "locker": ((-1.6, 39.19, 1.54), (-0.39, 35.78, 1.17), 26, [], TUNNEL),
    "open": (
        (0.39, 39.11, 1.53),
        (-0.01, 35.87, 1.17),
        25,
        ["locker_shut", "locker_open"],
        TUNNEL,
    ),
    "cutwall": (
        (-6.46, 36.57, 1.65),
        (-3.39, 40.7, 1.5),
        28,
        ["breach_0_sealed", "breach_0_open"],
        TUNNEL,
    ),
    "lamp": ((-20.6, 36.53, 1.67), (-17.96, 33.17, 1.48), 37, [], ROOM),
    "relic": (polar(22.47, 285, 7.44), polar(24.93, 285, 6.85), 39, [], ALCOVE),
    "mural": ((-64.75, -20.44, -24.25), (-59.58, -15.21, -23.2), 20, [], ART),
    "cabin": ((5.99, -19.91, -24.36), (9.71, -16.39, -24.23), 23, [], LIFT),
    "ledge": ((5.21, -15.75, 24.73), (-0.17, -14.34, 24.57), 32, [], ROOF),
    "splice": ((25.33, -16.22, 17.92), (29.98, -14.41, 14.61), 31, [], ROOF),
    "climb": ((32.73, -14.58, 15.2), (9.71, -15.36, 22.26), 27, [], ROOF),
}


def preview_objects(bank, site, layout):
    import field_stock
    import service
    from forms import Part

    objects = {}
    for row in read("service/szene.json")["instances"]:
        if row["zone"] in (ART, ROOM) and not row.get("hidden"):
            layout.rows.append(row)
    for row in layout.rows:
        key = row["mesh"]
        if key.startswith("SM_Service_") and key not in objects:
            p = Part(0)
            field_stock.capture(p)
            service.KIT[key.removeprefix("SM_Service_")](p)
            ob = objects[key] = p.object(key, bank)
            field_stock.project(p, ob.data)
            ob.hide_render = True
    return objects
