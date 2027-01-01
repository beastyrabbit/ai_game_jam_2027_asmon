"""Last shift, vehicle court, demarcation and shared coast of Orisune."""

from math import cos, pi, sin, tau

import passage
from corekit import Layout, cm
from forms import polar, steps
from metal import block, pipe
from service import A, D, L, R, U, W, Y, Z, bolts, rod
from terrain import height

NAME = "outlook"
MILL = True


AXLES = (-3.09, -1.34, 2.88)
SIDES = (1, -1)
TRUCK = "SM_Outlook_Lastwagen"
RIM = "SM_Outlook_Rad"
HEAD = [((4.469, s * 0.971, 1.56), 465, 1250, 29) for s in SIDES]
TAIL = [((-4.552, s * 0.974, 1.974), 24, 360, 16) for s in SIDES]


def vehicle():
    return {
        "body": TRUCK,
        "wheel": RIM,
        "forward": "+X",
        "axle": "Y",
        "wheels": [
            {
                "cm": cm((x, s * 1.177, 0.743)),
                "radiusCm": 74.3,
                "yaw": 180 if s > 0 else 0,
                "spinSign": -s,
                "steerable": x == AXLES[-1],
            }
            for x in AXLES
            for s in SIDES
        ],
        "maxSteerDeg": 35,
        "seats": {
            label: {"cm": cm((2.02, s * 0.641, 2.025)), "yaw": 0}
            for label, s in zip(("driver", "passenger"), SIDES, strict=True)
        },
        "lights": [
            {
                "cm": cm(pos),
                "kind": "point",
                "role": role,
                "colorLinear": color,
                "intensityCd": cd,
                "diameterCm": dia,
                "rangeCm": reach,
                "maxDrawCm": reach * 6,
            }
            for role, sockets, color in [
                ("head", HEAD, [1, 0.45, 0.12]),
                ("tail", TAIL, [1, 0.018, 0.005]),
            ]
            for pos, cd, reach, dia in sockets
        ],
    }


def park(w, pos, yaw, **kw):
    w.sockets[TRUCK.removeprefix(w.prefix)] = HEAD + TAIL
    body = w.put(TRUCK, pos, yaw, useUCX=w.zone != "ferne", **kw)
    for axle in vehicle()["wheels"]:
        x, y, z = axle["cm"]
        w.child(body, RIM, (x / 100, -y / 100, z / 100), -axle["yaw"], **kw)


def tune(data):
    sockets = vehicle()["lights"]
    for i, row in enumerate(data["instances"]):
        if row["mesh"] != TRUCK:
            continue
        fixed = [l for l in data["lights"] if l["ownerIndex"] == i]
        for lamp, local in zip(fixed, sockets, strict=True):
            lamp.update(colorLinear=local["colorLinear"], role=local["role"])


def wheel(p):
    # Axle Y. Tyre pattern, rim, recessed ventilated drum and locking nuts.
    n = 4 * p.N

    def axle(m, a, b, r):
        pipe(p, m, [(0, -a, 0), (0, -b, 0)], r, n)

    axle(U, -0.23, 0.23, 0.704)
    axle("Boot", -0.194, 0.194, 0.743 if p.lod == 2 else 0.726)
    axle(A, 0.212, 0.244, 0.49)
    axle("Burnt", 0.239, 0.249, 0.398)
    axle("Locker", 0.243, 0.269, 0.339)
    axle(R, 0.262, 0.315, 0.172)
    axle(D, 0.305, 0.343, 0.103)
    if p.lod < 2:
        for i in range(24 >> p.lod):
            a = tau * i / (24 >> p.lod)
            for k in (-1, 1):
                p.solid(
                    [
                        [
                            (
                                r * cos(a + t + 0.07 * k * v),
                                v,
                                r * sin(a + t + 0.07 * k * v),
                            )
                            for t, v in [
                                (-0.078, k * 0.121 - 0.104),
                                (0.078, k * 0.121 - 0.104),
                                (0.078, k * 0.121 + 0.104),
                                (-0.078, k * 0.121 + 0.104),
                            ]
                        ]
                        for r in (0.69, 0.743)
                    ],
                    U,
                )
        for i in range(8):
            a = i * tau / 8
            for m, r, b, diam in [(Z, 0.221, 0.29, 0.034), (U, 0.303, 0.276, 0.029)]:
                u, v = r * cos(a), r * sin(a)
                rod(p, m, (u, -0.26, v), (u, -b, v), diam, 6)


