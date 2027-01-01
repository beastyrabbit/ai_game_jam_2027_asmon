"""One skeleton for both roles. Absolute transforms, planted stance and articulated hose."""

import sys
import numpy as np
from mathutils import Vector
from workshop import A, here, X, Y, Z, sin, pi, cos, unit
import folk as f

sys.path.insert(0, str(here.parent / "beetles"))
from motion import trans, ypr, about, curve


def rig():
    sk = {}

    def add(k, p, parent, end=None):
        p = A(p, float)
        sk[k] = (p, p + X * 3 if end is None else end, Z, parent)

    add("root", [0, 0, 0], None)
    add("pelvis", [0, 0, 56], "root")
    add("chest", [0, 0, 69], "pelvis")
    add("head", [14, 0, 119], "chest")
    add("throat", [18, 0, 112], "head")
    add("capsule", f.cap, "chest")
    add("gear", f.handle, "chest")
    add("breech", [34, -15, 94], "gear")
    for s, tag in [(1, "r"), (-1, "l")]:
        add("lid_" + tag, f.eyes[tag], "head")
        add("strap_" + tag, [18, 9 * s, 62], "chest")
        for keys, parent, pts in [
            (["thigh", "shin", "foot"], "pelvis", f.joints(s)),
            (["arm", "wrist", "hand"], "chest", f.arm_points(s, False)),
        ]:
            for j, key in enumerate(keys):
                add(key + "_" + tag, pts[j], parent, pts[j + 1] if j < 2 else None)
                if j == 2:
                    parent = key + "_" + tag
        add("finger_" + tag, pts[2] - Z * 4, parent)
    path = f.route(f.handle + 11 * Z + Y * 5)
    for i, p in enumerate(path[:-1]):
        add("hose" + str(i), p, "chest", path[i + 1])
    return sk


def aim(a, b, c, d):
    src = Vector(b - a)
    dst = Vector(d - c)
    rot = np.array(src.rotation_difference(dst).to_matrix().to_4x4())
    axis = unit(b - a)
    rot[:3, :3] = rot[:3, :3] @ (
        np.eye(3) + np.outer(axis, axis) * (dst.length / src.length - 1)
    )
    return trans(c) @ rot @ trans(-a)


def point(M, v):
    return M[:3, :3] @ v + M[:3, 3]


def clips(slim):
    common = dict(Idle=120, Walk=32, Run=18, Cover=60, Attack=56, Hit=16, Death=48)
    return common | (
        dict(Aim=32, Shot=12, Reload=54) if slim else dict(Revive=84, Cancel=22)
    )


