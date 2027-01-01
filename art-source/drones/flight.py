"""Shared flight envelope and export options for modular, unarmed drones."""

from importlib import import_module
from math import pi, sin, tau

import airframe
import numpy as np
from mathutils import Matrix as M
from mathutils import Vector as V


def select(args):
    return (
        import_module(args[args.index("--") + 2].lower())
        if len(args) > args.index("--") + 2
        and args[args.index("--") + 2] not in ("pictures", "quick", "build")
        else airframe
    )


def movement(clip, t, hinges, height, bank_limit, local):
    # Keep the landing pads parallel to the ground during the whole lift.
    u = t if clip == "Takeoff" else 1 - t if clip == "Land" else 1
    power = airframe.smooth(u)
    pulse = sin(pi * t) ** 2
    roll = pitch = yaw = 0
    lift = height * power
    if clip == "Hover":
        lift += 0.09 * height * pulse
        roll = 0.014 * sin(tau * t)
    elif clip == "Bank":
        roll = bank_limit * pulse
        yaw = 0.35 * roll
        lift += height * 0.12 * pulse
    elif clip == "Brake":
        pitch = -bank_limit * 0.54 * pulse
        lift += height * 0.17 * pulse
    pivot = V(hinges["chassis"][0])
    chassis = (
        M.Translation(pivot + V((0, 0, lift)))
        @ M.Rotation(yaw, 4, "Z")
        @ M.Rotation(pitch, 4, "Y")
        @ M.Rotation(roll, 4, "X")
        @ M.Translation(-pivot)
    )
    pose = {"root": np.eye(4)}
    for key, (point, parent) in hinges.items():
        if not parent:
            continue
        extra = local(key, t, power, roll, pitch)
        pose[key] = np.array(
            chassis
            if extra is None
            else chassis @ M.Translation(point) @ extra @ M.Translation(-V(point))
        )
    return pose


def simple_hull(build, exclude=()):
    """Combine the last skeletal level at its true rest coordinates."""
    import forms_drone as geo

    build()
    geo.pieces[:] = [
        ("chassis", m, v, f) for k, m, v, f in geo.pieces if k not in exclude
    ]