def truck(p):
    from build_graybox import FACES, corners

    # Retain all four parking hulls. Moving wheels are cosmetic children.
    for center, size in [
        ((-0.03, 0, 0.957), (8.64, 1.77, 0.42)),
        ((2.43, 0, 1.675), (2.724, 2.671, 0.934)),
        ((2.217, 0, 2.683), (2.193, 2.657, 1.405)),
        ((-1.715, 0, 1.616), (5.536, 2.884, 0.147)),
    ]:
        p.hulls.append(
            (corners({"center": center, "size": size, "yaw": 0, "pitch": 0}), FACES)
        )
    # The front of the chassis narrows between the steering knuckles.
    block(p, A, (-1.215, 0, 0.957), (6.27, 1.77, 0.42), radius=0.092)
    block(p, A, (3.105, 0, 0.957), (2.37, 1.02, 0.42), radius=0.082)
    for x in AXLES:
        rod(p, D, (x, -1.177, 0.743), (x, 1.177, 0.743), 0.156)
        if p.lod < 2:
            for s in SIDES:
                for i in range(4):
                    block(
                        p,
                        A,
                        (x, s * (0.43 if x > 0 else 0.851), 0.547 - 0.037 * i),
                        (1.58 - 0.18 * i, 0.121, 0.043),
                    )
    # Underfloor tank and step.
    for s in (-1, 1):
        block(p, A, (0.324, s * 1.058, 0.901), (1.26, 0.543, 0.827), radius=0.113)
        for x in (-0.11, 0.744):
            block(p, D, (x, s * 1.066, 0.901), (0.086, 0.548, 0.836))
        block(p, "Plate", (1.503, s * 1.161, 0.792), (0.915, 0.493, 0.076))
        block(p, "Plate", (1.503, s * 1.161, 1.037), (0.915, 0.493, 0.076))
        block(p, "Locker", (-2.187, s * 1.186, 1.561), (3.594, 0.568, 0.091))
        block(p, A, (-3.937, s * 1.226, 1.009), (0.094, 0.512, 1.115))
    # Seats and footwell inside a hollow cab, separate from the simple collision.
    block(
        p,
        "Locker",
        (2.43, 0, 1.586),
        (2.724, 2.671, 0.125),
        radius=0.04,
    )
    block(
        p,
        "Locker",
        (1.184, 0, 2.444),
        (0.135, 2.657, 1.797),
        radius=0.044,
    )
    block(p, "Locker", (3.577, 0, 1.865), (0.43, 2.671, 0.548))
    block(p, D, (3.193, 0, 2.176), (0.443, 2.61, 0.269))
    for s in SIDES:
        block(p, A, (2.021, 0.641 * s, 1.806), (0.576, 0.611, 0.35))
        block(p, U, (2.021, 0.641 * s, 1.959), (0.664, 0.697, 0.132), radius=0.05)
        block(
            p,
            U,
            (1.681, 0.641 * s, 2.336),
            (0.135, 0.697, 0.873),
            pitch=7,
            radius=0.056,
        )
    block(p, D, (2.177, 0, 3.349), (2.366, 2.811, 0.146), radius=0.069)
    block(p, R, (3.753, 0, 1.952), (1.046, 2.493, 0.531), radius=0.096)
    block(p, A, (4.1, 0, 1.417), (0.349, 2.531, 0.812))
    block(p, A, (4.286, 0, 0.972), (0.398, 2.976, 0.311), radius=0.061)
    block(p, U, (4.296, 0, 1.612), (0.079, 1.273, 0.773))
    for j in range(9):
        block(p, D, (4.352, 0, 1.263 + 0.086 * j), (0.071, 1.266, 0.034), pitch=-16)
    for s in (-1, 1):
        block(p, "Locker", (4.146, s * 0.917, 1.97), (0.317, 0.569, 0.127))
        block(p, "Brass", (4.327, s * 1.117, 1.033), (0.347, 0.227, 0.072), pitch=6)
        rod(p, A, (4.392, s * 0.522, 0.802), (4.392, s * 0.522, 1.147), 0.094)
        rod(p, Z, (4.406, s * 0.47, 0.863), (4.406, s * 0.574, 0.863), 0.062, 6)
        bolts(p, 4.492, s * 0.852, 0.983, 0.231, 0.081, 0.027)
        pipe(
            p,
            A,
            [
                (1.162, s * 1.252, 1.009),
                (1.162, s * 1.474, 1.151),
                (1.162, s * 1.474, 2.788),
                (1.162, s * 1.265, 2.89),
            ],
            0.043,
            p.N + 3,
        )
        if p.lod < 2:
            for j in range(8):
                rod(
                    p,
                    Z,
                    (3.307, 0.197 * s + j * 0.126 * s, 3.257),
                    (3.386, 0.197 * s + j * 0.126 * s, 3.257),
                    0.017,
                    6,
                )
            for j in range(11):
                x = -4.22 + 0.495 * j
                pipe(
                    p,
                    "Brass",
                    [
                        (x, s * 1.425, 2.477),
                        (x + 0.228, s * 1.488, 2.11),
                        (x + 0.491, s * 1.425, 2.477),
                    ],
                    0.015,
                    6,
                )
            for j in range(2):
                block(
                    p, A, (-4.491, s * 0.718, 1.708 + j * 0.296), (0.036, 0.073, 0.092)
                )
                rod(
                    p,
                    Z,
                    (-4.512, s * 0.721, 1.704 + j * 0.297),
                    (-4.512, s * 0.954, 1.704 + j * 0.297),
                    0.032,
                )
    block(p, "Badge", (4.395, 0, 1.703), (0.02, 0.344, 0.181))
    for s in (-1, 1):
        block(
            p,
            A,
            (3.308, s * 0.653, 2.783),
            (0.161, 1.254, 0.946),
            pitch=-9,
            radius=0.063,
        )
        block(
            p, "SmokeGlass", (3.384, s * 0.653, 2.783), (0.051, 1.131, 0.806), pitch=-9
        )
        block(p, "Bone", (2.214, s * 1.335, 2.36), (1.938, 0.039, 1.658))
        block(p, "Locker", (2.214, s * 1.36, 2.36), (1.878, 0.038, 1.584))
        block(p, A, (2.214, s * 1.384, 2.786), (1.728, 0.047, 0.813))
        block(p, "SmokeGlass", (2.208, s * 1.409, 2.786), (1.594, 0.026, 0.713))
        block(p, R, (2.217, s * 1.394, 2.192), (1.882, 0.051, 0.172))
        block(p, D, (1.584, s * 1.436, 2.029), (0.317, 0.063, 0.071))
        block(p, A, (4.273, s * 0.971, 1.557), (0.166, 0.603, 0.587), radius=0.076)
        for r, m, u in [(0.231, D, 4.35), (0.194, "Brass", 4.379), (0.158, L, 4.396)]:
            rod(p, m, (u - 0.046, s * 0.971, 1.56), (u, s * 0.971, 1.56), r, 24)
        if p.lod < 2:
            for j in (-1, 0, 1):
                rod(
                    p,
                    A,
                    (4.415, s * 0.971 + j * 0.094, 1.373),
                    (4.415, s * 0.971 + j * 0.094, 1.747),
                    0.012,
                    8,
                )
            bolts(p, 4.36, s * 0.971, 1.56, 0.248, 0.232, 0.021)
            pipe(
                p,
                A,
                [
                    (2.932, s * 1.342, 2.194),
                    (2.963, s * 1.476, 2.427),
                    (2.963, s * 1.476, 2.97),
                ],
                0.022,
                p.N,
            )
            block(p, A, (2.969, s * 1.474, 2.79), (0.145, 0.076, 0.422))
            rod(p, A, (3.51, s * 0.217, 2.423), (3.394, s * 0.921, 2.94), 0.016)
            rod(p, U, (3.435, s * 0.53, 2.807), (3.356, s * 1.089, 3.084), 0.021)
            for j in range(8):
                p.box(
                    U,
                    (3.132 + 0.116 * j, s * 1.255, 2.001),
                    (0.056, 0.026, 0.257),
                    pitch=-15,
                )
        block(p, "Locker", (3.07, s * 1.21, 1.609), (2.198, 0.534, 0.134))
    block(p, D, (-1.715, 0, 1.616), (5.536, 2.884, 0.147))
    for i in range(13):
        p.box("Burnt", (-1.716, 0.214 * (i - 6), 1.703), (5.502, 0.209, 0.041))
    for s in (-1, 1):
        for j in range(3):
            block(
                p,
                "Locker",
                (-1.715, s * 1.392, 1.835 + j * 0.247),
                (5.545, 0.092, 0.235),
                radius=0.027,
            )
        for j in range(6):
            x = -4.374 + j * 1.058
            block(p, A, (x, s * 1.448, 2.024), (0.115, 0.093, 0.891))
            if p.lod < 2:
                for z in (1.76, 2.33):
                    rod(p, Z, (x, s * 1.479, z), (x, s * 1.504, z), 0.026, 6)
    block(p, "Locker", (0.962, 0, 2.198), (0.096, 2.817, 1.018))
    for j in range(3):
        block(p, "Locker", (-4.406, 0, 1.818 + j * 0.247), (0.131, 2.773, 0.231))
    for s in (-1, 1):
        block(p, "Tail", (-4.499, s * 0.974, 1.974), (0.035, 0.289, 0.191))
        block(p, Y, (-4.47, s * 0.974, 1.974), (0.041, 0.35, 0.286))
        block(p, A, (-4.451, s * 0.728, 1.688), (0.086, 0.313, 0.392))
    # Open rear, real ribs and cloth thickness. Slack varies from bay to bay.
    for j in range(6):
        x = -4.287 + j * 1.027
        pipe(
            p,
            A,
            [
                (x, 1.347 * cos(a * pi), 2.329 + 1.199 * sin(a * pi))
                for a in steps(2 * p.N)
            ],
            0.042,
            p.N + 2,
        )
    rows = []
    for t in steps((40, 20, 10)[p.lod]):
        x = -4.329 + 5.25 * t
        slack = 0.123 * sin(t * 5 * pi) ** 2
        arc = []
        for a in steps((28, 14, 8)[p.lod]):
            z = 2.372 + 1.215 * sin(pi * a) - slack * (0.3 + 0.7 * sin(pi * a))
            y = (1.411 + 0.041 * sin(t * 27 + a * 8) - slack * 0.32) * cos(a * pi)
            arc.append((x, y, z))
        rows.append(arc + [(u, v * 0.981, h - 0.027) for u, v, h in reversed(arc)])
    p.solid(rows, "Duck")


