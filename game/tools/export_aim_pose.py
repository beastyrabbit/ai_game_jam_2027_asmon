#!/usr/bin/env python3
"""
Deterministic Python reference mirror of OutpostCharacterAnimRules::SolveProceduralPose
(game/Source/Outpost/OutpostCharacterAnim.cpp) for Blender re-measurement and C++ parity tests.

Coordinate system: Unreal Engine 5 (cm, left-handed: +X forward, +Y right, +Z up).
Quaternions are exported as [x, y, z, w].
Blender conversion (right-handed: +X forward, +Y left, +Z up, flip = diag(1, -1, 1)):
  pos_blender  = [pos_ue[0], -pos_ue[1], pos_ue[2]]
  quat_blender_wxyz = [w, -x, y, -z]
  bone.matrix  = Translation(pos_b) @ quat_b.to_matrix().to_4x4() @ Translation(-rest_pos_b) @ bone.bone.matrix_local
"""

import argparse
import json
import math
from pathlib import Path

# ---------------------------------------------------------------------------
# Exact UE5 math primitives (left-handed +X fwd, +Y right, +Z up)
# ---------------------------------------------------------------------------

ANKLE_TO_SOLE_HEIGHT_CM = 15.0
REST_PELVIS_Z_CM = 97.0
ARM_UPPER_LENGTH_CM = 26.22
ARM_LOWER_LENGTH_CM = 21.50
ARM_TOTAL_REACH_CM = 47.72
LEG_UPPER_LENGTH_CM = 38.44
LEG_LOWER_LENGTH_CM = 44.28
MAX_AIM_HEAD_ROLL_DEG = 25.0
MAX_AIM_NECK_HEAD_YAW_DEG = 50.0
MIN_LEFT_ARM_RESERVE_FRACTION = 0.04
AIM_EYE_TOLERANCE_CM = 1.5
AIM_EYE_SURFACE_LATERAL_TOLERANCE_CM = 4.0
PRONE_AIM_VERTICAL_TOLERANCE_CM = 4.0
PRONE_STOCK_VERTICAL_TOLERANCE_CM = 4.0
PRONE_PELVIS_REST_Z_CM = 17.5
PRONE_CHEST_REST_Z_CM = 18.3
PRONE_KNEE_REST_Z_CM = 14.0
PRONE_ELBOW_REST_Z_CM = 8.5
PRONE_FOOT_SIDE_RADIUS_CM = 10.7
PRONE_SPINE_ALPHAS = (0.01, 0.03, 0.07, 0.14, 1.00)
MAX_AIM_FOREGRIP_SLIDE_REAR_CM = 10.0
RIFLE_MAX_AIM_FOREGRIP_SLIDE_REAR_CM = 6.0
SHOTGUN_MAX_AIM_FOREGRIP_SLIDE_REAR_CM = 6.0
PATIENCE_MAX_AIM_FOREGRIP_SLIDE_REAR_CM = 2.5

DEFAULT_BODY_METRICS = {
    "name": "A01_M190_12_6_162",
    "height_cm": 190.0,
    "shoulder_r_ref_cm": (12.0, 6.0, 162.0),
    "eye_ref_cm": (8.239, 3.135, 176.89),
    "prone_pelvis_height_cm": PRONE_PELVIS_REST_Z_CM,
    "prone_chest_height_cm": PRONE_CHEST_REST_Z_CM,
    "prone_knee_height_cm": PRONE_KNEE_REST_Z_CM,
    "prone_foot_height_cm": PRONE_FOOT_SIDE_RADIUS_CM,
    "prone_elbow_height_cm": PRONE_ELBOW_REST_Z_CM,
}


def clamp(x, lo, hi):
    return lo if x < lo else (hi if x > hi else x)


def lerp(a, b, t):
    return a + (b - a) * t


def smoothstep(t):
    t = clamp(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def v_add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def v_sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def v_mul(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def v_lerp(a, b, t):
    return (lerp(a[0], b[0], t), lerp(a[1], b[1], t), lerp(a[2], b[2], t))


def v_dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def v_cross(a, b):
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def v_len(a):
    return math.sqrt(v_dot(a, a))


def v_norm(a):
    l = v_len(a)
    return (a[0] / l, a[1] / l, a[2] / l) if l > 1e-12 else (0.0, 0.0, 0.0)


def v_dist(a, b):
    return v_len(v_sub(a, b))


def q_norm(q):
    l = math.sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3])
    return (q[0] / l, q[1] / l, q[2] / l, q[3] / l) if l > 1e-12 else (0.0, 0.0, 0.0, 1.0)


def q_mul(q1, q2):
    x1, y1, z1, w1 = q1
    x2, y2, z2, w2 = q2
    return (
        w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2,
        w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2,
        w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2,
        w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2,
    )


def q_conj(q):
    return (-q[0], -q[1], -q[2], q[3])


def q_rot(q, v):
    qxyz = (q[0], q[1], q[2])
    t = v_mul(v_cross(qxyz, v), 2.0)
    return v_add(v_add(v, v_mul(t, q[3])), v_cross(qxyz, t))


def q_slerp(q1, q2, t):
    dot = q1[0] * q2[0] + q1[1] * q2[1] + q1[2] * q2[2] + q1[3] * q2[3]
    if dot < 0.0:
        q2 = (-q2[0], -q2[1], -q2[2], -q2[3])
        dot = -dot
    if dot > 0.9995:
        return q_norm(tuple(lerp(a, b, t) for a, b in zip(q1, q2)))
    theta0 = math.acos(clamp(dot, -1.0, 1.0))
    sin0 = math.sin(theta0)
    w1 = math.sin((1.0 - t) * theta0) / sin0
    w2 = math.sin(t * theta0) / sin0
    return q_norm(tuple(a * w1 + b * w2 for a, b in zip(q1, q2)))


def rot_to_q(pitch_deg, yaw_deg, roll_deg):
    sp, cp = math.sin(math.radians(pitch_deg) * 0.5), math.cos(math.radians(pitch_deg) * 0.5)
    sy, cy = math.sin(math.radians(yaw_deg) * 0.5), math.cos(math.radians(yaw_deg) * 0.5)
    sr, cr = math.sin(math.radians(roll_deg) * 0.5), math.cos(math.radians(roll_deg) * 0.5)
    return q_norm((
        cr * sp * sy - sr * cp * cy,
        -cr * sp * cy - sr * cp * sy,
        cr * cp * sy - sr * sp * cy,
        cr * cp * cy + sr * sp * sy,
    ))


def q_to_rot(q):
    x, y, z, w = q
    sing = z * x - w * y
    yaw = math.degrees(math.atan2(2.0 * (w * z + x * y), 1.0 - 2.0 * (y * y + z * z)))
    if sing < -0.4999995:
        return (-90.0, yaw, -yaw - 2.0 * math.degrees(math.atan2(x, w)))
    if sing > 0.4999995:
        return (90.0, yaw, yaw - 2.0 * math.degrees(math.atan2(x, w)))
    pitch = math.degrees(math.asin(clamp(2.0 * sing, -1.0, 1.0)))
    roll = math.degrees(math.atan2(-2.0 * (w * x + y * z), 1.0 - 2.0 * (x * x + y * y)))
    return (pitch, yaw, roll)


def normalize_axis(deg):
    deg = math.fmod(deg, 360.0)
    if deg > 180.0:
        deg -= 360.0
    elif deg < -180.0:
        deg += 360.0
    return deg


def q_axis_deg(axis, deg):
    r = math.radians(deg) * 0.5
    s, c = math.sin(r), math.cos(r)
    return q_norm((axis[0] * s, axis[1] * s, axis[2] * s, c))


def build_right_hand_finger_quats(fcfg, trig_blend, fire_pull):
    """Exact mirror of CharAnim_BuildRightHandFingerQuats (delta_rest_hand_ue quaternions, 15 bones)."""
    t1 = q_norm(q_mul(q_mul(q_axis_deg((0.0, 0.0, 1.0), -9.150), q_axis_deg((0.0, 1.0, 0.0), 5.466)), q_axis_deg((1.0, 0.0, 0.0), -19.349)))
    t2 = q_axis_deg((0.0, 0.0, 1.0), -12.152)
    t3 = q_axis_deg((0.0, 0.0, 1.0), 17.028)

    s_rx = fcfg["straight_flexion_deg"]
    s_ry = fcfg["straight_spread_deg"]
    f_rx = fcfg["trigger_flexion_deg"]
    f_ry = fcfg["trigger_spread_deg"]
    p_dx = fcfg["fire_pull_delta_deg"]

    i1_r = q_norm(q_mul(q_axis_deg((1.0, 0.0, 0.0), s_rx[0]), q_axis_deg((0.0, 1.0, 0.0), s_ry)))
    i1_f = q_norm(q_mul(q_axis_deg((1.0, 0.0, 0.0), f_rx[0]), q_axis_deg((0.0, 1.0, 0.0), f_ry)))
    i2_r = q_axis_deg((1.0, 0.0, 0.0), s_rx[1])
    i2_f = q_axis_deg((1.0, 0.0, 0.0), f_rx[1])
    i3_r = q_axis_deg((1.0, 0.0, 0.0), s_rx[2])
    i3_f = q_axis_deg((1.0, 0.0, 0.0), f_rx[2])

    t = clamp(trig_blend, 0.0, 1.0)
    i1 = q_slerp(i1_r, i1_f, t)
    i2 = q_slerp(i2_r, i2_f, t)
    i3 = q_slerp(i3_r, i3_f, t)
    if fire_pull > 1e-4:
        i1 = q_norm(q_mul(q_axis_deg((1.0, 0.0, 0.0), p_dx[0] * fire_pull), i1))
        i2 = q_norm(q_mul(q_axis_deg((1.0, 0.0, 0.0), p_dx[1] * fire_pull), i2))
        i3 = q_norm(q_mul(q_axis_deg((1.0, 0.0, 0.0), p_dx[2] * fire_pull), i3))

    pinky = fcfg["pinky_grip_flexion_deg"]
    return {
        "thumb_01_r": t1,
        "thumb_02_r": t2,
        "thumb_03_r": t3,
        "index_01_r": i1,
        "index_02_r": i2,
        "index_03_r": i3,
        "middle_01_r": q_axis_deg((1.0, 0.0, 0.0), 6.509),
        "middle_02_r": q_axis_deg((1.0, 0.0, 0.0), -50.965),
        "middle_03_r": q_axis_deg((1.0, 0.0, 0.0), -34.188),
        "ring_01_r": q_axis_deg((1.0, 0.0, 0.0), -12.416),
        "ring_02_r": q_axis_deg((1.0, 0.0, 0.0), -31.026),
        "ring_03_r": q_axis_deg((1.0, 0.0, 0.0), -44.364),
        "pinky_01_r": q_axis_deg((1.0, 0.0, 0.0), pinky[0]),
        "pinky_02_r": q_axis_deg((1.0, 0.0, 0.0), pinky[1]),
        "pinky_03_r": q_axis_deg((1.0, 0.0, 0.0), pinky[2]),
    }


def q_between(u, v):
    u = v_norm(u)
    v = v_norm(v)
    d = clamp(v_dot(u, v), -1.0, 1.0)
    if d > 0.999999:
        return (0.0, 0.0, 0.0, 1.0)
    if d < -0.999999:
        axis = v_cross((1.0, 0.0, 0.0), u)
        if v_len(axis) < 1e-6:
            axis = v_cross((0.0, 1.0, 0.0), u)
        axis = v_norm(axis)
        return (axis[0], axis[1], axis[2], 0.0)
    c = v_cross(u, v)
    return q_norm((c[0], c[1], c[2], 1.0 + d))


class Transform:
    def __init__(self, rot=(0.0, 0.0, 0.0, 1.0), loc=(0.0, 0.0, 0.0)):
        self.rot = q_norm(rot)
        self.loc = (float(loc[0]), float(loc[1]), float(loc[2]))

    def __mul__(self, other):
        return Transform(
            q_mul(other.rot, self.rot),
            v_add(other.loc, q_rot(other.rot, self.loc)),
        )

    def inverse(self):
        ir = q_conj(self.rot)
        return Transform(ir, v_mul(q_rot(ir, self.loc), -1.0))

    def get_relative(self, base):
        return self * base.inverse()

    def transform_pos(self, p):
        return v_add(self.loc, q_rot(self.rot, p))


def solve_analytical_limb_ik(root, upper_len, lower_len, target, bend_hint):
    to_t = v_sub(target, root)
    raw_d = v_len(to_t)
    if raw_d <= 1e-6:
        return v_add(root, v_mul(v_norm(bend_hint), upper_len)), root
    min_reach = abs(upper_len - lower_len) + 1.5
    max_reach = (upper_len + lower_len) * 0.996
    dist = clamp(raw_d, min_reach, max_reach)
    direction = v_mul(to_t, 1.0 / raw_d)
    end_pos = v_add(root, v_mul(direction, dist))
    bn = v_sub(bend_hint, v_mul(direction, v_dot(bend_hint, direction)))
    if v_len(bn) < 1e-6:
        bn = v_norm(v_cross(direction, (0.0, 1.0, 0.0)))
        if v_len(bn) < 1e-6:
            bn = (0.0, 0.0, 1.0)
    else:
        bn = v_norm(bn)
    cos_a = clamp((upper_len * upper_len + dist * dist - lower_len * lower_len) / (2.0 * upper_len * dist), -1.0, 1.0)
    sin_a = math.sqrt(max(0.0, 1.0 - cos_a * cos_a))
    mid_pos = v_add(v_add(root, v_mul(direction, upper_len * cos_a)), v_mul(bn, upper_len * sin_a))
    return mid_pos, end_pos


