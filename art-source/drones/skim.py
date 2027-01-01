"""Reconnaissance delta with a three-leaf field sail on either wingtip."""

from math import pi, sin

import flight
import forge as f
import thrust
from forms_drone import B, C, L, P, S, block, link, rod
from mathutils import Matrix as M
from modules import hull, sides

title, prefix, code = "Skim", "SKM", "D10"
extent, datum, lift = 382, 46, 74
parts = {
    "Frame": "arrow",
    "Face": "slit",
    "Antenna": "rudders",
    "Wing": "delta",
    "Drive": "sail",
}
moving, contact = "sail_", "chassis"


def slot(key):
    return {"chassis": "Frame", "snout": "Face", "keel": "Antenna", "wing": "Wing"}.get(
        key.split("_")[0], "Drive"
    )


def runners():
    link("chassis", None)
    for s in sides:
        for x in (-40, 38):
            rod(f.T, (x, s * 14, -6), (x - 12, s * 22, -42), 5, 5, 0)
            rod(S, (x - 3, s * 14, -10), (x - 7, s * 22, -31), 2, 3, 0)
        block(f.D, (-13, s * 22, -43), (114, 7, 6), 0)
        block(B, (30, s * 22, -40), (22, 7, 2), 0)


def assemble():
    f.skim(lambda s: thrust.sails(s, flight=True))
    runners()


def silhouette(sky=False):
    link("chassis", (0, 0, 0), "root")
    hull(
        f.T,
        [
            (-94, 0, 1, 16, 6),
            (-58, 0, 2, 27, 14),
            (60, 0, 0, 21, 10),
            (119, 0, -6, 6, 3),
        ],
        0,
    )
    if not sky:
        runners()
    link("snout", (95, 0, -4))
    hull(C, [(42, 0, 6, 18, 8), (128, 0, -5, 6, 2)], 0)
    block(f.I, (125, 0, -6), (7, 12, 2), 0)
    for s in sides:
        link(f"wing_{s}", (0, s * 21, 0))
        f.plate(
            f.T,
            [
                (72, s * 14),
                (-56, 154 * s),
                (-104, 158 * s),
                (-60, 74 * s),
                (-69, s * 14),
            ],
            0,
            10,
            0,
        )
        f.plate(
            C, [(66, s * 19), (-56, 150 * s), (-69, 145 * s), (-28, s * 67)], 6, 4, 0
        )
        link(f"jet_{s}", (-52, 41 * s, 0))
        hull(
            f.D,
            [(-110, 45 * s, 5, 8, 7), (-31, s * 43, 6, 17, 14), (43, 30 * s, 3, 7, 6)],
            0,
        )
        link(f"keel_{s}", (-70, s * 41, 14))
        f.flank(C, [(-94, 8), (-44, 14), (-86, 53), (-105, 53)], 45 * s, 6, 0)
        if not sky:
            block(P, (-93, s * 45, 47), (20, 7, 5), 0)
        link(f"Drive_{s}", (-58, 147 * s, 0))
        block(f.D, (-46, 154 * s, 4), (8, 35, 29), 0)
        block(L, (-46, 172 * s, 4), (6, 3, 7), 0)
        for k in (-1, 0, 1):
            link(f"sail_{s}_{k}", (-52, 168 * s, 4 + 13 * k), f"Drive_{s}")
            tip = (-171 + 16 * abs(k), 170 * s, 11 + k * 38)
            p = (-52, 168 * s, 4 + k * 13)
            q = (-105, 176 * s, 8 + k * 33)
            for a, b in [(p, q), (q, tip)]:
                rod(C if k else f.T, a, b, 17, 4, 0)
                if not sky:
                    rod(
                        f.I,
                        (a[0], a[1] + 8 * s, a[2]),
                        (b[0], b[1] + 8 * s, b[2]),
                        2,
                        3,
                        0,
                    )


def low():
    silhouette()


def far():
    flight.simple_hull(lambda: silhouette(True))


def pose(name, t, hinges):
    def local(key, t, power, roll, pitch):
        if key.startswith(moving):
            side, blade = map(int, key.split("_")[1:])
            spread = 0.16 * (power - 1) + 0.27 * roll * side - 0.31 * pitch
            if name == "Hover":
                spread += 0.038 * sin(pi * t) ** 2
            return M.Rotation(blade * spread - 0.12 * pitch, 4, "Y")

    return flight.movement(name, t, hinges, lift, 0.34, local)


def boxes(bones):
    return (
        [("chassis", [0, 0, 0], [183, 44, 27]), ("snout", [8, 0, 0], [48, 22, 12])]
        + [(f"wing_{s}", [-29, 57 * s, 0], [89, 113, 13]) for s in sides]
        + [(f"Drive_{s}", [-38, 22 * s, 6], [110, 32, 55]) for s in sides]
    )
