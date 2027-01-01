"""Small, bounded pendulums. +X forward, angles about the rest-frame +Y axis."""

from math import pi, radians, sin
from mathutils import Matrix as M
import numpy as np

FPS = 30
CLIP = "AS_Spare_Sway"
# parent, anchor in cm, effective length, frequency, damping ratio, stops (degrees)
LINKS = {
    "strap_l": ("spine_04", (-21.5, 14.5, 137), 13, 3.1, 0.21, (-6, 24)),
    "strap_r": ("spine_04", (-21.5, -14.5, 137), 15, 2.8, 0.23, (-5, 22)),
    "cloth_top": ("spine_04", (-23.5, 0, 120), 5, 3.8, 0.28, (-9, 18)),
    "cloth_hem": ("cloth_top", (-24, 0, 115), 5, 3.0, 0.26, (-12, 21)),
    "pouch_l": ("pelvis", (-17.5, 6, 105), 10, 4.2, 0.39, (-4, 11)),
    "pouch_r": ("pelvis", (-17.5, -6, 105), 10, 4.6, 0.41, (-4, 10)),
}


def extend(add):
    for k, (parent, p, length, *_) in LINKS.items():
        add(k, p, (p[0], p[1], p[2] - length), parent)


def spec():
    return {
        "clip": CLIP + ".fbx",
        "fps": FPS,
        "frames": 46,
        "links": {
            k: dict(
                parent=parent,
                pivot_ue_cm=[x, -y, z],
                length_cm=length,
                frequency_hz=f,
                damping_ratio=damping,
                angle_range_deg=list(stops),
            )
            for k, (parent, (x, y, z), length, f, damping, stops) in LINKS.items()
        },
    }


def impulse():
    # A short forward acceleration, followed by free damped return. Integrate
    # at 240 Hz. The hem responds to the moving upper panel, not just the pack.
    dt = 1 / (8 * FPS)
    angle = dict.fromkeys(LINKS, 0.0)
    speed = angle.copy()
    yield angle.copy()
    for i in range(45 * 8):
        t = (i + 0.5) * dt
        drive = 1340 * sin(pi * t / 0.093) if t < 0.093 else 0
        acceleration = {}
        for k, (parent, _, length, f, damping, limits) in LINKS.items():
            w = 2 * pi * f
            torque = drive / length
            if parent in LINKS:
                torque -= acceleration[parent] * LINKS[parent][2] / length
            a = torque - w * w * angle[k] - 2 * damping * w * speed[k]
            previous = speed[k]
            speed[k] += a * dt
            angle[k] += speed[k] * dt
            lo, hi = map(radians, limits)
            if not lo <= angle[k] <= hi:
                angle[k] = min(hi, max(lo, angle[k]))
                speed[k] = 0.0
            acceleration[k] = (speed[k] - previous) / dt
        if (i + 1) % 8 == 0:
            yield angle.copy() if i < 359 else dict.fromkeys(LINKS, 0.0)


def apply(pose, angles):
    pose = pose.copy()
    for k, (parent, p, *_) in LINKS.items():
        pivot = M.Translation(p)
        pose[k] = pose[parent] @ pivot @ M.Rotation(angles[k], 4, "Y") @ pivot.inverted()
    return pose


def bake(arm, directory):
    import rigkit, bpy

    scene = bpy.context.scene
    scene.render.fps = FPS
    rest = {b.name: M.Identity(4) for b in arm.data.bones}
    frames = [{k: np.array(m) for k, m in apply(rest, a).items()} for a in impulse()]
    act = rigkit.action(arm, CLIP, frames, False, subset=LINKS)
    rigkit.export_action(arm, act, str(directory / (CLIP + ".fbx")))
    scene.frame_set(0)