# ---------------------------------------------------------------------------
# Reference sockets & weapon definitions (identical to OutpostCharacterAnim.cpp)
# ---------------------------------------------------------------------------

SPARE_WEAPON_R_REF = Transform((0.19079104, 0.73010182, 0.22614557, 0.61596131), (10.86566, 51.59061, 98.39449))
SPARE_PALM_L_REF = Transform((-0.88476777, 1e-8, 1e-8, 0.46603224), (3.72, -49.64511, 104.32877))
SPARE_REST_HAND_R = Transform((0.0, 0.0, 0.0, 1.0), (2.0, 51.0, 112.0))
SPARE_REST_HAND_L = Transform((0.0, 0.0, 0.0, 1.0), (2.0, -51.0, 112.0))
WEAPON_R_LOCAL = SPARE_WEAPON_R_REF.get_relative(SPARE_REST_HAND_R)
PALM_L_LOCAL = SPARE_PALM_L_REF.get_relative(SPARE_REST_HAND_L)

LONG_PINKY_RX_DEG = (-8.955, -39.414, -42.021)
PISTOL_PINKY_RX_DEG = (-8.955, -35.414, -36.021)
DEFAULT_FIRE_PULL_RX_DEG = (-1.5, -2.5, -1.5)

WEAPONS = {
    "assault_rifle": {
        "label": "Sturmgewehr",
        "sidearm": False,
        "has_stock": True,
        "max_foregrip_slide_rear_cm": RIFLE_MAX_AIM_FOREGRIP_SLIDE_REAR_CM,
        "foregrip": Transform((0.0, 0.0, 0.0, 1.0), (29.54, 0.0, -1.37)),
        "stock": Transform((0.0, 0.0, 0.0, 1.0), (-30.7814, -2.1, 2.775)),
        "sight": (7.61, 0.0, 12.43),
        "mag_target": Transform((0.0, 0.0, 0.0, 1.0), (16.5, 0.0, -10.5)),
        "finger": {
            "straight_flexion_deg": (18.0, 12.0, 15.0),
            "straight_spread_deg": -8.5,
            "trigger_flexion_deg": (12.0, -12.0, -8.5),
            "trigger_spread_deg": -12.5,
            "fire_pull_delta_deg": DEFAULT_FIRE_PULL_RX_DEG,
            "pinky_grip_flexion_deg": LONG_PINKY_RX_DEG,
        },
    },
    "schrotflinte": {
        "label": "Schrotflinte (Door Opener / Schleuse)",
        "sidearm": False,
        "has_stock": True,
        "max_foregrip_slide_rear_cm": SHOTGUN_MAX_AIM_FOREGRIP_SLIDE_REAR_CM,
        "foregrip": Transform((0.0, 0.0, 0.0, 1.0), (26.25, 2.44, -2.02)),
        "stock": Transform((0.0, 0.0, 0.06104855, 0.99813479), (-33.54, -2.38, -4.25)),
        "sight": (2.65, 0.0, 9.92),
        "mag_target": Transform((0.0, 0.0, 0.0, 1.0), (10.04, 0.0, -2.66)),
        "finger": {
            "straight_flexion_deg": (18.0, 12.0, 15.0),
            "straight_spread_deg": 0.0,
            "trigger_flexion_deg": (16.0, -14.0, -16.0),
            "trigger_spread_deg": -12.5,
            "fire_pull_delta_deg": DEFAULT_FIRE_PULL_RX_DEG,
            "pinky_grip_flexion_deg": LONG_PINKY_RX_DEG,
        },
    },
    "patience": {
        "label": "Patience",
        "sidearm": False,
        "has_stock": True,
        "max_foregrip_slide_rear_cm": PATIENCE_MAX_AIM_FOREGRIP_SLIDE_REAR_CM,
        "foregrip": Transform((-0.27563733, 0.0, 0.0, 0.96126175), (39.47, -1.3, -2.276)),
        "stock": Transform((0.0, 0.0, 0.05233602, 0.99862957), (-22.44, -3.38, 3.5)),
        "sight": (0.5, 0.0, 13.89),
        "mag_target": Transform((0.0, 0.0, 0.0, 1.0), (19.42, 0.0, -18.14)),
        "finger": {
            "straight_flexion_deg": (18.0, 12.0, 15.0),
            "straight_spread_deg": 0.0,
            "trigger_flexion_deg": (16.0, -16.0, -8.5),
            "trigger_spread_deg": -10.0,
            "fire_pull_delta_deg": DEFAULT_FIRE_PULL_RX_DEG,
            "pinky_grip_flexion_deg": LONG_PINKY_RX_DEG,
        },
    },
    "service_pistol": {
        "label": "Pistole",
        "sidearm": True,
        "has_stock": False,
        "max_foregrip_slide_rear_cm": 0.0,
        "foregrip": Transform((0.0, 0.0, 0.0, 1.0), (4.5, -1.8, -2.5)),
        "stock": Transform(),
        "sight": (-4.63, 0.0, 7.73),
        "mag_target": Transform((0.0, 0.0, 0.0, 1.0), (-1.5, 0.0, -11.5)),
        "finger": {
            "straight_flexion_deg": (18.0, 12.0, 15.0),
            "straight_spread_deg": -8.5,
            "trigger_flexion_deg": (12.0, -12.0, -8.5),
            "trigger_spread_deg": -12.5,
            "fire_pull_delta_deg": DEFAULT_FIRE_PULL_RX_DEG,
            "pinky_grip_flexion_deg": PISTOL_PINKY_RX_DEG,
        },
    },
}


def _sync_weapons_from_data_json():
    """Loads per-weapon maxForegripSlideRearCm and measured finger angles from game/Content/Data/weapons.json."""
    wpath = Path(__file__).resolve().parents[1] / "Content" / "Data" / "weapons.json"
    if not wpath.exists():
        return
    data = json.loads(wpath.read_text(encoding="utf-8"))
    for entry in data.get("weapons", []):
        wid = entry.get("id")
        if wid not in WEAPONS:
            continue
        model = entry.get("model") or {}
        if "maxForegripSlideRearCm" in model:
            WEAPONS[wid]["max_foregrip_slide_rear_cm"] = float(model["maxForegripSlideRearCm"])
        if len(model.get("indexReadyRxDeg", [])) >= 3 and len(model.get("indexFireRxDeg", [])) >= 3:
            WEAPONS[wid]["finger"]["straight_flexion_deg"] = tuple(float(v) for v in model["indexReadyRxDeg"][:3])
            WEAPONS[wid]["finger"]["straight_spread_deg"] = float(model.get("indexReadyRyDeg", 0.0))
            WEAPONS[wid]["finger"]["trigger_flexion_deg"] = tuple(float(v) for v in model["indexFireRxDeg"][:3])
            WEAPONS[wid]["finger"]["trigger_spread_deg"] = float(model.get("indexFireRyDeg", 0.0))
        if len(model.get("pinkyGripRxDeg", [])) >= 3:
            WEAPONS[wid]["finger"]["pinky_grip_flexion_deg"] = tuple(float(v) for v in model["pinkyGripRxDeg"][:3])


_sync_weapons_from_data_json()


def soft_band_sq(value, comfort_lo, comfort_hi):
    if value < comfort_lo:
        d = comfort_lo - value
        return d * d
    if value > comfort_hi:
        d = value - comfort_hi
        return d * d
    return 0.0


def solve_long_gun_aim_params(
    base_chest_pitch_deg,
    height_scale,
    shoulder_r_from_clav_r,
    eye_from_head,
    stock_local,
    foregrip_local,
    sight_local,
    max_foregrip_slide_rear_cm=MAX_AIM_FOREGRIP_SLIDE_REAR_CM,
    use_soft_joint_limit_penalty=True,
):
    rest_clav_l = (0.0, -6.0 * height_scale, 6.0 * height_scale)
    rest_clav_r = (0.0, 6.0 * height_scale, 6.0 * height_scale)
    rest_ua_l = (0.0, -16.0 * height_scale, -4.0 * height_scale)
    rest_ua_r = (0.0, 16.0 * height_scale, -4.0 * height_scale)
    rest_n1 = (0.0, 0.0, 11.0 * height_scale)
    rest_n2 = (0.0, 0.0, 4.0 * height_scale)
    rest_hd = (0.0, 0.0, 4.0 * height_scale)
    soft_arm_limit = (ARM_TOTAL_REACH_CM * height_scale) * 0.955
    wep_r_inv = WEAPON_R_LOCAL.inverse()
    palm_l_inv = PALM_L_LOCAL.inverse()
    clamped_max_slide = clamp(max_foregrip_slide_rear_cm, 0.0, MAX_AIM_FOREGRIP_SLIDE_REAR_CM)

    lo = [0.0, -6.0, -20.0, 0.0, -10.0, -20.0, 0.0, 0.0, -clamped_max_slide]
    hi = [48.0, 12.0, 20.0, 10.0, 8.0, 12.0, 25.0, 22.0, 0.0]
    seeds = [
        [4.0, 4.0, -16.0, 4.0, -4.0, -8.0, 16.0, 12.0, -clamped_max_slide],
        [22.0, 4.0, -16.0, 4.0, -4.0, -6.0, 16.0, 12.0, -clamped_max_slide],
        [36.0, 6.0, -18.0, 4.0, -4.0, -6.0, 20.0, 16.0, -clamped_max_slide],
        [24.0, 4.0, 0.0, 4.0, -4.0, -6.0, 14.0, 10.0, -clamped_max_slide * 0.5],
        [46.0, 6.0, 16.0, 6.0, -6.0, -6.0, 18.0, 14.0, 0.0],
    ]

    def eval_obj(v):
        q_ch = rot_to_q(base_chest_pitch_deg, v[0], v[1])
        q_cr = q_norm(q_mul(q_ch, rot_to_q(v[3], v[2], v[4])))
        q_cl = q_norm(q_mul(q_ch, rot_to_q(0.0, v[7], 0.0)))
        cr_p = q_rot(q_ch, rest_clav_r)
        cl_p = q_rot(q_ch, rest_clav_l)
        sh_r = v_add(cr_p, q_rot(q_cr, shoulder_r_from_clav_r))
        ua_r = v_add(cr_p, q_rot(q_cr, rest_ua_r))
        ua_l = v_add(cl_p, q_rot(q_cl, rest_ua_l))

        gun = Transform((0.0, 0.0, 0.0, 1.0), v_sub(sh_r, stock_local.loc))
        sight = v_add(gun.loc, sight_local)

        n1 = q_rot(q_ch, rest_n1)
        q_n1 = rot_to_q(v[5] * 0.5, 0.0, v[6] * 0.5)
        q_n2 = rot_to_q(v[5], 0.0, v[6])
        n2 = v_add(n1, q_rot(q_n1, rest_n2))
        hd = v_add(n2, q_rot(q_n2, rest_hd))
        q_h = rot_to_q(0.0, 0.0, v[6])
        eye = v_add(hd, q_rot(q_h, eye_from_head))

        slid_fg = Transform(foregrip_local.rot, (foregrip_local.loc[0] + v[8], foregrip_local.loc[1], foregrip_local.loc[2]))
        hand_l = palm_l_inv * (slid_fg * gun)
        hand_r = wep_r_inv * gun
        dist_l = v_dist(hand_l.loc, ua_l)
        dist_r = v_dist(hand_r.loc, ua_r)

        dy = eye[1] - sight[1]
        dz = eye[2] - sight[2]
        dx = eye[0] - sight[0]

        pen = 0.0
        if dist_l > soft_arm_limit:
            ex = dist_l - soft_arm_limit
            pen += 600.0 * ex * ex
        if dist_r > soft_arm_limit:
            ex = dist_r - soft_arm_limit
            pen += 600.0 * ex * ex
        if dx > -1.0:
            ex = dx + 1.0
            pen += 30.0 * ex * ex
        reg = 0.004 * (v[1] * v[1] + v[3] * v[3] + v[4] * v[4] + 0.2 * v[5] * v[5] + 0.05 * v[7] * v[7] + 0.04 * v[8] * v[8])
        if not use_soft_joint_limit_penalty:
            return dy * dy + 10.0 * dz * dz + pen + reg
        lat_term = 0.25 * dy * dy + 1.0 * soft_band_sq(dy, -1.5, 1.5)
        vert_term = 2.0 * dz * dz + 80.0 * soft_band_sq(dz, -1.15, 1.15)
        limit_pen = (
            0.12 * soft_band_sq(v[6], 0.0, 14.0)
            + 0.10 * soft_band_sq(v[7], 0.0, 12.0)
            + 0.04 * soft_band_sq(v[2], -14.0, 14.0)
            + 0.04 * soft_band_sq(v[1], -4.0, 7.0)
            + 0.03 * soft_band_sq(v[3], 0.0, 7.0)
            + 0.03 * soft_band_sq(v[4], -7.0, 5.0)
            + 0.02 * soft_band_sq(v[5], -14.0, 8.0)
        )
        return lat_term + vert_term + limit_pen + pen + reg

    best_obj = 1e30
    best_x = list(seeds[0])
    eps = 0.05
    for seed in seeds:
        x = list(seed)
        for _ in range(14):
            for i in range(9):
                f0 = eval_obj(x)
                xp = list(x)
                xm = list(x)
                xp[i] = min(hi[i], x[i] + eps)
                xm[i] = max(lo[i], x[i] - eps)
                hp = xp[i] - x[i]
                hm = x[i] - xm[i]
                if hp + hm < 1e-6:
                    continue
                fp = eval_obj(xp)
                fm = eval_obj(xm)
                if hp > 1e-5 and hm > 1e-5:
                    g = (fp - fm) / (hp + hm)
                    h2 = (fp - 2.0 * f0 + fm) / (eps * eps)
                else:
                    g = (fp - f0) / hp if hp > hm else (f0 - fm) / hm
                    h2 = 0.0
                denom = max(0.5, h2 + 0.25)
                delta = clamp(-g / denom, -6.0, 6.0)
                cand = list(x)
                cand[i] = clamp(x[i] + delta, lo[i], hi[i])
                if eval_obj(cand) < f0:
                    x = cand
                else:
                    cand[i] = clamp(x[i] + delta * 0.35, lo[i], hi[i])
                    if eval_obj(cand) < f0:
                        x = cand
        end_obj = eval_obj(x)
        if end_obj < best_obj:
            best_obj = end_obj
            best_x = list(x)
    return {
        "chest_pitch_deg": base_chest_pitch_deg,
        "chest_yaw_deg": best_x[0],
        "chest_roll_deg": best_x[1],
        "clav_r_yaw_deg": best_x[2],
        "clav_r_pitch_deg": best_x[3],
        "clav_r_roll_deg": best_x[4],
        "neck_pitch_deg": best_x[5],
        "head_roll_deg": best_x[6],
        "clav_l_yaw_deg": best_x[7],
        "clav_l_pitch_deg": 0.0,
        "clav_l_roll_deg": 0.0,
        "foregrip_slide_x_cm": best_x[8],
        "stock_vertical_offset_cm": 0.0,
        "stock_lateral_offset_cm": 0.0,
    }