def rack(p):
    block(p, A, (0, 0, 0.068), (0.546, 1.343, 0.136), collision=True)
    for s in (-1, 1):
        block(p, "Locker", (-0.187, s * 0.61, 0.69), (0.103, 0.078, 1.31))
        p.beam(A, (-0.177, s * 0.61, 0.524), (0.218, s * 0.61, 0.108), 0.069)
    for z in (0.36, 1.073):
        block(p, "Locker", (-0.168, 0, z), (0.096, 1.26, 0.152))
    block(p, A, (-0.186, 0, 1.398), (0.103, 0.109, 0.683))
    block(p, D, (-0.034, 0, 1.709), (0.406, 0.118, 0.074))
    block(p, A, (0.137, 0, 1.638), (0.192, 0.496, 0.113))
    block(p, L, (0.137, 0, 1.569), (0.146, 0.432, 0.032))
    for j in (-1, 0, 1):
        y = j * 0.388
        block(p, U, (0.02, y, 0.146), (0.31, 0.196, 0.03))
        for t in (-1, 1):
            block(p, D, (-0.022, y + 0.069 * t, 1.075), (0.277, 0.046, 0.057))
            rod(
                p,
                "Brass",
                (0.111, y + 0.069 * t, 1.043),
                (0.111, y + 0.069 * t, 1.111),
                0.023,
            )
        block(p, "Badge", (-0.111, y, 0.35), (0.021, 0.235, 0.111))


