"""Ore finder with three rail pairs and a jointed tuning fork."""

from math import pi

import drive_set
import forge as f
import scout
from forms_drone import B, C, L, P, S, block, link, rod
from modules import hull, sides

title, prefix, code = "Telltale", "TT", "D02"
extent = 76
angle = (59, 30)
reuse = "Mote"
datum, lift, slot, pose, moving, contact = (
    scout.datum,
    scout.lift,
    scout.slot,
    scout.pose,
    scout.moving,
    scout.contact,
)
parts = {
    "Frame": "wishbone",
    "Face": "ore_reader",
    "Antenna": "tines",
    "Drive": "rails",
    "Tool": "fork",
}
stations = [(10, -27, 1), (10, 27, 1), (-30, 0, 1)]


def body(detail):
    scout.skeleton()
    hull(
        f.D,
        [(-20, 0, 1, 2, 2), (-7, 0, 1, 7, 4), (5, 0, 1, 7, 3.8), (15, 0, 0, 4, 2)],
        0.48 if detail else 0,
    )
    hull(
        C,
        [(-18, 0, 3, 2, 1), (-9, 0, 5, 5, 2), (4, 0, 5, 6, 2), (10, 0, 3, 4, 1)],
        0.3 if detail else 0,
    )
    if detail:
        hull(P, [(-10, 0, 5, 5, 2.1), (-7, 0, 5, 5.4, 2.1)], 0.1)
        f.patch(-3, 0, 7.13, 0.95)
        f.gills(2, 0, 7.09, 4, 6, 0.86)
        for s in sides:
            block(B, (-5, s * 6.8, 1), (10, 0.9, 1), 0.17)
    for s in sides:
        for x in (-9, 4):
            rod(f.T, (x, s * 4, 0), (x - 2, s * 8, -8), 1.2, 1.3, 0)
        block(S, (-4, s * 8, -8.25), (18, 2, 1.5), 0)
        if detail:
            block(B, (-3, s * 8, -7.42), (7, 1.8, 0.59), 0.12)
        f.plate(
            f.T,
            [(-10, s * 5), (4, s * 6), (14, s * 26), (7, s * 28)],
            1,
            3,
            0.37 if detail else 0,
        )
        if detail:
            f.plate(
                C, [(-7, s * 6), (2, s * 6), (13, s * 25), (10, s * 25)], 2.8, 1.6, 0.25
            )
            f.plate(
                P, [(5, s * 17), (9, s * 17), (10, s * 19), (6, s * 19)], 3.61, 0.25, 0
            )
            rod(B, (-7, s * 7, 1), (8, s * 26, 1), 1.2, 1.2, 0.1)
            for x in (-2, 2):
                f.cap(S, x, 8 * s, 3.62, 0.86, 0.56, n=8)
    block(f.T, (-21, 0, 1), (17, 4, 4), 0)
    link("Drive", None)
    for x, y, z in stations:
        if detail:
            scout.module(drive_set.rails, (x, y, z), 0.29, pi if x < 0 else 0)
        else:
            block(f.T, (x, y, z), (14, 7, 3), 0)
            for s in sides:
                block(C, (x, y + 3.4 * s, z), (21, 2.4, 3), 0)
    link("mask", None)
    hull(
        f.G,
        [(7, 0, 1, 6, 3), (16, 0, 1, 5, 2.3), (18, 0, 1, 2, 2)],
        0.23 if detail else 0,
    )
    for s in sides:
        rod(C, (6, s * 5, 4), (17, s * 3, 3), 2, 1.6, 0.16 if detail else 0)
        for i in range(3 if detail else 1):
            rod(
                f.I,
                (16.1 + i * 0.58, s * (5 - i * 0.9), 0),
                (16.1 + i * 0.58, s * (5 - i * 0.9), 2.1 - i * 0.31),
                0.46,
                0.55,
                0,
            )
    f.cap(B, 17.92, 0, 1, 1.58, 1.18, "X", 10)
    f.cap(L, 18.55, 0, 1, 1.02, 0.26, "X", 8)
    f.cap(f.T, 4.5, 0, -2.61, 1.23, 1.68, n=10)
    link("receiver", None)
    for s in sides:
        f.flank(
            f.T,
            [(-8, 5), (-13, 6), (-20, 14), (-18, 15), (-13, 12)],
            s * 2.7,
            1,
            0.09 if detail else 0,
        )
        if detail:
            rod(B, (-10, s * 2.7, 6), (-18, s * 2.7, 14), 1.37, 1, 0.14)
            block(P, (-18, s * 2.7, 14), (1.6, 1.3, 2), 0.26)
    link("tool", None)
    block(f.T, (6, 0, -4.76), (5, 4, 1.87), 0.21 if detail else 0)
    for s in sides:
        rod(
            B,
            (6, s * 1.35, -4.81),
            (33, s * 4.8, -5.7),
            1.23,
            1.18,
            0.12 if detail else 0,
        )
        f.cap(S, 33, s * 4.8, -5.7, 1.74, 3.15, n=12 if detail else 6)
        if detail:
            rod(f.T, (10, s * 1.86, -4.96), (19, s * 3, -5.27), 1.8, 1.69, 0.2)
            for j in range(4):
                rod(
                    C,
                    (20 + 2 * j, s * (3.14 + j * 0.25), -5.31 - j * 0.07),
                    (21 + 2 * j, s * (3.27 + j * 0.25), -5.34 - j * 0.07),
                    1.47,
                    1.39,
                    0.1,
                )
            f.cap(L, 33, s * 4.8, -4.06, 1.13, 0.29, n=10)
            f.cap(f.D, 33, s * 4.8, -7.27, 1.52, 0.68, n=10)


def assemble():
    body(True)


def low():
    body(False)


def far():
    link("chassis", (0, 0, 0), "root")
    hull(C, [(-24, 0, 1, 3, 2), (0, 0, 2, 8, 6), (18, 0, 1, 4, 3)], 0)
    f.flank(f.T, [(-7, 4), (-19, 15), (-13, 4)], 0, 5, 0)
    for s in sides:
        rod(f.T, (-5, s * 4, 1), (11, s * 27, 1), 8, 3, 0)
        rod(B, (6, s, -2), (34, s * 5, -6), 2, 2, 0)
        block(L, (33, 5 * s, -6), (4, 4, 4), 0)
    for x, y, z in stations:
        block(f.T, (x, y, z), (14, 7, 4), 0)
        for s in sides:
            block(C, (x, y + 3.4 * s, z), (21, 2.4, 3), 0)


def boxes(bones):
    return [
        ("chassis", [-3, 0, 1], [32, 13, 9]),
        ("tool", [15, 0, -1.7], [31, 10, 3]),
        ("mask", [10, 0, 1], [10, 10, 5]),
    ] + [("Drive", [x, y, 0], [21, 10, 4]) for x, y, _ in stations]
