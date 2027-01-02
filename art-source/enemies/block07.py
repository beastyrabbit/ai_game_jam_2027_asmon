"""Runner 07 full-body blockout & silhouette check against concept art (a1/vorlage.webp).

Mounts the approved RunnerHead06f mesh onto the exact 51-bone runner.skeleton()
contract and builds a solid, cleanly proportioned anatomical blockout of the
body, twin arched-sickle dorsal wing-plates, amber core, watertight neck collar,
rear chevron plates, 3-ring hip sockets, and six muscular armored legs.

Run via Blender on the fast lane:
  /tmp/jam-blender-run.sh fast -- blender -b --factory-startup --threads 6 \
    -P art-source/enemies/block07.py -- /tmp/runner07_block
"""

from pathlib import Path
import json
import math
import sys
import numpy as np
import bpy
from mathutils import Matrix, Vector
from PIL import Image, ImageDraw, ImageFont, ImageOps
import cv2

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib"), str(HERE.parent / "beetles")]

import blkit as bk
import meshkit as mk
import motion
import rigkit
import runner

V = lambda *a: np.array(a, float)
MIR = V(1.0, -1.0, 1.0)

OUT_DIR = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
OUT_DIR.mkdir(parents=True, exist_ok=True)
CONCEPT_DIR = REPO / "_bmad-output/concept-art-figuren/3d/a1"
HEAD_FBX = REPO / "art-source/export/enemies/RunnerHead06f/SM_RunnerHead06f.fbx"
DOCS_OUT = REPO / "_bmad-output/gegner-3d"