def mess(p):
    for s in (-1, 1):
        block(p, A, (s * 0.936, 0.361, 1.399), (0.042, 0.049, 1.015))
        block(p, D, (s * 0.936, 0.181, 1.886), (0.053, 0.44, 0.062))
    block(p, "Locker", (0, 0, 1.885), (1.96, 0.144, 0.082))
    block(p, L, (0, 0, 1.837), (1.678, 0.073, 0.021))
    for x in (-0.794, 0.794):
        for s in (-1, 1):
            block(p, D, (x, s * 0.341, 0.424), (0.067, 0.067, 0.841))
            block(p, U, (x, s * 0.341, 0.036), (0.086, 0.086, 0.07))
            p.beam(A, (x, s * 0.34, 0.223), (x, -s * 0.34, 0.769), 0.036)
    block(p, A, (0, 0, 0.205), (1.634, 0.36, 0.065))
    block(p, "Locker", (0, 0, 0.882), (2, 0.84, 0.098), collision=True)
    for y in (-0.39, 0.39):
        block(p, "Brass", (0, y, 0.935), (1.967, 0.044, 0.023))
    for j in range(3):
        x = -0.624 + j * 0.622
        for z in range(5 if not p.lod else 2):
            h = 0.937 + 0.026 * z
            path = [
                (0.01, h),
                (0.139, h),
                (0.182, h + 0.049),
                (0.177, h + 0.06),
                (0.129, h + 0.023),
                (0.01, h + 0.023),
            ]
            start = len(p.v)
            p.lathe(W if z % 2 else D, path, 0, 360, p.N * 2)
            for i in range(start, len(p.v)):
                a, b, c = p.v[i]
                p.v[i] = (a + x, b + 0.103, c)
        rod(
            p, "Brass", (x - 0.169, -0.239, 0.945), (x + 0.081, -0.239, 0.945), 0.012, 8
        )
        block(p, A, (x + 0.112, -0.239, 0.948), (0.092, 0.061, 0.017))