def frame(clip, i, slim, source):
    n = clips(slim)[clip]
    u = i / n
    t = 2 * pi * u
    gait = clip in ("Walk", "Run")
    walk = clip == "Walk"
    step = sin(t) * gait
    breathe = sin(t) * (0.32 if gait else 1)
    cover = clip == "Cover"
    death = curve(i, [(0, 0), (9, 0.1), (36, 1)]) if clip == "Death" else 0
    hit = curve(i, [(0, 0), (4, 1), (16, 0)]) if clip == "Hit" else 0
    lift = (
        curve(i, [(0, 0), (21, 1), (32, 1), (36, 0.83), (56, 0)])
        if clip == "Attack"
        else 0
    )
    channel = (
        curve(i, [(0, 0), (16, 1), (84, 1)])
        if clip == "Revive"
        else curve(i, [(0, 1), (7, 0.33), (22, 0)])
        if clip == "Cancel"
        else 0
    )
    yaw = 3 * breathe + 4 * step
    settle = (7 if slim else 0) + 12 * cover + 2 * hit + gait * (3 + 1.6 * cos(2 * t))
    root = trans([0, 2 * step, -settle + 0.64 * breathe])
    torso = root @ about(
        [0, 0, 64], ypr(yaw, 3 * cover - 9 * hit + 3 * channel + 2 * lift, 1.6 * step)
    )
    head = torso @ about(
        [14, 0, 119],
        ypr(-4 * sin(t * 2), 1.6 * breathe + 4 * channel - 7 * hit, 1.7 * sin(t * 3)),
    )
    D = {
        "root": np.eye(4),
        "pelvis": root,
        "chest": torso,
        "head": head,
        "capsule": torso,
    }
    D["throat"] = head @ about(
        [19, 0, 112],
        np.diag([1 + 0.044 * breathe, 1 + 0.046 * breathe, 1 + 0.083 * breathe, 1]),
    )
    blink = (
        curve(u, [(0, 0), (0.32, 0), (0.348, 1), (0.374, 1), (0.405, 0), (1, 0)])
        if n > 46
        else hit
    )
    for s, tag in [(1, "r"), (-1, "l")]:
        D["lid_" + tag] = head @ about(f.eyes[tag], ypr(0, 116 * max(death, blink)))
        D["strap_" + tag] = torso @ about(
            [18, 9 * s, 62], ypr(0, -3 - 1.6 * breathe - 6 * abs(step), 2 * s * step)
        )
        a, b, c = f.joints(s)
        offset = np.zeros(3)
        if gait:
            phase = (u + (0.5 if s < 0 else 0)) % 1
            q = (phase - 0.5) * 2
            span = 13 if walk else 17
            offset = X * span * (1 - phase * 4 if phase < 0.5 else -cos(pi * q)) + Z * (
                6 if walk else 9
            ) * max(0, sin(pi * q))
        hip = point(root, a)
        ankle = c + offset
        axis = unit(ankle - hip)
        bend = unit(X - axis * axis[0] + s * 0.31 * Y)
        knee = (hip + ankle) * 0.5 + bend * np.sqrt(
            max(39, 30**2 - np.linalg.norm(hip - ankle) ** 2 * 0.25)
        )
        D["thigh_" + tag] = aim(a, b, hip, knee)
        D["shin_" + tag] = aim(b, c, knee, ankle)
        D["foot_" + tag] = trans(offset)
    turn = channel * 105 + lift * 98 - 8 * hit + step * 4
    gear = trans(
        [lift * 3, channel * 19 + lift * 19, channel * 23 + lift * 21 + breathe * 1.6]
    ) @ about(f.handle, ypr(-54 * sin(pi * min(1, max(0, turn) / 98)) / 1.04, turn))
    reload = 0
    if slim:
        gear, reload = f.rifle_pose(clip, i, lift, step, breathe)
    D["gear"] = torso @ gear
    D["breech"] = D["gear"] @ about([34, -15, 94], ypr(0, -48 * reload))
    for s, tag in [(1, "r"), (-1, "l")]:
        a, b, c = f.arm_points(s, slim)
        hand = (
            gear
            if s > 0 or slim
            else trans([step * 8, -hit * 4, 5 * lift + 2 * breathe])
            @ about(c, ypr(0, step * 9))
        )
        if slim and s < 0:
            hand = trans(A([1, -7, 7]) * reload) @ hand
        end = point(hand, c)
        if s > 0 and not slim:
            toward = gear[:3, :3].T @ (b - end)
            spin = np.degrees(np.arctan2(toward[1], toward[0]) - np.arctan2(1.9, -6.3))
            hand = gear @ about(c, ypr(spin))
        elbow = b + (end - c) * 0.18 + Y * s * abs(step) * 1.6
        D["arm_" + tag] = torso @ aim(a, b, a, elbow)
        D["wrist_" + tag] = torso @ aim(b, c, elbow, end)
        D["hand_" + tag] = torso @ hand
        D["finger_" + tag] = (
            torso
            @ hand
            @ about(
                c - Z * 4, ypr(0, (-12 + 11 * breathe) if s < 0 and not slim else 0)
            )
        )
    rest = f.route(f.handle + 11 * Z + Y * 5)
    path = f.route(point(gear, f.handle + 11 * Z + Y * 5))
    for j in range(len(path)):
        path[j] += sin(pi * j / 16) * A(
            [0.6 * step, 1.36 * breathe, 1.21 * sin(t + j * 0.54)]
        )
    for j in range(16):
        D["hose" + str(j)] = torso @ aim(rest[j], rest[j + 1], path[j], path[j + 1])
    if death:
        fall = about([0, 0, 4], ypr(0, -88 * death, 8 * death))
        D = {k: fall @ v for k, v in D.items()}
        low = min(np.min(p @ D[k][2, :3]) + D[k][2, 3] for k, p in source.items())
        for k in D:
            D[k][2, 3] -= low
    return D