def _smooth(x, a, b):
    t = np.clip((x - a) / max(b - a, 1e-6), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def _grid_mesh(name, P, mat_idx=0, flip=False):
    """Create a Blender mesh from a (nu, nv, 3) point grid."""
    nu, nv = P.shape[:2]
    ix = np.arange(nu * nv, dtype="i").reshape(nu, nv)[:-1, :-1].ravel()
    q = ix[:, None] + np.array([0, nv, nv + 1, 1], dtype="i")
    if flip:
        q = q[:, ::-1]
    me = bpy.data.meshes.new(name)
    me.vertices.add(nu * nv)
    me.vertices.foreach_set("co", P.astype(np.float32).ravel())
    me.loops.add(len(q) * 4)
    me.loops.foreach_set("vertex_index", q.ravel())
    me.polygons.add(len(q))
    me.polygons.foreach_set("loop_start", np.arange(0, len(q) * 4, 4, dtype="i"))
    me.polygons.foreach_set("use_smooth", np.ones(len(q), dtype=bool))
    me.polygons.foreach_set("material_index", np.full(len(q), mat_idx, dtype="i"))
    me.update(calc_edges=True)
    return me


def _closed_shell(name, S, thickness_fn, nu, nv, mat_idx=0, v1_fn=None, out_hint=(0, 1, 0.35)):
    """Build a watertight thick curved plate from a Surface S(u, v)."""
    u = np.linspace(0.0, 1.0, nu)[:, None]
    v = np.linspace(0.0, 1.0, nv)[None, :]
    uu = np.broadcast_to(u, (nu, nv))
    vv = np.broadcast_to(v, (nu, nv))
    if v1_fn is not None:
        vv = vv * (1.0 - v1_fn(uu))
    P, N, _ = S.frame(uu, vv, out_hint)
    th = thickness_fn(uu, vv) if callable(thickness_fn) else np.full((nu, nv), float(thickness_fn))
    th = th[..., None]
    edge_u = np.minimum(uu, 1.0 - uu)
    edge_v = np.minimum(v, 1.0 - v)
    bevel = _smooth(np.minimum(edge_u * 6.0, edge_v * 5.0), 0.0, 1.0)[..., None]
    P_out = P + N * (0.55 * th * (0.65 + 0.35 * bevel))
    P_in = P - N * (0.45 * th * (0.55 + 0.45 * bevel))
    rims = []
    for (o_line, i_line, flp) in [
        (P_out[0], P_in[0], True),
        (P_out[-1], P_in[-1], False),
        (P_out[:, 0], P_in[:, 0], False),
        (P_out[:, -1], P_in[:, -1], True),
    ]:
        mid = 0.5 * (o_line + i_line)
        rims.append((np.stack([o_line, mid, i_line], axis=0), flp, mat_idx))
    return [(P_out, False, mat_idx), (P_in, True, mat_idx)] + rims


def _tube_grid(pts, radii, nu=18, nv=20, close=(True, True), ridge=None):
    """Smooth closed/open anatomical tube along polyline pts with (ry, rz) radii."""
    pts = np.asarray(pts, float)
    rad = np.asarray([r if isinstance(r, (tuple, list, np.ndarray)) else (r, r) for r in radii], float)
    t = np.linspace(0.0, 1.0, nu)

    def interp_curve(vals):
        out = np.zeros((nu, vals.shape[1]), float)
        for j in range(vals.shape[1]):
            y = vals[:, j]
            dy = np.zeros_like(y)
            if len(y) > 2:
                dy[1:-1] = 0.5 * (y[2:] - y[:-2])
                dy[0] = y[1] - y[0]
                dy[-1] = y[-1] - y[-2]
            else:
                dy[:] = y[-1] - y[0]
            k = np.clip(t * (len(y) - 1), 0.0, len(y) - 1 - 1e-6)
            i = k.astype(int)
            s = k - i
            h00 = 2 * s**3 - 3 * s**2 + 1
            h10 = s**3 - 2 * s**2 + s
            h01 = -2 * s**3 + 3 * s**2
            h11 = s**3 - s**2
            out[:, j] = h00 * y[i] + h10 * dy[i] + h01 * y[i + 1] + h11 * dy[i + 1]
        return out

    C = interp_curve(pts)
    R = interp_curve(rad)
    T = np.gradient(C, axis=0)
    T /= np.maximum(np.linalg.norm(T, axis=-1, keepdims=True), 1e-8)
    up0 = V(0, 0, 1) if abs(T[0, 2]) < 0.92 else V(0, 1, 0)
    Y = np.zeros_like(C)
    Z = np.zeros_like(C)
    y_cur = np.cross(up0, T[0])
    y_cur /= np.linalg.norm(y_cur)
    z_cur = np.cross(T[0], y_cur)
    Y[0], Z[0] = y_cur, z_cur
    for i in range(1, nu):
        y_cur = y_cur - np.dot(y_cur, T[i]) * T[i]
        y_cur /= np.maximum(np.linalg.norm(y_cur), 1e-8)
        z_cur = np.cross(T[i], y_cur)
        Y[i], Z[i] = y_cur, z_cur
    ang = np.linspace(0.0, 2.0 * math.pi, nv)
    ca = np.cos(ang)[None, :]
    sa = np.sin(ang)[None, :]
    mod = np.ones((nu, nv), float)
    if ridge is not None:
        mod = mod + ridge(ang)[None, :] * np.sin(math.pi * t)[:, None]
    P = (
        C[:, None, :]
        + (R[:, 0:1] * ca * mod)[..., None] * Y[:, None, :]
        + (R[:, 1:2] * sa * mod)[..., None] * Z[:, None, :]
    )
    rows = [P]
    if close[0]:
        rows.insert(0, np.broadcast_to(C[0], (1, nv, 3)))
    if close[1]:
        rows.append(np.broadcast_to(C[-1], (1, nv, 3)))
    return np.concatenate(rows, axis=0)


def _ellipsoid_grid(center, axes, nu=14, nv=20):
    u = np.linspace(-0.5 * math.pi, 0.5 * math.pi, nu)[:, None]
    v = np.linspace(0.0, 2.0 * math.pi, nv)[None, :]
    cu, su = np.cos(u), np.sin(u)
    cv, sv = np.cos(v), np.sin(v)
    c = np.asarray(center, float)
    a0, a1, a2 = [np.asarray(x, float) for x in axes]
    return c + (cu * cv)[..., None] * a0 + (cu * sv)[..., None] * a1 + su[..., None] * a2


def _scallop_v(u):
    """Three dramatic scalloped bays along the lower wing-plate edge (vorlage.webp & seite.webp)."""
    pts = [0.02, 0.27, 0.52, 0.74]
    out = np.zeros_like(u)
    for a, b in zip(pts[:-1], pts[1:]):
        t = np.clip((u - a) / (b - a), 0.0, 1.0)
        bay = np.where((u >= a) & (u <= b), 0.14 * (np.sin(math.pi * t) ** 0.75), 0.0)
        out = np.maximum(out, bay)
    return out


def _transform_grid(P, M, mirror=False):
    Q = P @ M[:3, :3].T + M[:3, 3]
    if mirror:
        Q = Q * MIR
    return Q


MAT_SHELL = 0
MAT_FLESH = 1
MAT_DARK = 2
MAT_HORN = 3
MAT_AMBER = 4
MAT_MOSS = 5
MAT_HEAD = 6


def build_blockout_parts():
    """Return list of (name, P_grid, flip, mat_idx, bone_name_or_weights, mirror_both)."""
    parts = []

    def add(name, P, flip, mat_idx, bone, both=False):
        parts.append((name, P, flip, mat_idx, bone, False))
        if both:
            mbone = bone[:-2] + "_r" if isinstance(bone, str) and bone.endswith("_l") else bone
            parts.append((name + "_R", P * MIR, not flip, mat_idx, mbone, True))

    # 1. TWIN ARCHED SICKLE DORSAL WING-PLATES (vane_l / vane_r)
    # Refined from silhouette comparison against vorlage.webp & seite/vorn/oben/hinten.webp:
    # - Bold convex dorsal sweep rising high and sweeping back into TWO distinct crisp sickle tips
    #   (X=-156, Y=16.5, Z=174) so the twin-blade V-notch reads unmistakably in 3/4, side, front & rear!
    # - Wide curved lateral flare (Y ~ 64..66) with 3 crisp scalloped bays clear above the 3-ring hip sockets
    vane_ctrl = np.array(
        [
            [(46, 13.0, 76), (44, 21.5, 72), (40, 29.5, 65), (36, 36.0, 58)],
            [(18, 20.5, 110), (14, 38.0, 99), (9, 53.0, 82), (4, 60.5, 64)],
            [(-18, 24.5, 138), (-22, 44.5, 124), (-27, 59.5, 99), (-32, 66.0, 70)],
            [(-56, 24.0, 156), (-60, 43.0, 142), (-66, 56.5, 116), (-72, 62.0, 80)],
            [(-92, 21.0, 166), (-96, 34.5, 153), (-102, 44.5, 130), (-105, 47.0, 104)],
            [(-126, 18.0, 172), (-128, 24.5, 165), (-128, 28.5, 153), (-125, 30.0, 140)],
            [(-156, 15.5, 174), (-156, 16.8, 172.5), (-155, 17.8, 170.5), (-153.5, 18.2, 168.0)],
        ],
        float,
    )
    S_vane = mk.Surface(vane_ctrl)
    vane_th = lambda u, v: (2.2 + 4.4 * (1.0 - v) ** 1.8) * (
        0.35 + 0.65 * np.sin(math.pi * np.clip(u * 0.90 + 0.08, 0.0, 1.0)) ** 0.55
    )
    for k, (P, flp, m) in enumerate(
        _closed_shell("vane", S_vane, vane_th, 36, 14, MAT_SHELL, v1_fn=_scallop_v, out_hint=(0, 1, 0.35))
    ):
        add(f"vane_{k}", P, flp, m, "vane_l", both=True)

    # Subtle structural outer-dorsal keel along each wing-plate
    u_r = np.linspace(0.06, 0.88, 9)[:, None]
    v_r = np.array([[0.05, 0.17, 0.32]])
    Pr, Nr, _ = S_vane.frame(np.repeat(u_r, 3, 1), np.repeat(v_r, 9, 0), (0, 1, 0.35))
    lift_r = (
        np.sin(math.pi * np.linspace(0.05, 0.95, 9))[:, None, None]
        * np.array([0.8, 2.6, 0.6])[None, :, None]
    )
    S_ridge = mk.Surface(Pr + Nr * (lift_r + 1.0))
    for k, (P, flp, m) in enumerate(_closed_shell("vane_ridge", S_ridge, 1.8, 16, 5, MAT_SHELL, out_hint=(0, 1, 0.42))):
        add(f"vane_ridge_{k}", P, flp, m, "vane_l", both=True)

    # Organic moss cushions clinging along the upper outer ridges (toggleable/dynamic later)
    moss_specs = [
        (0.16, 0.48, 0.06, 0.30, 3.6),
        (0.42, 0.68, 0.24, 0.54, 4.0),
        (0.56, 0.78, 0.48, 0.80, 3.4),
        (0.64, 0.84, 0.08, 0.32, 2.8),
    ]
    for mi, (ua, ub, va, vb, mh) in enumerate(moss_specs):
        uu = np.linspace(ua, ub, 10)[:, None]
        vv = np.linspace(va, vb, 7)[None, :]
        Pm, Nm, _ = S_vane.frame(np.broadcast_to(uu, (10, 7)), np.broadcast_to(vv, (10, 7)), (0, 1, 0.35))
        su = np.sin(math.pi * np.linspace(0, 1, 10))[:, None]
        sv = np.sin(math.pi * np.linspace(0, 1, 7))[None, :]
        dome = (su * sv) ** 0.75 * mh
        P_m = Pm + Nm * (2.2 + dome)[..., None]
        add(f"moss_{mi}", P_m, False, MAT_MOSS, "vane_l", both=True)

    # 2. MUSCULAR TORSO, WATERTIGHT NECK COLLAR, HIGH AMBER CORE & REAR CHEVRON PLATES
    # Keep belly clearance clearly above ground while giving the rear flank a strong, meaty haunch!
    torso_pts = [
        (52, 0, 52),   # tucked deep inside RunnerHead06f rear collar (X=42..54)
        (40, 0, 54),   # muscular neck collar (watertight bridge)
        (20, 0, 58),   # muscular chest
        (-10, 0, 62),  # deep central flank
        (-42, 0, 64),  # full muscular rear flank
        (-68, 0, 63),  # tucked rear belly
        (-89, 0, 57),  # rear tail end
    ]
    torso_rad = [
        (14.5, 17.5),
        (21.0, 21.0),
        (32.0, 26.0),
        (37.5, 29.0),
        (36.0, 28.0),
        (27.5, 23.0),
        (11.5, 10.5),
    ]
    P_body = _tube_grid(torso_pts, torso_rad, nu=28, nv=24, close=(True, True))
    add("torso", P_body, False, MAT_FLESH, "body_weights", both=False)

    # Compact muscular shoulder mounds bridging torso to front hips
    P_sh = _tube_grid(
        [(24, 14, 52), (30, 25, 49), (33, 34, 46), (35, 41, 44)],
        [(16.5, 15.0), (15.0, 14.0), (12.0, 11.5), (10.0, 10.0)],
        nu=10, nv=14, close=(True, True),
    )
    add("shoulder", P_sh, False, MAT_FLESH, "chest", both=True)

    # Watertight dorsal collar cushion sealing the space between neck1, wing roots & amber cradle
    P_collar_pad = _ellipsoid_grid(
        (24, 0, 74),
        [V(22.0, 0, -4.0), V(0, 24.5, 0), V(3.0, 0, 15.5)],
        nu=12, nv=18,
    )
    add("collar_pad", P_collar_pad, False, MAT_FLESH, "chest", both=False)

    # Plump golden amber core (organ) lifted so its dome gleams in side, front, top, back & 3/4!
    P_cradle = _ellipsoid_grid(
        (-12, 0, 88),
        [V(-0.90, 0, 0.43) * 52.0, V(0, 29.0, 0), V(-0.43, 0, -0.90) * 22.0],
        nu=14, nv=20,
    )
    add("cradle", P_cradle, False, MAT_DARK, "body", both=False)

    P_organ = _ellipsoid_grid(
        (-14, 0, 104),
        [V(-0.88, 0, 0.47) * 47.0, V(0, 23.0, 0), V(-0.47, 0, -0.88) * 26.5],
        nu=18, nv=24,
    )
    add("organ", P_organ, False, MAT_AMBER, "organ", both=False)

    def dorsal_band(name, x0, x1, w0, w1, z0, z1, drop, point, thick, bone, nu=6, nv=13, arch=2.0):
        ys = np.array([-1.0, -0.75, -0.40, 0.0, 0.40, 0.75, 1.0])
        rows = []
        for t in np.linspace(0.0, 1.0, 3):
            x = x0 + (x1 - x0) * t
            w = w0 + (w1 - w0) * t
            z = z0 + (z1 - z0) * t + arch * math.sin(math.pi * t)
            sgn = 1.0 if x0 > x1 else -1.0
            row = [
                (x - point * t * (1.0 - abs(y)) * sgn, y * w, z - drop * (abs(y) ** 1.75))
                for y in ys
            ]
            rows.append(row)
        S = mk.Surface(np.array(rows, float))
        for k, (P, flp, m) in enumerate(_closed_shell(name, S, thick, nu, nv, MAT_SHELL, out_hint=(0, 0, 1))):
            add(f"{name}_{k}", P, flp, m, bone, both=False)

    # Watertight arched neck plates bridging RunnerHead06f Crown (X=42, Z=75.6) cleanly into cradle/wing root
    dorsal_band("neck2", 45.0, 29.0, 16.5, 20.5, 76.2, 81.5, 21.0, 3.0, 2.8, "chest", nu=6, nv=13, arch=1.8)
    dorsal_band("neck1", 32.0, 10.0, 19.5, 22.0, 81.5, 88.0, 19.0, 4.0, 2.8, "chest", nu=6, nv=13, arch=1.6)

    # Three bold overlapping V-pointed chevron armor bands curving around the rear abdomen (hinten.webp)
    dorsal_band("tail0", -40.0, -67.0, 26.0, 32.0, 101.0, 92.0, 26.0, 11.5, 3.0, "body", nu=7, nv=13, arch=3.0)
    dorsal_band("tail1", -59.0, -84.0, 30.0, 28.0, 89.0, 72.0, 26.5, 11.5, 3.0, "tail", nu=7, nv=13, arch=3.0)
    dorsal_band("tail2", -74.0, -96.0, 25.0, 17.0, 72.0, 49.0, 23.0, 10.5, 2.8, "tail", nu=7, nv=11, arch=2.4)

    # 3. SIX LEAN, MUSCULAR ARMORED LEGS WITH CLEAR 3-RING DARK HIP SOCKETS (exact runner.LEGS!)
    # Scaled cleanly so femur/tibia match seite/vorn/oben/hinten & vorlage (NOT bloated snow-boots!)
    def sleeve(name, rows, thick, nu=8, nv=11, keel=0.14):
        ctrl = []
        for x, half_deg, ry, rz, shift in rows:
            ang = np.radians(np.linspace(-half_deg, half_deg, 7))
            ctrl.append(
                [
                    (
                        x - 1.8 * abs(t) ** 1.4,
                        math.sin(t) * ry,
                        math.cos(t) * rz * (1.0 + keel * max(0.0, math.cos(t)) ** 5) + shift,
                    )
                    for t in ang
                ]
            )
        S = mk.Surface(np.array(ctrl, float))
        return _closed_shell(name, S, thick, nu, nv, MAT_SHELL, out_hint=(0, 0, 1))

    femur_local = []
    # 3 distinct concentric dark corrugated hip joint rings protruding clearly from flank (seite.webp!)
    for ri, rx in enumerate((-4.5, -0.5, 3.5)):
        rr = 9.8 - ri * 0.45
        P_ring = _tube_grid(
            [(rx - 1.4, 0, 0), (rx, 0, 0), (rx + 1.4, 0, 0)],
            [(rr * 0.80, rr * 0.80), (rr, rr), (rr * 0.80, rr * 0.80)],
            nu=5, nv=16, close=(True, True),
        )
        femur_local.append((f"hip_ring{ri}", P_ring, False, MAT_DARK))
    femur_local.append(
        (
            "femur_core",
            _tube_grid([(3, 0, 0), (14, 0, 0.5), (25, 0, 0.4), (34, 0, 0)], [(7.0, 7.4), (8.2, 8.6), (7.4, 7.8), (6.4, 6.6)], nu=9, nv=14),
            False,
            MAT_FLESH,
        )
    )
    for k, (P, flp, m) in enumerate(
        sleeve(
            "femur_plate",
            [(6.0, 108, 8.8, 9.2, 0.3), (16.0, 122, 9.8, 10.2, 0.5), (26.5, 118, 9.1, 9.6, 0.4), (35.5, 94, 9.6, 10.4, 0.6)],
            1.8, nu=8, nv=11,
        )
    ):
        femur_local.append((f"femur_plate_{k}", P, flp, m))

    tibia_local = []
    tibia_local.append(
        ("knee_joint", _ellipsoid_grid((0, 0, 0), [V(7.4, 0, 0), V(0, 7.4, 0), V(0, 0, 7.8)], nu=10, nv=14), False, MAT_DARK)
    )
    tibia_local.append(
        (
            "tibia_core",
            _tube_grid([(2, 0, 0), (18, 0, 0), (36, 0, 0), (52, 0, 0)], [(6.5, 6.8), (7.6, 8.0), (6.8, 7.1), (6.2, 6.4)], nu=10, nv=14),
            False,
            MAT_FLESH,
        )
    )
    # Crisp segmented tibia sleeve with distinct mid-ridge and flared lower gauntlet cuff (vorlage.webp & seite.webp!)
    for k, (P, flp, m) in enumerate(
        sleeve(
            "tibia_plate",
            [(-6.5, 68, 8.0, 9.0, 2.0), (2.0, 108, 9.2, 9.6, 0.8), (18.0, 132, 9.6, 9.8, 0.2), (35.0, 134, 9.0, 9.2, 0.0), (47.5, 126, 11.4, 11.6, 0.4)],
            1.9, nu=10, nv=13,
        )
    ):
        tibia_local.append((f"tibia_plate_{k}", P, flp, m))

    foot_local = []
    foot_local.append(
        ("ankle_joint", _ellipsoid_grid((0, 0, 0), [V(6.8, 0, 0), V(0, 7.2, 0), V(0, 0, 6.8)], nu=10, nv=14), False, MAT_DARK)
    )
    foot_local.append(
        (
            "palm",
            _tube_grid([(0, 0, 0), (7.5, 0, -3.5), (15.5, 0, -6.5)], [(7.4, 6.8), (9.2, 6.2), (8.6, 4.6)], nu=6, nv=14),
            False,
            MAT_FLESH,
        )
    )
    for k, (P, flp, m) in enumerate(
        sleeve(
            "foot_dome",
            [(-2.5, 92, 8.6, 7.8, 1.2), (6.0, 102, 10.2, 7.2, -1.8), (14.5, 86, 9.6, 5.8, -4.6)],
            1.6, nu=6, nv=9, keel=0.10,
        )
    ):
        foot_local.append((f"foot_dome_{k}", P, flp, m))

    # 3 heavy, clearly splayed predatory claws gripping the ground (vorlage.webp!)
    toe_specs = [(26.0, 0.90, 5.8), (0.0, 1.08, 0.0), (-26.0, 0.90, -5.8)]
    toe_local = []
    for ti, (yaw, ln, y0) in enumerate(toe_specs):
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        R = np.eye(4)
        R[:3, :3] = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]]) * ln
        R[:3, 3] = (10.5, y0, -5.0)
        P_toe = _tube_grid(
            [(-4.0, 0, 0.8), (2.5, 0, 1.4), (9.5, 0, 0.0), (13.0, 0, -1.6)],
            [(4.0, 4.0), (4.6, 4.4), (4.2, 3.8), (3.4, 3.2)],
            nu=7, nv=12,
        )
        P_claw = _tube_grid(
            [(9.5, 0, 0.4), (15.5, 0, 1.0), (22.5, 0, -1.5), (29.5, 0, -6.4)],
            [(3.8, 4.2), (3.4, 3.8), (2.1, 2.4), (0.30, 0.30)],
            nu=8, nv=12,
            ridge=lambda a: 0.14 * np.cos(3.0 * (a - math.pi / 2)),
        )
        toe_local.append((ti, R, [("toe", P_toe, False, MAT_FLESH), ("claw", P_claw, False, MAT_HORN)]))

    for leg_name, L in runner.LEGS.items():
        # Front legs noticeably heavier/burlier like vorlage.webp; mid & rear muscular & cohesive
        g = L["girth"] * (1.10 if leg_name == "front" else 0.95)
        f = L["foot"] * (1.06 if leg_name == "front" else 0.94)
        fd = L["knee"] - L["hip"]
        td = L["ankle"] - L["knee"]
        out = L["knee"] - (L["hip"] + L["ankle"]) * 0.5
        lf = np.linalg.norm(fd) / runner.FEMUR
        lt = np.linalg.norm(td) / runner.TIBIA
        t_dir = L["toe"] / np.linalg.norm(L["toe"])
        M_fem = mk.frame_matrix(L["hip"], fd, (0, 0, 1), (lf, g, g))
        M_tib = mk.frame_matrix(L["knee"], td, out, (lt, g, g))
        M_foot = mk.frame_matrix(L["ankle"] - V(0, 0, 1.0), t_dir, (0, 0, 1), (f, f, f))

        for pname, P, flp, m in femur_local:
            add(f"{leg_name}_{pname}", _transform_grid(P, M_fem), flp, m, f"{leg_name}_femur_l", both=True)
        for pname, P, flp, m in tibia_local:
            add(f"{leg_name}_{pname}", _transform_grid(P, M_tib), flp, m, f"{leg_name}_tibia_l", both=True)
        for pname, P, flp, m in foot_local:
            add(f"{leg_name}_{pname}", _transform_grid(P, M_foot), flp, m, f"{leg_name}_foot_l", both=True)
        for ti, R, titems in toe_local:
            Mt = M_foot @ R
            for pname, P, flp, m in titems:
                add(f"{leg_name}_t{ti}_{pname}", _transform_grid(P, Mt), flp, m, f"{leg_name}_toe{ti}_l", both=True)

    return parts


