"""Centimetre module list and rigid flight controls for the Watchbill pilot."""

from math import cos, pi, sin, tau

import forge as f
import numpy as np
import thrust
from forms_drone import B, C, L, P, S, block, link
from mathutils import Matrix as M
from mathutils import Vector as V
from modules import bar, box, hull, sides

# A landed vehicle has its root on the ground, independent of the chosen payload.
datum = 78
clips = {"Hover": 60, "Bank": 60, "Brake": 42, "Takeoff": 60, "Land": 60}
parts = {
    "Frame": "keel",
    "Face": "visor",
    "Antenna": "paired_fins",
    "Drive": "vector",
    "Mount": "yoke",
    "Weapon": "patience",
}


def slot(key):
    return {
        "antenna": "Antenna",
        "brow": "Face",
        "Drive": "Drive",
        "flap": "Drive",
        "swivel": "Mount",
        "shoe": "Mount",
        "payload": "Weapon",
    }.get(key.split("_")[0], "Frame")


def undercarriage():
    for s in sides:
        for i, x in enumerate((-32, 40)):
            y = s * 21
            link("chassis", None)
            bar(f.T, (x, 13 * s, -6), (x, y, -19), 5, 6)
            f.cap(B, x, y, -20, 3.8, 7, "Y", 10)
            link(f"strut_{s}_{i}", (x, y, -20), "chassis")
            block(S, (x, y, -47), (3.1, 3.2, 46), 0)
            box(f.T, (x, y, -34), (5.4, 5.6, 20), 0.55)
            box(C, (x, y, -33), (5.84, 5.94, 12))
            box(P, (x, y, -40), (5.86, 5.97, 2), 0)
            box(f.D, (x, y, -69), (4.86, 5, 11), 0.47)
            box(B, (x, y, -65), (5.19, 5.25, 2), 0)
            box(f.T, (x, y, -74.7), (14, 7, 3), 0.62)
            block(f.R, (x, y, -77), (12, 6, 2), 0)
            box(L, (x, y + 3.45 * s, -74.6), (7, 0.5, 0.75), 0)


def assemble():
    f.watchbill(lambda s: thrust.vectors(s, flight=True), flight=True)
    undercarriage()
    link("payload", (1, 0, -34), "shoe")


def far():
    # A single distant traffic mesh. No landing gear at this screen size.
    link("chassis", (0, 0, 0), "root")
    hull(
        f.T,
        [
            (-72, 0, 1, 16, 10),
            (-27, 0, 2, 23, 14),
            (52, 0, 1, 16, 10),
            (73, 0, -3, 8, 5),
        ],
        0,
    )
    hull(C, [(18, 0, 8, 17, 5), (65, 0, 4, 11, 4)], 0)
    block(L, (73, 0, -2), (1, 15, 2), 0)
    for s in sides:
        f.flank(f.T, [(-42, 10), (-62, 35), (-58, 12)], s * 14, 3, 0)
        f.plate(
            f.D, [(-57, 10 * s), (47, 11 * s), (36, 63 * s), (-73, 88 * s)], -1, 12, 0
        )
        for j in range(4):
            x = -51 + 31 * j
            y = (62 - j * 8.6) * s
            z = 8 - j * 2.1
            block(
                C if j in (0, 3) else S,
                (x, y, z),
                (25, 47, 15),
                0,
                M.Rotation(s * 0.34, 3, "Z"),
            )
            block(L, (x - 8, y + 24 * s, z - 9), (17, 3, 5), 0)
    block(f.D, (0, 0, -27), (20, 13, 28), 0)
    block(C, (18, 0, -43), (59, 10, 12), 0)
    block(f.D, (59, 0, -44), (34, 6, 6), 0)
    block(P, (25, 0, -57), (15, 8, 17), 0)


def smooth(t):
    x = min(1, max(0, t))
    return x * x * (3 - 2 * x)