def mat3_to_q(ex, ey, ez):
    m00, m01, m02 = ex[0], ey[0], ez[0]
    m10, m11, m12 = ex[1], ey[1], ez[1]
    m20, m21, m22 = ex[2], ey[2], ez[2]
    tr = m00 + m11 + m22
    if tr > 0.0:
        s = math.sqrt(tr + 1.0) * 2.0
        w = 0.25 * s
        x = (m21 - m12) / s
        y = (m02 - m20) / s
        z = (m10 - m01) / s
    elif m00 > m11 and m00 > m22:
        s = math.sqrt(1.0 + m00 - m11 - m22) * 2.0
        w = (m21 - m12) / s
        x = 0.25 * s
        y = (m01 + m10) / s
        z = (m02 + m20) / s
    elif m11 > m22:
        s = math.sqrt(1.0 + m11 - m00 - m22) * 2.0
        w = (m02 - m20) / s
        x = (m01 + m10) / s
        y = 0.25 * s
        z = (m12 + m21) / s
    else:
        s = math.sqrt(1.0 + m22 - m00 - m11) * 2.0
        w = (m10 - m01) / s
        x = (m02 + m20) / s
        y = (m12 + m21) / s
        z = 0.25 * s
    return q_norm((x, y, z, w))


def make_prone_foot_delta_quat(sign, body_yaw_deg):
    yaw_rad = math.radians(body_yaw_deg)
    c, s = math.cos(yaw_rad), math.sin(yaw_rad)
    body_fwd = (c, s, 0.0)
    body_right = (-s, c, 0.0)
    toes_dir = v_norm(v_add(v_mul(body_fwd, -0.30), v_mul(body_right, sign * 0.95)))
    shin_dir = v_norm(v_add(v_mul(body_fwd, 0.95), v_mul(body_right, sign * 0.30)))
    side_dir = v_norm(v_cross(shin_dir, toes_dir))
    shin_ortho = v_norm(v_cross(toes_dir, side_dir))
    return mat3_to_q(toes_dir, side_dir, shin_ortho)


def solve_prone_elbow_on_floor_ik(root_pos, upper_len, lower_len, target_pos, outward_hint_dir, target_elbow_z):
    to_t = v_sub(target_pos, root_pos)
    raw_d = v_len(to_t)
    if raw_d <= 1e-6:
        return v_add(root_pos, v_mul(v_norm(outward_hint_dir), upper_len)), root_pos
    min_r = abs(upper_len - lower_len) + 1.5
    max_r = (upper_len + lower_len) * 0.996
    dist = clamp(raw_d, min_r, max_r)
    dir_v = v_mul(to_t, 1.0 / raw_d)
    end_p = v_add(root_pos, v_mul(dir_v, dist))

    cos_a = clamp((upper_len * upper_len + dist * dist - lower_len * lower_len) / (2.0 * upper_len * dist), -1.0, 1.0)
    sin_a = math.sqrt(max(0.0, 1.0 - cos_a * cos_a))
    center = v_add(root_pos, v_mul(dir_v, upper_len * cos_a))
    radius = upper_len * sin_a

    down_vec = (0.0, 0.0, -1.0)
    u_down = v_sub(down_vec, v_mul(dir_v, v_dot(down_vec, dir_v)))
    if v_len(u_down) < 1e-6:
        u_down = v_norm(outward_hint_dir)
    else:
        u_down = v_norm(u_down)
    u_out = v_norm(v_cross(dir_v, u_down))
    if v_dot(u_out, outward_hint_dir) < 0.0:
        u_out = v_mul(u_out, -1.0)

    cos_phi = 0.7
    if radius > 1e-4 and abs(u_down[2]) > 1e-4:
        req_cos = (target_elbow_z - center[2]) / (radius * u_down[2])
        cos_phi = clamp(req_cos, -0.75, 0.985)
    sin_phi = math.sqrt(max(0.0, 1.0 - cos_phi * cos_phi))
    bend_dir = v_norm(v_add(v_mul(u_down, cos_phi), v_mul(u_out, sin_phi)))
    mid_p = v_add(center, v_mul(bend_dir, radius))
    return mid_p, end_p


_PRONE_SOLVE_CACHE = {}


def compute_prone_pelvis_pitch_deg(prone_pelvis_h, prone_chest_h, height_scale):
    spine12_len = max(1.0, 19.0 * height_scale)
    extra_dz = prone_chest_h - (prone_pelvis_h + 0.8 * height_scale)
    ratio = clamp(extra_dz / spine12_len, -0.07, 0.25)
    return -88.0 + math.degrees(math.asin(ratio))


def solve_prone_long_gun_aim_params(
    height_scale,
    prone_pelvis_height_cm,
    prone_chest_height_cm,
    prone_elbow_height_cm,
    shoulder_r_from_clav_r,
    eye_from_head,
    stock_local,
    foregrip_local,
    sight_local,
    max_foregrip_slide_rear_cm=MAX_AIM_FOREGRIP_SLIDE_REAR_CM,
):
    clamped_slide = clamp(max_foregrip_slide_rear_cm, 0.0, MAX_AIM_FOREGRIP_SLIDE_REAR_CM)
    cache_key = (
        round(height_scale, 4),
        round(prone_pelvis_height_cm, 4),
        round(prone_chest_height_cm, 4),
        round(prone_elbow_height_cm, 4),
        tuple(round(c, 4) for c in shoulder_r_from_clav_r),
        tuple(round(c, 4) for c in eye_from_head),
        tuple(round(c, 4) for c in stock_local.loc),
        tuple(round(c, 4) for c in foregrip_local.loc),
        tuple(round(c, 5) for c in foregrip_local.rot),
        tuple(round(c, 4) for c in sight_local),
        round(clamped_slide, 4),
    )
    if cache_key in _PRONE_SOLVE_CACHE:
        return dict(_PRONE_SOLVE_CACHE[cache_key])

    rest_clav_l = (0.0, -6.0 * height_scale, 6.0 * height_scale)
    rest_clav_r = (0.0, 6.0 * height_scale, 6.0 * height_scale)
    rest_ua_l = (0.0, -16.0 * height_scale, -4.0 * height_scale)
    rest_ua_r = (0.0, 16.0 * height_scale, -4.0 * height_scale)
    rest_n1 = (0.0, 0.0, 11.0 * height_scale)
    rest_n2 = (0.0, 0.0, 4.0 * height_scale)
    rest_hd = (0.0, 0.0, 4.0 * height_scale)
    spine_offsets = [
        (0.0, 0.0, 8.0 * height_scale),
        (0.0, 0.0, 11.0 * height_scale),
        (0.0, 0.0, 10.0 * height_scale),
        (0.0, 0.0, 11.0 * height_scale),
        (0.0, 0.0, 10.0 * height_scale),
    ]
    arm_upper = ARM_UPPER_LENGTH_CM * height_scale
    arm_lower = ARM_LOWER_LENGTH_CM * height_scale
    arm_total = arm_upper + arm_lower
    soft_arm_limit = arm_total * 0.952
    pelvis_pitch_deg = compute_prone_pelvis_pitch_deg(prone_pelvis_height_cm, prone_chest_height_cm, height_scale)
    ref_q_pelvis = rot_to_q(pelvis_pitch_deg, 14.0, 0.0)
    target_elbow_z = prone_elbow_height_cm
    wep_r_inv = WEAPON_R_LOCAL.inverse()
    palm_l_inv = PALM_L_LOCAL.inverse()

    lo = [-14.0, 22.0, -12.0, -24.0, -18.0, -14.0, -42.0,  0.0,  0.0, -22.0, -26.0, -clamped_slide, -3.9, -3.5]
    hi = [ -4.0, 48.0,  12.0,  18.0,  22.0,  20.0,   6.0, 25.0, 42.0,  22.0,  10.0,  0.0,            3.9,  0.0]
    seeds = [
        [ -8.0, 46.0, -4.0, -12.0,  10.0,  8.0, -30.0, 22.0, 38.0,  4.0, -22.0, -clamped_slide, -3.0, -2.4],
        [ -6.0, 48.0,  8.0,  -8.0,  20.0,  4.0, -32.0, 25.0, 40.0, 12.0, -24.0, -clamped_slide, -3.0, -2.5],
        [ -6.0, 48.0, 12.0, -10.0,  22.0,  4.0, -28.0, 25.0, 40.0, 14.0, -24.0, -clamped_slide, -2.6, -2.9],
        [-12.0, 44.0, -8.0, -16.0, -12.0, 16.0, -38.0, 25.0, 40.0,  6.0, -24.0, -clamped_slide, -3.2, -2.2],
    ]

    def eval_obj(v):
        q_ch = rot_to_q(v[0], v[1], v[2])
        q_cr = q_norm(q_mul(q_ch, rot_to_q(v[4], v[3], v[5])))
        q_cl = q_norm(q_mul(q_ch, rot_to_q(v[9], v[8], v[10])))

        s5 = (0.0, 0.0, prone_pelvis_height_cm)
        cur_q = ref_q_pelvis
        for idx, off in enumerate(spine_offsets):
            s5 = v_add(s5, q_rot(cur_q, off))
            cur_q = q_slerp(ref_q_pelvis, q_ch, PRONE_SPINE_ALPHAS[idx])
        cl_p = v_add(s5, q_rot(q_ch, rest_clav_l))
        cr_p = v_add(s5, q_rot(q_ch, rest_clav_r))
        ua_l = v_add(cl_p, q_rot(q_cl, rest_ua_l))
        ua_r = v_add(cr_p, q_rot(q_cr, rest_ua_r))
        sh_r = v_add(cr_p, q_rot(q_cr, shoulder_r_from_clav_r))

        st_y = v[13]
        st_z = v[12]
        st_r = math.hypot(st_y, st_z)
        if st_r > 3.90:
            sc = 3.90 / st_r
            st_y *= sc
            st_z *= sc
        stock_tgt = (sh_r[0], sh_r[1] + st_y, sh_r[2] + st_z)
        gun = Transform((0.0, 0.0, 0.0, 1.0), v_sub(stock_tgt, stock_local.loc))
        sight = v_add(gun.loc, sight_local)

        n1 = v_add(s5, q_rot(q_ch, rest_n1))
        q_n1 = rot_to_q(v[6] * 0.65, 0.0, v[7] * 0.5)
        q_n2 = rot_to_q(v[6], 0.0, v[7])
        n2 = v_add(n1, q_rot(q_n1, rest_n2))
        hd = v_add(n2, q_rot(q_n2, rest_hd))
        q_h = rot_to_q(0.0, 0.0, v[7])
        eye = v_add(hd, q_rot(q_h, eye_from_head))

        slid_fg = Transform(foregrip_local.rot, (foregrip_local.loc[0] + v[11], foregrip_local.loc[1], foregrip_local.loc[2]))
        hand_l = palm_l_inv * (slid_fg * gun)
        hand_r = wep_r_inv * gun
        dist_l = v_dist(hand_l.loc, ua_l)
        dist_r = v_dist(hand_r.loc, ua_r)

        elb_l, _ = solve_prone_elbow_on_floor_ik(ua_l, arm_upper, arm_lower, hand_l.loc, (0.0, -1.0, 0.0), target_elbow_z)
        elb_r, _ = solve_prone_elbow_on_floor_ik(ua_r, arm_upper, arm_lower, hand_r.loc, (0.0, 1.0, 0.0), target_elbow_z)

        dy = eye[1] - sight[1]
        dz = eye[2] - sight[2]
        dx = eye[0] - sight[0]

        pen = 0.0
        if dist_l > soft_arm_limit:
            ex = dist_l - soft_arm_limit
            pen += 1200.0 * ex * ex
        if dist_r > soft_arm_limit:
            ex = dist_r - soft_arm_limit
            pen += 1200.0 * ex * ex
        if dx > -1.0:
            ex = dx + 1.0
            pen += 30.0 * ex * ex
        head_vs_chest = q_to_rot(q_norm(q_mul(q_conj(q_ch), q_h)))
        neck_yaw = abs(normalize_axis(head_vs_chest[1]))
        if neck_yaw > 48.0:
            ex = neck_yaw - 48.0
            pen += 1200.0 * ex * ex
        if st_r > 3.90:
            ex = st_r - 3.90
            pen += 200.0 * ex * ex
        el_err = max(0.0, elb_l[2] - (target_elbow_z + 0.05))
        er_err = max(0.0, elb_r[2] - (target_elbow_z + 0.05))
        pen += 350.0 * (el_err * el_err + er_err * er_err)

        lat_term = 0.35 * dy * dy + 3000.0 * soft_band_sq(dy, -3.55, 3.55)
        vert_term = 0.45 * dz * dz + 3000.0 * soft_band_sq(dz, -3.55, 3.55)
        reg = 0.004 * (
            (v[0] + 8.0) ** 2 + v[2] * v[2] + v[3] * v[3] + 0.4 * v[4] * v[4] + 0.4 * v[5] * v[5]
            + 0.05 * v[6] * v[6] + 0.04 * v[9] * v[9] + 0.04 * v[10] * v[10]
            + 0.06 * (v[12] * v[12] + v[13] * v[13])
        )
        return lat_term + vert_term + pen + reg

    best_obj = 1e30
    best_x = list(seeds[0])
    eps = 0.05
    for seed in seeds:
        x = list(seed)
        for _ in range(18):
            for i in range(14):
                f0 = eval_obj(x)
                xp = list(x)
                xm = list(x)
                xp[i] = min(hi[i], x[i] + eps)
                xm[i] = max(lo[i], x[i] - eps)
                hp = xp[i] - x[i]
                hm = x[i] - xm[i]
                if hp + hm < 1e-6:
                    continue
                fp = eval_obj(xp)
                fm = eval_obj(xm)
                if hp > 1e-5 and hm > 1e-5:
                    g = (fp - fm) / (hp + hm)
                    h2 = (fp - 2.0 * f0 + fm) / (eps * eps)
                else:
                    g = (fp - f0) / hp if hp > hm else (f0 - fm) / hm
                    h2 = 0.0
                denom = max(0.5, h2 + 0.25)
                delta = clamp(-g / denom, -6.0, 6.0)
                cand = list(x)
                cand[i] = clamp(x[i] + delta, lo[i], hi[i])
                if eval_obj(cand) < f0:
                    x = cand
                else:
                    cand[i] = clamp(x[i] + delta * 0.35, lo[i], hi[i])
                    if eval_obj(cand) < f0:
                        x = cand
        end_obj = eval_obj(x)
        if end_obj < best_obj:
            best_obj = end_obj
            best_x = list(x)

    out_st_y = best_x[13]
    out_st_z = best_x[12]
    out_st_r = math.hypot(out_st_y, out_st_z)
    if out_st_r > 3.90:
        sc = 3.90 / out_st_r
        out_st_y *= sc
        out_st_z *= sc

    res = {
        "chest_pitch_deg": best_x[0],
        "chest_yaw_deg": best_x[1],
        "chest_roll_deg": best_x[2],
        "clav_r_yaw_deg": best_x[3],
        "clav_r_pitch_deg": best_x[4],
        "clav_r_roll_deg": best_x[5],
        "neck_pitch_deg": best_x[6],
        "head_roll_deg": best_x[7],
        "clav_l_yaw_deg": best_x[8],
        "clav_l_pitch_deg": best_x[9],
        "clav_l_roll_deg": best_x[10],
        "foregrip_slide_x_cm": best_x[11],
        "stock_vertical_offset_cm": out_st_z,
        "stock_lateral_offset_cm": out_st_y,
    }
    _PRONE_SOLVE_CACHE[cache_key] = dict(res)
    return res