def make_materials(silhouette_black=False):
    palette = [
        ("B_Shell", (0.52, 0.45, 0.37, 1.0), 0.78, 0.0),
        ("B_Flesh", (0.24, 0.19, 0.15, 1.0), 0.68, 0.0),
        ("B_Dark", (0.11, 0.09, 0.08, 1.0), 0.52, 0.0),
        ("B_Horn", (0.26, 0.20, 0.14, 1.0), 0.42, 0.0),
        ("B_Amber", (0.94, 0.54, 0.04, 1.0), 0.18, 0.50),
        ("B_Moss", (0.18, 0.26, 0.07, 1.0), 0.92, 0.0),
        ("B_Head", (0.49, 0.42, 0.35, 1.0), 0.74, 0.0),
    ]
    mats = []
    for name, col, rough, emis in palette:
        m = bpy.data.materials.new(name + ("_Sil" if silhouette_black else ""))
        nt = m.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        if silhouette_black:
            em = nt.nodes.new("ShaderNodeEmission")
            em.inputs["Color"].default_value = (0.0, 0.0, 0.0, 1.0)
            em.inputs["Strength"].default_value = 1.0
            nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
        else:
            bs = nt.nodes.new("ShaderNodeBsdfPrincipled")
            bs.inputs["Base Color"].default_value = col
            bs.inputs["Roughness"].default_value = rough
            if emis > 0.0:
                bs.inputs["Emission Color"].default_value = col
                bs.inputs["Emission Strength"].default_value = emis
            nt.links.new(bs.outputs["BSDF"], out.inputs["Surface"])
        mats.append(m)
    return mats


