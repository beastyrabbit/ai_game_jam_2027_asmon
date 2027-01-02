"""World-space deltas from Spare's rest pose. Distances in cm, samples at 30 Hz."""

from math import sin, cos, tau, pi, radians
from mathutils import Matrix as M, Vector as V
import numpy as np

CLIPS = {
    "Idle": (90, True, {}),
    "Walk": (40, True, {"plant_l": 0, "plant_r": 20}),
    "Bless": (84, False, {"lift": 12, "sweep": 33, "return": 62}),
    "Seal": (78, False, {"show": 26, "press": 47, "release": 53}),
    "Offer": (90, False, {"extend": 17, "receive": 53, "detach": 61}),
}


def smooth(t):
    t = min(1, max(0, t))
    return t * t * (3 - 2 * t)


def between(t, a, b, c, d):
    return smooth((t - a) / (b - a)) * smooth((d - t) / (d - c))


def rot(axis, degrees):
    return M.Rotation(radians(degrees), 4, axis)


def pose(arm, base, clip, f):
    n = CLIPS[clip][0]
    phase = tau * f / n
    walk = clip == "Walk"
    bless = clip == "Bless"
    offer = clip == "Offer"
    seal = clip == "Seal"
    breathe = sin(phase)
    step = sin(phase) if walk else 0
    lift = between(f, 6, 32, 49, 78) if bless else 0
    show = between(f, 3, 25, 28, 47) if seal else 0
    press = between(f, 28, 47, 53, 75) if seal else 0
    present = between(f, 12, 49, 61, 89) if offer else 0
    head = show * 6 - press * 8 + lift * 6 - present * 7
    body = 1.1 * breathe + 3.1 * press + 4 * present - 2 * lift
    turns = {
        "head": [
            ("Y", head + 0.96 * breathe),
            ("Z", 10 * show - 10 * lift + 2.4 * breathe),
        ],
        "spine_03": [("Y", body), ("Z", -3 * step + 6 * lift)],
        "fan": [("Y", 0.67 * sin(phase - 0.4) + 0.94 * present)],
    }
    if not walk:
        turns["fan"] = [("Y", 0.61 * breathe + 0.9 * present)]
    for s, k in ((1, "l"), (-1, "r")):
        raise_arm = 73 * show + 74 * press if s == 1 else 37 * lift
        bend = 46 * show - 9 * press if s == 1 else 13 * lift
        if offer:
            raise_arm = 22 + 25 * present
            bend = 39 - 20 * present
        sweep = sin(phase * 1.5 - 0.73) * lift
        turns["upperarm_" + k] = [
            ("Y", -raise_arm + 6 * s * step + 0.8 * breathe),
            ("Z", (-16 * show - 12 * press) if s == 1 else 18 * sweep),
        ]
        if not offer and s == -1:
            turns["upperarm_r"].extend([("X", -12), ("Y", -8)])
        turns["lowerarm_" + k] = [("Y", -bend - 0.63 * breathe)]
        turns["hand_" + k] = [
            ("Y", 2 * show + 6 * press if s == 1 else -0.8 * lift),
            ("Z", 50 * show + 74 * press if s == 1 else -9 * sweep),
        ]
        if offer:
            turns["hand_" + k] = [("X", s * 61), ("Y", -4 + 7 * present)]
        turns["ovid_drape_" + k] = [("Y", raise_arm * 0.43 + 1.23 * breathe)]
        for i in range(3):
            turns["ovid_tie_" + k + str(i)] = [
                (
                    "Y",
                    (-3.3 if i == 0 else 0.7) * head / 9 + 1.55 * sin(phase - 0.36 * i),
                ),
                ("X", s * breathe * 0.66),
            ]
        turns["robe_" + k] = [
            ("Y", -s * 3.35 * cos(phase - 0.18) if walk else 0.37 * breathe)
        ]
        turns["stole_" + k] = [
            (
                "Y",
                (-1.5 - 0.85 * s * cos(phase - 0.4) if walk else -0.52)
                + 0.34 * sin(phase - 0.66),
            )
        ]
    moves = {}
    if walk:
        # Tilt both bones about their own joints. Shorten the stride under the robe.
        moves["pelvis"] = M.Translation((0, 1.05 * step, -1.7 + 0.53 * sin(phase) ** 2))

    if walk:
        for i, k in enumerate(("l", "r")):
            # One full step in stance, one eased return with a toe clearance arc.
            t = (f / n + 0.5 * i) % 1
            u = t * 2 if t < 0.5 else (t - 0.5) * 2
            x = 13 - 26 * u if t < 0.5 else -13 + 26 * smooth(u)
            z = 0 if t < 0.5 else 6 * sin(pi * u) ** 2
            moves["foot_" + k] = M.Translation((x, 0, z))
            hip, knee, ankle = [
                arm.data.bones[name + "_" + k].head_local.copy()
                for name in ("thigh", "calf", "foot")
            ]
            h = moves["pelvis"] @ hip
            end = moves["foot_" + k] @ ankle
            axis = end - h
            a, b = (knee - hip).length, (ankle - knee).length
            d = axis.length
            assert d < a + b
            along = (a * a + d * d - b * b) / (2 * d)
            pole = V((1, 0, 0))
            bend = (pole - pole.project(axis)).normalized()
            mid = h + axis.normalized() * along + bend * (a * a - along * along) ** 0.5
            for key, first, last, u, v in [
                ("thigh", hip, knee, h, mid),
                ("calf", knee, ankle, mid, end),
            ]:
                moves[key + "_" + k] = (
                    M.Translation(u)
                    @ (last - first).rotation_difference(v - u).to_matrix().to_4x4()
                    @ M.Translation(-first)
                )
    result = {}
    for b in arm.data.bones:
        k = b.name
        d = (
            result[b.parent.name] @ base[b.parent.name].inverted()
            if b.parent
            else M.Identity(4)
        )
        m = d @ base[k]
        if k in moves:
            m = moves[k]
        pivot = M.Translation(m @ b.head_local)
        for axis, angle in turns.get(k, []):
            m = pivot @ rot(axis, angle) @ pivot.inverted() @ m
        if k in ("chain", "censer"):
            anchor = m @ b.head_local
            swing = lift * (11 * sin(phase * 2 - 0.65) - 7) + 2.5 * step + 1.3 * breathe
            cross = 9 * lift * cos(phase * 1.5) + 0.6 * step
            if k == "censer":
                swing = swing * 0.72 + lift * 4 * sin(phase * 2 - 1.11)
            m = (
                M.Translation(anchor)
                @ rot("X", cross)
                @ rot("Y", swing)
                @ M.Translation(-(base[k] @ b.head_local))
                @ base[k]
            )
        if k == "offer" and offer:
            # Present the existing Patience asset crosswise. The box hangs between the wrists.
            r, l = [
                result["hand_" + side]
                @ base["hand_" + side].inverted()
                @ V((15, s * 28, 98))
                for side, s in [("r", -1), ("l", 1)]
            ]
            m = (
                M.Translation((l + r) * 0.5 + V((0, 0, 6.72 + 0.72 * present)))
                @ rot("Z", 90)
                @ rot("Y", -0.92 + 0.4 * present)
                @ M.Translation((-15, 0, 0))
            )
        result[k] = m
    return {k: np.array(v) for k, v in result.items()}