def solve_procedural_pose(
    weapon_id="assault_rifle",
    state="Idle",
    aim_pitch_deg=0.0,
    aim_yaw_deg=0.0,
    aim_blend=1.0,
    world_time=0.0,
    forward_speed=0.0,
    right_speed=0.0,
    gait_cycle=0.0,
    recoil_kick=0.0,
    fire_elapsed=-1.0,
    body_metrics=None,
    detail_tier="Full",
    use_soft_joint_limit_penalty=True,
):
    w = WEAPONS[weapon_id]
    bm = DEFAULT_BODY_METRICS if body_metrics is None else body_metrics
    b_sidearm = w["sidearm"]
    b_has_stock = w["has_stock"] and not b_sidearm
    weapon_max_slide = clamp(w.get("max_foregrip_slide_rear_cm", MAX_AIM_FOREGRIP_SLIDE_REAR_CM), 0.0, MAX_AIM_FOREGRIP_SLIDE_REAR_CM)

    breath = math.sin(world_time * 1.9)
    aim_pitch = clamp(aim_pitch_deg, -70.0, 70.0)
    aim_yaw = clamp(aim_yaw_deg, -55.0, 55.0)
    ground_speed = math.hypot(forward_speed, right_speed)
    b_moving = ground_speed > 12.0
    b_crouched = state in ("CrouchIdle", "CrouchWalk")
    b_prone = state == "Prone"
    b_slide = state == "Slide"
    b_air = state == "Jump"
    b_running = state == "Run"

    stride_len = 152.0 if b_running else (94.0 if state == "CrouchWalk" else 126.0)
    stride_half = clamp(stride_len, 60.0, 160.0) * 0.25

    height_scale = clamp(bm["height_cm"] / 190.0, 0.75, 1.25)
    prone_pelvis_h = clamp(bm.get("prone_pelvis_height_cm", PRONE_PELVIS_REST_Z_CM), 8.0, 30.0)
    prone_chest_h = clamp(bm.get("prone_chest_height_cm", PRONE_CHEST_REST_Z_CM), 8.0, 35.0)
    prone_knee_h = clamp(bm.get("prone_knee_height_cm", PRONE_KNEE_REST_Z_CM), 6.0, 25.0)
    prone_foot_h = clamp(bm.get("prone_foot_height_cm", PRONE_FOOT_SIDE_RADIUS_CM), 4.0, 20.0)
    prone_elbow_h = clamp(bm.get("prone_elbow_height_cm", PRONE_ELBOW_REST_Z_CM), 4.0, 20.0)

    pelvis_pitch = 0.0
    pelvis_roll = 0.0
    pelvis_fwd_x = 0.0
    pelvis_right_y = 0.0
    if b_prone:
        pelvis_z = prone_pelvis_h
        pelvis_pitch = compute_prone_pelvis_pitch_deg(prone_pelvis_h, prone_chest_h, height_scale)
        if b_moving:
            pelvis_roll = math.sin(gait_cycle * 2.0 * math.pi) * 3.5
    elif b_slide:
        pelvis_z = 48.0
        pelvis_pitch = 42.0
        pelvis_fwd_x = -12.0
    elif b_crouched:
        pelvis_z = 68.0
        pelvis_pitch = -10.0
    elif b_air:
        pelvis_z = 94.0
    else:
        bob = abs(math.sin(gait_cycle * 2.0 * math.pi)) * (3.5 if b_running else 2.2) if b_moving else breath * 0.65
        pelvis_z = (85.0 if b_running else 95.0) - bob
        max_leg_total = (LEG_UPPER_LENGTH_CM + LEG_LOWER_LENGTH_CM) * 0.985
        horiz_reach = (stride_half + 11.0) if b_moving else 16.0
        max_vert_leg = math.sqrt(max(400.0, max_leg_total * max_leg_total - horiz_reach * horiz_reach))
        pelvis_z = min(pelvis_z, ANKLE_TO_SOLE_HEIGHT_CM + max_vert_leg)
        if b_moving and not b_air:
            pelvis_roll = math.sin(gait_cycle * 2.0 * math.pi) * (3.2 if b_running else 1.6)
            pelvis_right_y = math.sin(gait_cycle * 2.0 * math.pi) * (2.8 if b_running else 1.5)

    arm_upper = ARM_UPPER_LENGTH_CM * height_scale
    arm_lower = ARM_LOWER_LENGTH_CM * height_scale
    arm_total = arm_upper + arm_lower
    rest_clav_l = (0.0, -6.0 * height_scale, 6.0 * height_scale)
    rest_clav_r = (0.0, 6.0 * height_scale, 6.0 * height_scale)
    rest_ua_l = (0.0, -16.0 * height_scale, -4.0 * height_scale)
    rest_ua_r = (0.0, 16.0 * height_scale, -4.0 * height_scale)
    rest_n1 = (0.0, 0.0, 11.0 * height_scale)
    rest_n2 = (0.0, 0.0, 4.0 * height_scale)
    rest_hd = (0.0, 0.0, 4.0 * height_scale)
    spine_offsets = [
        (0.0, 0.0, 8.0 * height_scale),
        (0.0, 0.0, 11.0 * height_scale),
        (0.0, 0.0, 10.0 * height_scale),
        (0.0, 0.0, 11.0 * height_scale),
        (0.0, 0.0, 10.0 * height_scale),
    ]
    sh_r_from_clav = v_sub(bm["shoulder_r_ref_cm"], (0.0, 6.0 * height_scale, 153.0 * height_scale))
    eye_from_head = v_sub(bm["eye_ref_cm"], (0.0, 0.0, 166.0 * height_scale))

    b_can_aim = not b_slide
    effective_aim = clamp(aim_blend, 0.0, 1.0) if b_can_aim else 0.0
    aim_smooth = smoothstep(effective_aim)
    b_far = detail_tier == "Far"

    base_stance_yaw = (8.0 if b_sidearm else 14.0) if b_prone else (10.0 if b_sidearm else 18.0)
    aim_yaw_share = clamp(aim_yaw * 0.25, -20.0, 20.0) if b_prone else clamp(aim_yaw * 0.45, -30.0, 30.0)
    pelvis_yaw = base_stance_yaw + aim_yaw_share * (0.5 if b_far else 1.0)
    if b_prone:
        yaw_rad = math.radians(pelvis_yaw)
        pelvis_fwd_x = -48.0 * height_scale * math.cos(yaw_rad)
        pelvis_right_y = -48.0 * height_scale * math.sin(yaw_rad)

    pelvis_pos = (pelvis_fwd_x, pelvis_right_y, pelvis_z)
    q_pelvis = rot_to_q(pelvis_pitch, pelvis_yaw, pelvis_roll)

    aim_q = rot_to_q(aim_pitch, aim_yaw, 0.0)
    aim_fwd = q_rot(aim_q, (1.0, 0.0, 0.0))
    aim_right = q_rot(aim_q, (0.0, 1.0, 0.0))
    aim_up = q_rot(aim_q, (0.0, 0.0, 1.0))

    solved_head_roll = 0.0
    active_slide_x = 0.0
    active_stock_vert_off = 0.0
    active_stock_lat_off = 0.0
    solved_aim_params = None
    foregrip_on_weapon = w["foregrip"]
    if b_far or b_slide:
        spine_breath = (0.4 if b_moving else 1.2) * breath
        spine_pitch_base = 6.0 if b_crouched else 0.0
        combat_turn = 12.0 if b_sidearm else 22.0
        if b_prone:
            prone_far_yaw = 14.0 if b_sidearm else 28.0
            q_chest = q_norm(q_mul(aim_q, rot_to_q(-12.0 + spine_breath * 0.5, prone_far_yaw, 0.0)))
        elif b_slide:
            q_chest = rot_to_q(14.0 + aim_pitch * 0.35, aim_yaw * 0.55 + combat_turn, 0.0)
        else:
            spine_rot = (spine_pitch_base + aim_pitch * 0.55 + spine_breath, aim_yaw * 0.55 + combat_turn, 0.0)
            q_chest = q_norm(q_mul(q_pelvis, rot_to_q(*spine_rot)))
        q_clav_l = q_chest
        q_clav_r = q_chest
        q_neck1 = q_slerp(q_chest, aim_q, 0.4)
        q_neck2 = q_slerp(q_chest, aim_q, 0.75)
        q_head = aim_q
    else:
        breath_scale = (0.35 if b_moving else 1.0) * (1.0 - 0.85 * aim_smooth)
        spine_breath = breath * 0.8 * breath_scale
        base_cp = -12.0 if b_prone else (-4.0 if b_crouched else -2.0)
        clp = 0.0
        clr = 0.0
        if b_has_stock:
            if aim_smooth > 1e-4:
                if b_prone:
                    sol = solve_prone_long_gun_aim_params(
                        height_scale, prone_pelvis_h, prone_chest_h, prone_elbow_h,
                        sh_r_from_clav, eye_from_head,
                        w["stock"], w["foregrip"], w["sight"],
                        max_foregrip_slide_rear_cm=weapon_max_slide,
                    )
                else:
                    sol = solve_long_gun_aim_params(
                        base_cp, height_scale, sh_r_from_clav, eye_from_head,
                        w["stock"], w["foregrip"], w["sight"],
                        max_foregrip_slide_rear_cm=weapon_max_slide,
                        use_soft_joint_limit_penalty=use_soft_joint_limit_penalty,
                    )
            else:
                sol = {
                    "chest_pitch_deg": base_cp,
                    "chest_yaw_deg": 46.0, "chest_roll_deg": 6.0,
                    "clav_r_yaw_deg": 16.0, "clav_r_pitch_deg": 6.0, "clav_r_roll_deg": -6.0,
                    "neck_pitch_deg": -6.0, "head_roll_deg": 22.0, "clav_l_yaw_deg": 18.0,
                    "clav_l_pitch_deg": 0.0, "clav_l_roll_deg": 0.0,
                    "foregrip_slide_x_cm": 0.0, "stock_vertical_offset_cm": 0.0, "stock_lateral_offset_cm": 0.0,
                }
            solved_aim_params = sol
            active_slide_x = lerp(0.0, clamp(sol["foregrip_slide_x_cm"], -weapon_max_slide, 0.0), aim_smooth)
            if abs(active_slide_x) > 1e-4:
                foregrip_on_weapon = Transform(
                    w["foregrip"].rot,
                    (w["foregrip"].loc[0] + active_slide_x, w["foregrip"].loc[1], w["foregrip"].loc[2]),
                )
            if b_prone:
                cp = lerp(base_cp, sol["chest_pitch_deg"], aim_smooth) + spine_breath
                cy = lerp(28.0, sol["chest_yaw_deg"], aim_smooth)
                cr = lerp(0.0, sol["chest_roll_deg"], aim_smooth)
                cry = lerp(-8.0, sol["clav_r_yaw_deg"], aim_smooth)
                crp = lerp(4.0, sol["clav_r_pitch_deg"], aim_smooth)
                crr = lerp(14.0, sol["clav_r_roll_deg"], aim_smooth)
                cly = lerp(26.0, sol["clav_l_yaw_deg"], aim_smooth)
                clp = lerp(4.0, sol["clav_l_pitch_deg"], aim_smooth)
                clr = lerp(-20.0, sol["clav_l_roll_deg"], aim_smooth)
                np_d = lerp(-14.0, sol["neck_pitch_deg"], aim_smooth)
                np1_d = np_d * 0.65
                hr = lerp(0.0, sol["head_roll_deg"], aim_smooth)
                active_stock_vert_off = lerp(0.0, sol["stock_vertical_offset_cm"], aim_smooth)
                active_stock_lat_off = lerp(0.0, sol["stock_lateral_offset_cm"], aim_smooth)
            else:
                cy = lerp(26.0, sol["chest_yaw_deg"], aim_smooth)
                cp = base_cp + spine_breath
                cr = lerp(0.0, sol["chest_roll_deg"], aim_smooth)
                cry = lerp(0.0, sol["clav_r_yaw_deg"], aim_smooth)
                crp = lerp(0.0, sol["clav_r_pitch_deg"], aim_smooth)
                crr = lerp(0.0, sol["clav_r_roll_deg"], aim_smooth)
                cly = lerp(0.0, sol["clav_l_yaw_deg"], aim_smooth)
                np_d = lerp(0.0, sol["neck_pitch_deg"], aim_smooth)
                np1_d = np_d * 0.5
                hr = lerp(0.0, sol["head_roll_deg"], aim_smooth)
        elif b_prone:
            cy = lerp(14.0, 18.0, aim_smooth)
            cp = lerp(-10.0, -12.0, aim_smooth) + spine_breath
            cr = lerp(0.0, -11.0, aim_smooth)
            cry = lerp(-8.0, -16.0, aim_smooth)
            crp = lerp(4.0, -14.0, aim_smooth)
            crr = lerp(14.0, 22.0, aim_smooth)
            cly = lerp(26.0, 34.0, aim_smooth)
            clp = lerp(4.0, 6.0, aim_smooth)
            clr = lerp(-20.0, -24.0, aim_smooth)
            np1_d = lerp(-12.0, -34.0, aim_smooth)
            np_d = lerp(-16.0, -44.0, aim_smooth)
            hr = 0.0
        else:
            cy = lerp(14.0, 12.0, aim_smooth)
            cp = base_cp + spine_breath
            cr = 0.0
            cry = lerp(0.0, -8.0, aim_smooth)
            crp = 0.0
            crr = 0.0
            cly = lerp(0.0, 8.0, aim_smooth)
            np_d = lerp(0.0, -4.0, aim_smooth)
            np1_d = np_d * 0.5
            hr = 0.0

        solved_head_roll = clamp(hr, -MAX_AIM_HEAD_ROLL_DEG, MAX_AIM_HEAD_ROLL_DEG)
        q_chest = q_norm(q_mul(aim_q, rot_to_q(cp, cy, cr)))
        q_clav_r = q_norm(q_mul(q_chest, rot_to_q(crp, cry, crr)))
        q_clav_l = q_norm(q_mul(q_chest, rot_to_q(clp, cly, clr)))
        q_neck1 = q_norm(q_mul(aim_q, rot_to_q(np1_d, 0.0, solved_head_roll * 0.5)))
        q_neck2 = q_norm(q_mul(aim_q, rot_to_q(np_d, 0.0, solved_head_roll)))
        q_head = q_norm(q_mul(aim_q, rot_to_q(0.0, 0.0, solved_head_roll)))

    # Forward kinematics
    spine_pos = []
    spine_q = []
    cur_p = pelvis_pos
    cur_q = q_pelvis
    for i, off in enumerate(spine_offsets):
        cur_p = v_add(cur_p, q_rot(cur_q, off))
        alpha = PRONE_SPINE_ALPHAS[i] if b_prone else ((i + 1) / 5.0)
        qi = q_slerp(q_pelvis, q_chest, alpha)
        spine_pos.append(cur_p)
        spine_q.append(qi)
        cur_q = qi

    s5_pos = spine_pos[4]
    clav_l_pos = v_add(s5_pos, q_rot(q_chest, rest_clav_l))
    clav_r_pos = v_add(s5_pos, q_rot(q_chest, rest_clav_r))
    sh_l = v_add(clav_l_pos, q_rot(q_clav_l, rest_ua_l))
    sh_r = v_add(clav_r_pos, q_rot(q_clav_r, rest_ua_r))
    sh_r_contact = v_add(clav_r_pos, q_rot(q_clav_r, sh_r_from_clav))

    n1_pos = v_add(s5_pos, q_rot(q_chest, rest_n1))
    n2_pos = v_add(n1_pos, q_rot(q_neck1, rest_n2))
    head_pos = v_add(n2_pos, q_rot(q_neck2, rest_hd))
    eye_cs = v_add(head_pos, q_rot(q_head, eye_from_head))

    # Legs
    move_dir = v_norm((forward_speed, right_speed, 0.0)) if ground_speed > 1e-3 else (1.0, 0.0, 0.0)
    speed_alpha = clamp(ground_speed / 35.0, 0.0, 1.0)
    stance_foot_y = 19.0 if b_crouched else 17.0
    hip_pos, knee_pos, foot_pos = [], [], []
    foot_delta_q = [None, None]
    max_foot_err = 0.0
    for side in (0, 1):
        sign = -1.0 if side == 0 else 1.0
        hp = v_add(pelvis_pos, q_rot(q_pelvis, (0.0, sign * 12.0, 0.0)))
        stance_w = 1.0
        if b_prone:
            yaw_rad = math.radians(pelvis_yaw)
            body_back = (-math.cos(yaw_rad), -math.sin(yaw_rad), 0.0)
            body_side = (-math.sin(yaw_rad), math.cos(yaw_rad), 0.0)
            crawl_phase = math.sin((gait_cycle + side * 0.5) * 2.0 * math.pi) if b_moving else 0.0
            crawl_pull = max(0.0, crawl_phase)
            back_dist = 78.0 - crawl_pull * 16.0
            spread_dist = 26.0 + crawl_pull * 10.0
            p_xy = v_add(v_add(pelvis_pos, v_mul(body_back, back_dist)), v_mul(body_side, sign * spread_dist))
            tgt_ankle = (p_xy[0], p_xy[1], prone_foot_h)
            foot_delta_q[side] = make_prone_foot_delta_quat(sign, pelvis_yaw)
        elif b_slide:
            tgt_ankle = (52.0 if side == 0 else 22.0, sign * 16.0, ANKLE_TO_SOLE_HEIGHT_CM)
        elif b_air:
            tgt_ankle = (18.0 if side == 0 else -16.0, sign * 17.0, max(ANKLE_TO_SOLE_HEIGHT_CM + 18.0, pelvis_pos[2] - 64.0))
            stance_w = 0.0
        else:
            phase = math.fmod(abs(gait_cycle + side * 0.5), 1.0)
            idle_x = 10.0 if side == 0 else -10.0
            if b_moving and speed_alpha > 0.05:
                if phase < 0.5:
                    along = lerp(stride_half, -stride_half, phase * 2.0)
                    lift_z = 0.0
                    stance_w = 1.0
                else:
                    st = (phase - 0.5) * 2.0
                    along = lerp(-stride_half, stride_half, smoothstep(st))
                    lift_z = math.sin(st * math.pi) * (22.0 if b_running else (12.0 if b_crouched else 15.0))
                    stance_w = 0.0
                horiz = v_mul(move_dir, along * speed_alpha)
                tgt_ankle = (lerp(idle_x, horiz[0], speed_alpha), sign * stance_foot_y + horiz[1], ANKLE_TO_SOLE_HEIGHT_CM + lift_z * speed_alpha)
            else:
                tgt_ankle = (idle_x, sign * stance_foot_y, ANKLE_TO_SOLE_HEIGHT_CM)
        if b_prone:
            yaw_rad = math.radians(pelvis_yaw)
            body_side = (-math.sin(yaw_rad), math.cos(yaw_rad), 0.0)
            kp, fp = solve_prone_elbow_on_floor_ik(hp, LEG_UPPER_LENGTH_CM, LEG_LOWER_LENGTH_CM, tgt_ankle, v_mul(body_side, sign), prone_knee_h)
        else:
            knee_hint = v_norm((1.0, sign * 0.18, 0.08))
            kp, fp = solve_analytical_limb_ik(hp, LEG_UPPER_LENGTH_CM, LEG_LOWER_LENGTH_CM, tgt_ankle, knee_hint)
        hip_pos.append(hp)
        knee_pos.append(kp)
        foot_pos.append(fp)
        foot_clear = prone_foot_h if b_prone else ANKLE_TO_SOLE_HEIGHT_CM
        if stance_w > 0.5:
            max_foot_err = max(max_foot_err, abs((fp[2] - foot_clear) - 0.0))

    # Weapon placement
    long_pull = 0.0 if b_sidearm else clamp(foregrip_on_weapon.loc[0] - 30.0, 0.0, 14.0)
    hip_fwd = 30.0 if b_sidearm else (16.5 - long_pull * 0.92)
    hip_right = -7.0 if b_sidearm else (-4.5 - long_pull * 0.15)
    hip_up = -10.0 if b_sidearm else -9.5
    if b_running and aim_smooth < 0.5:
        rw = 1.0 - aim_smooth * 2.0
        hip_fwd -= 2.5 * rw
        hip_up -= 4.0 * rw
    elif b_prone:
        crawl_arm = math.sin(gait_cycle * 2.0 * math.pi) * 2.0 if b_moving else 0.0
        hip_fwd = (18.0 if b_sidearm else (19.0 - long_pull * 0.50)) + crawl_arm
        hip_right = -7.0 if b_sidearm else (-5.0 - long_pull * 0.15)
        hip_up = 1.0 if b_sidearm else 2.0

    breath_wep_z = breath * 0.45 * (1.0 - 0.85 * aim_smooth)
    kick_cm = clamp(recoil_kick, 0.0, 1.0) * 2.8
    hip_grip = v_add(v_add(v_add(sh_r, v_mul(aim_fwd, hip_fwd - kick_cm)), v_mul(aim_right, hip_right)), v_mul(aim_up, hip_up + breath_wep_z))

    aim_grip = hip_grip
    if not b_far and aim_smooth > 1e-4:
        if b_has_stock:
            stock_tgt = v_add(v_add(sh_r_contact, v_mul(aim_right, active_stock_lat_off)), v_mul(aim_up, active_stock_vert_off))
            aim_grip = v_sub(v_sub(stock_tgt, q_rot(aim_q, w["stock"].loc)), v_mul(aim_fwd, kick_cm))
        elif b_prone:
            prone_pistol_relief = 13.0 * height_scale
            prone_pistol_drop = 3.8 * height_scale
            aim_grip = v_sub(
                v_sub(v_add(eye_cs, v_mul(aim_fwd, prone_pistol_relief - kick_cm)), v_mul(aim_up, prone_pistol_drop)),
                q_rot(aim_q, w["sight"]),
            )
        else:
            relief = 40.0 * height_scale
            comfort = arm_total * 0.88
            wep_r_inv = WEAPON_R_LOCAL.inverse()
            palm_l_inv = PALM_L_LOCAL.inverse()
            for _ in range(4):
                cand_grip = v_sub(v_add(eye_cs, v_mul(aim_fwd, relief - kick_cm)), q_rot(aim_q, w["sight"]))
                cand_wep = Transform(aim_q, cand_grip)
                chr_t = wep_r_inv * cand_wep
                chl_t = palm_l_inv * (foregrip_on_weapon * cand_wep)
                max_d = max(v_dist(chr_t.loc, sh_r), v_dist(chl_t.loc, sh_l))
                aim_grip = cand_grip
                if max_d <= comfort:
                    break
                relief = max(18.0 * height_scale, relief - (max_d - comfort) - 0.5)

    desired_grip = v_lerp(hip_grip, aim_grip, aim_smooth)
    wep_pitch, wep_yaw, wep_roll = aim_pitch, aim_yaw, 0.0
    if b_running and not b_sidearm and aim_smooth < 1.0:
        sf = 1.0 - aim_smooth
        wep_yaw -= 18.0 * sf
        wep_pitch -= 10.0 * sf
    desired_wep = Transform(rot_to_q(wep_pitch, wep_yaw, wep_roll), desired_grip)

    desired_hand_r = WEAPON_R_LOCAL.inverse() * desired_wep
    r_hint = v_norm(v_sub(v_sub(v_mul(aim_right, 0.75), v_mul(aim_up, 0.55)), v_mul(aim_fwd, 0.35)))
    prone_target_elbow_z = prone_elbow_h
    if b_prone:
        r_out = v_norm((aim_right[0], aim_right[1], 0.0))
        if v_len(r_out) < 1e-6:
            r_out = (0.0, 1.0, 0.0)
        elbow_r, hand_r_pos = solve_prone_elbow_on_floor_ik(sh_r, arm_upper, arm_lower, desired_hand_r.loc, r_out, prone_target_elbow_z)
    else:
        elbow_r, hand_r_pos = solve_analytical_limb_ik(sh_r, arm_upper, arm_lower, desired_hand_r.loc, r_hint)
    hand_r_cs = Transform(desired_hand_r.rot, hand_r_pos)
    wep_cs = WEAPON_R_LOCAL * hand_r_cs

    raw_hand_l = PALM_L_LOCAL.inverse() * (foregrip_on_weapon * wep_cs)
    left_dist = v_dist(sh_l, raw_hand_l.loc)
    safe_left = arm_total * (1.0 - MIN_LEFT_ARM_RESERVE_FRACTION)
    if left_dist > safe_left:
        pull_in = left_dist - safe_left + 0.5
        pull_dir = v_norm(v_sub(sh_l, raw_hand_l.loc))
        desired_wep = Transform(desired_wep.rot, v_add(desired_grip, v_mul(pull_dir, pull_in)))
        desired_hand_r = WEAPON_R_LOCAL.inverse() * desired_wep
        if b_prone:
            r_out = v_norm((aim_right[0], aim_right[1], 0.0))
            if v_len(r_out) < 1e-6:
                r_out = (0.0, 1.0, 0.0)
            elbow_r, hand_r_pos = solve_prone_elbow_on_floor_ik(sh_r, arm_upper, arm_lower, desired_hand_r.loc, r_out, prone_target_elbow_z)
        else:
            elbow_r, hand_r_pos = solve_analytical_limb_ik(sh_r, arm_upper, arm_lower, desired_hand_r.loc, r_hint)
        hand_r_cs = Transform(desired_hand_r.rot, hand_r_pos)
        wep_cs = WEAPON_R_LOCAL * hand_r_cs
        raw_hand_l = PALM_L_LOCAL.inverse() * (foregrip_on_weapon * wep_cs)

    if b_prone:
        l_out = v_norm((-aim_right[0], -aim_right[1], 0.0))
        if v_len(l_out) < 1e-6:
            l_out = (0.0, -1.0, 0.0)
        elbow_l, hand_l_pos = solve_prone_elbow_on_floor_ik(sh_l, arm_upper, arm_lower, raw_hand_l.loc, l_out, prone_target_elbow_z)
    else:
        if b_sidearm:
            l_hint = v_norm(v_sub(v_sub(v_mul(aim_right, -0.70), v_mul(aim_up, 0.62)), v_mul(aim_fwd, 0.35)))
        else:
            l_hint = v_norm(v_sub(v_sub(v_mul(aim_right, -0.94), v_mul(aim_up, 0.22)), v_mul(aim_fwd, 0.25)))
        elbow_l, hand_l_pos = solve_analytical_limb_ik(sh_l, arm_upper, arm_lower, raw_hand_l.loc, l_hint)
    hand_l_cs = Transform(raw_hand_l.rot, hand_l_pos)
    palm_l_cs = PALM_L_LOCAL * hand_l_cs
    foregrip_cs = foregrip_on_weapon * wep_cs

    # Limb delta quats for Blender export (exact bone-chain deltas from rest pose)
    rest_arm_vec_l = v_sub((-2.0, -40.0, 130.0), (0.0, -22.0, 149.0))
    rest_arm_vec_r = v_sub((-2.0, 40.0, 130.0), (0.0, 22.0, 149.0))
    rest_fore_vec_l = v_sub((2.0, -51.0, 112.0), (-2.0, -40.0, 130.0))
    rest_fore_vec_r = v_sub((2.0, 51.0, 112.0), (-2.0, 40.0, 130.0))
    rest_thigh_vec_l = v_sub((3.0, -17.0, 59.0), (0.0, -12.0, 97.0))
    rest_thigh_vec_r = v_sub((3.0, 17.0, 59.0), (0.0, 12.0, 97.0))
    rest_calf_vec_l = v_sub((0.0, -21.0, 15.0), (3.0, -17.0, 59.0))
    rest_calf_vec_r = v_sub((0.0, 21.0, 15.0), (3.0, 17.0, 59.0))
    q_ua_l = q_between(rest_arm_vec_l, v_sub(elbow_l, sh_l))
    q_ua_r = q_between(rest_arm_vec_r, v_sub(elbow_r, sh_r))
    q_la_l = q_between(rest_fore_vec_l, v_sub(hand_l_pos, elbow_l))
    q_la_r = q_between(rest_fore_vec_r, v_sub(hand_r_pos, elbow_r))
    q_thigh_l = q_between(rest_thigh_vec_l, v_sub(knee_pos[0], hip_pos[0]))
    q_thigh_r = q_between(rest_thigh_vec_r, v_sub(knee_pos[1], hip_pos[1]))
    q_calf_l = q_between(rest_calf_vec_l, v_sub(foot_pos[0], knee_pos[0]))
    q_calf_r = q_between(rest_calf_vec_r, v_sub(foot_pos[1], knee_pos[1]))

    # Measured right-hand fingers (all 15 joints from fingerwinkel-*.json, rest-aligned hand_r UE space)
    fcfg = w["finger"]
    b_firing = (fire_elapsed >= 0.0 and fire_elapsed <= 0.25) or recoil_kick > 0.05
    trig_blend = 1.0 if b_firing else (effective_aim if effective_aim > 0.05 else 0.0)
    fire_pull = clamp(math.sin((fire_elapsed / 0.12) * math.pi) if (0.0 <= fire_elapsed < 0.12) else recoil_kick, 0.0, 1.0) if b_firing else 0.0
    idx_flex = v_add(v_lerp(fcfg["straight_flexion_deg"], fcfg["trigger_flexion_deg"], trig_blend), v_mul(fcfg["fire_pull_delta_deg"], fire_pull))
    idx_spread = lerp(fcfg["straight_spread_deg"], fcfg["trigger_spread_deg"], trig_blend)
    finger_delta_rest_hand = build_right_hand_finger_quats(fcfg, trig_blend, fire_pull)

    # Measurements
    stock_cs = wep_cs.transform_pos(w["stock"].loc) if b_has_stock else wep_cs.loc
    sight_cs = wep_cs.transform_pos(w["sight"])
    wep_fwd = q_rot(wep_cs.rot, (1.0, 0.0, 0.0))
    wep_right = q_rot(wep_cs.rot, (0.0, 1.0, 0.0))
    wep_up = q_rot(wep_cs.rot, (0.0, 0.0, 1.0))
    eye_rel = v_sub(eye_cs, sight_cs)
    eye_x = v_dot(eye_rel, wep_fwd)
    eye_lat = v_dot(eye_rel, wep_right)
    eye_vert = v_dot(eye_rel, wep_up)
    stock_err = v_dist(stock_cs, sh_r_contact) if b_has_stock else 0.0
    r_err = v_dist(wep_cs.loc, desired_wep.loc)
    l_err = v_dist(palm_l_cs.loc, foregrip_cs.loc)
    l_reach = v_dist(sh_l, hand_l_pos)
    r_reach = v_dist(sh_r, hand_r_pos)
    l_res = (1.0 - l_reach / arm_total) * 100.0
    r_res = (1.0 - r_reach / arm_total) * 100.0

    head_vs_chest = q_to_rot(q_norm(q_mul(q_conj(q_chest), q_head)))
    neck_head_yaw = abs(normalize_axis(head_vs_chest[1]))
    head_fwd = q_rot(q_head, (1.0, 0.0, 0.0))
    gaze_err = math.degrees(math.acos(clamp(v_dot(head_fwd, aim_fwd), -1.0, 1.0)))

    def r3(v):
        return [round(float(v[0]), 4), round(float(v[1]), 4), round(float(v[2]), 4)]

    def r4(q):
        return [round(float(q[0]), 6), round(float(q[1]), 6), round(float(q[2]), 6), round(float(q[3]), 6)]

    bones_out = {
        "pelvis": {"position_cm": r3(pelvis_pos), "delta_rotation_xyzw": r4(q_pelvis)},
        "spine_01": {"position_cm": r3(spine_pos[0]), "delta_rotation_xyzw": r4(spine_q[0])},
        "spine_02": {"position_cm": r3(spine_pos[1]), "delta_rotation_xyzw": r4(spine_q[1])},
        "spine_03": {"position_cm": r3(spine_pos[2]), "delta_rotation_xyzw": r4(spine_q[2])},
        "spine_04": {"position_cm": r3(spine_pos[3]), "delta_rotation_xyzw": r4(spine_q[3])},
        "spine_05": {"position_cm": r3(spine_pos[4]), "delta_rotation_xyzw": r4(spine_q[4])},
        "clavicle_l": {"position_cm": r3(clav_l_pos), "delta_rotation_xyzw": r4(q_clav_l)},
        "clavicle_r": {"position_cm": r3(clav_r_pos), "delta_rotation_xyzw": r4(q_clav_r)},
        "neck_01": {"position_cm": r3(n1_pos), "delta_rotation_xyzw": r4(q_neck1)},
        "neck_02": {"position_cm": r3(n2_pos), "delta_rotation_xyzw": r4(q_neck2)},
        "head": {"position_cm": r3(head_pos), "delta_rotation_xyzw": r4(q_head)},
        "thigh_l": {"position_cm": r3(hip_pos[0]), "delta_rotation_xyzw": r4(q_thigh_l)},
        "calf_l": {"position_cm": r3(knee_pos[0]), "delta_rotation_xyzw": r4(q_calf_l)},
        "foot_l": (
            {"position_cm": r3(foot_pos[0]), "delta_rotation_xyzw": r4(foot_delta_q[0])}
            if foot_delta_q[0] is not None
            else {"position_cm": r3(foot_pos[0])}
        ),
        "thigh_r": {"position_cm": r3(hip_pos[1]), "delta_rotation_xyzw": r4(q_thigh_r)},
        "calf_r": {"position_cm": r3(knee_pos[1]), "delta_rotation_xyzw": r4(q_calf_r)},
        "foot_r": (
            {"position_cm": r3(foot_pos[1]), "delta_rotation_xyzw": r4(foot_delta_q[1])}
            if foot_delta_q[1] is not None
            else {"position_cm": r3(foot_pos[1])}
        ),
        "upperarm_l": {"position_cm": r3(sh_l), "delta_rotation_xyzw": r4(q_ua_l)},
        "lowerarm_l": {"position_cm": r3(elbow_l), "delta_rotation_xyzw": r4(q_la_l)},
        "hand_l": {"position_cm": r3(hand_l_pos), "delta_rotation_xyzw": r4(hand_l_cs.rot)},
        "upperarm_r": {"position_cm": r3(sh_r), "delta_rotation_xyzw": r4(q_ua_r)},
        "lowerarm_r": {"position_cm": r3(elbow_r), "delta_rotation_xyzw": r4(q_la_r)},
        "hand_r": {"position_cm": r3(hand_r_pos), "delta_rotation_xyzw": r4(hand_r_cs.rot)},
    }
    # Export all 15 right-hand finger bones with exact rest-aligned hand_r delta_rest_hand_ue_xyzw
    # AND component-space cumulative delta_rotation_xyzw (HandDeltaCS * Q_cum(B) * HandDeltaCS^-1).
    hand_r_inv = q_conj(hand_r_cs.rot)
    for finger_prefix in ("thumb", "index", "middle", "ring", "pinky"):
        q_cum = (0.0, 0.0, 0.0, 1.0)
        for seg in ("01", "02", "03"):
            bname = f"{finger_prefix}_{seg}_r"
            q_delta = finger_delta_rest_hand[bname]
            q_cum = q_norm(q_mul(q_cum, q_delta))
            q_cs = q_norm(q_mul(q_mul(hand_r_cs.rot, q_cum), hand_r_inv))
            bones_out[bname] = {
                "delta_rest_hand_ue_xyzw": r4(q_delta),
                "delta_rotation_xyzw": r4(q_cs),
            }

    return {
        "weapon_id": weapon_id,
        "weapon_label": w["label"],
        "state": state,
        "aim_pitch_deg": aim_pitch,
        "aim_yaw_deg": aim_yaw,
        "aim_blend": effective_aim,
        "max_foregrip_slide_rear_cm": weapon_max_slide,
        "use_soft_joint_limit_penalty": use_soft_joint_limit_penalty,
        "body_metrics": {
            "name": bm["name"],
            "height_cm": bm["height_cm"],
            "shoulder_r_ref_cm": r3(bm["shoulder_r_ref_cm"]),
            "eye_ref_cm": r3(bm["eye_ref_cm"]),
            "prone_pelvis_height_cm": round(prone_pelvis_h, 4),
            "prone_chest_height_cm": round(prone_chest_h, 4),
            "prone_knee_height_cm": round(prone_knee_h, 4),
            "prone_foot_height_cm": round(prone_foot_h, 4),
            "prone_elbow_height_cm": round(prone_elbow_h, 4),
        },
        "bones": bones_out,
        "points_cs": {
            "weapon_origin_cm": r3(wep_cs.loc),
            "weapon_rotation_xyzw": r4(wep_cs.rot),
            "shoulder_r_contact_cm": r3(sh_r_contact),
            "weapon_stock_cm": r3(stock_cs),
            "weapon_sight_cm": r3(sight_cs),
            "eye_cm": r3(eye_cs),
            "foregrip_l_cm": r3(foregrip_cs.loc),
            "palm_l_cm": r3(palm_l_cs.loc),
        },
        "metrics": {
            "eye_to_sight_lateral_cm": round(eye_lat, 4),
            "eye_to_sight_vertical_cm": round(eye_vert, 4),
            "eye_to_sight_along_x_cm": round(eye_x, 4),
            "eye_target_reached_1_5cm": abs(eye_lat) <= AIM_EYE_TOLERANCE_CM and abs(eye_vert) <= AIM_EYE_TOLERANCE_CM,
            "eye_target_reached_surface_4cm_1_5cm": abs(eye_lat) <= AIM_EYE_SURFACE_LATERAL_TOLERANCE_CM and abs(eye_vert) <= AIM_EYE_TOLERANCE_CM,
            "active_foregrip_slide_x_cm": round(active_slide_x, 4),
            "stock_to_shoulder_r_cm": round(stock_err, 4),
            "right_hand_to_grip_cm": round(r_err, 4),
            "left_palm_to_foregrip_cm": round(l_err, 4),
            "left_arm_reach_cm": round(l_reach, 4),
            "left_arm_reserve_pct": round(l_res, 3),
            "right_arm_reach_cm": round(r_reach, 4),
            "right_arm_reserve_pct": round(r_res, 3),
            "head_roll_deg": round(solved_head_roll, 4),
            "neck_head_yaw_vs_torso_deg": round(neck_head_yaw, 4),
            "gaze_error_deg": round(gaze_err, 4),
            "max_stance_foot_ground_error_cm": round(max_foot_err, 4),
            "trigger_finger_blend": round(trig_blend, 4),
            "index_r_flexion_deg": r3(idx_flex),
            "index_r_spread_deg": round(idx_spread, 4),
        },
        "solved_aim_params": (
            {k: round(float(v), 4) for k, v in solved_aim_params.items()}
            if solved_aim_params is not None
            else None
        ),
    }