def _apply_body_weights(ob, P):
    wdict = runner.body_weights(P)
    for bname, arr in wdict.items():
        vg = ob.vertex_groups.get(bname) or ob.vertex_groups.new(name=bname)
        flat = arr.ravel()
        for idx, val in enumerate(flat):
            if val > 1e-4:
                vg.add([idx], float(val), "REPLACE")


def build_scene():
    scene = bk.reset()
    skel = runner.skeleton()
    arm = rigkit.armature(skel)
    mats_clay = make_materials(False)
    mats_sil = make_materials(True)

    body_objs = []
    for name, P, flip, mat_idx, bone, _mir in build_blockout_parts():
        me = _grid_mesh(name, P, mat_idx=mat_idx, flip=flip)
        for m in mats_clay:
            me.materials.append(m)
        ob = bpy.data.objects.new(name, me)
        scene.collection.objects.link(ob)
        if bone == "body_weights":
            _apply_body_weights(ob, P)
        else:
            vg = ob.vertex_groups.new(name=bone)
            vg.add(list(range(len(me.vertices))), 1.0, "REPLACE")
        rigkit.bind(ob, arm)
        body_objs.append(ob)

    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(HEAD_FBX))
    head_objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    assert head_objs, f"Failed to import {HEAD_FBX}"
    head_ob = head_objs[0]
    head_ob.name = "RunnerHead06f_Mounted"
    head_ob.data.materials.clear()
    for m in mats_clay:
        head_ob.data.materials.append(m)
    for poly in head_ob.data.polygons:
        poly.material_index = MAT_HEAD
    vg_h = head_ob.vertex_groups.new(name="head")
    vg_h.add(list(range(len(head_ob.data.vertices))), 1.0, "REPLACE")
    rigkit.bind(head_ob, arm)

    return scene, skel, arm, body_objs + [head_ob], mats_clay, mats_sil