def papers(p):
    block(p, "Burnt", (0, 0, 0.019), (0.354, 0.484, 0.038))
    for j in range(13 if not p.lod else 3):
        p.box(
            "Lint",
            (0.007 * sin(j), 0.005 * cos(j), 0.041 + 0.004 * j),
            (0.311, 0.423, 0.004),
            yaw=4 * sin(j),
        )
    p.box("Lint", (0, 0, 0.096), (0.321, 0.437, 0.005))
    if p.lod < 2:
        from lettering import letters

        for line, y, size, m in (
            ("RELIEF", 0.115, 0.009, R),
            ("REQUEST", 0.067, 0.005, D),
            ("HOBDAY", -0.009, 0.008, D),
            ("POST  07", -0.068, 0.004, D),
        ):
            for a, char in enumerate(line):
                for b, bits in enumerate(letters[char]):
                    for c in range(3):
                        if int(bits) & (4 >> c):
                            p.box(
                                m,
                                (-0.119 + (4 * a + c) * size, y - size * b, 0.0991),
                                (size * 0.96, size * 0.96, 0.0008),
                            )
        for y in (0.158, 0.036, -0.104, -0.172):
            p.box(D, (0, y, 0.0991), (0.264, 0.002, 0.001))
    if not p.lod:
        pipe(
            p,
            "Brass",
            [
                (0.063 + 0.041 * cos(i * tau), -0.129 + 0.041 * sin(i * tau), 0.111)
                for i in steps(16)
            ],
            0.002,
            6,
        )
    for j in (-1, 1):
        block(p, A, (j * 0.097, 0.183, 0.105), (0.041, 0.059, 0.013))
    rod(p, "Brass", (-0.109, 0.206, 0.118), (0.108, 0.206, 0.118), 0.009)
    rod(p, R, (0.062, -0.129, 0.097), (0.062, -0.129, 0.111), 0.039, 24)