def build_reference_document():
    cases = {}
    # 1. Core 4 weapons x 3 stances at approved Shoulder_R = (12, 6, 162) cm with real slide caps & measured fingers
    for wid in ("assault_rifle", "schrotflinte", "patience", "service_pistol"):
        for st in ("Idle", "CrouchIdle", "Prone"):
            key = f"{wid}_{st.lower()}_aim_p0_y0"
            cases[key] = solve_procedural_pose(weapon_id=wid, state=st, aim_pitch_deg=0.0, aim_yaw_deg=0.0, aim_blend=1.0)

    # 2. Extreme look angles for assault_rifle (standing)
    for p, y in ((60.0, 0.0), (-60.0, 0.0), (0.0, 55.0), (0.0, -55.0)):
        key = f"assault_rifle_idle_aim_p{int(p)}_y{int(y)}"
        cases[key] = solve_procedural_pose(weapon_id="assault_rifle", state="Idle", aim_pitch_deg=p, aim_yaw_deg=y, aim_blend=1.0)

    # 3. Hip (ready_finger_off) for all 4 weapons + mid-blend transition for assault_rifle
    for wid in ("assault_rifle", "schrotflinte", "patience", "service_pistol"):
        cases[f"{wid}_idle_hip_p0_y0"] = solve_procedural_pose(weapon_id=wid, state="Idle", aim_pitch_deg=0.0, aim_yaw_deg=0.0, aim_blend=0.0)
    cases["assault_rifle_idle_blend50_p0_y0"] = solve_procedural_pose(weapon_id="assault_rifle", state="Idle", aim_pitch_deg=0.0, aim_yaw_deg=0.0, aim_blend=0.5)

    # 3b. Round 6 Prone hip, crawl, and distant DetailTier::Far cases for Blender verification
    for wid in ("assault_rifle", "service_pistol"):
        cases[f"{wid}_prone_hip_p0_y0"] = solve_procedural_pose(weapon_id=wid, state="Prone", aim_pitch_deg=0.0, aim_yaw_deg=0.0, aim_blend=0.0)
        cases[f"{wid}_prone_crawl_p0_y0"] = solve_procedural_pose(
            weapon_id=wid, state="Prone", aim_pitch_deg=0.0, aim_yaw_deg=0.0, aim_blend=0.0,
            forward_speed=120.0, gait_cycle=0.25,
        )
        cases[f"{wid}_prone_far_p0_y0"] = solve_procedural_pose(
            weapon_id=wid, state="Prone", aim_pitch_deg=0.0, aim_yaw_deg=0.0, aim_blend=1.0,
            detail_tier="Far",
        )

    # 4. Raw A/B comparison (without soft joint-limit barrier) at approved (12, 6, 162) cm for Blender comparison
    for wid in ("assault_rifle", "schrotflinte", "patience"):
        cases[f"{wid}_idle_aim_p0_y0_raw"] = solve_procedural_pose(
            weapon_id=wid, state="Idle", aim_pitch_deg=0.0, aim_yaw_deg=0.0, aim_blend=1.0,
            use_soft_joint_limit_penalty=False,
        )

    return {
        "schema": "outpost.aim_pose.v1",
        "coordinate_system": "UE_cm_+X_fwd_+Y_right_+Z_up",
        "blender_conversion": {
            "position_cm": "[x, -y, z]",
            "delta_rotation_wxyz": "[w, -x, y, -z]",
            "note": "Apply bone delta from rest pose: bone.matrix = Translation(pos_b) @ delta_rot_b @ Translation(-rest_pos_b) @ bone.bone.matrix_local. Right-hand fingers also include delta_rest_hand_ue_xyzw matching fingerwinkel-*.json.",
        },
        "source_mirror": "game/Source/Outpost/OutpostCharacterAnim.cpp::OutpostCharacterAnimRules::SolveProceduralPose",
        "default_body_metrics": {
            "name": DEFAULT_BODY_METRICS["name"],
            "height_cm": DEFAULT_BODY_METRICS["height_cm"],
            "shoulder_r_ref_cm": list(DEFAULT_BODY_METRICS["shoulder_r_ref_cm"]),
            "eye_ref_cm": list(DEFAULT_BODY_METRICS["eye_ref_cm"]),
            "prone_pelvis_height_cm": DEFAULT_BODY_METRICS["prone_pelvis_height_cm"],
            "prone_chest_height_cm": DEFAULT_BODY_METRICS["prone_chest_height_cm"],
            "prone_knee_height_cm": DEFAULT_BODY_METRICS["prone_knee_height_cm"],
            "prone_foot_height_cm": DEFAULT_BODY_METRICS["prone_foot_height_cm"],
            "prone_elbow_height_cm": DEFAULT_BODY_METRICS["prone_elbow_height_cm"],
        },
        "limits": {
            "eye_tolerance_cm": AIM_EYE_TOLERANCE_CM,
            "eye_surface_lateral_tolerance_cm": AIM_EYE_SURFACE_LATERAL_TOLERANCE_CM,
            "max_foregrip_slide_rear_cm_by_weapon": {
                wid: WEAPONS[wid]["max_foregrip_slide_rear_cm"] for wid in WEAPONS
            },
            "max_head_roll_deg": MAX_AIM_HEAD_ROLL_DEG,
            "max_neck_head_yaw_vs_torso_deg": MAX_AIM_NECK_HEAD_YAW_DEG,
            "min_left_arm_reserve_pct": MIN_LEFT_ARM_RESERVE_FRACTION * 100.0,
        },
        "cases": cases,
    }