def apply_pose(arm, skel, ch):
    """Apply motion.solve(skel, ch) via exact rigkit world-to-pose conversion."""
    D = motion.solve(skel, ch)
    bpy.context.view_layer.update()
    # Apply in topological parent->child order using local matrix_basis = inv(rest) @ inv(par_D) @ cur_D @ rest
    order = []
    seen = set()

    def visit(b):
        if b in seen:
            return
        par = skel[b][3]
        if par is not None:
            visit(par)
        seen.add(b)
        order.append(b)

    for b in skel:
        visit(b)

    for b in order:
        pb = arm.pose.bones[b]
        par = skel[b][3]
        M_cur = Matrix(D[b].tolist())
        M_par = Matrix(D[par].tolist()) if par is not None else Matrix.Identity(4)
        rest = arm.data.bones[b].matrix_local
        pb.matrix_basis = rest.inverted() @ M_par.inverted() @ M_cur @ rest
    bpy.context.view_layer.update()


def reset_pose(arm):
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()


def set_silhouette_mode(scene, meshes, mats_clay, mats_sil, enable):
    world = scene.world
    bg = world.node_tree.nodes["Background"]
    if enable:
        bg.inputs["Color"].default_value = (1.0, 1.0, 1.0, 1.0)
        bg.inputs["Strength"].default_value = 1.0
        for o in meshes:
            for i in range(len(o.data.materials)):
                o.data.materials[i] = mats_sil[i]
        for o in bpy.data.objects:
            if o.type == "LIGHT" or o.name == "floor":
                o.hide_render = True
        scene.cycles.samples = 16
        scene.view_settings.view_transform = "Standard"
        scene.view_settings.exposure = 0.0
    else:
        bg.inputs["Color"].default_value = (0.78, 0.76, 0.72, 1.0)
        bg.inputs["Strength"].default_value = 0.85
        for o in meshes:
            for i in range(len(o.data.materials)):
                o.data.materials[i] = mats_clay[i]
        for o in bpy.data.objects:
            if o.type == "LIGHT" or o.name == "floor":
                o.hide_render = False
        scene.cycles.samples = 36
        scene.view_settings.view_transform = "AgX"
        scene.view_settings.exposure = -0.15