def barricade(p):
    for y in (-2.47, 2.47):
        block(p, "Stone", (0, y, 0.24), (1.046, 0.826, 0.87), radius=0.085)
        block(p, A, (0, y, 1.34), (0.247, 0.247, 3.31))
        block(p, Y, (0, y, 2.929), (0.296, 0.296, 0.149))
    for j in range(3):
        z = 0.767 + 0.582 * j
        block(p, D, (0, 0, z), (0.19, 5.996, 0.347), collision=True)
        for i in range(-6, 7):
            p.box(Y if (i + j) % 2 else W, (0.102, 0.448 * i, z), (0.026, 0.307, 0.277))
    block(p, A, (0.128, 0, 2.152), (0.151, 1.966, 1.142))
    block(p, R, (0.209, 0, 2.152), (0.026, 1.864, 1.044))
    rod(p, W, (0.223, 0, 2.152), (0.247, 0, 2.152), 0.438, 24)
    rod(p, R, (0.246, 0, 2.152), (0.254, 0, 2.152), 0.385, 24)
    block(p, W, (0.258, 0, 2.152), (0.016, 0.613, 0.148))
    bolts(p, 0.228, 0, 2.152, 0.876, 0.452, 0.031)


def globe(p):
    # Avoid a seam through the visible face. UV0 is shared with the gallery.
    n = 6 * p.N
    for j in range(n // 2 + 1):
        v = j / (n // 2)
        b = (v - 0.5) * pi
        for i in range(n + 1):
            a = tau * (i / n - 0.5)
            p.v.append((cos(a) * cos(b), sin(a) * cos(b), sin(b)))
            if i * j:
                k = len(p.v) - 1
                face = [k - n - 2, k - n - 1, k, k - 1]
                if j == 1:
                    face.pop(0)
                if j == n // 2:
                    face.pop()
                p.f.append(face)
                p.slots.append("Map")


def project(key, mesh):
    if key == "Planet":
        n = round((0.25 + 2 * len(mesh.vertices)) ** 0.5 - 1.5)
        for i, loop in enumerate(mesh.loops):
            j, k = divmod(loop.vertex_index, n + 1)
            mesh.uv_layers.active.data[i].uv = (k / n, 2 * j / n)


KIT = {
    "Lastwagen": truck,
    "Rad": wheel,
    "Halter": rack,
    "Ausgabe": mess,
    "Gesuch": papers,
    "Sperre": barricade,
    "Planet": globe,
}


def layout():
    w = Layout(NAME)
    w.data["vehicle"] = vehicle()
    w.sockets["Halter"] = [((0.137, 0, 1.503), 91, 304, 29)]
    w.sockets["Ausgabe"] = [((0, 0, 1.765), 145, 386, 47)]
    placed = {"state": "convoy", "visible": False}
    for pos, a in [((35, 56, 0), -31), ((47, 67, 0), -54)]:
        park(w, pos, a, **placed)
    w.zone = "raum4_innenhof"
    arms = []
    for angle in [20, 25, 30]:
        # A low rack in the outer bay. Three separate stock points each.
        idx = w.put(
            "Halter", polar(19.72, angle, 0), angle + 180, useUCX=True, **placed
        )
        for j in (-1, 0, 1):
            y = j * 0.388
            arms.append(
                {
                    "stockCm": cm(w.at(idx, (0.02, y, 0.162))),
                    "yaw": -angle - 180,
                    "pitch": 94,
                }
            )
            w.child(idx, "SM_Service_Siegel", (-0.091, y, 0.315), **placed)
    w.data["attachments"]["rifles"] = arms
    w.put("Gesuch", polar(1.812, 112, 1.151), -159, **placed)
    w.put("Ausgabe", (-11.25, 10.376, 0), 24, **placed)
    w.put("Ausgabe", (-8.57, 4.76, 0), 35, **placed)
    w.zone = "aussen_hof"
    for i, (x, y, a) in enumerate([(-157, 225, -63), (-33, -344, 66), (148, -26, 162)]):
        w.put(
            "Sperre", (x, y, height(x, y)), a, state="boundary_" + str(i), useUCX=True
        )
    # The moving descent camera owns this body. It is absent from the ground scene.
    w.data["approach"] = {
        "mesh": "SM_Outlook_Planet",
        "radiusCm": 100,
        "texture": "../passage/Orisune_C.png",
        "axis": [0, 0, 1],
        "collision": False,
    }
    w.data["phases"] = {"fertig": {"hide": [], "show": ["convoy"]}}
    return w


views = {
    "orbit": ((3.91, 0.125, 0.219), (0, 0, 0), 35, [], "orbit"),
    "mess": (
        (-7.88, 7.67, 1.71),
        (-11.27, 10.41, 1.07),
        32,
        ["convoy"],
        "raum4_innenhof",
    ),
    "park": ((39.66, 42.39, 2.12), (35.46, 56, 1.74), 31, ["convoy"], "aussen_hof"),
    "load": ((27.03, 56.86, 2.14), (31.96, 57.57, 2.23), 32, ["convoy"], "aussen_hof"),
    "rack": (
        polar(15.6, 24, 1.54),
        polar(19.72, 25, 0.931),
        24,
        ["convoy"],
        "raum4_innenhof",
    ),
    "desk": (
        (-1.11, 2.746, 2.013),
        polar(1.812, 112, 1.204),
        51,
        ["convoy"],
        "raum4_innenhof",
    ),
}


def materials(bank, specs, root):
    import common

    bank["Tail"] = common.material("Ref_Tail", (1, 0.018, 0.005), 0.37, 0, 4)
    specs["Ref_Tail"] = {
        "colorLinear": [1, 0.018, 0.005],
        "roughness": 0.37,
        "metallic": 0,
        "emission": 4,
    }
    bank["SmokeGlass"] = common.material(
        "Ref_SmokeGlass", (0.028, 0.057, 0.063), 0.29, 0.21
    )
    specs["Ref_SmokeGlass"] = {
        "colorLinear": [0.028, 0.057, 0.063],
        "metallic": 0.21,
        "roughness": 0.29,
        "emission": 0,
    }
    passage.materials(bank, specs, root)
    specs["Ref_Orisune"]["base"] = "../passage/Orisune_C.png"


def preview_objects(bank, site, layout):
    import field_stock
    import service
    from forms import Part

    layout.zone = "orbit"
    layout.put("Planet", (0, 0, 0), -35)
    part = Part(0)
    field_stock.capture(part)
    service.seal(part)
    ob = part.object("Seal", bank)
    field_stock.project(part, ob.data)
    ob.hide_render = True
    return {"SM_Service_Siegel": ob}
