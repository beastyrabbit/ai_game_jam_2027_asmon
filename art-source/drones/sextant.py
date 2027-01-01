"""Survey craft with counter-rotating engraved drums."""

import itertools
from math import pi, tau

import flight
import forge as f
import thrust
from forms_drone import B, C, L, S, block, link, rod
from mathutils import Matrix as M
from modules import polar

title, prefix, code = "Sextant", "SX", "D07"
extent, datum, lift = 129, 39, 26
parts = {"Frame": "crown", "Face": "scanner", "Antenna": "astrolabe", "Drive": "votive"}
moving, contact = "drum_", "chassis"


def slot(key):
    return {"chassis": "Frame", "instrument": "Antenna", "sensor": "Face"}.get(
        key, "Drive"
    )


def feet():
    link("chassis", None)
    for j in range(3):
        a = j * tau / 3 + pi
        rod(f.T, polar(14, a, -10), polar(25, a, -37), 3, 3, 0)
        block(S, polar(25, a, -37.5), (9, 6, 3), 0, M.Rotation(a, 3, "Z"))


def assemble():
    f.sextant(lambda j, a: thrust.votives(j, a, flight=True))
    feet()


def low():
    link("chassis", (0, 0, 0), "root")
    f.cap(C, 0, 0, 0, 24, 21, n=12)
    feet()
    link("instrument", (0, 0, 11))
    f.cap(f.G, 0, 0, 15, 12, 16, n=8)
    for a in (0, pi / 2):
        pts = [
            polar(26 * f.cos(i * pi / 6), a, 14 + 26 * f.sin(i * pi / 6))
            for i in range(7)
        ]
        for p, q in itertools.pairwise(pts):
            rod(B, p, q, 2, 2, 0)
    link("sensor", (23, 0, 0))
    block(f.D, (24, 0, 0), (13, 14, 9), 0)
    block(L, (31, 0, 0), (1, 12, 2), 0)
    for j in range(6):
        a = (j + 0.5) * pi / 3
        c = polar(54, a, -7 * f.cos(a))
        link("chassis", None)
        rod(f.T, polar(17, a, -3), polar(46, a, c.z - 3), 8, 5, 0)
        link(f"Drive_{j}", c)
        for z in (-16, 16):
            f.cap(C, c.x, c.y, c.z + z, 10, 10, n=6)
        rod(B, c - polar(9, a, 14), c - polar(9, a, -14), 2, 3, 0)
        link(f"drum_{j}", c, f"Drive_{j}")
        f.cap(f.D, *c, 5.6, 18, n=8)
        block(L, c + polar(5.5, a), (1, 1, 13), 0)


def far():
    link("chassis", (0, 0, 0), "root")
    f.cap(C, 0, 0, 0, 25, 24, n=10)
    f.cap(f.G, 0, 0, 19, 14, 19, n=6)
    for j in range(6):
        a = (j + 0.5) * pi / 3
        c = polar(54, a, -7 * f.cos(a))
        rod(f.T, polar(17, a, -3), c, 9, 6, 0)
        f.cap(C, *c, 10, 39, n=6)
        f.cap(L, c.x, c.y, c.z - 22, 5, 5, n=5)
        f.cap(f.D, c.x, c.y, c.z, 11, 15, n=6)


def pose(name, t, hinges):
    def local(k, t, power, roll, pitch):
        if k.startswith(moving):
            phase = 1 - power if name == "Land" else power if name == "Takeoff" else t
            return M.Rotation(tau * phase * (-1) ** int(k[-1]), 4, "Z")

    return flight.movement(name, t, hinges, lift, 0.24, local)


def boxes(bones):
    return [
        ("chassis", [0, 0, 0], [44, 44, 28]),
        ("instrument", [0, 0, 11], [37, 37, 29]),
        ("sensor", [2, 0, 0], [13, 17, 11]),
    ] + [(k, [0, 0, -3], [20, 20, 50]) for k in bones if k.startswith("Drive")]