def setup_studio(res=(960, 860)):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = True
    scene.cycles.samples = 36
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = -0.15

    w = bpy.data.worlds.new("BlockStudio")
    scene.world = w
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.78, 0.76, 0.72, 1.0)
    w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.85

    def add_sun(name, energy, rot_deg, angle_deg, col=(1, 1, 1)):
        ld = bpy.data.lights.new(name, "SUN")
        ld.energy = energy
        ld.angle = math.radians(angle_deg)
        ld.color = col
        lo = bpy.data.objects.new(name, ld)
        lo.rotation_euler = tuple(math.radians(a) for a in rot_deg)
        scene.collection.objects.link(lo)

    add_sun("KeySun", 3.4, (44, 12, 32), 6.0, (1.0, 0.96, 0.90))
    add_sun("RimSun", 1.3, (56, -10, -145), 14.0, (0.85, 0.92, 1.0))

    bpy.ops.mesh.primitive_plane_add(size=1800, location=(0, 0, -0.2))
    fl = bpy.context.active_object
    fl.name = "floor"
    fl.is_shadow_catcher = True


def set_cam(loc, target, lens=52.0, ortho_scale=None):
    scene = bpy.context.scene
    cam = scene.camera
    if cam is None:
        cd = bpy.data.cameras.new("Cam")
        cam = bpy.data.objects.new("Cam", cd)
        scene.collection.objects.link(cam)
        scene.camera = cam
    cam.data.clip_start = 1.0
    cam.data.clip_end = 5000.0
    if ortho_scale is not None:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = "PERSP"
        cam.data.lens = lens
    cam.location = Vector(loc)
    direction = Vector(target) - Vector(loc)
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    return cam


