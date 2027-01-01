"""Rest-to-world transforms, 30 Hz. The controller places the root on the landing plane."""

from math import sin, cos, pi
from mathutils import Matrix as M, Vector as V
import numpy as np
from forms_drone import hinges
from model import rotors

clips = {"Hover": 60, "Bank": 60, "Land": 45, "Serum": 90}


def frame(key, i):
    q = {}

    def pose(b, delta=(0, 0, 0), angle=0, axis="Z", extra=None):
        p, parent = hinges[b]
        pivot = M.Translation(V(p))
        q[b] = (
            q.get(parent, M.Identity(4))
            @ M.Translation(V(delta))
            @ pivot
            @ M.Rotation(angle, 4, axis)
            @ (extra if extra is not None else M.Identity(4))
            @ pivot.inverted()
        )

    t = i / clips[key]

    def smooth(a, b):
        u = min(1, max(0, (t - a) / (b - a)))
        return u * u * (3 - 2 * u)

    def pulse(a, b, c, d):
        return smooth(a, b) - smooth(c, d)

    f = t * 2 * pi
    h, roll, pitch, spin = 0, 0, 0, 0
    if key in ("Hover", "Bank"):
        h = 12 + 0.89 * sin(f)
        roll = (0.032 if key == "Hover" else 0.23) * sin(f)
        pitch = 0.023 * sin(2 * f) if key == "Hover" else 0.144 * (1 - cos(f)) * 0.5
        spin = 4 * t
    if key == "Land":
        h = 12 * (1 - smooth(0, 0.78))
        pitch = 0.083 * sin(f) * (1 - smooth(0.4, 0.69))
        spin = 4 * t - 2 * t * t
    pose("root")
    pose("chassis", (0, 0, h), roll, "X", M.Rotation(pitch, 4, "Y"))
    for b, s in rotors.items():
        pose(b, angle=s * spin * 2 * pi)
    give = key == "Serum"
    pose("hatch", angle=-1.87 * pulse(0, 0.16, 0.84, 1) * give)
    pose("carriage", (-13.69 * pulse(0.16, 0.33, 0.67, 0.84) * give, 0, 0))
    pose("gripper", angle=-pi * 0.5 * pulse(0.33, 0.45, 0.55, 0.67) * give, axis="Y")
    dose = pulse(0.45, 0.49, 0.51, 0.55) * give
    pose("dose", (-1.27 * dose, 0, 0))
    pose("ampoule", angle=0.32 * dose, axis="X")
    return {k: np.array(v) for k, v in q.items()}
