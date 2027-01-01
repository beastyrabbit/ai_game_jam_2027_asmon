"""Bake the six legs to the original Porter hierarchy. Coordinates in centimetres."""

import numpy as np
from mathutils import Vector as V
from functools import lru_cache
import sculpt as sc, pose, motion
from boss import place, placements


@lru_cache(maxsize=1)
def soles():
    return {
        k: np.vstack([p for owner, _, p, *_ in sc.parts if owner == k])
        for k in {a[0] for a in sc.parts if "_toe" in a[0] or "_foot" in a[0]}
    }


def frame(name, i):
    q = pose.frame(name, i)
    ch = pose.clips[name][0](float(i))
    q["tail"] = q["chest"].copy()
    q["organ"] = q["chest"].copy()
    for side, s in [("l", 1), ("r", -1)]:
        angle = np.clip(ch.get("vane_open", 0) * 0.24, -0.35, 5)
        if name == "RamStuck":
            angle += 3 * np.sin(np.pi * i / 54) ** 2
        q["vane_" + side] = q["chest"] @ motion.about(
            (-48, s * 122, 178), motion.ypr(-s * angle, 0, s * 0.14 * angle)
        )
        for row in placements:
            fk = row + "_" + side
            key = lambda part: row + "_" + part + "_" + side
            x, y, z, pitch = (*ch.get(fk, (0, 0, 0)), 0)[:4]
            lift = max(0, z) * 0.41
            if name == "Death":
                lift *= max(0, 1 - i / 18)
            dx = 0.64 * x
            dy = s * (0.76 * y + 0.91 * lift)
            pitch = np.clip(0.18 * pitch, -min(4, lift), min(4, lift))
            hip, knee, ankle = [
                pose.skeleton[key(k)][0] for k in ("femur", "tibia", "foot")
            ]
            foot = motion.trans([dx, dy, lift]) @ motion.about(
                ankle, motion.ypr(0, pitch, 0)
            )
            q[key("foot")] = foot
            keys = [key("foot")]
            for j in range(3):
                bone = key("toe" + str(j))
                t = place(row, s)([207, 168 + (1 - j) * 31, 22])
                curl = (
                    lift * (0.29, 0.56, 0.37)[j]
                    + ch.get("curl_" + fk, 0) * (0.36, 0.44, 0.28)[j]
                )
                axis = np.cross(
                    [0, 0, 1], pose.skeleton[bone][1] - pose.skeleton[bone][0]
                )
                q[bone] = foot @ motion.about(t, motion.rot(axis, curl))
                keys.append(bone)
            low = min(np.min(soles()[k] @ q[k][2, :3]) + q[k][2, 3] for k in keys)
            for k in keys:
                q[k][2, 3] += lift - low
            # The knee and ankle are connected in FBX. Match the distal end exactly.
            tibia = motion.ypr(0, np.clip(-dx * 0.25, -5, 5), 0.09 * dy)
            tibia[:3, 3] = ((foot - tibia) @ [*ankle, 1])[:3]
            q[key("tibia")] = tibia
            goal = (tibia @ [*knee, 1] - q["chest"] @ [*hip, 1])[:3]
            rot = V(knee - hip).rotation_difference(V(goal))
            femur = np.array(rot.to_matrix().to_4x4())
            femur[:3, 3] = ((tibia - femur) @ [*knee, 1])[:3]
            q[key("femur")] = femur
    return q