def run_self_check():
    # 0. Verify weapons.json sync (real Round 5 slide caps: Rifle 6.0, Shotgun 6.0, Patience 2.5, Pistol 0.0)
    assert abs(WEAPONS["assault_rifle"]["max_foregrip_slide_rear_cm"] - 6.0) < 1e-4
    assert abs(WEAPONS["schrotflinte"]["max_foregrip_slide_rear_cm"] - 6.0) < 1e-4
    assert abs(WEAPONS["patience"]["max_foregrip_slide_rear_cm"] - 2.5) < 1e-4
    assert abs(WEAPONS["service_pistol"]["max_foregrip_slide_rear_cm"] - 0.0) < 1e-4

    # 1. Verify full 420-case aiming sweep at approved (12, 6, 162) cm (4 weapons x 3 stances x 7 pitches x 5 yaws)
    for wid in ("assault_rifle", "schrotflinte", "patience", "service_pistol"):
        max_slide = WEAPONS[wid]["max_foregrip_slide_rear_cm"]
        for st in ("Idle", "CrouchIdle", "Prone"):
            is_prone = st == "Prone"
            vert_tol = PRONE_AIM_VERTICAL_TOLERANCE_CM if is_prone else AIM_EYE_TOLERANCE_CM
            stock_tol = PRONE_STOCK_VERTICAL_TOLERANCE_CM if is_prone else 0.05
            for p in (-60.0, -45.0, -30.0, 0.0, 30.0, 45.0, 60.0):
                for y in (-55.0, -30.0, 0.0, 30.0, 55.0):
                    r = solve_procedural_pose(weapon_id=wid, state=st, aim_pitch_deg=p, aim_yaw_deg=y, aim_blend=1.0)
                    m = r["metrics"]
                    assert m["stock_to_shoulder_r_cm"] <= stock_tol, (wid, st, p, y, m)
                    assert m["right_hand_to_grip_cm"] < 0.05, (wid, st, p, y, m)
                    assert m["left_palm_to_foregrip_cm"] < 0.05, (wid, st, p, y, m)
                    assert m["left_arm_reserve_pct"] >= 4.0, (wid, st, p, y, m)
                    assert abs(m["head_roll_deg"]) <= 25.01, (wid, st, p, y, m)
                    assert m["neck_head_yaw_vs_torso_deg"] <= 50.01, (wid, st, p, y, m)
                    assert m["gaze_error_deg"] < 0.1, (wid, st, p, y, m)
                    assert abs(m["eye_to_sight_vertical_cm"]) <= vert_tol, (wid, st, p, y, m)
                    assert m["max_stance_foot_ground_error_cm"] <= 2.0, (wid, st, p, y, m)
                    assert -max_slide - 0.001 <= m["active_foregrip_slide_x_cm"] <= 0.001, (wid, st, p, y, m)
                    if wid == "service_pistol":
                        assert abs(m["eye_to_sight_lateral_cm"]) <= AIM_EYE_TOLERANCE_CM, (wid, st, p, y, m)
                        if not is_prone:
                            assert m["eye_target_reached_1_5cm"], (wid, st, p, y, m)
                    else:
                        assert abs(m["eye_to_sight_lateral_cm"]) <= AIM_EYE_SURFACE_LATERAL_TOLERANCE_CM, (wid, st, p, y, m)
                        if not is_prone:
                            assert m["eye_target_reached_surface_4cm_1_5cm"], (wid, st, p, y, m)
                    if is_prone and p == 0.0:
                        b = r["bones"]
                        assert 16.5 <= b["pelvis"]["position_cm"][2] <= 18.5, (wid, b["pelvis"])
                        assert b["spine_05"]["position_cm"][2] <= 24.5, (wid, b["spine_05"])
                        assert 8.0 <= b["lowerarm_l"]["position_cm"][2] <= 12.0, (wid, b["lowerarm_l"])
                        assert 8.0 <= b["lowerarm_r"]["position_cm"][2] <= 10.0, (wid, b["lowerarm_r"])
                        assert 13.0 <= b["calf_l"]["position_cm"][2] <= 15.0, (wid, b["calf_l"])
                        assert 13.0 <= b["calf_r"]["position_cm"][2] <= 15.0, (wid, b["calf_r"])
                        assert 10.0 <= b["foot_l"]["position_cm"][2] <= 11.5, (wid, b["foot_l"])
                        assert "delta_rotation_xyzw" in b["foot_l"] and "delta_rotation_xyzw" in b["foot_r"]

    # 1b. Verify Prone hip, crawl, and DetailTier::Far ground contact (all 4 weapons, both elbows at 8.5 cm)
    for wid in ("assault_rifle", "schrotflinte", "patience", "service_pistol"):
        for mode_label, kw in (
            ("prone_hip", dict(aim_blend=0.0)),
            ("prone_crawl", dict(aim_blend=0.0, forward_speed=120.0, gait_cycle=0.25)),
            ("prone_far", dict(aim_blend=1.0, detail_tier="Far")),
        ):
            r = solve_procedural_pose(weapon_id=wid, state="Prone", **kw)
            b = r["bones"]
            m = r["metrics"]
            assert m["right_hand_to_grip_cm"] < 0.05, (wid, mode_label, m)
            assert m["left_palm_to_foregrip_cm"] < 0.05, (wid, mode_label, m)
            assert 16.5 <= b["pelvis"]["position_cm"][2] <= 18.5, (wid, mode_label, b["pelvis"])
            assert b["spine_05"]["position_cm"][2] <= 24.5, (wid, mode_label, b["spine_05"])
            elb_max = 11.0 if mode_label == "prone_far" else 9.0
            assert 8.0 <= b["lowerarm_l"]["position_cm"][2] <= elb_max, (wid, mode_label, b["lowerarm_l"])
            assert 8.0 <= b["lowerarm_r"]["position_cm"][2] <= elb_max, (wid, mode_label, b["lowerarm_r"])
            assert 13.0 <= b["calf_l"]["position_cm"][2] <= 15.0, (wid, mode_label, b["calf_l"])
            assert 10.0 <= b["foot_l"]["position_cm"][2] <= 11.5, (wid, mode_label, b["foot_l"])
            assert "delta_rotation_xyzw" in b["foot_l"] and "delta_rotation_xyzw" in b["foot_r"]

    # 2. Verify all legacy armed stances (hip, walk, run, slide, jump) keep hands < 2 cm
    for wid in ("assault_rifle", "patience", "service_pistol"):
        for st, fwd, right, aim in (
            ("Idle", 0.0, 0.0, 0.0),
            ("Walk", 250.0, 0.0, 0.0),
            ("Run", 560.0, 0.0, 0.0),
            ("CrouchWalk", 160.0, 40.0, 1.0),
            ("Slide", 480.0, 0.0, 0.0),
            ("Jump", 200.0, 0.0, 1.0),
        ):
            r = solve_procedural_pose(weapon_id=wid, state=st, forward_speed=fwd, right_speed=right, aim_blend=aim, gait_cycle=0.25)
            m = r["metrics"]
            assert m["right_hand_to_grip_cm"] < 2.0, (wid, st, m)
            assert m["left_palm_to_foregrip_cm"] < 2.0, (wid, st, m)
            assert m["left_arm_reserve_pct"] >= 3.9, (wid, st, m)

    # 3. Verify smooth Hip <-> Aim transition (no jump between 5% blend increments)
    prev = None
    for step in range(21):
        b = step / 20.0
        cur = solve_procedural_pose(weapon_id="assault_rifle", state="Idle", aim_blend=b)
        if prev is not None:
            dw = v_dist(cur["points_cs"]["weapon_origin_cm"], prev["points_cs"]["weapon_origin_cm"])
            de = v_dist(cur["points_cs"]["eye_cm"], prev["points_cs"]["eye_cm"])
            assert dw < 4.5, f"Weapon jump {dw} cm at blend={b}"
            assert de < 2.5, f"Eye jump {de} cm at blend={b}"
        prev = cur

    # 4. Verify pitch continuity across -60..+60 deg at approved (12, 6, 162) cm for all 3 long guns
    for wid in ("assault_rifle", "schrotflinte", "patience"):
        prev_params = None
        for p in range(-60, 65, 5):
            r = solve_procedural_pose(weapon_id=wid, state="Idle", aim_pitch_deg=float(p), aim_yaw_deg=0.0, aim_blend=1.0)
            if prev_params is not None:
                for k, val in r["solved_aim_params"].items():
                    assert abs(val - prev_params[k]) < 0.05, f"Pitch jump in {k} for {wid} at pitch={p}"
            prev_params = r["solved_aim_params"]

    print("SELF-CHECK OK: 420 aim sweep at (12/6/162) + 18 legacy + 21 blend + Round 5 slide-cap & pitch-continuity checks passed.")


