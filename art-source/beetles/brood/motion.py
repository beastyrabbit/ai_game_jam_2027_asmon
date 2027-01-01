"""One loop includes a blink, tasting, opening mandibles and a flex of the sickle."""

from math import pi, sin, cos
from mathutils import Matrix as M, Vector as V
import sculpt as sc
import numpy as np


def frame(t):
    f = t * 2 * pi
    moves = {}

    def rotate(key, axis, angle):
        pivot, parent = sc.bones[key]
        to = M.Translation(V(pivot))
        moves[key] = (
            moves.get(parent, M.Identity(4))
            @ to
            @ M.Rotation(angle, 4, axis)
            @ to.inverted()
        )

    rotate("root", "Z", 0)
    rotate("skull", "Y", 0.053 * sin(f))
    for label, s in [("R", -1), ("L", 1)]:
        blink = max(0, cos(f - 3.17 - 0.047 * s)) ** 38
        for sign, tag in [(1, "upper"), (-1, "lower")]:
            key = tag + "_lid_" + label
            rotate(
                key,
                V(sc.lid_axes[key]),
                sign * (0.265 * blink + 0.028 * sin(2 * f) ** 2),
            )
        rotate("jaw_" + label, "X", s * (0.108 * (1 - cos(f)) * 0.5 - 0.021))
        rotate("inner_" + label, "X", s * 0.11 * sin(f) ** 2)
        rotate("palp_" + label, "Z", s * 0.137 * sin(2 * f + 0.45 * s))
        rotate("palp_tip_" + label, "X", s * 0.29 * sin(3 * f + 0.8 * s))
        rotate("antenna_" + label, "X", s * 0.109 * sin(f + 0.3 * s))
        rotate("whip_" + label, "X", s * 0.21 * sin(2 * f - 0.84 + 0.3 * s))
    rotate("upper_arm", "X", -0.079 * sin(f))
    rotate("forearm", "X", 0.11 * sin(f - 0.36))
    rotate("sickle", "X", 0.135 * sin(f - 0.81))
    return {k: np.array(v) for k, v in moves.items()}