def pose(name, t, hinges):
    """Rest-to-pose matrices. Travel along the route stays with the actor."""
    lift = 34.0
    bank = pitch = yaw = 0.0
    retract = 1.0
    pulse = sin(t * tau) ** 2
    if name in ("Land", "Takeoff"):
        u = t if name == "Takeoff" else 1 - t
        lift *= smooth(u / 0.84)
        retract = smooth((u - 0.26) / 0.65)
        pitch = -0.034 * sin(pi * u) ** 2
    elif name == "Hover":
        lift += 1.75 * (1 - cos(t * tau))
        bank = 0.025 * sin(t * tau)
    elif name == "Bank":
        bank = 0.39 * sin(pi * t) ** 2
        yaw = 0.17 * sin(pi * t) ** 2
        pitch = -0.09 * sin(pi * t) ** 2
        lift += 5 * pulse
    elif name == "Brake":
        pitch = -0.26 * sin(pi * t) ** 2
        lift += 8 * sin(pi * t) ** 2
    else:
        raise ValueError(name)
    center = V((0, 0, datum))
    flying = (
        M.Translation(center + V((0, 0, lift)))
        @ M.Rotation(yaw, 4, "Z")
        @ M.Rotation(pitch, 4, "Y")
        @ M.Rotation(bank, 4, "X")
        @ M.Translation(-center)
    )
    frame = {"root": np.eye(4)}
    for key, (p, parent) in hinges.items():
        if not parent:
            continue
        point = V(p)
        turn = M.Identity(4)
        if key.startswith("strut_"):
            turn = M.Rotation(retract * 1.35, 4, "Y")
        if key.startswith("flap_"):
            _, s, j = key.split("_")
            angle = (
                -0.23 * (1 - retract)
                + bank * int(s) * 0.62
                + pitch * (int(j) - 1.5) * 0.8
            )
            if name == "Hover":
                angle += 0.079 * sin(t * tau + int(j) * pi / 2) * sin(t * pi) ** 2
            turn = M.Rotation(int(s) * angle, 4, "X")
        frame[key] = np.array(
            flying @ M.Translation(point) @ turn @ M.Translation(-point)
        )
    return frame


def low():
    """Keep joints and the four contact pads exact at the last skeletal level."""
    link("chassis", None)
    hull(f.T, [(-72, 0, 1, 16, 10), (-27, 0, 2, 23, 14), (52, 0, 1, 16, 10)], 0)
    hull(S, [(-57, 0, 9, 10, 4), (-36, 0, 12, 16, 7), (27, 0, 12, 13, 3)], 0)
    link("brow", None)
    hull(C, [(18, 0, 8, 17, 5), (52, 0, 5, 16, 6), (73, 0, 0, 8, 3)], 0)
    hull(f.D, [(26, 0, -4, 15, 7), (72, 0, -4, 8, 3)], 0)
    block(L, (72, 0, -3), (1, 15, 2), 0)
    block(P, (21, 0, 9), (5, 35, 10), 0)
    for s in sides:
        link(f"antenna_{s}", None)
        f.flank(f.T, [(-42, 10), (-62, 35), (-58, 12)], s * 14, 3, 0)
        link("chassis", None)
        f.plate(
            f.D, [(-57, 10 * s), (47, 11 * s), (36, 58 * s), (-67, 78 * s)], -1, 10, 0
        )
        for i, x in enumerate((-32, 40)):
            y = s * 21
            link("chassis", None)
            block(f.T, (x, s * 18, -11), (7, 10, 16), 0)
            f.cap(B, x, y, -20, 3.8, 7, "Y", 8)
            link(f"strut_{s}_{i}", None)
            block(S, (x, y, -49), (3, 3, 50), 0)
            block(C, (x, y, -34), (5, 5, 19), 0)
            block(f.D, (x, y, -75.5), (13, 6, 5), 0)
        for j in range(4):
            x = -51 + 31 * j
            y = (62 - j * 8.6) * s
            z = 8 - j * 2.1
            link(f"Drive_{s}_{j}", None)
            rot = M.Rotation(s * 0.34, 3, "Z")
            block(f.D, (x, y, z - 2), (24, 44, 16), 0, rot)
            block(C if j in (0, 3) else S, (x, y, z + 7), (21, 34, 8), 0, rot)
            block(L, (x - 8, y + 21 * s, z - 6), (16, 3, 4), 0, rot)
            block(f.T, (x - 5, y + 14 * s, z - 12), (16, 11, 11), 0, rot)
            f.cap(B, x - 7.2, y + 20 * s, z - 18.4, 1.95, 17, "X", 8)
            link(f"flap_{s}_{j}", None)
            block(
                C,
                (x - 9.4, y + s * 26.7, z - 21),
                (14, 8, 1.5),
                0,
                M.Rotation(-s * 0.36, 3, "X"),
            )
    link("swivel", None)
    block(f.D, (0, 0, -20), (20, 13, 22), 0)
    f.cap(B, 2, 0, -28, 4, 19, "Y", 8)
    link("shoe", None)
    block(S, (1, 0, -29.36), (16, 10, 6), 0)
    link("payload", None)
    block(C, (18, 0, -43), (59, 10, 13), 0)
    block(f.D, (59, 0, -44), (34, 6, 6), 0)
    block(P, (25, 0, -57), (15, 8, 17), 0)
