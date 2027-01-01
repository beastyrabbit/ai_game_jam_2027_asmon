"""One centimetre skeleton and one animation set for the two small helpers."""

from math import sin, tau

import flight
import forms_drone as geo
from mathutils import Matrix as M
from mathutils import Vector as V

datum, lift = 9, 20
moving, contact = "tool", "chassis"
slots = {
    "chassis": "Frame",
    "mask": "Face",
    "receiver": "Antenna",
    "Drive": "Drive",
    "tool": "Tool",
}
centres = {
    "chassis": (0, 0, 0),
    "mask": (4, 0, 0),
    "receiver": (-3, 0, 3),
    "Drive": (0, 0, 1),
    "tool": (4.5, 0, -3.6),
}


def skeleton():
    for k, c in centres.items():
        geo.link(k, c, "root" if k == "chassis" else "chassis")
    geo.link("chassis", None)


def slot(k):
    return slots[k]


def module(build, location, scale, angle):
    geo.link("Drive", None)
    start = len(geo.pieces)
    build()
    rotation = M.Rotation(angle, 3, "Z")
    for idx in range(start, len(geo.pieces)):
        owner, m, vertices, faces = geo.pieces[idx]
        assert owner == "Drive"
        geo.pieces[idx] = (
            owner,
            m,
            [tuple(V(location) + rotation @ V(v) * scale) for v in vertices],
            faces,
        )


def pose(name, t, hinges):
    def local(key, t, power, roll, pitch):
        if key == "tool":
            sweep = 0.11 * sin(t * tau) if name == "Hover" else roll * 0.52
            return M.Rotation(sweep, 4, "Z") @ M.Rotation(
                0.06 * power - 0.18 * pitch, 4, "Y"
            )

    return flight.movement(name, t, hinges, lift, 0.27, local)
