"""Runner 07b full-body blockout & silhouette check (Mains 5 mass corrections).

Preserves the exact 51-bone runner.skeleton() contract (same bone names, rest
positions, 13 clips, 8 breakable parts) and mounts the approved RunnerHead06f
mesh at 1.0x while implementing all 5 massing corrections from Main:
  1. Muscular legs (no smooth tubes with rims): thick multi-lobed shoulder &
     thigh muscle packs, knotted bent joints, broken front-only armor plates,
     front legs ~2x stronger like a1/vorlage.webp.
  2. Wing-plates ~+25% larger, swept far back with curved inner bowl and sharp
     jagged scalloped lower edge.
  3. Head reads smaller and sits deep/low between massive shoulders & towering
     wing-plates (by growing body/plates around 1.0x RunnerHead06f).
  4. Stronger, deeper muscular torso & belly; amber core deeply embedded in
     its cradle between the curved inner wing walls; larger fan antennae
     clearly readable in silhouette.
  5. No thick green moss slabs in the blockout (moss is material + fine tufts later).

Run on the fast lane:
  /tmp/jam-blender-run.sh fast -- blender -b --factory-startup --threads 6 \
    -P art-source/enemies/block07b.py -- /tmp/runner07b_block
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


def _closed_shell(name, S, thickness_fn, nu, nv, mat_idx=0, v1_fn=None, u0_fn=None, out_hint=(0, 1, 0.35), relief_fn=None):
    """Build a watertight thick curved plate from Surface S(u, v) with optional jagged border & relief."""
    u = np.linspace(0.0, 1.0, nu)[:, None]
    v = np.linspace(0.0, 1.0, nv)[None, :]
    uu = np.broadcast_to(u, (nu, nv)).copy()
    vv = np.broadcast_to(v, (nu, nv)).copy()
    if v1_fn is not None:
        vv = vv * (1.0 - v1_fn(uu))
    if u0_fn is not None:
        uu = uu + (1.0 - uu) * u0_fn(vv)
    P, N, _ = S.frame(uu, vv, out_hint)
    if relief_fn is not None:
        P = P + N * relief_fn(uu, vv)[..., None]
    th = thickness_fn(uu, vv) if callable(thickness_fn) else np.full((nu, nv), float(thickness_fn))
    th = th[..., None]
    edge_u = np.minimum(u, 1.0 - u)
    edge_v = np.minimum(v, 1.0 - v)
    bevel = _smooth(np.minimum(edge_u * 6.0, edge_v * 5.0), 0.0, 1.0)[..., None]
    P_out = P + N * (0.58 * th * (0.62 + 0.38 * bevel))
    P_in = P - N * (0.42 * th * (0.55 + 0.45 * bevel))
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


def _tube_grid(pts, radii, nu=18, nv=20, close=(True, True), shape_fn=None):
    """Organic muscular tube along polyline pts with optional angular/axial sculpting shape_fn(t, ang)."""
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
    if shape_fn is not None:
        mod = mod + shape_fn(t[:, None], ang[None, :])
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


def _ellipsoid_grid(center, axes, nu=14, nv=20, sculpt_fn=None):
    u = np.linspace(-0.5 * math.pi, 0.5 * math.pi, nu)[:, None]
    v = np.linspace(0.0, 2.0 * math.pi, nv)[None, :]
    cu, su = np.cos(u), np.sin(u)
    cv, sv = np.cos(v), np.sin(v)
    mod = 1.0 if sculpt_fn is None else (1.0 + sculpt_fn(u, v))
    c = np.asarray(center, float)
    a0, a1, a2 = [np.asarray(x, float) for x in axes]
    return c + (cu * cv * mod)[..., None] * a0 + (cu * sv * mod)[..., None] * a1 + (su * mod)[..., None] * a2


def _jagged_vane_lower(u):
    """Deep, sharp, asymmetric jagged scalloped bays along the lower wing-plate edge (vorlage.webp!)."""
    # Sharp downward teeth at u = 0.03, 0.24, 0.49, 0.72 with deep arched scoops + small notches.
    pts = [(0.02, 0.24, 0.20), (0.24, 0.49, 0.23), (0.49, 0.72, 0.22), (0.72, 0.87, 0.14)]
    out = np.zeros_like(u)
    for a, b, depth in pts:
        t = np.clip((u - a) / (b - a), 0.0, 1.0)
        # Asymmetric scoop: steep front wall, sweeping rear wall
        bay = np.where((u >= a) & (u <= b), depth * (np.sin(math.pi * (t**0.82)) ** 0.68), 0.0)
        out = np.maximum(out, bay)
    # Add two crisp battle/growth chips along the rim
    chip1 = 0.055 * np.exp(-(((u - 0.36) / 0.024) ** 2))
    chip2 = 0.065 * np.exp(-(((u - 0.61) / 0.022) ** 2))
    return np.clip(out + chip1 + chip2, 0.0, 0.34)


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
MAT_HEAD = 5


def build_blockout_parts():
    """Return list of (name, P_grid, flip, mat_idx, bone_name_or_weights, mirror_both)."""
    parts = []

    def add(name, P, flip, mat_idx, bone, both=False):
        parts.append((name, P, flip, mat_idx, bone, False))
        if both:
            mbone = bone[:-2] + "_r" if isinstance(bone, str) and bone.endswith("_l") else bone
            parts.append((name + "_R", P * MIR, not flip, mat_idx, mbone, True))

    # =========================================================================
    # 1. MASSIVE DORSAL WING-PLATES (~+25% larger — THE dominant silhouette form!)
    # =========================================================================
    # - Starts forward & broad behind the neck (X=+50, front overhang dropping down to Z=62)
    # - Arches MUCH higher (Z=206) and sweeps FAR further back (X=-202) to recurved sickle tips!
    # - Deeply curved concave inner bowl cradling the sunken amber core (Y=18..29 inner -> Y=78..82 outer)
    # - Sharp jagged scalloped lower rim overhanging the muscular flanks
    # - NO green moss slabs (Main point 5)
    vane_ctrl = np.array(
        [
            [(50, 15.0, 88), (48, 27.0, 82), (44, 38.5, 74), (38, 46.0, 65)],
            [(16, 26.5, 129), (12, 49.0, 115), (6, 67.5, 93), (0, 76.0, 69)],
            [(-28, 32.0, 162), (-33, 56.5, 144), (-40, 74.5, 113), (-46, 82.0, 76)],
            [(-76, 29.0, 185), (-82, 53.0, 166), (-90, 69.5, 134), (-98, 76.0, 90)],
            [(-124, 24.0, 198), (-130, 42.0, 181), (-137, 54.0, 152), (-142, 57.5, 120)],
            [(-166, 18.5, 205), (-169, 27.5, 195), (-169, 33.0, 180), (-166, 35.0, 163)],
            [(-204, 15.0, 208), (-204, 16.8, 206.0), (-203, 18.2, 203.5), (-201, 19.0, 200.5)],
        ],
        float,
    )
    S_vane = mk.Surface(vane_ctrl)
    vane_th = lambda u, v: (2.8 + 5.6 * (1.0 - v) ** 1.75) * (
        0.34 + 0.66 * np.sin(math.pi * np.clip(u * 0.90 + 0.08, 0.0, 1.0)) ** 0.52
    )
    # Broad structural outer carapace ribs & concave inner curve modulation
    vane_relief = lambda u, v: (
        2.6 * np.sin(math.pi * u) * np.exp(-(((v - 0.24) / 0.16) ** 2))
        + 1.6 * np.sin(math.pi * u) * np.exp(-(((v - 0.58) / 0.14) ** 2))
        - 1.8 * np.sin(math.pi * u) * np.exp(-(((v - 0.40) / 0.11) ** 2))
    )
    for k, (P, flp, m) in enumerate(
        _closed_shell(
            "vane", S_vane, vane_th, 42, 16, MAT_SHELL,
            v1_fn=_jagged_vane_lower, out_hint=(0, 1, 0.34), relief_fn=vane_relief,
        )
    ):
        add(f"vane_{k}", P, flp, m, "vane_l", both=True)

    # Heavy fractured dorsal crest flange along the outer-upper edge (breaks smooth profile)
    u_r = np.linspace(0.05, 0.90, 11)[:, None]
    v_r = np.array([[0.03, 0.15, 0.30]])
    Pr, Nr, _ = S_vane.frame(np.repeat(u_r, 3, 1), np.repeat(v_r, 11, 0), (0, 1, 0.34))
    step_wave = 1.0 + 0.28 * np.sin(np.linspace(0.0, 5.0 * math.pi, 11))[:, None, None]
    lift_r = (
        np.sin(math.pi * np.linspace(0.04, 0.96, 11))[:, None, None]
        * np.array([1.2, 4.0, 0.8])[None, :, None]
        * step_wave
    )
    S_ridge = mk.Surface(Pr + Nr * (lift_r + 1.4))
    for k, (P, flp, m) in enumerate(_closed_shell("vane_ridge", S_ridge, 2.4, 20, 6, MAT_SHELL, out_hint=(0, 1, 0.42))):
        add(f"vane_ridge_{k}", P, flp, m, "vane_l", both=True)

    # =========================================================================
    # 2. STRONGER, DEEPER MUSCULAR TORSO & BELLY + DEEPLY EMBEDDED AMBER CORE
    # =========================================================================
    # Muscular ribbed torso filling out the body & deep belly cleanly underneath the huge wing-plates
    torso_pts = [
        (52, 0, 53),    # tucked deep inside RunnerHead06f rear collar (X=42..54)
        (38, 0, 56),    # thick muscular neck base
        (16, 0, 61),    # massive broad chest
        (-16, 0, 66),   # deep powerful mid-belly & flank
        (-52, 0, 70),   # heavy rounded rear haunch
        (-82, 0, 68),   # sweeping rear belly
        (-106, 0, 60),  # rear tail core
    ]
    torso_rad = [
        (16.0, 18.5),
        (24.5, 24.0),
        (38.5, 31.5),
        (45.5, 36.0),
        (43.5, 35.0),
        (33.0, 28.0),
        (14.5, 13.0),
    ]
    # Organic diagonal rib/muscle pleating along the exposed lateral flanks
    torso_muscle = lambda t, a: (
        0.07 * np.sin(math.pi * t) * np.sin(5.0 * math.pi * t + 1.8 * np.abs(np.cos(a))) * (np.cos(a) ** 2)
        - 0.05 * np.maximum(0.0, -np.sin(a)) * np.sin(math.pi * t)  # slightly firmer sculpted lower keel
    )
    P_body = _tube_grid(torso_pts, torso_rad, nu=32, nv=26, close=(True, True), shape_fn=torso_muscle)
    add("torso", P_body, False, MAT_FLESH, "body_weights", both=False)

    # Massive muscular deltoid/pectoral shoulder bundles projecting forward-outward to frame the low head!
    P_sh_upper = _ellipsoid_grid(
        (28, 34, 56),
        [V(22.0, 8.0, -4.0), V(-6.0, 20.5, -2.0), V(3.0, 3.0, 19.5)],
        nu=14, nv=18,
        sculpt_fn=lambda u, v: 0.08 * np.cos(3.0 * v) * np.cos(u),
    )
    add("shoulder_deltoid", P_sh_upper, False, MAT_FLESH, "chest", both=True)

    P_sh_lower = _ellipsoid_grid(
        (26, 28, 41),
        [V(19.0, 6.0, 2.0), V(-4.0, 16.5, 0.0), V(0.0, 0.0, 14.5)],
        nu=12, nv=16,
    )
    add("shoulder_pectoral", P_sh_lower, False, MAT_FLESH, "chest", both=True)

    # Watertight dorsal collar cushion tucked cleanly UNDER neck1/neck2 so neck armor plates read crisply
    P_collar_pad = _ellipsoid_grid(
        (24, 0, 69),
        [V(24.0, 0, -3.0), V(0, 26.5, 0), V(2.0, 0, 13.5)],
        nu=12, nv=18,
    )
    add("collar_pad", P_collar_pad, False, MAT_FLESH, "chest", both=False)

    # Deep dark sinew cradle & DEEPLY EMBEDDED amber core (nestled below soaring walls, clearly readable in 3/4!)
    P_cradle = _ellipsoid_grid(
        (-16, 0, 96),
        [V(-0.90, 0, 0.43) * 58.0, V(0, 35.0, 0), V(-0.43, 0, -0.90) * 26.0],
        nu=14, nv=20,
    )
    add("cradle", P_cradle, False, MAT_DARK, "body", both=False)

    # Segmented/lobed amber organ nestled deeply inside the curved wing trough (visible in 3/4, well below ridges!)
    P_organ = _ellipsoid_grid(
        (-14, 0, 108),
        [V(-0.88, 0, 0.47) * 54.0, V(0, 28.0, 0), V(-0.47, 0, -0.88) * 28.0],
        nu=20, nv=24,
        sculpt_fn=lambda u, v: 0.035 * np.sin(6.0 * u) * np.cos(u) + 0.025 * np.cos(4.0 * v) * np.cos(u),
    )
    add("organ", P_organ, False, MAT_AMBER, "organ", both=False)

    def dorsal_band(name, x0, x1, w0, w1, z0, z1, drop, point, thick, bone, nu=6, nv=13, arch=2.2):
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

    # Seamless neck plates bridging RunnerHead06f Crown (X=42, Z=75.6) into the tall wing-plate front
    dorsal_band("neck2", 45.0, 29.0, 17.5, 22.5, 76.5, 83.5, 21.0, 3.5, 3.0, "chest", nu=6, nv=13, arch=2.0)
    dorsal_band("neck1", 32.0, 8.0, 22.0, 25.5, 83.5, 92.5, 20.0, 4.5, 3.0, "chest", nu=6, nv=13, arch=2.0)

    # Three massive overlapping V-pointed chevron armor bands curving around the broader rear abdomen
    dorsal_band("tail0", -46.0, -76.0, 32.0, 39.0, 112.0, 102.0, 31.0, 13.5, 3.5, "body", nu=7, nv=13, arch=3.5)
    dorsal_band("tail1", -68.0, -96.0, 36.5, 34.0, 99.0, 80.0, 32.0, 13.5, 3.5, "tail", nu=7, nv=13, arch=3.5)
    dorsal_band("tail2", -86.0, -112.0, 31.0, 21.0, 80.0, 54.0, 28.0, 12.0, 3.2, "tail", nu=7, nv=11, arch=2.8)

    # =========================================================================
    # 3. MUSCULAR LEGS WITH KNOTTED JOINTS & BROKEN FRONT-ONLY ARMOR PLATES
    #    (NO uniform cylindrical sleeves with rims! Front legs ~2x stronger!)
    # =========================================================================
    def broken_front_plate(name, rows, thick, nu=8, nv=9, keel=0.18, jag_amp=0.14):
        """Broken anterior-only armor plate covering ONLY the front/dorsal face (half_deg <= 68 deg),
        leaving muscular sides/back clearly exposed, with jagged stepped lower/side edges."""
        ctrl = []
        for x, half_deg, ry, rz, shift in rows:
            ang = np.radians(np.linspace(-half_deg, half_deg, 7))
            ctrl.append(
                [
                    (
                        x - 2.4 * abs(t) ** 1.35,
                        math.sin(t) * ry,
                        math.cos(t) * rz * (1.0 + keel * max(0.0, math.cos(t)) ** 4) + shift,
                    )
                    for t in ang
                ]
            )
        S = mk.Surface(np.array(ctrl, float))
        jag_u = lambda v: jag_amp * (0.5 + 0.5 * np.sin(5.0 * math.pi * v + 0.7)) * np.sin(math.pi * v)
        relief = lambda u, v: 1.4 * np.sin(math.pi * v) * np.tanh(3.5 * np.sin(3.0 * math.pi * u))
        return _closed_shell(name, S, thick, nu, nv, MAT_SHELL, u0_fn=jag_u, out_hint=(0, 0, 1), relief_fn=relief)

    def build_leg_template(front=False):
        """Build anatomical muscular leg template. Front legs have ~2x cross-sectional mass
        (heavy bulging bicep/shoulder + massive forearm + jagged front shields + huge claws)."""
        s = 1.42 if front else 1.04  # ~2.0x cross-sectional area on front legs!
        femur_items, tibia_items, foot_items, toe_items = [], [], [], []

        # --- HIP / SHOULDER JOINT (corrugated dark arthrodial ring collar) ---
        for ri, rx in enumerate((-4.0, -0.5, 3.0)):
            rr = (10.5 if front else 9.2) - ri * 0.4
            P_ring = _tube_grid(
                [(rx - 1.3, 0, 0), (rx, 0, 0), (rx + 1.3, 0, 0)],
                [(rr * 0.80, rr * 0.80), (rr, rr), (rr * 0.80, rr * 0.80)],
                nu=5, nv=14, close=(True, True),
            )
            femur_items.append((f"hip_ring{ri}", P_ring, False, MAT_DARK))

        # --- FEMUR: Thick multi-lobed muscular thigh/upper-arm (NO tube!) ---
        # Main bulging bicep/quad belly tapering tightly into the knotted knee joint
        femur_muscle = lambda t, a: (
            0.16 * np.sin(math.pi * t) * np.cos(2.0 * a - 0.3)
            + 0.10 * np.sin(2.0 * math.pi * t) * np.sin(a)
        )
        femur_items.append(
            (
                "femur_muscle_main",
                _tube_grid(
                    [(2, 0, 0), (11, 0, 1.8 * s), (22, 0, 1.4 * s), (33, 0, 0)],
                    [(8.6 * s, 9.2 * s), (11.2 * s, 12.2 * s), (9.8 * s, 10.6 * s), (6.8 * s, 7.2 * s)],
                    nu=12, nv=16, shape_fn=femur_muscle,
                ),
                False,
                MAT_FLESH,
            )
        )
        # Secondary knotted tricep / posterior muscle belly
        femur_items.append(
            (
                "femur_muscle_lobe",
                _ellipsoid_grid(
                    (14.5, 2.2 * s, -3.2 * s),
                    [V(13.5, 0.0, 1.2), V(0.0, 7.8 * s, 0.0), V(0.0, 0.0, 7.6 * s)],
                    nu=10, nv=14,
                    sculpt_fn=lambda u, v: 0.09 * np.sin(3.0 * v) * np.cos(u),
                ),
                False,
                MAT_FLESH,
            )
        )
        # Broken front-only dorsal femur armor shard (covers ONLY top/front ~62 deg, NOT a wrap tube!)
        for k, (P, flp, m) in enumerate(
            broken_front_plate(
                "femur_armor_front",
                [
                    (6.0, 56, 10.8 * s, 11.4 * s, 1.8 * s),
                    (15.5, 68, 12.4 * s, 13.0 * s, 2.0 * s),
                    (25.5, 62, 11.2 * s, 11.8 * s, 1.4 * s),
                    (33.5, 44, 9.4 * s, 10.2 * s, 1.2 * s),
                ],
                2.0 * s, nu=8, nv=9,
            )
        ):
            femur_items.append((f"femur_armor_{k}", P, flp, m))

        # --- KNOTTED ELBOW / KNEE JOINT (angular bony condyles + dark joint crease) ---
        tibia_items.append(
            (
                "knee_knot_core",
                _ellipsoid_grid(
                    (0, 0, 0),
                    [V(8.2 * s, 0, 0), V(0, 8.6 * s, 0), V(0, 0, 8.8 * s)],
                    nu=10, nv=14,
                    sculpt_fn=lambda u, v: 0.14 * np.cos(3.0 * v) * np.cos(u),
                ),
                False,
                MAT_DARK,
            )
        )
        # Prominent lateral bony condyle knots on both sides of the bent joint
        for side_s in (-1.0, 1.0):
            tibia_items.append(
                (
                    f"knee_condyle_{'p' if side_s > 0 else 'n'}",
                    _ellipsoid_grid(
                        (-1.5, side_s * 6.8 * s, 1.5 * s),
                        [V(6.5 * s, 0, 0), V(0, 4.4 * s, 0), V(0, 0, 5.4 * s)],
                        nu=8, nv=12,
                    ),
                    False,
                    MAT_FLESH,
                )
            )

        # --- TIBIA / FOREARM: Heavy knotted muscle belly + broken stepped FRONT armor shields ---
        tibia_muscle = lambda t, a: (
            0.14 * np.sin(math.pi * t) * np.cos(2.0 * a)
            - 0.10 * np.sin(math.pi * t) * np.sin(a)  # fuller muscular bulge on back/flexor side
        )
        tibia_items.append(
            (
                "tibia_muscle_main",
                _tube_grid(
                    [(2, 0, 0), (16, 0, -1.0 * s), (34, 0, -0.5 * s), (51, 0, 0)],
                    [(8.2 * s, 8.6 * s), (10.4 * s, 11.2 * s), (8.6 * s, 9.2 * s), (7.2 * s, 7.6 * s)],
                    nu=12, nv=16, shape_fn=tibia_muscle,
                ),
                False,
                MAT_FLESH,
            )
        )
        # Two stepped, broken FRONT-ONLY armor plates (upper knee-shield + lower jagged wrist guard)
        # Notice: half_deg <= 68 deg so the muscular sides/back remain exposed — ZERO cylindrical tube look!
        for k, (P, flp, m) in enumerate(
            broken_front_plate(
                "tibia_shield_upper",
                [
                    (-7.5, 48, 9.2 * s, 10.6 * s, 3.0 * s),
                    (3.0, 66, 11.4 * s, 12.2 * s, 1.8 * s),
                    (16.0, 72, 11.8 * s, 12.4 * s, 1.2 * s),
                    (28.0, 56, 10.6 * s, 11.2 * s, 0.8 * s),
                ],
                2.2 * s, nu=8, nv=9, keel=0.22,
            )
        ):
            tibia_items.append((f"tibia_upper_{k}", P, flp, m))

        for k, (P, flp, m) in enumerate(
            broken_front_plate(
                "tibia_shield_lower",
                [
                    (24.0, 58, 10.0 * s, 10.6 * s, 1.0 * s),
                    (35.0, 74, 11.0 * s, 11.4 * s, 1.2 * s),
                    (46.0, 82, 12.8 * s, 13.0 * s, 1.6 * s),
                ],
                2.2 * s, nu=7, nv=9, keel=0.20, jag_amp=0.18,
            )
        ):
            tibia_items.append((f"tibia_lower_{k}", P, flp, m))

        # --- WRIST & MASSIVE 3-CLAWED DIGGING PAW ---
        foot_items.append(
            (
                "ankle_knot",
                _ellipsoid_grid(
                    (0, 0, 0),
                    [V(7.4 * s, 0, 0), V(0, 8.0 * s, 0), V(0, 0, 7.2 * s)],
                    nu=10, nv=14,
                    sculpt_fn=lambda u, v: 0.12 * np.cos(3.0 * v) * np.cos(u),
                ),
                False,
                MAT_DARK,
            )
        )
        foot_items.append(
            (
                "palm",
                _tube_grid(
                    [(0, 0, 0), (8.0, 0, -3.5), (17.0, 0, -6.5)],
                    [(8.4 * s, 7.4 * s), (10.6 * s, 6.8 * s), (9.8 * s, 5.2 * s)],
                    nu=6, nv=14,
                ),
                False,
                MAT_FLESH,
            )
        )
        # Broken ridged dorsal hand armor over the knuckles
        for k, (P, flp, m) in enumerate(
            broken_front_plate(
                "hand_plate",
                [
                    (-2.0, 62, 9.6 * s, 8.6 * s, 1.8 * s),
                    (6.5, 72, 11.4 * s, 8.0 * s, -1.6),
                    (15.5, 62, 10.6 * s, 6.6 * s, -4.4),
                ],
                1.8 * s, nu=6, nv=9, keel=0.16,
            )
        ):
            foot_items.append((f"hand_plate_{k}", P, flp, m))

        # 3 massive predatory toes + curved horn claws
        toe_specs = [(26.0, 0.92, 6.2 * s), (0.0, 1.12, 0.0), (-26.0, 0.92, -6.2 * s)]
        for ti, (yaw, ln, y0) in enumerate(toe_specs):
            c, sn = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
            R = np.eye(4)
            R[:3, :3] = np.array([[c, -sn, 0], [sn, c, 0], [0, 0, 1]]) * ln
            R[:3, 3] = (11.5, y0, -5.0)
            P_toe = _tube_grid(
                [(-4.0, 0, 0.8), (3.0, 0, 1.4), (10.5, 0, 0.0), (14.5, 0, -1.8)],
                [(4.2 * s, 4.2 * s), (5.0 * s, 4.6 * s), (4.5 * s, 4.0 * s), (3.6 * s, 3.4 * s)],
                nu=7, nv=12,
            )
            P_claw = _tube_grid(
                [(10.5, 0, 0.4), (17.5, 0, 1.2), (25.5, 0, -1.6), (33.5, 0, -6.6)],
                [(4.0 * s, 4.5 * s), (3.5 * s, 4.0 * s), (2.2 * s, 2.5 * s), (0.30, 0.30)],
                nu=8, nv=12,
                shape_fn=lambda t, a: 0.14 * np.cos(3.0 * (a - math.pi / 2)) * np.sin(math.pi * t),
            )
            toe_items.append((ti, R, [("toe", P_toe, False, MAT_FLESH), ("claw", P_claw, False, MAT_HORN)]))

        return femur_items, tibia_items, foot_items, toe_items

    front_tpl = build_leg_template(front=True)
    other_tpl = build_leg_template(front=False)

    for leg_name, L in runner.LEGS.items():
        femur_local, tibia_local, foot_local, toe_local = front_tpl if leg_name == "front" else other_tpl
        # Keep exact runner.LEGS bone vectors; slightly stronger girth on rear haunch too
        g = L["girth"] * (1.02 if leg_name == "front" else (1.08 if leg_name == "rear" else 0.94))
        f = L["foot"] * (1.04 if leg_name == "front" else (1.00 if leg_name == "rear" else 0.92))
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


def _enlarge_head_fans(head_ob, skel, scale_factor=1.42):
    """Enlarge the Head06f_Fan vertices cleanly around their fan_l/fan_r socket pivots
    and assign them to fan_l/fan_r bones so the larger fan antennae read boldly in silhouette."""
    me = head_ob.data
    fan_slot_idxs = {i for i, m in enumerate(me.materials) if m and "Fan" in m.name}
    fan_verts_l, fan_verts_r = set(), set()
    for poly in me.polygons:
        if poly.material_index in fan_slot_idxs:
            cy = sum(me.vertices[vi].co.y for vi in poly.vertices) / len(poly.vertices)
            target = fan_verts_l if cy >= 0.0 else fan_verts_r
            target.update(poly.vertices)

    # Scale each fan outward around its own stalk base (closest vertex to head centerline/socket)
    for side, vset in (("l", fan_verts_l), ("r", fan_verts_r)):
        if not vset:
            continue
        piv = Vector(skel[f"fan_{side}"][0].tolist())
        # Tilt fans slightly forward & outward so their wide oval face reads clearly in 3/4 silhouette and clears vane front
        sgn = 1.0 if side == "l" else -1.0
        rot = (
            Matrix.Rotation(math.radians(-18.0 * sgn), 3, "X")
            @ Matrix.Rotation(math.radians(16.0), 3, "Y")
            @ Matrix.Rotation(math.radians(-12.0 * sgn), 3, "Z")
        )
        for vi in vset:
            v = me.vertices[vi]
            rel = v.co - piv
            v.co = piv + (rot @ (rel * scale_factor))
    me.update()
    return fan_verts_l, fan_verts_r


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

    # Enlarge the fan antennae BEFORE replacing materials so we use the exact Head06f_Fan slot
    fan_l, fan_r = _enlarge_head_fans(head_ob, skel, scale_factor=1.45)

    head_ob.data.materials.clear()
    for m in mats_clay:
        head_ob.data.materials.append(m)
    for poly in head_ob.data.polygons:
        poly.material_index = MAT_HEAD

    vg_h = head_ob.vertex_groups.new(name="head")
    vg_fl = head_ob.vertex_groups.new(name="fan_l")
    vg_fr = head_ob.vertex_groups.new(name="fan_r")
    all_v = set(range(len(head_ob.data.vertices)))
    vg_h.add(sorted(all_v - fan_l - fan_r), 1.0, "REPLACE")
    if fan_l:
        vg_fl.add(sorted(fan_l), 1.0, "REPLACE")
    if fan_r:
        vg_fr.add(sorted(fan_r), 1.0, "REPLACE")
    rigkit.bind(head_ob, arm)

    return scene, skel, arm, body_objs + [head_ob], mats_clay, mats_sil


def apply_pose(arm, skel, ch):
    D = motion.solve(skel, ch)
    bpy.context.view_layer.update()
    order, seen = [], set()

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

    w = bpy.data.worlds.new("BlockStudio07b")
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

    bpy.ops.mesh.primitive_plane_add(size=2200, location=(0, 0, -0.2))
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
    cam.data.clip_end = 6000.0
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
    im = Image.open(img_path).convert("RGB")
    arr = np.asarray(im, dtype=np.float32)
    bg = np.median(np.concatenate([arr[:12, :12].reshape(-1, 3), arr[:12, -12:].reshape(-1, 3)], axis=0), axis=0)
    dist = np.linalg.norm(arr - bg[None, None, :], axis=-1)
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
        (1, 0, "Blockmodell 07b + Kopf 06f (Massen korrigiert)", fit_tile(clay, tw, th, (224, 221, 214))),
        (0, 1, "Schwarze Silhouette · Vorlage", fit_tile(ref_sil, tw, th, (255, 255, 255))),
        (1, 1, "Schwarze Silhouette · Blockmodell 07b", fit_tile(sil, tw, th, (255, 255, 255))),
    ]
    for cx, cy, label, im in tiles:
        x0 = pad + cx * (tw + pad)
        y0 = pad + cy * (th + hdr + pad)
        draw.text((x0 + 8, y0 + 9), label, fill=(240, 240, 240), font=fnt)
        board.paste(im, (x0, y0 + hdr))

    board.save(out_path, "WEBP", quality=92, method=6)


def compose_ortho_board(renders, out_path):
    pairs = [
        ("seite", "Seite · Vorlage", "Seite · Blockmodell 07b"),
        ("vorn", "Vorn · Vorlage", "Vorn · Blockmodell 07b"),
        ("oben", "Oben · Vorlage", "Oben · Blockmodell 07b"),
        ("hinten", "Hinten · Vorlage", "Hinten · Blockmodell 07b"),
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

    # Measure rest-pose overall bounds & per-zone bounds
    dg = bpy.context.evaluated_depsgraph_get()
    pts, head_pts, vane_pts = [], [], []
    body_tris = head_tris = 0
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
            co = tuple(mat @ v.co)
            pts.append(co)
            if o.name.startswith("RunnerHead06f"):
                head_pts.append(co)
            elif o.name.startswith("vane"):
                vane_pts.append(co)
        ev.to_mesh_clear()
    pts = np.asarray(pts, float)
    head_pts = np.asarray(head_pts, float)
    vane_pts = np.asarray(vane_pts, float)
    bmin, bmax = pts.min(axis=0), pts.max(axis=0)
    extent = bmax - bmin

    # 1. POSED 3/4 ACTION VIEW MATCHING vorlage.webp
    # Heavy predatory lunge: huge muscular front legs thrusting forward, head tucked low & level
    # with bold splayed fan antennae, towering +25% wing-plates framing deep amber core,
    # rear left leg kicking backward!
    vorlage_pose = {
        "z": 10.0,
        "pitch": 6.5,
        "chest_pitch": 2.5,
        "head_pitch": -7.5,
        "head_yaw": 10.0,
        "jaw": 14.0,
        "tusk": 4.0,
        "fan_lift": 12.0,
        "fan_sweep": 10.0,
        "vane_open": 7.0,
        "vane_drop": -2.0,
        "front_l": (36.0, -24.0, 0.0, 5.0),
        "front_r": (32.0, -22.0, 0.0, 4.0),
        "mid_l": (-22.0, -18.0, 4.0, -8.0),
        "mid_r": (-18.0, -10.0, 0.0, -4.0),
        "rear_l": (-24.0, -16.0, 26.0, -28.0),
        "rear_r": (-16.0, -10.0, 2.0, -8.0),
    }
    apply_pose(arm, skel, vorlage_pose)

    # Frame the bigger +25% wing-plates & forward-reaching front claws cleanly inside the frame
    cam_vorlage = ((420.0, 435.0, 165.0), (-26.0, 6.0, 88.0), 50.0)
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
        "seite": ((0.0, 680.0, 98.0), (-30.0, 0.0, 98.0), 395.0),
        "vorn": ((680.0, 0.0, 100.0), (0.0, 0.0, 100.0), 305.0),
        "oben": ((0.0, 0.0, 760.0), (-30.0, 0.0, 50.0), 395.0),
        "hinten": ((-680.0, 0.0, 100.0), (0.0, 0.0, 100.0), 305.0),
    }
    ortho_paths = {}
    for key, (loc, tgt, osc) in ortho_specs.items():
        cam = set_cam(loc, tgt, ortho_scale=osc)
        if key == "oben":
            cam.rotation_euler = (0.0, 0.0, math.radians(90.0))
        p = OUT_DIR / f"ortho_{key}.png"
        shoot(p)
        ortho_paths[key] = p

    # 3. NECK / HEAD / SHOULDER COLLAR CLOSE-UP
    scene.render.resolution_x, scene.render.resolution_y = 1080, 760
    set_cam((188.0, 148.0, 134.0), (36.0, 0.0, 66.0), lens=58.0)
    neck_p = OUT_DIR / "neck_close.png"
    shoot(neck_p)

    compose_vorlage_board(clay_p, sil_p, DOCS_OUT / "laeufer-07b-umriss-vergleich.webp")
    compose_ortho_board(ortho_paths, DOCS_OUT / "laeufer-07b-ansichten.webp")
    Image.open(neck_p).convert("RGB").save(DOCS_OUT / "laeufer-07b-hals-nah.webp", "WEBP", quality=92, method=6)

    metrics = {
        "version": "07b",
        "bones": len(skel),
        "skeleton_contract": "100% identical bone names and rest transforms to Beetle_Runner.json",
        "head_scale": 1.0,
        "fan_scale": 1.45,
        "blockout_body_triangles": body_tris,
        "mounted_head06f_triangles": head_tris,
        "bbox_min_cm": [round(float(x), 1) for x in bmin],
        "bbox_max_cm": [round(float(x), 1) for x in bmax],
        "extent_cm": [round(float(x), 1) for x in extent],
        "vane_extent_cm": [round(float(x), 1) for x in (vane_pts.max(0) - vane_pts.min(0))],
        "head_extent_cm": [round(float(x), 1) for x in (head_pts.max(0) - head_pts.min(0))],
    }
    (OUT_DIR / "metrics.json").write_text(json.dumps(metrics, indent=2))
    print("METRICS", json.dumps(metrics), flush=True)


if __name__ == "__main__":
    main()
