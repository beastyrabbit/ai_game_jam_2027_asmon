"""Global bind-to-pose matrices. A fixed ankle target keeps the feet planted."""

import numpy as np
from math import sin, cos, pi
from mathutils import Matrix as M, Vector as V
import anatomy as a, sculpt as sc, motion

I = M.Identity(4)
T = M.Translation


def R(axis, v):
    return M.Rotation(v, 4, axis)


def around(p, r):
    return T(V(p)) @ r @ T(-V(p))


def link(a, b, p, q):
    return (
        T(V(p)) @ V(b - a).rotation_difference(V(q - p)).to_matrix().to_4x4() @ T(-V(a))
    )


def ik(a, b, c, p, r, pole):
    l1 = np.linalg.norm(b - a)
    l2 = np.linalg.norm(c - b)
    ray = r - p
    d = np.linalg.norm(ray)
    assert abs(l1 - l2) < d < l1 + l2, (d, l1 + l2)
    ray /= d
    bend = sc.norm(pole - ray * (ray @ pole))
    x = (d * d + l1 * l1 - l2 * l2) / (2 * d)
    return p + ray * x + bend * np.sqrt(max(0, l1 * l1 - x * x))


# Clip length excludes the closing key. Attack time is the cue for gameplay.
clips = {
    "Hang": (72, True, True, None),
    "Slash": (57, False, True, 36),
    "Arc": (63, False, True, 38),
    "BroodPulse": (60, False, True, 42),
    "Roots": (60, False, True, 37),
    "Drop": (72, False, False, 58),
    "Idle": (72, True, False, None),
    "Pursue": (30, True, False, None),
    "Stomp": (51, False, False, 34),
    "Charge": (30, True, False, None),
    "Pinned": (57, False, False, 30),
    "Spit": (51, False, False, 33),
    "Scream": (66, False, False, 39),
    "Draw": (60, False, False, 33),
    "Guard": (66, False, False, 40),
    "Flood": (60, False, False, 39),
    "LastCall": (87, False, False, 63),
    "Hit": (16, False, False, 3),
    "Death": (60, False, False, 41),
}


def ease(x):
    x = min(1.0, max(0.0, x))
    return x * x * (3 - 2 * x)


def frame(t=0, hanging=False, anchors=None, name="Idle"):

    f = 2 * pi * t
    at = clips[name][3]
    start = (at or 0) / clips[name][0]
    prep = ease(t / max(0.01, start - 0.13)) * (1 - ease((t - start + 0.13) / 0.13))
    burst = ease((t - start + 0.14) / 0.14) * (1 - ease((t - start) / (1 - start)))

    def event(*names):
        return float(name in names)

    sweep = event("Slash")
    acid = event("Spit", "Arc", "Flood")
    call = event("Scream", "Draw", "LastCall")
    guard = event("Guard", "Roots", "BroodPulse")
    hit = event("Hit", "Pinned")
    dead = event("Death") * ease(t / 0.72)
    walk = event("Pursue", "Charge")
    stomp = event("Stomp")
    lower = (
        call * 13 * burst
        + walk * (14 + 3 * cos(2 * f))
        + dead * 38
        + stomp * burst * 22
        + hit * burst * 9
    )
    tug = event("Drop") * sin(2 * f) * sin(pi * t) ** 2
    body = T((0, 0, 3 * sin(f) - lower + 8 * tug))
    breathe = (
        guard * (0.018 * prep + 0.012 * burst * sin(3 * f))
        + event("BroodPulse") * 0.018 * prep * sin(4 * f)
        + 0.004 * sin(f)
    )
    brood = body @ around(
        a.center, M.Diagonal((1 + breathe, 1 + breathe, 1 + breathe, 1))
    )
    bow = (
        acid * (-0.072 * prep + 0.112 * burst)
        - call * (0.072 * prep + 0.105 * burst)
        + dead * 0.108
        + hit * burst * 0.102
    )
    bow += stomp * (0.087 * burst - 0.047 * prep) + guard * 0.037 * prep
    twist = (
        acid * (0.048 if hanging else 0.154) * sin(f) * sin(f / 2) ** 2
        + call * 0.044 * sin(3 * f) * burst
    )

    chest = body @ around(
        a.joints["chest"][0],
        R("Z", twist) @ R("Y", 0.033 * sin(f - 0.4) + (0.235 if hanging else 0) + bow),
    )
    D = {"root": I, "chest": chest, "brood": brood}
    for key, m in motion.frame(t).items():
        if key in ("root", "upper_arm", "forearm", "sickle"):
            continue
        D[key] = chest @ T(V(a.shift)) @ M(m.tolist()) @ T(-V(a.shift))
    for side, s in a.sides:
        jaw = "jaw_" + side
        D[jaw] = D[jaw] @ around(
            a.joints[jaw][0], R("X", s * 0.168 * (call + acid) * burst)
        )
        yaw = -0.335 if hanging else (-0.839 if s == 1 else -0.81)
        lift = -0.095 if hanging else (-0.101 if s == 1 else 0.185)
        strike = sweep * (1.0 if s == 1 else 0.27)
        yaw += (
            event("Roots") * 0.052 * burst * cos(3 * f)
            + strike * (-0.12 * prep - 0.055 * burst)
            + guard * 0.092 * prep
            + event("Guard") * 0.165 * burst
        )
        lift += (
            strike * (0.072 * prep - 0.144 * burst) + guard * 0.033 * sin(2 * f) * prep
        )
        lift += (
            0.092 * call * prep
            + 0.072 * stomp * prep
            + 0.046 * walk * (1 + sin(f + s))
            + hit * 0.063 * burst
        )
        lift += 0.107 * dead + 0.046 * tug + 0.041 * guard * prep

        def turn(k, rot):
            name = k + "_" + side
            p, par = a.joints[name]
            D[name] = D[par] @ around(p, rot)

        turn(
            "upper_arm",
            R("Z", s * (yaw + 0.022 * sin(f))) @ R("X", s * (lift + 0.03 * cos(f))),
        )
        turn(
            "forearm",
            R(
                "X",
                s * (0.047 * sin(f - 0.7) + strike * (0.065 * prep - 0.115 * burst)),
            ),
        )
        turn(
            "sickle",
            R(
                "X",
                s
                * (0.062 * sin(f - 1.1) + strike * 0.15 * burst + 0.11 * call * burst),
            ),
        )
        turn("nurse", R("Y", 0.04 * sin(f) - guard * 0.057 * prep))
        turn("palm", R("Y", 0.014 * sin(f - 0.7)))
    D["offering"] = D["palm_L"]
    for code, (base, knee, ankle) in a.mounts.items():
        s = 1 if code[-1] == "L" else -1
        direction = 1 if code[0] in "12" else -1
        p = np.array(D[a.joints["thigh_" + code][1]] @ V(base))
        if hanging:
            if anchors is None:
                r = base + np.array([direction * 117, s * 304, 215])
            else:
                r = np.array(anchors[code])
            pole = np.array([direction * 0.42, s * 0.6, -1.0])
            foot = R("Y", direction * -1.51) @ R("X", s * 0.27)
        else:
            r = ankle.copy()
            phase = (t + (0.5 if (int(code[0]) + (s < 0)) % 2 else 0)) % 1
            arc = 2 * phase - 1
            if walk:
                travel = 92 if name == "Charge" else 74
                r[0] += travel * (0.25 - phase + (ease(arc) if arc > 0 else 0))
                r[2] += max(0, sin(pi * arc)) ** 2 * (48 if name == "Charge" else 34)
            if code[0] == "1":
                r[2] += stomp * prep * 90
            pole = knee - base
            foot = I
        q = ik(base, knee, ankle, p, r, pole)
        D["thigh_" + code] = link(base, knee, p, q)
        D["shin_" + code] = link(knee, ankle, q, r)
        D["foot_" + code] = T(V(r)) @ foot @ T(-V(ankle))
    return {name: np.array(mat) for name, mat in D.items()}