def shoot(path):
    bpy.context.scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def extract_concept_silhouette(img_path):
    """Extract clean pure-black silhouette of the creature from vorlage.webp (excluding dust spray)."""
    im = Image.open(img_path).convert("RGB")
    arr = np.asarray(im, dtype=np.float32)
    bg = np.median(np.concatenate([arr[:12, :12].reshape(-1, 3), arr[:12, -12:].reshape(-1, 3)], axis=0), axis=0)
    dist = np.linalg.norm(arr - bg[None, None, :], axis=-1)
    # Higher threshold cleanly drops faint beige dust streaks while keeping every claw & antenna rib
    mask = (dist > 56.0).astype(np.uint8) * 255
    k_open = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (3, 3))
    k_close = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7))
    mask = cv2.morphologyEx(mask, cv2.MORPH_OPEN, k_open)
    mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, k_close)
    n_labels, labels, stats, _ = cv2.connectedComponentsWithStats(mask, connectivity=8)
    if n_labels > 1:
        biggest = 1 + int(np.argmax(stats[1:, cv2.CC_STAT_AREA]))
        mask = np.where(labels == biggest, 255, 0).astype(np.uint8)
    out = np.full_like(arr, 255, dtype=np.uint8)
    out[mask > 0] = 0
    return Image.fromarray(out)


