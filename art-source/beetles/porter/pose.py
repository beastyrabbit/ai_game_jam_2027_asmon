"""Preserve the 51-bone layout, clip keys, loop points and attack timing of the first boss."""

import numpy as np
from mathutils import Matrix as M, Vector as V
import runner, variants, motion
import sculpt as sc

source = runner.skeleton()
skeleton = {
    k: (p * 2.05, t * 2.05, a, parent) for k, (p, t, a, parent) in source.items()
}
clips = variants.clips("Porter")


def footprint():
    return {
        k: np.concatenate([p for owner, _, p, *_ in sc.parts if owner == k])
        for k in {
            part[0]
            for part in sc.parts
            if part[0].startswith(("front_foot", "front_toe"))
        }
    }


def frame(name, i):
    channels = clips[name][0](float(i))
    ch = channels.copy()
    # The projecting brow should not enter the gate, even under the full hit recoil.
    for key in [
        "yaw",
        "chest_yaw",
        "pitch",
        "roll",
        "chest_pitch",
        "chest_roll",
        "z",
        "x",
        "y",
    ]:
        if key in ch:
            ch[key] *= 0.174
    for foot in motion.FEET:
        x, y, z, pitch = (*ch.get(foot, (0, 0, 0)), 0)[:4]
        ch[foot] = [
            0.31 * x,
            0.41 * y
            + (0.23 * max(0, z) if name in ("Run", "ChargeRun", "Walk") else 0),
            0.195 * max(0, z) * (max(0, 1 - i / 18) if name == "Death" else 1),
            np.clip(pitch * 0.25, -min(5, max(0, z)), min(5, max(0, z)))
            if name != "Death"
            else 0,
        ]
    ch["leg_free"] = 0
    q = motion.solve(source, ch)
    for m in q.values():
        m[:3, 3] *= 2.05

    def about(parent, key, p, axis, angle):
        pivot = M.Translation(V(p))
        q[key] = q[parent] @ np.array(
            pivot @ M.Rotation(angle, 4, axis) @ pivot.inverted()
        )

    def offset(k, f):
        return np.radians(ch.get(k, 0) * f)

    q["head"] = q["chest"] @ motion.about(
        (158, 0, 79),
        motion.ypr(
            ch.get("head_yaw", 0) * 0.26,
            ch.get("head_pitch", 0) * 0.13,
            ch.get("head_roll", 0) * 0.14,
        ),
    )
    about("head", "jaw", (148, 0, 56), "Y", offset("jaw", 0.57) - np.radians(5.1))
    for label, s in [("l", 1), ("r", -1)]:
        c, axis = sc.eye_frames[label]
        about("head", "lid_" + label, c, V(axis), 0.52 * ch.get("blink_" + label, 0))
        about(
            "head",
            "tusk_" + label,
            (186, 33 * s, 60),
            "Z",
            s
            * (offset("tusk", 0.87) + offset("tusk_" + label, 0.64) - np.radians(1.6)),
        )
    for j in range(3):
        key = "front_toe" + str(j) + "_l"
        old = q[key]
        foot = q["front_foot_l"]
        rel = np.linalg.inv(foot) @ old
        c = (207, 168 + (1 - j) * 31, 22)
        rot = M(rel.tolist()).to_quaternion()
        quat = M.Identity(3).to_quaternion().slerp(rot, 0.44)
        q[key] = foot @ motion.about(c, np.array(quat.to_matrix().to_4x4()))
    # Put the swept sole on the supporting plane and preserve swing height.
    points = footprint()
    low = min(np.min(p @ q[k][2, :3]) + q[k][2, 3] for k, p in points.items())
    lift = ch["front_l"][2] * 2.05
    for k in points:
        q[k][2, 3] += lift - low

    # FBX readers can reconnect knee and ankle. Keep both exactly coincident
    # with the parent tail even when the sole is pitched.
    ankle = skeleton["front_foot_l"][0]
    knee = skeleton["front_tibia_l"][0]
    hip = skeleton["front_femur_l"][0]
    foot = q["front_foot_l"]
    delta = (foot - q["chest"]) @ [*ankle, 1]
    tibia = motion.ypr(
        0, np.clip(-0.13 * delta[0] + 0.09 * lift, -3, 4), -0.11 * delta[1]
    )
    tibia[:3, 3] = ((foot - tibia) @ [*ankle, 1])[:3]
    q["front_tibia_l"] = tibia
    goal = (tibia @ [*knee, 1] - q["chest"] @ [*hip, 1])[:3]
    rot = V(knee - hip).rotation_difference(V(goal))
    femur = np.array(rot.to_matrix().to_4x4())
    femur[:3, 3] = ((tibia - femur) @ [*knee, 1])[:3]
    q["front_femur_l"] = femur
    return q