def run_sensitivity_table(x_step=1, use_soft_joint_limit_penalty=True):
    """Computes Round 4 surface Shoulder_R points (X=12..20, Y=6..20, Z=155..168 cm) achieving <= 4 cm lat & <= 1.5 cm vert."""
    weapons = ("assault_rifle", "schrotflinte", "patience")
    records = {wid: [] for wid in weapons}
    by_point = {}
    mode_lbl = "mit weicher Anschlag-Strafe" if use_soft_joint_limit_penalty else "ohne Anschlag-Strafe (Rohsuche)"
    print(f"Modus: {mode_lbl} (Schrotflinte max 6 cm, Sturmgewehr/Patience max 10 cm)")
    print("X  | Sturmgewehr             | Schrotflinte (6 cm)     | Patience                | Alle 3 gemeinsam")
    print("---+-------------------------+-------------------------+-------------------------+-------------------------")
    for x in range(12, 21, x_step):
        sets = {}
        for wid in weapons:
            valid = set()
            for y in range(6, 21):
                for z in range(155, 169):
                    bm = {
                        "name": "sensitivity_probe",
                        "height_cm": 190.0,
                        "shoulder_r_ref_cm": (float(x), float(y), float(z)),
                        "eye_ref_cm": DEFAULT_BODY_METRICS["eye_ref_cm"],
                    }
                    r = solve_procedural_pose(
                        weapon_id=wid, state="Idle", aim_pitch_deg=0.0, aim_yaw_deg=0.0, aim_blend=1.0,
                        body_metrics=bm, use_soft_joint_limit_penalty=use_soft_joint_limit_penalty,
                    )
                    m = r["metrics"]
                    if (
                        abs(m["eye_to_sight_lateral_cm"]) <= AIM_EYE_SURFACE_LATERAL_TOLERANCE_CM
                        and abs(m["eye_to_sight_vertical_cm"]) <= AIM_EYE_TOLERANCE_CM
                        and m["stock_to_shoulder_r_cm"] < 0.05
                        and m["right_hand_to_grip_cm"] < 0.05
                        and m["left_palm_to_foregrip_cm"] < 0.05
                        and m["left_arm_reserve_pct"] >= 4.0
                        and m["right_arm_reserve_pct"] >= 4.0
                        and m["eye_to_sight_along_x_cm"] < 0.0
                    ):
                        valid.add((y, z))
                        rec = {
                            "pt": (x, y, z),
                            "score": math.hypot(m["eye_to_sight_lateral_cm"], m["eye_to_sight_vertical_cm"]),
                            "metrics": m,
                            "params": r["solved_aim_params"],
                        }
                        records[wid].append(rec)
                        by_point.setdefault((x, y, z), {})[wid] = rec
            sets[wid] = valid
        shared = sets["assault_rifle"] & sets["schrotflinte"] & sets["patience"]

        def fmt(s):
            if not s:
                return "--"
            ys = sorted({p[0] for p in s})
            zs = sorted({p[1] for p in s})
            return f"Y={ys[0]}..{ys[-1]}, Z={zs[0]}..{zs[-1]} ({len(s)})"

        print(f"{x:2d} | {fmt(sets['assault_rifle']):23s} | {fmt(sets['schrotflinte']):23s} | {fmt(sets['patience']):23s} | {fmt(shared)}")

    def fmt_params(p):
        return (
            f"cy={p['chest_yaw_deg']:.1f}, cr={p['chest_roll_deg']:+.1f}, "
            f"clavR=({p['clav_r_pitch_deg']:.1f},{p['clav_r_yaw_deg']:+.1f},{p['clav_r_roll_deg']:+.1f}), "
            f"np={p['neck_pitch_deg']:+.1f}, hr={p['head_roll_deg']:.1f}, "
            f"cly={p['clav_l_yaw_deg']:.1f}, slide={p['foregrip_slide_x_cm']:+.1f}"
        )

    for wid in weapons:
        print(f"\nTop 3 {wid}:")
        for rec in sorted(records[wid], key=lambda item: item["score"])[:3]:
            m = rec["metrics"]
            print(
                f"  {rec['pt']}: lat={m['eye_to_sight_lateral_cm']:+.2f}, vert={m['eye_to_sight_vertical_cm']:+.2f}, "
                f"Lres={m['left_arm_reserve_pct']:.1f}%, Rres={m['right_arm_reserve_pct']:.1f}% | {fmt_params(rec['params'])}"
            )

    shared_pts = [pt for pt, d in by_point.items() if len(d) == 3]
    if shared_pts:
        def shared_key(pt):
            d = by_point[pt]
            return (
                max(abs(d[w]["metrics"]["eye_to_sight_lateral_cm"]) for w in weapons)
                + 2.0 * max(abs(d[w]["metrics"]["eye_to_sight_vertical_cm"]) for w in weapons)
            )

        for label, filt in (
            ("Best shared (all X=12..20)", lambda p: True),
            ("Best shared (X>=14)", lambda p: p[0] >= 14),
            ("Best shared (X>=14, Y>=8)", lambda p: p[0] >= 14 and p[1] >= 8),
        ):
            cand = [p for p in shared_pts if filt(p)]
            if not cand:
                continue
            best = min(cand, key=shared_key)
            print(f"\n{label}: {best}")
            for wid in weapons:
                rec = by_point[best][wid]
                m = rec["metrics"]
                print(
                    f"  {wid:13s}: lat={m['eye_to_sight_lateral_cm']:+.2f}, vert={m['eye_to_sight_vertical_cm']:+.2f}, "
                    f"Lres={m['left_arm_reserve_pct']:.1f}%, Rres={m['right_arm_reserve_pct']:.1f}% | {fmt_params(rec['params'])}"
                )


def main():
    parser = argparse.ArgumentParser(description="Export OutpostCharacterAnim aiming poses to JSON for Blender verification.")
    parser.add_argument(
        "--out",
        default="_bmad-output/technik/zielhaltung-referenz.json",
        help="Output JSON path (default: _bmad-output/technik/zielhaltung-referenz.json)",
    )
    parser.add_argument("--check", action="store_true", help="Run full 420-case + legacy + transition + surface self-check")
    parser.add_argument("--sensitivity", action="store_true", help="Print Round 4 surface Shoulder_R sensitivity table (X=12..20, Y=6..20, Z=155..168)")
    parser.add_argument("--raw", action="store_true", help="Disable soft joint-limit penalty in --sensitivity (compare raw vs natural)")
    parser.add_argument("--x-step", type=int, default=1, help="X step in cm for --sensitivity (default: 1)")
    args = parser.parse_args()

    if args.check:
        run_self_check()
    if args.sensitivity:
        run_sensitivity_table(x_step=max(1, args.x_step), use_soft_joint_limit_penalty=not args.raw)
        return

    doc = build_reference_document()
    out_path = Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {len(doc['cases'])} reference poses to {out_path}")


if __name__ == "__main__":
    main()