def placement(t, location):
    from chamber import matrix

    # Fall from rest under gravity. The root is placed by the game, once.
    u = max(0, min((t * 72 - 12) / 46, 1.0))
    return matrix(
        location["offset"],
        location["height"] * (1 - u * u),
        location["pitch"] * (1 - ease(u)),
    )


def sample(name, index, location):
    length, _, hanging, _ = clips[name]
    t = index / length
    if name != "Drop":
        return frame(t, hanging, location["anchors"], name)
    if index <= 12:
        return frame(index / 12, True, location["anchors"], "Drop")
    index -= 12
    start = frame(0, True, location["anchors"])
    end = frame(0, False, location["anchors"])
    u = ease((index - 20) / 25)
    land = 31 * max(0, sin(pi * (index - 46) / 14)) ** 2 if index > 46 else 0
    D = {"root": I}
    for key, (p, parent) in a.joints.items():
        if key == "root":
            continue
        r0 = M(start[key].tolist()).to_quaternion()
        r1 = M(end[key].tolist()).to_quaternion()
        r = r0.slerp(r1, u).to_matrix().to_4x4()
        dest = D[parent] @ V(p)
        if parent == "root":
            dest.z -= land
        D[key] = T(dest) @ r @ T(-V(p))
    D["offering"] = D["palm_L"]
    # Withdraw the rear hooks from three forks before unfolding towards the floor.
    for code, angle, axis in [
        ("3_L", 0.13, (0, 1, 0)),
        ("3_R", 0.064, (0, 1, 0)),
        ("4_R", 0.13, (-1, 1, 0)),
    ]:
        hip = D["thigh_" + code] @ V(a.mounts[code][0])
        delta = around(
            hip, R(V(axis), angle * ease(index / 11) * (1 - ease((index - 16) / 11)))
        )
        for prefix in ("thigh_", "shin_", "foot_"):
            D[prefix + code] = delta @ D[prefix + code]
    if land:
        for code, (base, knee, ankle) in a.mounts.items():
            p = np.array(D[a.joints["thigh_" + code][1]] @ V(base))
            q = ik(base, knee, ankle, p, ankle, knee - base)
            D["thigh_" + code] = link(base, knee, p, q)
            D["shin_" + code] = link(knee, ankle, q, ankle)
            D["foot_" + code] = I
    return {k: np.array(v) for k, v in D.items()}
