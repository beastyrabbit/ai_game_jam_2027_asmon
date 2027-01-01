"""Pocket lantern. Four open coils, one round eye and a suspended work light."""

from math import atan2, pi, tau

import drive_set
import forge as f
import scout
from forms_drone import B, C, L, P, S, block, link, rod, turn
from modules import polar, ring, sides

title, prefix, code = "Mote", "MT", "D01"
extent = 24
angle = (31, 19)
datum, lift, slot, pose, moving, contact = (
    scout.datum,
    scout.lift,
    scout.slot,
    scout.pose,
    scout.moving,
    scout.contact,
)
parts = {
    "Frame": "button",
    "Face": "cyclops",
    "Antenna": "fireflies",
    "Drive": "coil",
    "Tool": "lantern",
}
stations = [(x, y, 1) for x in (-5.1, 5.1) for y in (-8.45, 8.45)]


def body(detail):
    scout.skeleton()
    if detail:
        turn(
            f.T,
            (0, 0, 0),
            [(2.4, -3.2), (4.2, -2.8), (5.5, -1.2), (5.4, 1.4), (4.3, 3), (3, 3.8)],
            n=20,
        )
        turn(
            C,
            (0, 0, 0),
            [(5.52, 0.2), (5.62, 1.5), (4.51, 3.23), (2.8, 4.2), (0.85, 4.35)],
            n=24,
        )
        ring(P, (0, 0, 1.5), 5.66, 0.3, 0.54, n=28)
        ring(B, (0, 0, -1.45), 5.27, 0.54, 0.46, n=24)
        f.cap(B, 0, 0, 4.18, 2, 0.51, n=16)
        f.cap(f.G, 0, 0, 4.46, 1.35, 0.16)
        f.patch(0, 0, 4.55, 0.39)
        for i in range(9):
            a = pi * (0.39 + 0.15 * i)
            rod(f.D, polar(5.14, a, 2.4), polar(3.9, a, 3.75), 0.38, 0.36, 0.04)
    else:
        f.cap(C, 0, 0, 0.4, 5.5, 6, n=10)
        f.cap(P, 0, 0, 1.2, 5.8, 0.8, n=10)
    for s in sides:
        for x in (-2.85, 2.4):
            rod(f.T, (x, s * 2.7, -1), (x - 0.9, s * 4.2, -8.5), 0.7, 0.78, 0)
        block(S, (-1, s * 4.2, -8.45), (8.3, 1.34, 1.1), 0)
        if detail:
            block(B, (1.8, s * 4.2, -7.95), (1, 1.36, 0.32), 0.07)
    for x, y, z in stations:
        rod(f.T, (x * 0.55, y * 0.36, 0), (x, y, z), 1.27, 0.91, 0)
    link("mask", None)
    f.cap(f.D, 5, 0, 0, 3, 2.6, "X", 16 if detail else 8)
    if detail:
        f.cap(B, 6.3, 0, 0, 2.66, 0.7, "X", 24)
        f.cap(f.G, 6.75, 0, 0, 2.23, 0.5, "X", 24)
        ring(B, (7.1, 0, 0), 1.85, 0.24, 0.22, "X", 24)
        for s in sides:
            block(C, (5.23, s * 2.85, 0), (1.6, 0.8, 3.4), 0.21)
    for s in sides:
        block(L, (7.03 if detail else 6.32, s * 0.79, 0.12), (0.23, 0.64, 1.72), 0.09)
    f.cap(f.T, 4.5, 0, -3, 1.24, 0.94, n=10)
    link("receiver", None)
    for s in sides:
        rod(S, (-2.2, s * 1.6, 3), (-4.3, s * 3.1, 6.74), 0.36, 0.36, 0)
        f.cap(B, -4.3, s * 3.1, 6.7, 0.58, 0.73, n=8)
        f.cap(L, -4.3, s * 3.1, 7.23, 0.44, 0.41, n=6)
    link("tool", None)
    f.cap(B, 4.5, 0, -4.52, 1.58, 1.67, n=12 if detail else 6)
    f.cap(L, 4.5, 0, -5.98, 1.9, 1.37, n=16 if detail else 6)
    if detail:
        for j in range(6):
            a = tau * j / 6
            rod(
                f.T,
                polar(1.48, a, -4.9) + f.V((4.5, 0, 0)),
                polar(1.88, a, -6.76) + f.V((4.5, 0, 0)),
                0.24,
                0.24,
                0,
            )
        ring(B, (4.5, 0, -6.74), 2.02, 0.34, 0.32, n=16)
    link("Drive", None)
    for x, y, z in stations:
        if detail:
            scout.module(drive_set.coil, (x, y, z), 0.169, atan2(y, x))
        else:
            f.cap(f.T, x, y, z, 3.55, 2.8, n=8)
            f.cap(B, x, y, z + 1.5, 3.21, 0.64, n=8)


def assemble():
    body(True)


def low():
    body(False)


def far():
    link("chassis", (0, 0, 0), "root")
    f.cap(C, 0, 0, 0, 5.5, 6, n=8)
    f.cap(L, 5.6, 0, 0, 2, 1.6, "X", 6)
    f.cap(L, 4.5, 0, -4, 2, 4, n=6)
    for x, y, z in stations:
        rod(f.T, (x / 2, y / 3, 0), (x, y, z), 2, 1, 0)
        f.cap(B, x, y, z, 3.55, 3, n=8)


def boxes(bones):
    return [("chassis", [0, 0, 0], [11, 10, 7]), ("tool", [0, 0, -2], [4, 4, 3])] + [
        ("Drive", [x, y, 0], [7, 7, 3.5]) for x, y, _ in stations
    ]