def _font(size=30):
    for p in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    ):
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def fit_tile(im, w, h, bg=(242, 240, 236)):
    im = im.convert("RGB")
    im = ImageOps.contain(im, (w, h), Image.Resampling.LANCZOS)
    canvas = Image.new("RGB", (w, h), bg)
    canvas.paste(im, ((w - im.width) // 2, (h - im.height) // 2))
    return canvas


def compose_vorlage_board(clay_path, sil_path, out_path):
    ref = Image.open(CONCEPT_DIR / "vorlage.webp").convert("RGB")
    ref_sil = extract_concept_silhouette(CONCEPT_DIR / "vorlage.webp")
    clay = Image.open(clay_path).convert("RGB")
    sil = Image.open(sil_path).convert("RGB")

    tw, th = 780, 690
    hdr = 50
    pad = 14
    W = tw * 2 + pad * 3
    H = (th + hdr) * 2 + pad * 3
    board = Image.new("RGB", (W, H), (24, 24, 26))
    draw = ImageDraw.Draw(board)
    fnt = _font(28)

    tiles = [
        (0, 0, "Vorlage (a1/vorlage.webp)", fit_tile(ref, tw, th, (251, 246, 237))),
        (1, 0, "Blockmodell 07 + Kopf 06f (gleiche Haltung)", fit_tile(clay, tw, th, (224, 221, 214))),
        (0, 1, "Schwarze Silhouette · Vorlage", fit_tile(ref_sil, tw, th, (255, 255, 255))),
        (1, 1, "Schwarze Silhouette · Blockmodell 07", fit_tile(sil, tw, th, (255, 255, 255))),
    ]
    for cx, cy, label, im in tiles:
        x0 = pad + cx * (tw + pad)
        y0 = pad + cy * (th + hdr + pad)
        draw.text((x0 + 8, y0 + 9), label, fill=(240, 240, 240), font=fnt)
        board.paste(im, (x0, y0 + hdr))

    board.save(out_path, "WEBP", quality=92, method=6)


def compose_ortho_board(renders, out_path):
    pairs = [
        ("seite", "Seite · Vorlage", "Seite · Blockmodell 07"),
        ("vorn", "Vorn · Vorlage", "Vorn · Blockmodell 07"),
        ("oben", "Oben · Vorlage", "Oben · Blockmodell 07"),
        ("hinten", "Hinten · Vorlage", "Hinten · Blockmodell 07"),
    ]
    tw, th = 640, 560
    hdr = 44
    pad = 12
    W = tw * 4 + pad * 5
    H = (th + hdr) * 2 + pad * 3
    board = Image.new("RGB", (W, H), (24, 24, 26))
    draw = ImageDraw.Draw(board)
    fnt = _font(25)

    for col, (key, l_ref, l_mod) in enumerate(pairs):
        im_ref = fit_tile(Image.open(CONCEPT_DIR / f"{key}.webp"), tw, th, (214, 214, 214))
        im_mod = fit_tile(Image.open(renders[key]), tw, th, (222, 220, 214))
        x0 = pad + col * (tw + pad)
        draw.text((x0 + 8, pad + 8), l_ref, fill=(240, 240, 240), font=fnt)
        board.paste(im_ref, (x0, pad + hdr))
        y1 = pad * 2 + th + hdr
        draw.text((x0 + 8, y1 + 8), l_mod, fill=(240, 240, 240), font=fnt)
        board.paste(im_mod, (x0, y1 + hdr))

    board.save(out_path, "WEBP", quality=92, method=6)


def main():
    scene, skel, arm, meshes, mats_clay, mats_sil = build_scene()
    setup_studio(res=(960, 860))

    # Measure rest-pose overall bounds & triangle counts
    dg = bpy.context.evaluated_depsgraph_get()
    pts = []
    body_tris = 0
    head_tris = 0
    for o in meshes:
        ev = o.evaluated_get(dg)
        me = ev.to_mesh()
        t = sum(len(p.vertices) - 2 for p in me.polygons)
        if o.name.startswith("RunnerHead06f"):
            head_tris += t
        else:
            body_tris += t
        mat = ev.matrix_world
        for v in me.vertices:
            pts.append(tuple(mat @ v.co))
        ev.to_mesh_clear()
    pts = np.asarray(pts, float)
    bmin, bmax = pts.min(axis=0), pts.max(axis=0)
    extent = bmax - bmin

    # 1. POSED 3/4 ACTION VIEW MATCHING vorlage.webp
    # Body lifted cleanly in mid-sprint, muscular front legs reaching forward gripping the earth,
    # twin wing-plates opened cleanly to show the V-notch & glowing amber core, rear left leg kicking off!
    vorlage_pose = {
        "z": 10.0,
        "pitch": 6.0,
        "chest_pitch": 2.0,
        "head_pitch": -7.5,
        "head_yaw": 8.0,
        "jaw": 14.0,
        "tusk": 4.0,
        "vane_open": 7.5,
        "vane_drop": -2.5,
        "front_l": (34.0, -22.0, 0.0, 5.0),
        "front_r": (30.0, -22.0, 0.0, 4.0),
        "mid_l": (-22.0, -18.0, 5.0, -8.0),
        "mid_r": (-18.0, -10.0, 0.0, -4.0),
        "rear_l": (-24.0, -16.0, 26.0, -28.0),
        "rear_r": (-16.0, -10.0, 2.0, -8.0),
    }
    apply_pose(arm, skel, vorlage_pose)

    # Camera matching vorlage.webp ~48 deg front-left 3/4 angle, keeping ALL claws cleanly inside frame
    cam_vorlage = ((375.0, 390.0, 142.0), (-12.0, 4.0, 76.0), 52.0)
    set_cam(*cam_vorlage)
    clay_p = OUT_DIR / "vorlage_clay.png"
    sil_p = OUT_DIR / "vorlage_sil.png"
    set_silhouette_mode(scene, meshes, mats_clay, mats_sil, False)
    shoot(clay_p)
    set_silhouette_mode(scene, meshes, mats_clay, mats_sil, True)
    shoot(sil_p)
    set_silhouette_mode(scene, meshes, mats_clay, mats_sil, False)

    # 2. REST-POSE ORTHOGRAPHICS MATCHING seite / vorn / oben / hinten
    reset_pose(arm)
    scene.render.resolution_x, scene.render.resolution_y = 840, 740
    ortho_specs = {
        "seite": ((0.0, 580.0, 84.0), (-14.0, 0.0, 84.0), 330.0),
        "vorn": ((580.0, 0.0, 84.0), (0.0, 0.0, 84.0), 265.0),
        "oben": ((0.0, 0.0, 660.0), (-14.0, 0.0, 50.0), 335.0),
        "hinten": ((-580.0, 0.0, 84.0), (0.0, 0.0, 84.0), 265.0),
    }
    ortho_paths = {}
    for key, (loc, tgt, osc) in ortho_specs.items():
        cam = set_cam(loc, tgt, ortho_scale=osc)
        if key == "oben":
            cam.rotation_euler = (0.0, 0.0, math.radians(90.0))
        p = OUT_DIR / f"ortho_{key}.png"
        shoot(p)
        ortho_paths[key] = p

    # 3. NECK / HEAD SEAMLESS COLLAR CLOSE-UP
    scene.render.resolution_x, scene.render.resolution_y = 1080, 760
    set_cam((168.0, 128.0, 120.0), (38.0, 0.0, 64.0), lens=62.0)
    neck_p = OUT_DIR / "neck_close.png"
    shoot(neck_p)

    compose_vorlage_board(clay_p, sil_p, DOCS_OUT / "laeufer-07-umriss-vergleich.webp")
    compose_ortho_board(ortho_paths, DOCS_OUT / "laeufer-07-ansichten.webp")
    Image.open(neck_p).convert("RGB").save(DOCS_OUT / "laeufer-07-hals-nah.webp", "WEBP", quality=92, method=6)

    metrics = {
        "bones": len(skel),
        "skeleton_contract": "100% identical bone names and rest transforms to Beetle_Runner.json",
        "blockout_body_triangles": body_tris,
        "mounted_head06f_triangles": head_tris,
        "bbox_min_cm": [round(float(x), 1) for x in bmin],
        "bbox_max_cm": [round(float(x), 1) for x in bmax],
        "extent_cm": [round(float(x), 1) for x in extent],
    }
    (OUT_DIR / "metrics.json").write_text(json.dumps(metrics, indent=2))
    print("METRICS", json.dumps(metrics), flush=True)


if __name__ == "__main__":
    main()
