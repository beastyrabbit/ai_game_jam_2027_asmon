"""Portal hauler with a removable sling and separate loaded and empty flybys."""

from math import sin, tau

import flight
import forge as f
import thrust
from forms_drone import B, C, L, S, block, link, rod
from mathutils import Matrix as M
from modules import hull, sides

title, prefix, code = "Towline", "TW", "D15"
extent, datum, lift = 343, 191, 62
parts = {
    "Frame": "portal",
    "Face": "grille",
    "Antenna": "short_fins",
    "Drive": "piston",
    "Rigging": "sling",
    "Cargo": "ore_skip",
}
moving, contact = "press_", "chassis"


def slot(key):
    return {
        "chassis": "Frame",
        "tug": "Face",
        "antenna": "Antenna",
        "sling": "Rigging",
        "cargo": "Cargo",
    }.get(key.split("_")[0], "Drive")


def supports(detail):
    link("chassis", None)
    for x in (-108, 103):
        for s in sides:
            block(S, (x, s * 56, -135), (10, 13, 98), 0)
            block(f.D, (x, s * 56, -185), (21, 26, 12), 0)
            if detail:
                block(f.O, (x, s * 56, -107), (17, 18, 37), 1.2)
                block(f.T, (x, s * 56, -170), (16, 19, 24), 1)
                block(B, (x, s * 56, -158), (16, 19, 3), 0.3)
                for z in (-97, -105, -113):
                    block(f.D, (x, s * 65, z), (13, 1.7, 3), 0)
                block(L, (x, s * 69, -185), (13, 1.8, 2), 0)


def assemble():
    f.towline(lambda s: thrust.pistons(s, flight=True), flight=True)
    supports(True)


def silhouette(sky=False):
    link("chassis", (0, 0, 0), "root")
    block(f.O, (0, 0, 48), (60, 110, 48), 0)
    for x in (-108, 103):
        block(f.T, (x, 0, 0), (37, 112, 22), 0)
    if not sky:
        supports(False)
    for s in sides:
        link("chassis", None)
        block(C, (0, s * 52, 0), (292, 35, 41), 0)
        block(f.T, (0, s * 87, 0), (288, 46, 19), 0)
        for x in (-108, 103):
            block(f.T, (x, s * 56, -47), (25, 23, 85), 0)
            if sky:
                block(S, (x, s * 56, -136), (14, 17, 109), 0)
        link(f"antenna_{s}", (-112, 49 * s, 23))
        f.flank(f.D, [(-110, 19), (-134, 58), (-128, 19)], 49 * s, 7, 0)
        for i, x in enumerate((-103, 0, 103)):
            y = s * 131
            link(f"Drive_{s}_{i}", (x, y, 5))
            block(f.O, (x, y, 16), (79, 72, 48), 0)
            block(f.T, (x, y, -20), (59, 55, 26), 0)
            if not sky:
                block(C, (x, y, 39), (62, 52, 10), 0)
                block(L, (x, y, -16), (62, 57, 6), 0)
                block(L, (x, y, -27), (62, 57, 6), 0)
            link(f"press_{s}_{i}", (x, y, -43), f"Drive_{s}_{i}")
            block(f.O, (x, y, -41), (54, 49, 11), 0)
            if not sky:
                block(L, (x, y, -48), (34, 31, 4), 0)
    link("tug_head", (116, 0, 2))
    hull(f.D, [(72, 0, 5, 21, 10), (108, 0, 6, 33, 20), (165, 0, -2, 25, 15)], 0)
    for s in sides:
        block(L, (165, s * 12, 0), (3, 13, 7), 0)
    link("sling", (0, 0, 36))
    for s in sides:
        for j in sides:
            rod(S, (s * 21, j * 26, 28), (s * 64, j * 39, -98), 4, 4, 0)
        block(f.T, (s * 64, 0, -98), (13, 110, 11), 0)
    link("cargo", (0, 0, -100), "sling")
    block(f.O, (0, 0, -144), (164, 101, 84), 0)
    for s in sides:
        block(f.T, (0, 0, -144 + s * 41), (179, 110, 10), 0)
        if not sky:
            block(f.D, (s * 64, 0, -144), (10, 113, 89), 0)


def low():
    silhouette()


def far():
    flight.simple_hull(lambda: silhouette(True))


def empty():
    flight.simple_hull(lambda: silhouette(True), ("cargo", "sling"))


def pose(name, t, hinges):
    def local(key, t, power, roll, pitch):
        if key.startswith(moving):
            # Paired feet stay level under load. Front and rear oppose the middle.
            delta = power * (5 + 4 * sin(tau * t) * (-1) ** int(key[-1]))
            return M.Translation((0, 0, -delta))

    return flight.movement(name, t, hinges, lift, 0.12, local)


def boxes(bones):
    return (
        [
            ("chassis", [0, 0, 0], [285, 128, 40]),
            ("tug_head", [18, 0, 0], [61, 62, 38]),
            ("cargo", [0, 0, -44], [179, 110, 92]),
        ]
        + [(k, [0, 0, 0], [75, 68, 103]) for k in bones if k.startswith("Drive")]
        + [
            ("chassis", [x, 56 * s, -100], [20, 23, 182])
            for x in (-108, 103)
            for s in sides
        ]
    )
