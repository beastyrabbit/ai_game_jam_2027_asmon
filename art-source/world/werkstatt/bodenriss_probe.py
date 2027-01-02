"""1x1 m cracked Orisune floor slab probe (v3): angular concrete fracture walls, matte dusty sand bed & splitt.

Key improvements in v3 (addressing all 3 review findings from bodenriss04):
  1. Fracture wall: isotropic 1:1 UVs (zero horizontal rope stretching), crisp angular broken concrete
     terraces + sporadic angular gravel aggregates & popped sockets + real 3D triplanar 4K CC0 concrete
     micro-relief (no horizontal wavy rope bands). All hairline notch walls extend below the dust bed
     so zero background gaps ever peek through at 2m.
  2. Concrete splitt & rubble: 6-face non-overlapping box UVs per chip (0 zero-UV tris, 0 black bake
     artifacts), clustered naturally in crack corners and along wall bases, matte dusty light-grey
     concrete color (high roughness 0.94-0.98, low specular -> zero glossy black coal look).
  3. Crack dust bed: denser sculpted dust-drift geometry in open cracks + 520 fine sand/grit grains
     baked into crisp 2K maps + matte dry roughness-attenuated specular -> real dry dust, sand and
     fine grit instead of a smooth glossy trough.

Usage (inside Blender 5.3.1):
  blender --background --python-exit-code 1 --threads 8 --python art-source/world/werkstatt/bodenriss_probe.py -- <workdir> <mode> [views...]
"""

import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.geometry import delaunay_2d_cdt


# ---------------------------------------------------------------------------
# 1. Deterministic 3D Noise & Angular Mineral Fracture Helpers
# ---------------------------------------------------------------------------

def _hash3(ix, iy, iz, seed=1337):
    n = (ix * 374761393 + iy * 668265263 + iz * 2147483647 + seed * 1442695041) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    n = n ^ (n >> 16)
    return (n & 0xFFFFFF).astype(np.float32) / float(0x1000000)


def value_noise_3d(x, y, z, scale=1.0, seed=101):
    xs, ys, zs = x * scale, y * scale, z * scale
    ix = np.floor(xs).astype(np.int64)
    iy = np.floor(ys).astype(np.int64)
    iz = np.floor(zs).astype(np.int64)
    fx = (xs - ix).astype(np.float32)
    fy = (ys - iy).astype(np.float32)
    fz = (zs - iz).astype(np.float32)
    ux = fx * fx * (3.0 - 2.0 * fx)
    uy = fy * fy * (3.0 - 2.0 * fy)
    uz = fz * fz * (3.0 - 2.0 * fz)

    c000 = _hash3(ix, iy, iz, seed)
    c100 = _hash3(ix + 1, iy, iz, seed)
    c010 = _hash3(ix, iy + 1, iz, seed)
    c110 = _hash3(ix + 1, iy + 1, iz, seed)
    c001 = _hash3(ix, iy, iz + 1, seed)
    c101 = _hash3(ix + 1, iy, iz + 1, seed)
    c011 = _hash3(ix, iy + 1, iz + 1, seed)
    c111 = _hash3(ix + 1, iy + 1, iz + 1, seed)

    x00 = c000 + (c100 - c000) * ux
    x10 = c010 + (c110 - c010) * ux
    x01 = c001 + (c101 - c001) * ux
    x11 = c011 + (c111 - c011) * ux
    y0 = x00 + (x10 - x00) * uy
    y1 = x01 + (x11 - x01) * uy
    return (y0 + (y1 - y0) * uz) * 2.0 - 1.0


def fbm_3d(x, y, z, base_scale=1.0, octaves=4, seed=101):
    val = np.zeros_like(x, dtype=np.float32)
    amp, freq, norm = 0.5, base_scale, 0.0
    for o in range(octaves):
        val += amp * value_noise_3d(x, y, z, freq, seed + o * 97)
        norm += amp
        amp *= 0.5
        freq *= 2.07
    return val / max(norm, 1e-6)


def worley_3d(x, y, z, scale=1.0, seed=503):
    """Return (f1, f2_minus_f1, cell_id, dx_cell, dy_cell, dz_cell) for angular broken rock planes."""
    xs, ys, zs = x * scale, y * scale, z * scale
    ix = np.floor(xs).astype(np.int64)
    iy = np.floor(ys).astype(np.int64)
    iz = np.floor(zs).astype(np.int64)
    fx = (xs - ix).astype(np.float32)
    fy = (ys - iy).astype(np.float32)
    fz = (zs - iz).astype(np.float32)

    f1 = np.full_like(fx, 1e9, dtype=np.float32)
    f2 = np.full_like(fx, 1e9, dtype=np.float32)
    cid = np.zeros_like(fx, dtype=np.float32)
    rx = np.zeros_like(fx, dtype=np.float32)
    ry = np.zeros_like(fx, dtype=np.float32)
    rz = np.zeros_like(fx, dtype=np.float32)

    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                cx, cy, cz = ix + dx, iy + dy, iz + dz
                px = dx + _hash3(cx, cy, cz, seed) * 0.86 + 0.07
                py = dy + _hash3(cx, cy, cz, seed + 17) * 0.86 + 0.07
                pz = dz + _hash3(cx, cy, cz, seed + 37) * 0.86 + 0.07
                vx, vy, vz = fx - px, fy - py, fz - pz
                dist2 = vx * vx + vy * vy + vz * vz
                closer = dist2 < f1
                second = (~closer) & (dist2 < f2)
                f2 = np.where(closer, f1, np.where(second, dist2, f2))
                f1 = np.where(closer, dist2, f1)
                cid = np.where(closer, _hash3(cx, cy, cz, seed + 71), cid)
                rx = np.where(closer, vx, rx)
                ry = np.where(closer, vy, ry)
                rz = np.where(closer, vz, rz)
    f1 = np.sqrt(f1)
    f2 = np.sqrt(f2)
    return f1, f2 - f1, cid, rx, ry, rz


def load_image_np(path, colorspace="sRGB"):
    img = bpy.data.images.load(str(path), check_existing=True)
    img.colorspace_settings.name = colorspace
    w, h = img.size
    arr = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(arr)
    arr = arr.reshape((h, w, 4))
    bpy.data.images.remove(img)
    return arr


def sample_tile(arr, u, v):
    h, w = arr.shape[:2]
    fu = (u % 1.0) * w
    fv = (v % 1.0) * h
    x0 = np.floor(fu).astype(np.int32) % w
    y0 = np.floor(fv).astype(np.int32) % h
    x1 = (x0 + 1) % w
    y1 = (y0 + 1) % h
    tx = (fu - np.floor(fu)).astype(np.float32)
    ty = (fv - np.floor(fv)).astype(np.float32)
    if arr.ndim == 3:
        tx, ty = tx[..., None], ty[..., None]
    return (arr[y0, x0] * (1 - tx) + arr[y0, x1] * tx) * (1 - ty) + (
        arr[y1, x0] * (1 - tx) + arr[y1, x1] * tx
    ) * ty


# ---------------------------------------------------------------------------
# 2. Shared Master Fracture Contours (identical Low & High alignment)
# ---------------------------------------------------------------------------

def subdivide_jagged(pts, depth=4, amp=0.072, rng=None):
    if rng is None:
        rng = np.random.default_rng(7)
    arr = [np.array(p, dtype=np.float64) for p in pts]
    for level in range(depth):
        out = [arr[0]]
        local_amp = amp * (0.64 ** level)
        for a, b in zip(arr[:-1], arr[1:]):
            d = b - a
            length = np.linalg.norm(d)
            if length < 1e-6:
                out.append(b)
                continue
            perp = np.array([-d[1], d[0]]) / length
            t = rng.uniform(0.36, 0.64)
            off = rng.uniform(-1.0, 1.0) * local_amp * length
            out.append(a + d * t + perp * off)
            out.append(b)
        arr = out
    return np.array(arr, dtype=np.float64)


def resample_with_attrs(pts, attrs_list, step):
    diffs = np.diff(pts, axis=0)
    seg_lens = np.linalg.norm(diffs, axis=1)
    cum = np.r_[0.0, np.cumsum(seg_lens)]
    total = float(cum[-1])
    if total < 1e-9:
        return pts.copy(), [a.copy() for a in attrs_list], np.zeros(len(pts)), 0.0
    n = max(2, int(math.ceil(total / step)) + 1)
    s_new = np.linspace(0.0, total, n)
    out_pts = np.column_stack((np.interp(s_new, cum, pts[:, 0]), np.interp(s_new, cum, pts[:, 1])))
    out_attrs = [np.interp(s_new, cum, a) for a in attrs_list]
    return out_pts, out_attrs, s_new, total


def polyline_normals(pts):
    n = len(pts)
    t = np.zeros_like(pts)
    t[0] = pts[1] - pts[0]
    t[-1] = pts[-1] - pts[-2]
    if n > 2:
        t[1:-1] = pts[2:] - pts[:-2]
    t = t / np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
    return np.column_stack((-t[:, 1], t[:, 0]))


def offset_master_curve(pts, hw_arr, side, rng, jitter=0.22):
    """Offset fine master curve with angular local stone chipping along arclength."""
    nrm = polyline_normals(pts)
    m = len(pts)
    s = np.linspace(0.0, 1.0, m)
    # Angular jagged edge chips instead of smooth sine waves
    chip = (
        0.48 * np.sin(s * 43.0 + rng.uniform(0, 6.28))
        + 0.32 * np.sign(np.sin(s * 83.0 + rng.uniform(0, 6.28))) * (np.abs(np.sin(s * 83.0)) ** 0.5)
        + 0.20 * np.sin(s * 167.0 + rng.uniform(0, 6.28))
    )
    chip[0] = 0.0
    chip[-1] = 0.0
    w = np.maximum(0.0006, hw_arr * (1.0 + jitter * chip))
    return pts + side * nrm * w[:, None], w


def point_in_poly(px, py, poly):
    x = np.asarray(px, dtype=np.float64)
    y = np.asarray(py, dtype=np.float64)
    inside = np.zeros(x.shape, dtype=bool)
    n = len(poly)
    x1, y1 = poly[:, 0], poly[:, 1]
    x2, y2 = np.roll(x1, -1), np.roll(y1, -1)
    for i in range(n):
        cond = ((y1[i] > y) != (y2[i] > y)) & (
            x < (x2[i] - x1[i]) * (y - y1[i]) / ((y2[i] - y1[i]) + 1e-18) + x1[i]
        )
        inside ^= cond
    return inside


def dist_to_segments(pts_xy, seg_a, seg_b):
    m = len(pts_xy)
    out = np.full(m, 1e9, dtype=np.float64)
    ab = seg_b - seg_a
    ab2 = np.maximum(np.sum(ab * ab, axis=1), 1e-15)
    chunk = 4096
    for i in range(0, m, chunk):
        p = pts_xy[i : i + chunk]
        ap = p[:, None, :] - seg_a[None, :, :]
        t = np.clip(np.sum(ap * ab[None, :, :], axis=2) / ab2[None, :], 0.0, 1.0)
        proj = seg_a[None, :, :] + t[:, :, None] * ab[None, :, :]
        d2 = np.sum((p[:, None, :] - proj) ** 2, axis=2)
        out[i : i + chunk] = np.sqrt(np.min(d2, axis=1))
    return out


def make_master_hairline_notch(base_pt, direction, length, start_hw, master_step, rng):
    """Build tapered V-notch whose wall ALWAYS extends deeper than the crack bed (-0.032 m) -> zero peek-through!"""
    d = np.array(direction, dtype=np.float64)
    d /= np.linalg.norm(d)
    perp = np.array([-d[1], d[0]])
    ctrl = [
        base_pt,
        base_pt + d * (length * 0.34) + perp * rng.uniform(-0.022, 0.022),
        base_pt + d * (length * 0.70) + perp * rng.uniform(-0.020, 0.020),
        base_pt + d * length,
    ]
    raw = subdivide_jagged(ctrl, depth=4, amp=0.065, rng=rng)
    center, _, s_arr, total = resample_with_attrs(raw, [], master_step)
    t = s_arr / max(total, 1e-9)
    hw = start_hw * ((1.0 - t) ** 1.45) * (0.86 + 0.28 * np.sin(t * 13.0 + rng.uniform(0, 6)) ** 2)
    hw[-1] = 0.0
    nrm = polyline_normals(center)
    left = center + nrm * hw[:, None]
    right = center - nrm * hw[:, None]
    # IMPORTANT: Keep full wall depth >= 0.028 m all along open notch so CrackBed (-0.019 m) ALWAYS seals it!
    depth = np.full_like(t, 0.032)

    tip = center[-1]
    tip_dir = center[-1] - center[-3]
    tip_dir /= max(np.linalg.norm(tip_dir), 1e-9)
    tperp = np.array([-tip_dir[1], tip_dir[0]])
    ext_main = subdivide_jagged(
        [
            tip,
            tip + tip_dir * 0.065 + tperp * rng.uniform(-0.015, 0.015),
            tip + tip_dir * 0.145 + tperp * rng.uniform(-0.024, 0.024),
        ],
        depth=4,
        amp=0.075,
        rng=rng,
    )
    fork_pt = ext_main[len(ext_main) // 3]
    fork_dir = tip_dir * 0.72 + tperp * rng.choice([-1.0, 1.0]) * 0.69
    fork_dir /= np.linalg.norm(fork_dir)
    ext_fork = subdivide_jagged(
        [fork_pt, fork_pt + fork_dir * 0.045, fork_pt + fork_dir * 0.085],
        depth=3,
        amp=0.07,
        rng=rng,
    )
    return {
        "left": left,
        "right": right,
        "hw": hw,
        "depth": depth,
        "exts": [ext_main, ext_fork],
    }


def build_master_fractures():
    master_step = 0.0012
    rng = np.random.default_rng(202708)

    raw_c1a = subdivide_jagged(
        [(-0.50, -0.17), (-0.33, -0.10), (-0.15, -0.02), (0.01, 0.03)], depth=4, amp=0.072, rng=rng
    )
    raw_c1b = subdivide_jagged(
        [(0.01, 0.03), (0.16, 0.08), (0.33, 0.14), (0.50, 0.21)], depth=4, amp=0.068, rng=rng
    )
    raw_c2 = subdivide_jagged(
        [(0.01, 0.03), (0.10, -0.12), (0.21, -0.29), (0.31, -0.50)], depth=4, amp=0.070, rng=rng
    )

    c1a, _, s1a, l1a = resample_with_attrs(raw_c1a, [], master_step)
    c1b, _, s1b, l1b = resample_with_attrs(raw_c1b, [], master_step)
    c2, _, s2, l2 = resample_with_attrs(raw_c2, [], master_step)
    c1a[0, 0], c1b[-1, 0], c2[-1, 1] = -0.50, 0.50, -0.50

    t1a = s1a / l1a
    hw1a = (
        0.0014
        + 0.0145 * (t1a ** 2.1)
        + 0.0038 * np.exp(-((t1a - 0.66) / 0.11) ** 2)
        + 0.0016 * np.sin(t1a * 21.0) ** 2
    )
    t1b = s1b / l1b
    hw1b = (
        0.0013
        + 0.0142 * ((1.0 - t1b) ** 1.9)
        + 0.0032 * np.exp(-((t1b - 0.34) / 0.10) ** 2)
        + 0.0014 * np.sin(t1b * 23.0 + 1.0) ** 2
    )
    t2 = s2 / l2
    hw2 = (
        0.0014
        + 0.0128 * ((1.0 - t2) ** 1.75)
        + 0.0030 * np.exp(-((t2 - 0.30) / 0.13) ** 2)
        + 0.0015 * np.sin(t2 * 19.0 + 0.5) ** 2
    )

    c1a_N, w1a_N = offset_master_curve(c1a, hw1a, +1, np.random.default_rng(11), 0.22)
    c1a_S, w1a_S = offset_master_curve(c1a, hw1a, -1, np.random.default_rng(12), 0.22)
    c1b_N, w1b_N = offset_master_curve(c1b, hw1b, +1, np.random.default_rng(13), 0.22)
    c1b_S, w1b_S = offset_master_curve(c1b, hw1b, -1, np.random.default_rng(14), 0.22)
    c2_E, w2_E = offset_master_curve(c2, hw2, +1, np.random.default_rng(15), 0.22)
    c2_W, w2_W = offset_master_curve(c2, hw2, -1, np.random.default_rng(16), 0.22)

    c1a_N[0, 0] = c1a_S[0, 0] = -0.50
    c1b_N[-1, 0] = c1b_S[-1, 0] = 0.50
    c2_E[-1, 1] = c2_W[-1, 1] = -0.50

    trim_k = int(round(0.014 / master_step))
    aN, bN = c1a_N[:-trim_k], c1b_N[trim_k:]
    bridge_N = subdivide_jagged(
        [aN[-1], 0.5 * (aN[-1] + bN[0]) + np.array([0.005, 0.012]), bN[0]],
        depth=3,
        amp=0.10,
        rng=np.random.default_rng(91),
    )
    bridge_N, _, _, _ = resample_with_attrs(bridge_N, [], master_step)
    north_crack = np.vstack((aN, bridge_N[1:-1], bN))
    north_hw = np.r_[w1a_N[: len(aN)], np.full(len(bridge_N) - 2, 0.016), w1b_N[trim_k:]]

    trim_se = int(round(0.018 / master_step))
    se_c2, se_c1b = c2_E[trim_se:][::-1], c1b_S[trim_se:]
    se_hw2, se_hw1b = w2_E[trim_se:][::-1], w1b_S[trim_se:]
    bridge_SE = subdivide_jagged(
        [se_c2[-1], 0.5 * (se_c2[-1] + se_c1b[0]) + np.array([0.008, -0.007]), se_c1b[0]],
        depth=3,
        amp=0.10,
        rng=np.random.default_rng(92),
    )
    bridge_SE, _, _, _ = resample_with_attrs(bridge_SE, [], master_step)

    idx_p1 = int(np.argmin(np.abs(s1a - (l1a - 0.088))))
    idx_p2 = int(np.argmin(np.abs(s2 - 0.078)))
    p1_base, p2_base = c1a_S[idx_p1], c2_W[idx_p2]
    raw_c3 = subdivide_jagged(
        [p1_base, 0.5 * (p1_base + p2_base) + np.array([-0.014, -0.012]), p2_base],
        depth=3,
        amp=0.085,
        rng=np.random.default_rng(202799),
    )
    c3, _, s3, l3 = resample_with_attrs(raw_c3, [], master_step)
    hw3 = np.full(len(c3), 0.0038) + 0.0012 * np.sin(s3 / max(l3, 1e-6) * math.pi)
    c3_chip, w3_chip = offset_master_curve(c3, hw3, +1, np.random.default_rng(17), 0.16)
    c3_sw, w3_sw = offset_master_curve(c3, hw3, -1, np.random.default_rng(18), 0.16)

    t_sw = int(round(0.009 / master_step))
    t_k = int(round(0.018 / master_step))
    sw_c1a, sw_hw1a = c1a_S[: idx_p1 - t_sw], w1a_S[: idx_p1 - t_sw]
    sw_c2, sw_hw2 = c2_W[idx_p2 + t_sw :], w2_W[idx_p2 + t_sw :]

    chip_top = c1a_S[idx_p1 + t_sw : len(c1a_S) - t_k]
    chip_right = c2_W[t_k : idx_p2 - t_sw]
    chip_diag = c3_chip[t_sw : len(c3_chip) - t_sw][::-1]
    chip_hw = np.r_[
        w1a_S[idx_p1 + t_sw : len(c1a_S) - t_k],
        w2_W[t_k : idx_p2 - t_sw],
        w3_chip[t_sw : len(c3_chip) - t_sw][::-1],
    ]

    all_hairline_exts = []

    def insert_notch(curve, hw_c, frac_idx, notch_dir, length, start_hw, seed_n):
        rng_n = np.random.default_rng(seed_n)
        idx = int(frac_idx * (len(curve) - 1))
        half_span = max(2, int(round(start_hw * 1.25 / master_step)))
        i0 = max(4, idx - half_span)
        i1 = min(len(curve) - 5, idx + half_span)
        base = 0.5 * (curve[i0] + curve[i1])
        notch = make_master_hairline_notch(base, notch_dir, length, start_hw, master_step, rng_n)
        all_hairline_exts.extend(notch["exts"])
        tang = curve[i1] - curve[i0]
        cross = tang[0] * notch_dir[1] - tang[1] * notch_dir[0]
        if cross > 0:
            s_in, s_out = notch["left"][1:], notch["right"][1:-1][::-1]
        else:
            s_in, s_out = notch["right"][1:], notch["left"][1:-1][::-1]
        hw_in, hw_out = notch["hw"][1:], notch["hw"][1:-1][::-1]
        d_in, d_out = notch["depth"][1:], notch["depth"][1:-1][::-1]
        new_c = np.vstack((curve[: i0 + 1], s_in, s_out, curve[i1:]))
        new_hw = np.r_[hw_c[: i0 + 1], hw_in, hw_out, hw_c[i1:]]
        depth_c = np.r_[np.full(i0 + 1, 0.036), d_in, d_out, np.full(len(curve) - i1, 0.036)]
        return new_c, new_hw, depth_c

    north_crack, north_hw, north_depth = insert_notch(
        north_crack, north_hw, 0.36, (0.16, 0.987), 0.29, 0.0072, 301
    )
    se_c1b_n, se_hw1b_n, se_d1b_n = insert_notch(
        se_c1b, se_hw1b, 0.40, (-0.24, -0.97), 0.23, 0.0050, 302
    )
    sw_c1a_n, sw_hw1a_n, sw_d1a_n = insert_notch(
        sw_c1a, sw_hw1a, 0.50, (0.20, -0.98), 0.21, 0.0044, 303
    )

    se_crack = np.vstack((se_c2, bridge_SE[1:-1], se_c1b_n))
    se_hw = np.r_[se_hw2, np.full(len(bridge_SE) - 2, 0.015), se_hw1b_n]
    se_depth = np.r_[np.full(len(se_c2) + len(bridge_SE) - 2, 0.036), se_d1b_n]

    sw_crack = np.vstack((sw_c1a_n, c3_sw[t_sw : len(c3_sw) - t_sw], sw_c2))
    sw_hw = np.r_[sw_hw1a_n, w3_sw[t_sw : len(c3_sw) - t_sw], sw_hw2]
    sw_depth = np.r_[sw_d1a_n, np.full(len(c3_sw) - 2 * t_sw, 0.036), np.full(len(sw_c2), 0.036)]

    chip_poly = np.vstack((chip_top, chip_right, chip_diag))
    chip_depth = np.full(len(chip_poly), 0.036)

    return {
        "Slab_N": (north_crack, north_hw, north_depth, [(0.50, 0.50), (-0.50, 0.50)], +0.0020, (0.0022, 0.0014)),
        "Slab_SW": (sw_crack, sw_hw, sw_depth, [(-0.50, -0.50)], 0.0, (-0.0012, 0.0010)),
        "Slab_SE": (se_crack, se_hw, se_depth, [(0.50, -0.50)], -0.0026, (-0.0026, -0.0028)),
        "Slab_Chip": (chip_poly, chip_hw, chip_depth, [], -0.0058, (0.040, -0.032)),
    }, all_hairline_exts


def sample_slabs_from_master(master_dict, crack_step):
    def outer_edge(p0, p1, step=0.045):
        n = max(1, int(round(np.linalg.norm(np.array(p1) - np.array(p0)) / step)))
        t = np.linspace(0.0, 1.0, n + 1)[1:-1]
        return np.array([np.array(p0) * (1 - u) + np.array(p1) * u for u in t])

    slabs = []
    for name, (m_pts, m_hw, m_dep, corners, z_off, tilt) in master_dict.items():
        if name == "Slab_Chip":
            closed = np.vstack((m_pts, m_pts[0:1]))
            hw_cl = np.r_[m_hw, m_hw[0]]
            dep_cl = np.r_[m_dep, m_dep[0]]
            pts_r, (hw_r, dep_r), _, _ = resample_with_attrs(closed, [hw_cl, dep_cl], crack_step)
            pts_r, hw_r, dep_r = pts_r[:-1], hw_r[:-1], dep_r[:-1]
            outer_pts = np.empty((0, 2))
        else:
            pts_r, (hw_r, dep_r), _, _ = resample_with_attrs(m_pts, [m_hw, m_dep], crack_step)
            outer_list = []
            prev = pts_r[-1]
            for c in corners:
                e = outer_edge(prev, c)
                if len(e):
                    outer_list.append(e)
                outer_list.append(np.array([c]))
                prev = c
            e = outer_edge(prev, pts_r[0])
            if len(e):
                outer_list.append(e)
            outer_pts = np.vstack(outer_list) if outer_list else np.empty((0, 2))

        poly = np.vstack((pts_r, outer_pts)) if len(outer_pts) else pts_r.copy()
        is_crack = np.r_[np.ones(len(pts_r), dtype=bool), np.zeros(len(outer_pts), dtype=bool)]
        hws = np.r_[hw_r, np.zeros(len(outer_pts))]
        depths = np.r_[dep_r, np.full(len(outer_pts), 0.036)]

        area = 0.5 * np.sum(poly[:, 0] * np.roll(poly[:, 1], -1) - poly[:, 1] * np.roll(poly[:, 0], -1))
        if area < 0:
            poly = poly[::-1]
            is_crack = is_crack[::-1]
            hws = hws[::-1]
            depths = depths[::-1]

        slabs.append({
            "name": name,
            "poly": poly,
            "is_crack": is_crack,
            "hw": hws,
            "depth": depths,
            "z_off": z_off,
            "tilt": tilt,
        })
    return slabs


# ---------------------------------------------------------------------------
# 3. 3D Slab Geometry (Top via CDT + Angular Concrete Fracture Wall, NO rope waves!)
# ---------------------------------------------------------------------------

def slab_base_z(x, y, slab):
    return slab["z_off"] + slab["tilt"][0] * x + slab["tilt"][1] * y


def evaluate_top_geometry(x, y, slab, scans, high, hairline_exts, crack_seg_a, crack_seg_b):
    z0 = slab_base_z(x, y, slab)
    u = (x + 0.5) / 1.15 + 0.13
    v = (y + 0.5) / 1.15 + 0.27
    disp_scan = sample_tile(scans["disp"], u, v)
    d_norm = (disp_scan - 0.5) * 2.0

    n_micro = fbm_3d(x, y, np.zeros_like(x), base_scale=38.0, octaves=3, seed=41)
    n_med = fbm_3d(x, y, np.zeros_like(x), base_scale=11.0, octaves=3, seed=42)
    w_f1, w_edge, w_cid, *_ = worley_3d(x, y, np.zeros_like(x), scale=95.0, seed=777)

    # Crisp Orisune slab joints
    joint_h = np.abs(y - 0.19 + n_micro * 0.00055)
    joint_v = np.where(y > 0.19, np.abs(x + 0.22 + n_micro * 0.00055), 1.0)
    d_joint = np.minimum(joint_h, joint_v)
    joint_groove = np.clip(1.0 - (d_joint - 0.0010) / 0.0028, 0.0, 1.0)
    joint_groove = joint_groove * joint_groove * (3.0 - 2.0 * joint_groove)

    pts_xy = np.column_stack((x, y))
    d_crack = dist_to_segments(pts_xy, crack_seg_a, crack_seg_b)

    # Crisp, tiny granular edge chipping ONLY within 3-6 mm of the fracture lip (no smooth pale spall patches!)
    _, _, cid_sp, *_ = worley_3d(x, y, np.zeros_like(x), scale=120.0, seed=911)
    spall_mask = np.clip((0.0055 + 0.0025 * (cid_sp - 0.5) - d_crack) * 400.0, 0.0, 1.0) * np.clip((cid_sp - 0.58) * 18.0, 0.0, 1.0)

    hair_groove = np.zeros_like(x, dtype=np.float32)
    if hairline_exts:
        ha = np.vstack([e[:-1] for e in hairline_exts])
        hb = np.vstack([e[1:] for e in hairline_exts])
        d_hair = dist_to_segments(pts_xy, ha, hb)
        hair_groove = np.clip(1.0 - d_hair / 0.0015, 0.0, 1.0).astype(np.float32)

    lip_chip = (
        np.clip(1.0 - d_crack / 0.0026, 0.0, 1.0)
        * np.clip(0.3 + n_micro * 0.6 + (0.32 - w_edge) * 1.6, 0.0, 1.0)
    )

    if high:
        dz = (
            d_norm * 0.00095
            + n_med * 0.00055
            + n_micro * 0.00022
            - joint_groove * 0.0042
            - hair_groove * 0.0028
            - lip_chip * 0.0011
            - spall_mask * (0.0018 + (0.45 - w_f1) * 0.0010 + n_micro * 0.0005)
        )
    else:
        dz = -joint_groove * 0.0038

    z = z0 + dz
    rim_dust = np.clip(1.0 - (d_crack + n_med * 0.0022) / 0.0075, 0.0, 1.0) * 0.32
    mask = np.column_stack((spall_mask * 0.55, joint_groove, hair_groove, rim_dust)).astype(np.float32)
    return z, mask


def evaluate_wall_geometry(bx, by, bz_top, depth_frac, depth_max, nx, ny, hw, scans, high):
    """True angular broken concrete fracture wall: planar rock facets + discrete gravel pebbles + sockets.

    Explicitly avoids smooth wavy FBM bands or horizontal rope-like ridges!
    """
    d = depth_frac * depth_max
    z = bz_top - d

    # 1. Macro angular cleavage planes (Voronoi cells ~22 mm: each cell is a flat tilted fracture facet!)
    f1_mac, edge_mac, cid_mac, rx_m, ry_m, rz_m = worley_3d(bx, by, z, scale=46.0, seed=611)
    # 2. Secondary brittle chips (~9 mm)
    f1_chp, edge_chp, cid_chp, rx_c, ry_c, rz_c = worley_3d(bx, by, z, scale=110.0, seed=612)
    # 3. Discrete coarse & medium gravel aggregates (3.5-6.5 mm): ONLY ~26% of area, rest is rough cement mortar!
    f1_g1, _, cid_g1, *_ = worley_3d(bx, by, z, scale=165.0, seed=613)
    f1_g2, _, cid_g2, *_ = worley_3d(bx, by, z, scale=310.0, seed=614)
    # 4. Real 3D triplanar sample of CC0 concrete scan displacement for natural photographic micro-grain!
    u_tri = (bx + by) * 2.4 + 0.17
    v_tri = z * 2.4 + 0.31
    scan_d = (sample_tile(scans["disp"], u_tri, v_tri) - 0.5) * 2.0

    # Crisp top lip: 0 at d=0, ramps cleanly over 1.2 mm
    lip_ramp = np.clip(d / 0.0014, 0.0, 1.0)
    batter = 0.040 * d

    if high:
        # Flat tilted cleavage facets: each Voronoi cell gets a random tilt (rx, ry, rz) & slight step offset
        # -> produces crisp, blocky, irregular broken concrete faces instead of horizontal rope waves!
        tilt_a = (cid_mac - 0.5) * 1.4
        tilt_b = ((cid_mac * 7.31) % 1.0 - 0.5) * 1.4
        # Smooth only the sharpest 0.08 edge transition so mesh triangles stay clean
        edge_soft = np.clip(edge_mac / 0.09, 0.0, 1.0)
        macro_plane = ((cid_mac - 0.5) * 0.0028 + (rx_m * tilt_a + rz_m * tilt_b) * 0.0018) * (0.35 + 0.65 * edge_soft)

        # Secondary crisp brittle step chips
        chip_edge_soft = np.clip(edge_chp / 0.10, 0.0, 1.0)
        med_chip = ((cid_chp - 0.5) * 0.0015 + (ry_c - rz_c) * 0.0007) * (0.35 + 0.65 * chip_edge_soft)

        # Discrete angular gravel aggregates (only where cell_id selects a stone & inside pebble radius 0.30!)
        has_stone1 = (cid_g1 < 0.32) | (cid_g1 > 0.78)
        prof1 = np.clip(1.0 - (f1_g1 / 0.29) ** 2.4, 0.0, 1.0) * has_stone1.astype(np.float32)
        # 60% protruding crushed gravel, 40% concave socket where gravel pulled out into opposite wall!
        sign1 = np.where(cid_g1 < 0.32, 1.0, -0.92).astype(np.float32)
        agg1 = prof1 * sign1 * 0.0019

        has_stone2 = (cid_g2 < 0.28) | (cid_g2 > 0.80)
        prof2 = np.clip(1.0 - (f1_g2 / 0.28) ** 2.2, 0.0, 1.0) * has_stone2.astype(np.float32)
        sign2 = np.where(cid_g2 < 0.28, 1.0, -0.85).astype(np.float32)
        agg2 = prof2 * sign2 * 0.00105

        # Isotropic photographic concrete mortar grit
        mortar_grit = scan_d * 0.00055

        raw_off = batter + lip_ramp * (macro_plane + med_chip + agg1 + agg2 + mortar_grit)
    else:
        raw_off = batter

    max_inward = np.maximum(0.0002, hw * 0.44)
    off = np.clip(raw_off, -0.0044, max_inward)

    px = bx + nx * off
    py = by + ny * off

    # Encode aggregate presence cleanly into SurfMask.G (0.5 = mortar, >0.65 = protruding pebble, <0.35 = socket)
    agg_signal = np.clip(0.5 + 0.45 * (prof1 * sign1 + 0.6 * prof2 * sign2) if high else np.full_like(d, 0.5), 0.0, 1.0)
    depth_norm = np.clip(d / 0.028, 0.0, 1.0)
    mask = np.column_stack((
        np.ones_like(d, dtype=np.float32),
        agg_signal.astype(np.float32),
        depth_norm.astype(np.float32),
        np.ones_like(d, dtype=np.float32),
    ))
    return px, py, z, mask


def build_slab_mesh(slab, scans, high, hairline_exts, wall_uv_packer):
    poly = slab["poly"]
    is_crack = slab["is_crack"]
    hw = slab["hw"]
    depth_arr = slab["depth"]
    n_b = len(poly)

    c_a, c_b = [], []
    for i in range(n_b):
        j = (i + 1) % n_b
        if is_crack[i] and is_crack[j]:
            c_a.append(poly[i])
            c_b.append(poly[j])
    crack_seg_a = np.array(c_a, dtype=np.float64)
    crack_seg_b = np.array(c_b, dtype=np.float64)

    xmin, ymin = poly.min(axis=0)
    xmax, ymax = poly.max(axis=0)

    if high:
        gx = np.arange(xmin + 0.002, xmax, 0.0020)
        gy = np.arange(ymin + 0.002, ymax, 0.0020)
        xx, yy = np.meshgrid(gx, gy)
        cand = np.column_stack((xx.ravel(), yy.ravel()))
        cand = cand[point_in_poly(cand[:, 0], cand[:, 1], poly)]
        d_c = dist_to_segments(cand, crack_seg_a, crack_seg_b)
        d_j = np.minimum(np.abs(cand[:, 1] - 0.19), np.where(cand[:, 1] > 0.19, np.abs(cand[:, 0] + 0.22), 1.0))
        d_h = np.full(len(cand), 1.0)
        if hairline_exts:
            ha = np.vstack([e[:-1] for e in hairline_exts])
            hb = np.vstack([e[1:] for e in hairline_exts])
            d_h = dist_to_segments(cand, ha, hb)
        near = (d_c < 0.055) | (d_j < 0.016) | (d_h < 0.014)
        ix = np.round((cand[:, 0] - xmin) / 0.0020).astype(np.int64)
        iy = np.round((cand[:, 1] - ymin) / 0.0020).astype(np.int64)
        keep_far = ((ix % 2) == 0) & ((iy % 2) == 0)
        d_bound = dist_to_segments(cand, poly, np.roll(poly, -1, axis=0))
        inner_pts = cand[(near | keep_far) & (d_bound > 0.0011)]
    else:
        gx = np.arange(xmin + 0.014, xmax, 0.018)
        gy = np.arange(ymin + 0.014, ymax, 0.018)
        xx, yy = np.meshgrid(gx, gy)
        cand = np.column_stack((xx.ravel(), yy.ravel()))
        jx = np.arange(xmin + 0.01, xmax, 0.022)
        j_pts = np.vstack([np.column_stack((jx, np.full_like(jx, 0.19 + o))) for o in (-0.004, 0.0, 0.004)])
        jy = np.arange(0.195, ymax, 0.022)
        if len(jy):
            jv_pts = np.vstack([np.column_stack((np.full_like(jy, -0.22 + o), jy)) for o in (-0.004, 0.0, 0.004)])
            cand = np.vstack((cand, j_pts, jv_pts))
        else:
            cand = np.vstack((cand, j_pts))
        cand = cand[point_in_poly(cand[:, 0], cand[:, 1], poly)]
        d_c = dist_to_segments(cand, crack_seg_a, crack_seg_b)
        d_j = np.minimum(np.abs(cand[:, 1] - 0.19), np.where(cand[:, 1] > 0.19, np.abs(cand[:, 0] + 0.22), 1.0))
        d_bound = dist_to_segments(cand, poly, np.roll(poly, -1, axis=0))
        ix = np.round((cand[:, 0] - xmin) / 0.018).astype(np.int64)
        iy = np.round((cand[:, 1] - ymin) / 0.018).astype(np.int64)
        coarse = ((ix % 2) == 0) & ((iy % 2) == 0)
        inner_pts = cand[((d_c < 0.044) | (d_j < 0.006) | coarse) & (d_bound > 0.0052)]

    cdt_verts = [Vector((float(p[0]), float(p[1]))) for p in poly] + [
        Vector((float(p[0]), float(p[1]))) for p in inner_pts
    ]
    cdt_edges = [(i, (i + 1) % n_b) for i in range(n_b)]
    cdt_faces = [list(range(n_b))]
    out_v, _, out_f, _, _, _ = delaunay_2d_cdt(cdt_verts, cdt_edges, cdt_faces, 3, 1e-6)

    top_xy = np.array([(v.x, v.y) for v in out_v], dtype=np.float64)
    top_z, top_mask = evaluate_top_geometry(
        top_xy[:, 0], top_xy[:, 1], slab, scans, high, hairline_exts, crack_seg_a, crack_seg_b
    )

    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    mask_layer = bm.loops.layers.color.new("SurfMask")

    bm_top_verts = [
        bm.verts.new((float(top_xy[i, 0]), float(top_xy[i, 1]), float(top_z[i])))
        for i in range(len(top_xy))
    ]
    bm.verts.ensure_lookup_table()

    uv_nudge = {
        "Slab_N": (0.000, 0.007),
        "Slab_SW": (-0.006, -0.006),
        "Slab_SE": (0.007, -0.006),
        "Slab_Chip": (-0.002, -0.001),
    }[slab["name"]]

    def top_uv(x, y):
        # Maps [-0.5, 0.5]^2 into [0.022, 0.702] x [0.264, 0.944] -> 0.68 UV/m (~1390 px/m!)
        return (float(0.022 + (x + 0.5) * 0.68 + uv_nudge[0]), float(0.264 + (y + 0.5) * 0.68 + uv_nudge[1]))

    for f_idx in out_f:
        if len(f_idx) < 3:
            continue
        f_verts = [bm_top_verts[i] for i in f_idx]
        v0, v1, v2 = f_verts[0].co, f_verts[1].co, f_verts[2].co
        if (v1 - v0).cross(v2 - v0).z < 0:
            f_verts.reverse()
            f_idx = list(reversed(f_idx))
        try:
            face = bm.faces.new(f_verts)
        except ValueError:
            continue
        face.smooth = True
        for loop, vi in zip(face.loops, f_idx):
            loop[uv_layer].uv = top_uv(top_xy[vi, 0], top_xy[vi, 1])
            m = top_mask[vi]
            loop[mask_layer] = (float(m[0]), float(m[1]), float(m[2]), float(m[3]))

    edge_nx = np.zeros(n_b, dtype=np.float64)
    edge_ny = np.zeros(n_b, dtype=np.float64)
    for i in range(n_b):
        t = poly[(i + 1) % n_b] - poly[(i - 1) % n_b]
        tl = math.hypot(t[0], t[1])
        if tl > 1e-9:
            edge_nx[i] = t[1] / tl
            edge_ny[i] = -t[0] / tl

    b_top_idx = [
        int(np.argmin((top_xy[:, 0] - poly[i, 0]) ** 2 + (top_xy[:, 1] - poly[i, 1]) ** 2))
        for i in range(n_b)
    ]

    crack_edge_flags = [bool(is_crack[i] and is_crack[(i + 1) % n_b]) for i in range(n_b)]
    chains = []
    if all(crack_edge_flags):
        chains.append((list(range(n_b)) + [0], True))
    else:
        visited = [False] * n_b
        for i in range(n_b):
            if crack_edge_flags[i] and not crack_edge_flags[(i - 1) % n_b]:
                chain = [i]
                cur = i
                while crack_edge_flags[cur] and not visited[cur]:
                    visited[cur] = True
                    nxt = (cur + 1) % n_b
                    chain.append(nxt)
                    cur = nxt
                chains.append((chain, False))

    if high:
        # 32 vertical rings (~1.1 mm spacing) for razor-sharp angular rock facets
        depth_fracs = np.concatenate((
            np.array([0.0, 0.012, 0.028, 0.048, 0.072]),
            np.linspace(0.10, 1.0, 28),
        ))
    else:
        depth_fracs = np.array([0.0, 0.042, 0.25, 0.60, 1.0])

    n_rings = len(depth_fracs)

    for chain, is_closed in chains:
        m = len(chain)
        pts_c = poly[chain]
        seg_lens = np.linalg.norm(np.diff(pts_c, axis=0), axis=1)
        s_along = np.r_[0.0, np.cumsum(seg_lens)]
        total_len = float(s_along[-1])
        # Strict 1:1 isotropic UV packing (uv_scale_u == uv_scale_v!) -> ZERO horizontal rope stretching!
        uv_u0, uv_v0, uv_scale = wall_uv_packer(total_len)

        bx, by = pts_c[:, 0], pts_c[:, 1]
        bz = np.array([top_z[b_top_idx[idx]] for idx in chain], dtype=np.float64)
        nx, ny = edge_nx[chain], edge_ny[chain]
        hw_c = hw[chain]
        dmax_c = np.maximum(depth_arr[chain], 0.028)

        ring_verts, ring_masks = [], []
        for r_i, df in enumerate(depth_fracs):
            px, py, pz, wmask = evaluate_wall_geometry(bx, by, bz, df, dmax_c, nx, ny, hw_c, scans, high)
            if r_i == 0:
                verts_row = [bm_top_verts[b_top_idx[idx]] for idx in chain]
            else:
                if is_closed:
                    verts_row = [bm.verts.new((float(px[k]), float(py[k]), float(pz[k]))) for k in range(m - 1)]
                    verts_row.append(verts_row[0])
                else:
                    verts_row = [bm.verts.new((float(px[k]), float(py[k]), float(pz[k]))) for k in range(m)]
            ring_verts.append(verts_row)
            ring_masks.append(wmask)

        for r_i in range(n_rings - 1):
            for k in range(m - 1):
                v00, v01 = ring_verts[r_i][k], ring_verts[r_i][k + 1]
                v11, v10 = ring_verts[r_i + 1][k + 1], ring_verts[r_i + 1][k]
                if len({v00, v01, v11, v10}) < 3:
                    continue
                try:
                    face = bm.faces.new((v00, v10, v11, v01))
                except ValueError:
                    continue
                face.smooth = True
                u0 = uv_u0 + s_along[k] * uv_scale
                u1 = uv_u0 + s_along[k + 1] * uv_scale
                vv0 = uv_v0 + depth_fracs[r_i] * dmax_c[k] * uv_scale
                vv1 = uv_v0 + depth_fracs[r_i] * dmax_c[k + 1] * uv_scale
                vv0b = uv_v0 + depth_fracs[r_i + 1] * dmax_c[k] * uv_scale
                vv1b = uv_v0 + depth_fracs[r_i + 1] * dmax_c[k + 1] * uv_scale
                uvs = [(u0, vv0), (u0, vv0b), (u1, vv1b), (u1, vv1)]
                ms = [
                    ring_masks[r_i][k],
                    ring_masks[r_i + 1][k],
                    ring_masks[r_i + 1][k + 1],
                    ring_masks[r_i][k + 1],
                ]
                for loop, uv_p, mm in zip(face.loops, uvs, ms):
                    loop[uv_layer].uv = (float(uv_p[0]), float(uv_p[1]))
                    loop[mask_layer] = (float(mm[0]), float(mm[1]), float(mm[2]), float(mm[3]))

    # Outer 1x1 m perimeter cut face of the test block: clean neutral cut-concrete UV patch (no stretched stripes!)
    outer_edges = [i for i in range(n_b) if not crack_edge_flags[i]]
    if outer_edges:
        bot_map = {}
        for i in range(n_b):
            if not crack_edge_flags[i] or not crack_edge_flags[(i - 1) % n_b]:
                tv = bm_top_verts[b_top_idx[i]]
                bot_map[i] = bm.verts.new((tv.co.x, tv.co.y, -0.036))
        for i in outer_edges:
            j = (i + 1) % n_b
            v00, v01 = bm_top_verts[b_top_idx[i]], bm_top_verts[b_top_idx[j]]
            v10, v11 = bot_map[i], bot_map[j]
            try:
                face = bm.faces.new((v00, v10, v11, v01))
            except ValueError:
                continue
            face.smooth = False
            v_uv0 = 0.264 + (v00.co.y + 0.5) * 0.68
            v_uv1 = 0.264 + (v01.co.y + 0.5) * 0.68
            if abs(v_uv1 - v_uv0) < 1e-4:
                v_uv0 = 0.264 + (v00.co.x + 0.5) * 0.68
                v_uv1 = 0.264 + (v01.co.x + 0.5) * 0.68
            for loop, uvp in zip(face.loops, [(0.002, v_uv0), (0.012, v_uv0), (0.012, v_uv1), (0.002, v_uv1)]):
                loop[uv_layer].uv = uvp
                # Mark outer cut face as wall concrete core so it reads as clean cut stone, never wood!
                loop[mask_layer] = (1.0, 0.5, 0.3, 1.0)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(slab["name"] + ("_High" if high else "_Low"))
    bm.to_mesh(mesh)

    cage_mesh = None
    if not high:
        cage_bm = bm.copy()
        cage_bm.normal_update()
        crack_pts_xy = poly[is_crack]
        crack_hws = hw[is_crack]
        for v in cage_bm.verts:
            d2 = (crack_pts_xy[:, 0] - v.co.x) ** 2 + (crack_pts_xy[:, 1] - v.co.y) ** 2
            j_near = int(np.argmin(d2))
            dist_c = math.sqrt(float(d2[j_near]))
            loc_hw = float(crack_hws[j_near])
            if dist_c < 0.012:
                ext = min(0.0044, max(0.00035, loc_hw * 0.44))
            else:
                ext = 0.0044
            v.co += v.normal * ext
        cage_mesh = bpy.data.meshes.new(slab["name"] + "_Cage")
        cage_bm.to_mesh(cage_mesh)
        cage_bm.free()

    bm.free()
    return mesh, cage_mesh


# ---------------------------------------------------------------------------
# 4. Sculpted Dry Dust & Sand Crack Bed + Matte Angular Concrete Splitt Rubble
# ---------------------------------------------------------------------------

def build_bed_and_rubble(slabs, high):
    all_a, all_b = [], []
    for s in slabs:
        p, ic = s["poly"], s["is_crack"]
        for i in range(len(p)):
            j = (i + 1) % len(p)
            if ic[i] and ic[j]:
                all_a.append(p[i])
                all_b.append(p[j])
    seg_a, seg_b = np.array(all_a, dtype=np.float64), np.array(all_b, dtype=np.float64)

    # Denser Low-Poly bed (120x120 -> ~8mm cells ONLY kept inside cracks -> real dust drifts, zero smooth trough!)
    n_bed = 300 if high else 110
    xs, ys = np.linspace(-0.498, 0.498, n_bed), np.linspace(-0.498, 0.498, n_bed)
    xx, yy = np.meshgrid(xs, ys)
    flat_x, flat_y = xx.ravel(), yy.ravel()

    in_any = np.zeros(len(flat_x), dtype=bool)
    for s in slabs:
        in_any |= point_in_poly(flat_x, flat_y, s["poly"])
    d_wall = dist_to_segments(np.column_stack((flat_x, flat_y)), seg_a, seg_b)

    # Sculpted irregular dust drifts piling up in corners & along wall bases!
    n_drift = fbm_3d(flat_x, flat_y, np.zeros_like(flat_x), base_scale=16.0, octaves=3, seed=811)
    n_mound = fbm_3d(flat_x, flat_y, np.zeros_like(flat_x), base_scale=58.0, octaves=3, seed=812)
    f1_s, _, _, *_ = worley_3d(flat_x, flat_y, np.zeros_like(flat_x), scale=220.0, seed=813)

    # Dust drifts noticeably higher against crack walls & in knot corners (-16..-22 mm), so light hits dry dust!
    wall_bank = np.exp(-((d_wall / 0.007) ** 2)) * (0.0038 + 0.0014 * n_drift)
    # Extra corner dust accumulation around the dropped chip & central knot
    corner_pile = np.exp(-(((flat_x - 0.01) ** 2 + (flat_y - 0.01) ** 2) / (0.09 ** 2))) * 0.0022
    if high:
        bed_z = -0.0205 + wall_bank + corner_pile + n_drift * 0.0028 + n_mound * 0.0012 + (0.45 - f1_s) * 0.0009
    else:
        bed_z = -0.0205 + wall_bank + corner_pile + n_drift * 0.0024 + n_mound * 0.0008

    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    mask_layer = bm.loops.layers.color.new("SurfMask")

    # Keep bed faces inside open gaps + 20 mm under walls -> 100% sealed underneath every hairline!
    keep_v = (~in_any) | (d_wall < 0.022)
    v_map = {
        int(idx): bm.verts.new((float(flat_x[idx]), float(flat_y[idx]), float(bed_z[idx])))
        for idx in np.flatnonzero(keep_v)
    }

    def bed_uv(x, y):
        # Generous bed UV column: U in [0.735, 0.990], V in [0.255, 0.725] -> ~520 px/m + 520 baked 3D grains!
        return (float(0.736 + (x + 0.5) * 0.252), float(0.256 + (y + 0.5) * 0.465))

    for iy in range(n_bed - 1):
        r0, r1 = iy * n_bed, (iy + 1) * n_bed
        for ix in range(n_bed - 1):
            ids = (r0 + ix, r0 + ix + 1, r1 + ix + 1, r1 + ix)
            if all(i in v_map for i in ids):
                try:
                    face = bm.faces.new([v_map[i] for i in ids])
                except ValueError:
                    continue
                face.smooth = True
                for loop, vi in zip(face.loops, ids):
                    loop[uv_layer].uv = bed_uv(flat_x[vi], flat_y[vi])
                    loop[mask_layer] = (0.5, 0.0, 0.0, 0.0)

    # Strictly orient open bed faces +Z (NEVER call recalc_face_normals across open bed sheet!)
    bm.normal_update()
    for f in bm.faces:
        if f.normal.z < 0:
            f.normal_flip()

    # Deterministic rubble placement grid strictly inside open gaps
    grid_n = 220
    gxs, gys = np.linspace(-0.46, 0.46, grid_n), np.linspace(-0.46, 0.46, grid_n)
    gxx, gyy = np.meshgrid(gxs, gys)
    g_pts = np.column_stack((gxx.ravel(), gyy.ravel()))
    g_in = np.zeros(len(g_pts), dtype=bool)
    for s in slabs:
        g_in |= point_in_poly(g_pts[:, 0], g_pts[:, 1], s["poly"])
    g_dw = dist_to_segments(g_pts, seg_a, seg_b)

    # Keep large splitt chunks strictly inside wider open gaps (dw > 4.6 mm -> NEVER wedged into narrow 2m hairlines!)
    large_cands = np.flatnonzero((~g_in) & (g_dw > 0.0046))
    fine_cands = np.flatnonzero((~g_in) & (g_dw > 0.0014))

    # Use clean, positive-winding planar UV per splitt chip face (no mirrored negative-winding UVs!)
    # Later, we pack CrackRubble_Low cleanly with Blender's UV smart_project + direct self-bake for 0% black artifacts!
    def add_sharp_splitt(bm_t, uvl, mskl, cx, cy, cz, rx, ry, rz, rot_z, tone, uv_box, subdiv, sink=0.22):
        temp = bmesh.new()
        bmesh.ops.create_icosphere(temp, subdivisions=subdiv, radius=1.0)
        prng = np.random.default_rng(int(abs(cx * 9173 + cy * 17321)) % 100000 + 37)
        planes = []
        for _ in range(7):
            n = prng.normal(0.0, 1.0, 3)
            n /= max(np.linalg.norm(n), 1e-6)
            planes.append((n, prng.uniform(0.46, 0.78)))
        ca, sa = math.cos(rot_z), math.sin(rot_z)
        for v in temp.verts:
            p = np.array([v.co.x, v.co.y, v.co.z], dtype=np.float64)
            for n, d_lim in planes:
                proj = float(np.dot(p, n))
                if proj > d_lim:
                    p = p - n * (proj - d_lim) * 0.94
            if subdiv >= 2:
                p *= 1.0 + prng.uniform(-0.04, 0.04)
            if p[2] < -0.45:
                p[2] = -0.45 + (p[2] + 0.45) * 0.25
            px, py, pz = p[0] * rx, p[1] * ry, p[2] * rz
            v.co = Vector((cx + px * ca - py * sa, cy + px * sa + py * ca, cz + pz + rz * (0.42 - sink)))

        u0, v0, u1, v1 = uv_box
        cell_w = (u1 - u0) / 3.0
        cell_h = (v1 - v0) / 2.0
        pad_u = cell_w * 0.06
        pad_v = cell_h * 0.06
        center_v = Vector((cx, cy, cz + rz * (0.42 - sink)))
        inv_r = 1.0 / max(max(rx, ry, rz) * 2.2, 1e-5)

        v_copy = [bm_t.verts.new(v.co) for v in temp.verts]
        for f in temp.faces:
            nf = bm_t.faces.new([v_copy[v.index] for v in f.verts])
            nf.smooth = False
            nf.normal_update()
            # Choose right-handed tangent basis (t_u, t_v) aligned with face normal -> ALWAYS positive UV winding!
            n_v = nf.normal
            nx_a, ny_a, nz_a = abs(n_v.x), abs(n_v.y), abs(n_v.z)
            if nz_a >= nx_a and nz_a >= ny_a:
                col_i, row_i = 0, (0 if n_v.z >= 0 else 1)
                t_u = Vector((1.0, 0.0, 0.0)) if n_v.z >= 0 else Vector((-1.0, 0.0, 0.0))
                t_v = Vector((0.0, 1.0, 0.0))
            elif nx_a >= ny_a:
                col_i, row_i = 1, (0 if n_v.x >= 0 else 1)
                t_u = Vector((0.0, 1.0, 0.0)) if n_v.x >= 0 else Vector((0.0, -1.0, 0.0))
                t_v = Vector((0.0, 0.0, 1.0))
            else:
                col_i, row_i = 2, (0 if n_v.y >= 0 else 1)
                t_u = Vector((-1.0, 0.0, 0.0)) if n_v.y >= 0 else Vector((1.0, 0.0, 0.0))
                t_v = Vector((0.0, 0.0, 1.0))
            su0 = u0 + col_i * cell_w + pad_u
            su1 = u0 + (col_i + 1) * cell_w - pad_u
            sv0 = v0 + row_i * cell_h + pad_v
            sv1 = v0 + (row_i + 1) * cell_h - pad_v
            for loop in nf.loops:
                rel = loop.vert.co - center_v
                lu = max(0.02, min(0.98, rel.dot(t_u) * inv_r + 0.5))
                lv = max(0.02, min(0.98, rel.dot(t_v) * inv_r + 0.5))
                loop[uvl].uv = (su0 + lu * (su1 - su0), sv0 + lv * (sv1 - sv0))
                loop[mskl] = (0.75, float(tone), 0.0, 0.0)
        temp.free()

    bm_rubble = bmesh.new()
    r_uv = bm_rubble.loops.layers.uv.new("UVMap")
    r_msk = bm_rubble.loops.layers.color.new("SurfMask")

    # Helper to query exact local bed height at (px, py)
    def eval_bed_z(px, py, dw):
        ax = np.array([px], dtype=np.float64)
        ay = np.array([py], dtype=np.float64)
        az = np.zeros(1, dtype=np.float64)
        nd = float(fbm_3d(ax, ay, az, base_scale=16.0, octaves=3, seed=811)[0])
        wb = math.exp(-((dw / 0.007) ** 2)) * (0.0038 + 0.0014 * nd)
        cp = math.exp(-(((px - 0.01) ** 2 + (py - 0.01) ** 2) / (0.09 ** 2))) * 0.0022
        return -0.0205 + wb + cp + nd * 0.0024

    rng_r = np.random.default_rng(202788)
    chosen = []
    if len(large_cands):
        # 1) Place 3 larger broken concrete slab fragments (11-18 mm) right in the widest pockets!
        wide_cands = np.flatnonzero((~g_in) & (g_dw > 0.0095))
        if len(wide_cands):
            w_order = rng_r.permutation(wide_cands)
            for ci in w_order:
                px, py = g_pts[ci]
                dw = g_dw[ci]
                if any(math.hypot(px - ox, py - oy) < 0.036 for ox, oy, *_ in chosen):
                    continue
                rad = min(dw * 0.80, rng_r.uniform(0.0072, 0.0110))
                rx = rad * rng_r.uniform(1.05, 1.45)
                ry = rad * rng_r.uniform(0.68, 1.00)
                rz = rad * rng_r.uniform(0.36, 0.58)
                rot = rng_r.uniform(0, math.tau)
                bz_loc = eval_bed_z(px, py, dw)
                # Slightly warmer, dusty concrete slab tone (0.35-0.68)
                chosen.append((px, py, bz_loc, rx, ry, rz, rot, rng_r.uniform(0.35, 0.68)))
                if len(chosen) >= 3:
                    break

        # 2) Fill with 78 strongly size-graded & tone-graded matte concrete chunks (2.0-7.0 mm) clustered in corners!
        dist_knot = np.hypot(g_pts[large_cands, 0] - 0.01, g_pts[large_cands, 1] - 0.01)
        near_wall_bias = np.exp(-((g_dw[large_cands] - 0.0065) / 0.006) ** 2) + 0.35
        weights = (np.exp(-dist_knot / 0.22) + 0.14) * near_wall_bias
        weights /= weights.sum()
        order = rng_r.choice(large_cands, size=min(len(large_cands), 700), replace=False, p=weights)
        for ci in order:
            px, py = g_pts[ci]
            dw = g_dw[ci]
            if any(math.hypot(px - ox, py - oy) < 0.0080 for ox, oy, *_ in chosen):
                continue
            # Power-law size distribution: many small dusty crumbs + fewer medium chunks
            rad = min(dw * 0.70, 0.0018 + (rng_r.random() ** 1.8) * 0.0052)
            rx = rad * rng_r.uniform(0.85, 1.40)
            ry = rad * rng_r.uniform(0.55, 1.05)
            rz = rad * rng_r.uniform(0.36, 0.68)
            rot = rng_r.uniform(0, math.tau)
            bz_loc = eval_bed_z(px, py, dw)
            # Varied dust-coated earth-grey to pale-broken concrete tones
            chosen.append((px, py, bz_loc, rx, ry, rz, rot, rng_r.uniform(0.08, 0.92)))
            if len(chosen) >= 81:
                break

    # Pack 81 matte concrete splitt chips into 9x9 cells in U=[0.736, 0.990], V=[0.736, 0.990]
    cols_uv, rows_uv = 9, 9
    cw = (0.990 - 0.736) / cols_uv
    ch = (0.990 - 0.736) / rows_uv
    pad = 0.0018
    for k, (px, py, bz_loc, rx, ry, rz, rot, tone) in enumerate(chosen):
        gx_i, gy_i = k % cols_uv, k // cols_uv
        uv_box = (
            0.736 + gx_i * cw + pad,
            0.736 + gy_i * ch + pad,
            0.736 + (gx_i + 1) * cw - pad,
            0.736 + (gy_i + 1) * ch - pad,
        )
        add_sharp_splitt(bm_rubble, r_uv, r_msk, px, py, bz_loc, rx, ry, rz, rot, tone, uv_box, subdiv=2 if high else 1, sink=0.28)

    # In High-Poly, scatter 950 fine angular dust-coated crumbs & sand grains (0.8-3.0 mm) densely around corners & rubble feet!
    if high and len(fine_cands):
        dist_k = np.hypot(g_pts[fine_cands, 0] - 0.01, g_pts[fine_cands, 1] - 0.01)
        near_w = np.exp(-((g_dw[fine_cands] - 0.004) / 0.005) ** 2) + 0.35
        wf = (np.exp(-dist_k / 0.25) + 0.16) * near_w
        wf /= wf.sum()
        order_f = rng_r.choice(fine_cands, size=min(len(fine_cands), 950), replace=False, p=wf)
        for ci in order_f:
            px, py = g_pts[ci]
            dw = g_dw[ci]
            rad = min(dw * 0.72, 0.0008 + (rng_r.random() ** 1.5) * 0.0024)
            rx = rad * rng_r.uniform(0.8, 1.38)
            ry = rad * rng_r.uniform(0.62, 1.1)
            rz = rad * rng_r.uniform(0.38, 0.72)
            rot = rng_r.uniform(0, math.tau)
            bz_loc = eval_bed_z(px, py, dw)
            add_sharp_splitt(bm, uv_layer, mask_layer, px, py, bz_loc, rx, ry, rz, rot, rng_r.uniform(0.10, 0.88), (0.8, 0.3, 0.9, 0.4), subdiv=1, sink=0.32)

    bed_mesh = bpy.data.meshes.new("CrackBed" + ("_High" if high else "_Low"))
    bm.to_mesh(bed_mesh)
    bm.free()

    bmesh.ops.recalc_face_normals(bm_rubble, faces=bm_rubble.faces)
    rubble_mesh = bpy.data.meshes.new("CrackRubble" + ("_High" if high else "_Low"))
    bm_rubble.to_mesh(rubble_mesh)
    bm_rubble.free()

    return bed_mesh, rubble_mesh


class WallUVPacker:
    """Strict 1:1 isotropic UV strip packer (scale_u == scale_v) into V in [0.012, 0.246] -> ZERO rope stretching!"""

    def __init__(self, max_wall_depth=0.038):
        self.u_cur = 0.014
        self.row = 0
        self.u_max = 0.986
        self.scale = 0.56  # Strictly identical in U and V (~1150 px/m isotropic!)
        self.row_height = max_wall_depth * self.scale + 0.008  # ~0.029 -> up to 7 rows fit in [0.012, 0.246]!

    def __call__(self, length_m):
        span_u = length_m * self.scale
        if span_u > (self.u_max - 0.028):
            local_scale = (self.u_max - 0.028) / length_m
            if self.u_cur > 0.02:
                self.row += 1
                self.u_cur = 0.014
            u0, v0 = self.u_cur, 0.014 + self.row * (self.row_height + 0.006)
            self.row += 1
            self.u_cur = 0.014
            return u0, v0, local_scale
        if self.u_cur + span_u > self.u_max:
            self.row += 1
            self.u_cur = 0.014
        u0, v0 = self.u_cur, 0.014 + self.row * (self.row_height + 0.006)
        self.u_cur += span_u + 0.016
        return u0, v0, self.scale


# ---------------------------------------------------------------------------
# 5. Pixel-Level High-Poly Shader (4K CC0 Scan + Angular Concrete Aggregates + Matte Dry Dust)
# ---------------------------------------------------------------------------

def make_high_pixel_material(scans_dir, role="slab"):
    mat = bpy.data.materials.new("HighPixelMat_" + role)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    link = nt.links.new

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Specular IOR Level"].default_value = 0.12 if role in ("bed", "rubble") else 0.22
    link(bsdf.outputs["BSDF"], out.inputs["Surface"])

    tcoord = nt.nodes.new("ShaderNodeTexCoord")
    vmsk = nt.nodes.new("ShaderNodeVertexColor")
    vmsk.layer_name = "SurfMask"
    sep_m = nt.nodes.new("ShaderNodeSeparateColor")
    link(vmsk.outputs["Color"], sep_m.inputs["Color"])

    # 4K CC0 concrete scan mapped at 1.15 m on XY (and box-projected for walls!)
    map_top = nt.nodes.new("ShaderNodeMapping")
    map_top.inputs["Scale"].default_value = (1.0 / 1.15, 1.0 / 1.15, 1.0 / 1.15)
    map_top.inputs["Location"].default_value = (0.56, 0.71, 0.0)
    link(tcoord.outputs["Object"], map_top.inputs["Vector"])

    img_diff = nt.nodes.new("ShaderNodeTexImage")
    img_diff.image = bpy.data.images.load(str(scans_dir / "concrete_floor_damaged_01_Diffuse.jpg"), check_existing=True)
    img_diff.image.colorspace_settings.name = "sRGB"
    link(map_top.outputs["Vector"], img_diff.inputs["Vector"])

    img_rough = nt.nodes.new("ShaderNodeTexImage")
    img_rough.image = bpy.data.images.load(str(scans_dir / "concrete_floor_damaged_01_Rough.jpg"), check_existing=True)
    img_rough.image.colorspace_settings.name = "Non-Color"
    link(map_top.outputs["Vector"], img_rough.inputs["Vector"])

    img_disp = nt.nodes.new("ShaderNodeTexImage")
    img_disp.image = bpy.data.images.load(str(scans_dir / "concrete_floor_damaged_01_Displacement.jpg"), check_existing=True)
    img_disp.image.colorspace_settings.name = "Non-Color"
    link(map_top.outputs["Vector"], img_disp.inputs["Vector"])

    # Box-mapped 4K CC0 concrete scan on vertical walls (zero UV stretch!)
    map_wall = nt.nodes.new("ShaderNodeMapping")
    map_wall.inputs["Scale"].default_value = (2.6, 2.6, 2.6)
    link(tcoord.outputs["Object"], map_wall.inputs["Vector"])

    img_wall_disp = nt.nodes.new("ShaderNodeTexImage")
    img_wall_disp.image = img_disp.image
    img_wall_disp.projection = "BOX"
    img_wall_disp.projection_blend = 0.25
    link(map_wall.outputs["Vector"], img_wall_disp.inputs["Vector"])

    # Isotropic 3D concrete mortar sand & gravel noise
    vor_agg = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_agg.feature = "F1"
    vor_agg.inputs["Scale"].default_value = 185.0
    link(tcoord.outputs["Object"], vor_agg.inputs["Vector"])

    noise_grit = nt.nodes.new("ShaderNodeTexNoise")
    noise_grit.inputs["Scale"].default_value = 260.0
    noise_grit.inputs["Detail"].default_value = 12.0
    noise_grit.inputs["Roughness"].default_value = 0.75
    link(tcoord.outputs["Object"], noise_grit.inputs["Vector"])

    if role == "bed":
        # Dry, matte dusty concrete sand + fine grit specks (pixel-matched for crisp 50cm read!)
        vor_bed = nt.nodes.new("ShaderNodeTexVoronoi")
        vor_bed.feature = "F1"
        vor_bed.inputs["Scale"].default_value = 240.0
        link(tcoord.outputs["Object"], vor_bed.inputs["Vector"])

        noise_bed = nt.nodes.new("ShaderNodeTexNoise")
        noise_bed.inputs["Scale"].default_value = 140.0
        noise_bed.inputs["Detail"].default_value = 12.0
        noise_bed.inputs["Roughness"].default_value = 0.78
        link(tcoord.outputs["Object"], noise_bed.inputs["Vector"])

        ramp_sand = nt.nodes.new("ShaderNodeValToRGB")
        ramp_sand.color_ramp.elements[0].position = 0.20
        ramp_sand.color_ramp.elements[0].color = (0.140, 0.126, 0.102, 1.0)
        ramp_sand.color_ramp.elements[1].position = 0.80
        ramp_sand.color_ramp.elements[1].color = (0.305, 0.282, 0.238, 1.0)
        link(noise_bed.outputs["Fac"], ramp_sand.inputs["Fac"])

        speck_ramp = nt.nodes.new("ShaderNodeValToRGB")
        speck_ramp.color_ramp.elements[0].position = 0.0
        speck_ramp.color_ramp.elements[0].color = (0.41, 0.385, 0.332, 1.0)
        speck_ramp.color_ramp.elements[1].position = 0.44
        speck_ramp.color_ramp.elements[1].color = (0.165, 0.150, 0.124, 1.0)
        link(vor_bed.outputs["Distance"], speck_ramp.inputs["Fac"])

        mix_bed = nt.nodes.new("ShaderNodeMix")
        mix_bed.data_type = "RGBA"
        mix_bed.inputs["Factor"].default_value = 0.62
        link(ramp_sand.outputs["Color"], mix_bed.inputs["A"])
        link(speck_ramp.outputs["Color"], mix_bed.inputs["B"])

        is_peb = nt.nodes.new("ShaderNodeMath")
        is_peb.operation = "GREATER_THAN"
        is_peb.inputs[1].default_value = 0.62
        link(sep_m.outputs["Red"], is_peb.inputs[0])

        peb_ramp = nt.nodes.new("ShaderNodeValToRGB")
        peb_ramp.color_ramp.elements[0].position = 0.18
        peb_ramp.color_ramp.elements[0].color = (0.24, 0.222, 0.192, 1.0)
        peb_ramp.color_ramp.elements[1].position = 0.85
        peb_ramp.color_ramp.elements[1].color = (0.42, 0.398, 0.352, 1.0)
        link(sep_m.outputs["Green"], peb_ramp.inputs["Fac"])

        mix_final = nt.nodes.new("ShaderNodeMix")
        mix_final.data_type = "RGBA"
        link(is_peb.outputs["Value"], mix_final.inputs["Factor"])
        link(mix_bed.outputs["Result"], mix_final.inputs["A"])
        link(peb_ramp.outputs["Color"], mix_final.inputs["B"])

        link(mix_final.outputs["Result"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.98

        h_bed = nt.nodes.new("ShaderNodeMath")
        h_bed.operation = "MULTIPLY_ADD"
        h_bed.inputs[1].default_value = 0.55
        link(noise_bed.outputs["Fac"], h_bed.inputs[0])
        link(vor_bed.outputs["Distance"], h_bed.inputs[2])

        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 1.0
        bump.inputs["Distance"].default_value = 0.0026
        link(h_bed.outputs["Value"], bump.inputs["Height"])
        link(bump.outputs["Normal"], bsdf.inputs["Normal"])
        return mat

    if role == "rubble":
        # Natural earth-dusty to broken-concrete range (0.15-0.36 linear -> blends naturally with dust & slab, NOT uniformly bright!)
        peb_ramp = nt.nodes.new("ShaderNodeValToRGB")
        peb_ramp.color_ramp.elements[0].position = 0.10
        peb_ramp.color_ramp.elements[0].color = (0.155, 0.140, 0.116, 1.0)
        e_mid = peb_ramp.color_ramp.elements.new(0.55)
        e_mid.color = (0.245, 0.226, 0.194, 1.0)
        peb_ramp.color_ramp.elements[2].position = 0.92
        peb_ramp.color_ramp.elements[2].color = (0.355, 0.332, 0.288, 1.0)
        link(sep_m.outputs["Green"], peb_ramp.inputs["Fac"])

        mix_g = nt.nodes.new("ShaderNodeMix")
        mix_g.data_type = "RGBA"
        mix_g.blend_type = "MULTIPLY"
        mix_g.inputs["Factor"].default_value = 0.24
        link(peb_ramp.outputs["Color"], mix_g.inputs["A"])
        link(noise_grit.outputs["Color"], mix_g.inputs["B"])

        link(mix_g.outputs["Result"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.97
        return mat

    # --- SLAB (Top Orisune stone vs Angular Broken Concrete Fracture Wall) ---
    hsv_top = nt.nodes.new("ShaderNodeHueSaturation")
    hsv_top.inputs["Saturation"].default_value = 0.58
    hsv_top.inputs["Value"].default_value = 2.15
    link(img_diff.outputs["Color"], hsv_top.inputs["Color"])

    tint_top = nt.nodes.new("ShaderNodeMix")
    tint_top.data_type = "RGBA"
    tint_top.blend_type = "MULTIPLY"
    tint_top.inputs["Factor"].default_value = 0.65
    link(hsv_top.outputs["Color"], tint_top.inputs["A"])
    tint_top.inputs["B"].default_value = (0.80, 0.78, 0.72, 1.0)

    dark_joint = nt.nodes.new("ShaderNodeMix")
    dark_joint.data_type = "RGBA"
    dark_joint.blend_type = "MULTIPLY"
    link(sep_m.outputs["Green"], dark_joint.inputs["Factor"])
    link(tint_top.outputs["Result"], dark_joint.inputs["A"])
    dark_joint.inputs["B"].default_value = (0.45, 0.44, 0.41, 1.0)

    dark_rim = nt.nodes.new("ShaderNodeMix")
    dark_rim.data_type = "RGBA"
    dark_rim.blend_type = "MULTIPLY"
    link(vmsk.outputs["Alpha"], dark_rim.inputs["Factor"])
    link(dark_joint.outputs["Result"], dark_rim.inputs["A"])
    dark_rim.inputs["B"].default_value = (0.76, 0.74, 0.70, 1.0)

    dark_hair = nt.nodes.new("ShaderNodeMix")
    dark_hair.data_type = "RGBA"
    dark_hair.blend_type = "MULTIPLY"
    link(sep_m.outputs["Blue"], dark_hair.inputs["Factor"])
    link(dark_rim.outputs["Result"], dark_hair.inputs["A"])
    dark_hair.inputs["B"].default_value = (0.16, 0.15, 0.14, 1.0)

    # Fracture Wall / Spall Core: warm limestone-concrete interior matching Orisune top tone (zero cool blue cast!)
    wall_base = nt.nodes.new("ShaderNodeValToRGB")
    wall_base.color_ramp.elements[0].position = 0.22
    wall_base.color_ramp.elements[0].color = (0.145, 0.132, 0.110, 1.0)
    wall_base.color_ramp.elements[1].position = 0.78
    wall_base.color_ramp.elements[1].color = (0.245, 0.226, 0.192, 1.0)
    link(noise_grit.outputs["Fac"], wall_base.inputs["Fac"])

    # Color protruding gravel aggregates (SurfMask.G > 0.6) vs mortar (0.5) vs sockets (< 0.4)
    agg_ramp = nt.nodes.new("ShaderNodeValToRGB")
    agg_ramp.color_ramp.elements[0].position = 0.20
    agg_ramp.color_ramp.elements[0].color = (0.112, 0.102, 0.085, 1.0)  # darker warm socket
    e_m = agg_ramp.color_ramp.elements.new(0.50)
    e_m.color = (0.198, 0.184, 0.158, 1.0)                              # warm neutral mortar
    agg_ramp.color_ramp.elements[2].position = 0.80
    agg_ramp.color_ramp.elements[2].color = (0.325, 0.304, 0.264, 1.0)  # warm pale limestone gravel
    link(sep_m.outputs["Green"], agg_ramp.inputs["Fac"])

    wall_agg = nt.nodes.new("ShaderNodeMix")
    wall_agg.data_type = "RGBA"
    wall_agg.inputs["Factor"].default_value = 0.55
    link(wall_base.outputs["Color"], wall_agg.inputs["A"])
    link(agg_ramp.outputs["Color"], wall_agg.inputs["B"])

    # Extra fine pebble flecks in wall mortar
    fleck_col = nt.nodes.new("ShaderNodeValToRGB")
    fleck_col.color_ramp.elements[0].position = 0.15
    fleck_col.color_ramp.elements[0].color = (0.10, 0.096, 0.088, 1.0)
    fleck_col.color_ramp.elements[1].position = 0.85
    fleck_col.color_ramp.elements[1].color = (0.30, 0.288, 0.260, 1.0)
    link(vor_agg.outputs["Color"], fleck_col.inputs["Fac"])

    fleck_m = nt.nodes.new("ShaderNodeMapRange")
    fleck_m.inputs["From Min"].default_value = 0.14
    fleck_m.inputs["From Max"].default_value = 0.32
    fleck_m.inputs["To Min"].default_value = 0.42
    fleck_m.inputs["To Max"].default_value = 0.0
    link(vor_agg.outputs["Distance"], fleck_m.inputs["Value"])

    wall_fleck = nt.nodes.new("ShaderNodeMix")
    wall_fleck.data_type = "RGBA"
    link(fleck_m.outputs["Result"], wall_fleck.inputs["Factor"])
    link(wall_agg.outputs["Result"], wall_fleck.inputs["A"])
    link(fleck_col.outputs["Color"], wall_fleck.inputs["B"])

    depth_dust = nt.nodes.new("ShaderNodeMapRange")
    depth_dust.inputs["From Min"].default_value = 0.50
    depth_dust.inputs["From Max"].default_value = 1.0
    depth_dust.inputs["To Min"].default_value = 0.0
    depth_dust.inputs["To Max"].default_value = 0.35
    link(sep_m.outputs["Blue"], depth_dust.inputs["Value"])

    wall_final = nt.nodes.new("ShaderNodeMix")
    wall_final.data_type = "RGBA"
    link(depth_dust.outputs["Result"], wall_final.inputs["Factor"])
    link(wall_fleck.outputs["Result"], wall_final.inputs["A"])
    wall_final.inputs["B"].default_value = (0.145, 0.136, 0.120, 1.0)

    col_out = nt.nodes.new("ShaderNodeMix")
    col_out.data_type = "RGBA"
    link(sep_m.outputs["Red"], col_out.inputs["Factor"])
    link(dark_hair.outputs["Result"], col_out.inputs["A"])
    link(wall_final.outputs["Result"], col_out.inputs["B"])
    link(col_out.outputs["Result"], bsdf.inputs["Base Color"])

    r_top = nt.nodes.new("ShaderNodeMapRange")
    r_top.inputs["From Min"].default_value = 0.0
    r_top.inputs["From Max"].default_value = 1.0
    r_top.inputs["To Min"].default_value = 0.72
    r_top.inputs["To Max"].default_value = 0.90
    link(img_rough.outputs["Color"], r_top.inputs["Value"])

    r_out = nt.nodes.new("ShaderNodeMix")
    r_out.data_type = "FLOAT"
    link(sep_m.outputs["Red"], r_out.inputs["Factor"])
    link(r_top.outputs["Result"], r_out.inputs["A"])
    r_out.inputs["B"].default_value = 0.96
    link(r_out.outputs["Result"], bsdf.inputs["Roughness"])

    # Photographic box-mapped 4K CC0 scan + isotropic fine sand bump for fracture wall (zero rope stripes!)
    wall_h = nt.nodes.new("ShaderNodeMath")
    wall_h.operation = "MULTIPLY_ADD"
    wall_h.inputs[1].default_value = 0.55
    link(img_wall_disp.outputs["Color"], wall_h.inputs[0])
    link(noise_grit.outputs["Fac"], wall_h.inputs[2])

    h_mix = nt.nodes.new("ShaderNodeMix")
    h_mix.data_type = "FLOAT"
    link(sep_m.outputs["Red"], h_mix.inputs["Factor"])
    link(img_disp.outputs["Color"], h_mix.inputs["A"])
    link(wall_h.outputs["Value"], h_mix.inputs["B"])

    bump_str = nt.nodes.new("ShaderNodeMix")
    bump_str.data_type = "FLOAT"
    link(sep_m.outputs["Red"], bump_str.inputs["Factor"])
    bump_str.inputs["A"].default_value = 0.45
    bump_str.inputs["B"].default_value = 0.85

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.0011
    link(bump_str.outputs["Result"], bump.inputs["Strength"])
    link(h_mix.outputs["Result"], bump.inputs["Height"])
    link(bump.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


def make_micro_detail_maps(scans, out_dir):
    import cv2 as cv

    n = 512
    d_512 = cv.resize(scans["disp"], (n, n), interpolation=cv.INTER_AREA).astype(np.float32)
    c_512 = cv.resize(scans["diff"][:, :, :3], (n, n), interpolation=cv.INTER_AREA).astype(np.float32)

    def wrap_blur(img, sigma):
        pad = int(sigma * 3) + 2
        if img.ndim == 2:
            p = np.pad(img, ((pad, pad), (pad, pad)), mode="wrap")
            return cv.GaussianBlur(p, (0, 0), sigma)[pad:-pad, pad:-pad]
        p = np.pad(img, ((pad, pad), (pad, pad), (0, 0)), mode="wrap")
        return cv.GaussianBlur(p, (0, 0), sigma)[pad:-pad, pad:-pad, :]

    hp_d = d_512 - wrap_blur(d_512, 12.0)
    hp_c = c_512 - wrap_blur(c_512, 14.0)
    micro_c = np.clip(0.5 + hp_c * 1.25, 0.0, 1.0)
    cv.imwrite(str(out_dir / "StoneMicro_C.png"), (micro_c[:, :, ::-1] * 255).astype(np.uint8))

    h_m = hp_d * 0.00045
    pad = 2
    hp_pad = np.pad(h_m, ((pad, pad), (pad, pad)), mode="wrap")
    gx = cv.Sobel(hp_pad, cv.CV_32F, 1, 0, ksize=3)[pad:-pad, pad:-pad] * n / (8.0 * 0.14)
    gy = cv.Sobel(hp_pad, cv.CV_32F, 0, 1, ksize=3)[pad:-pad, pad:-pad] * n / (8.0 * 0.14)
    vec = np.dstack((-gx, gy, np.ones_like(h_m)))
    vec /= np.linalg.norm(vec, axis=2, keepdims=True)
    dx_img = np.clip(127.5 + 127.5 * vec, 0, 255).astype(np.uint8)
    cv.imwrite(str(out_dir / "StoneMicro_DX.png"), dx_img[:, :, ::-1])


def bake_all_maps(low_objs, high_objs, cage_objs, mat_rubble, out_dir, tex_size=2048):
    import cv2 as cv

    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False

    img_nrm = bpy.data.images.new("Bake_Normal", tex_size, tex_size, alpha=False, float_buffer=True)
    img_nrm.colorspace_settings.name = "Non-Color"
    img_col = bpy.data.images.new("Bake_Diffuse", tex_size, tex_size, alpha=False, float_buffer=True)
    img_col.colorspace_settings.name = "Linear Rec.709"
    img_rgh = bpy.data.images.new("Bake_Roughness", tex_size, tex_size, alpha=False, float_buffer=True)
    img_rgh.colorspace_settings.name = "Non-Color"
    img_ao = bpy.data.images.new("Bake_AO", tex_size, tex_size, alpha=False, float_buffer=True)
    img_ao.colorspace_settings.name = "Non-Color"

    bake_mat = bpy.data.materials.new("LowBakeTarget")
    bake_mat.use_nodes = True
    nt = bake_mat.node_tree
    tex_node = nt.nodes.new("ShaderNodeTexImage")
    nt.nodes.active = tex_node

    # Self-bake material for CrackRubble_Low (holds mat_rubble shader + active target image node -> ZERO ray misses!)
    rubble_self_mat = mat_rubble.copy()
    rubble_self_mat.name = "RubbleSelfBake"
    r_nt = rubble_self_mat.node_tree
    r_tex_node = r_nt.nodes.new("ShaderNodeTexImage")
    r_nt.nodes.active = r_tex_node

    for obj in low_objs:
        obj.data.materials.clear()
        obj.data.materials.append(rubble_self_mat if "Rubble" in obj.name else bake_mat)

    def run_bake_pass(bake_type, target_img, samples, group_isolated, pass_filter=None):
        scene.cycles.samples = samples
        tex_node.image = target_img
        r_tex_node.image = target_img
        scene.render.bake.margin = 0
        if bake_type == "NORMAL":
            scene.render.bake.normal_space = "TANGENT"
            scene.render.bake.normal_r = "POS_X"
            scene.render.bake.normal_g = "POS_Y"
            scene.render.bake.normal_b = "POS_Z"

        for o in low_objs + high_objs:
            o.hide_render = True
            o.hide_viewport = False
        for c in cage_objs:
            if c is not None:
                c.hide_render = True
                c.hide_viewport = False

        if group_isolated:
            for idx, (lo, hi, cg) in enumerate(zip(low_objs, high_objs, cage_objs)):
                scene.render.bake.use_clear = idx == 0
                for o in low_objs + high_objs:
                    o.hide_render = True
                    o.select_set(False)
                lo.hide_render = False
                lo.select_set(True)
                bpy.context.view_layer.objects.active = lo
                if "Rubble" in lo.name:
                    # Direct self-bake on angular rubble chips: 100% hit rate, neutral tangent normal, matte concrete!
                    if bake_type == "NORMAL":
                        continue
                    scene.render.bake.use_selected_to_active = False
                    scene.render.bake.use_cage = False
                    scene.render.bake.cage_object = None
                else:
                    scene.render.bake.use_selected_to_active = True
                    hi.hide_render = False
                    hi.select_set(True)
                    if cg is not None:
                        scene.render.bake.use_cage = True
                        scene.render.bake.cage_object = cg
                        scene.render.bake.max_ray_distance = 0.011
                    else:
                        scene.render.bake.use_cage = False
                        scene.render.bake.cage_object = None
                        scene.render.bake.cage_extrusion = 0.0055
                        scene.render.bake.max_ray_distance = 0.012
                kwargs = {"type": bake_type}
                if pass_filter is not None:
                    kwargs["pass_filter"] = pass_filter
                bpy.ops.object.bake(**kwargs)
        else:
            for hi in high_objs:
                hi.hide_render = False
            for idx, (lo, hi, cg) in enumerate(zip(low_objs, high_objs, cage_objs)):
                scene.render.bake.use_clear = idx == 0
                for o in low_objs:
                    o.hide_render = True
                    o.select_set(False)
                for h_other in high_objs:
                    h_other.select_set(False)
                lo.hide_render = False
                lo.select_set(True)
                bpy.context.view_layer.objects.active = lo
                if "Rubble" in lo.name:
                    # Bake AO directly onto rubble chips against surrounding crack walls & bed!
                    hi.hide_render = True
                    scene.render.bake.use_selected_to_active = False
                    scene.render.bake.use_cage = False
                    scene.render.bake.cage_object = None
                    bpy.ops.object.bake(type=bake_type)
                    hi.hide_render = False
                else:
                    scene.render.bake.use_selected_to_active = True
                    hi.select_set(True)
                    if cg is not None:
                        scene.render.bake.use_cage = True
                        scene.render.bake.cage_object = cg
                        scene.render.bake.max_ray_distance = 0.011
                    else:
                        scene.render.bake.use_cage = False
                        scene.render.bake.cage_object = None
                        scene.render.bake.cage_extrusion = 0.0055
                        scene.render.bake.max_ray_distance = 0.012
                    bpy.ops.object.bake(type=bake_type)

        scene.render.bake.use_cage = False
        scene.render.bake.cage_object = None
        for o in low_objs + high_objs:
            o.hide_render = False

    print("Baking NORMAL (pairwise isolated with adaptive cages)...", flush=True)
    run_bake_pass("NORMAL", img_nrm, samples=4, group_isolated=True)
    print("Baking DIFFUSE (pairwise isolated, 4K scan + angular mineral grain)...", flush=True)
    run_bake_pass("DIFFUSE", img_col, samples=4, group_isolated=True, pass_filter={"COLOR"})
    print("Baking ROUGHNESS (pairwise isolated)...", flush=True)
    run_bake_pass("ROUGHNESS", img_rgh, samples=4, group_isolated=True)
    print("Baking AO (full crack self-occlusion)...", flush=True)
    run_bake_pass("AO", img_ao, samples=24, group_isolated=False)

    def to_arr(img):
        w, h = img.size
        buf = np.empty(w * h * 4, dtype=np.float32)
        img.pixels.foreach_get(buf)
        return buf.reshape((h, w, 4))[::-1, :, :3].copy()

    nrm = to_arr(img_nrm)
    col = to_arr(img_col)
    rgh = to_arr(img_rgh)[:, :, 0]
    ao = to_arr(img_ao)[:, :, 0]

    # Valid masks: normal valid (for Slabs + Bed), color valid (for Slabs + Bed + Self-baked Rubble!)
    valid_nrm = (np.linalg.norm(nrm, axis=2) > 0.15).astype(np.uint8)
    valid_col = (np.linalg.norm(col, axis=2) > 0.015).astype(np.uint8)

    def dilate(arr, mask, iters=12):
        out = arr.copy()
        m = mask.copy()
        k3 = np.ones((3, 3), np.uint8)
        for _ in range(iters):
            grown = cv.dilate(m, k3)
            ring = (grown > 0) & (m == 0)
            if not ring.any():
                break
            if out.ndim == 3:
                for c in range(out.shape[2]):
                    sm = cv.blur(out[:, :, c] * m, (3, 3))
                    wt = np.maximum(cv.blur(m.astype(np.float32), (3, 3)), 1e-6)
                    out[:, :, c][ring] = (sm / wt)[ring]
            else:
                sm = cv.blur(out * m, (3, 3))
                wt = np.maximum(cv.blur(m.astype(np.float32), (3, 3)), 1e-6)
                out[ring] = (sm / wt)[ring]
            m = grown
        return out

    nrm = dilate(nrm, valid_nrm, 12)
    col = dilate(col, valid_col, 12)
    rgh = dilate(rgh, valid_col, 12)
    ao = dilate(ao, valid_col, 12)

    # Neutral forward normal (0.5, 0.5, 1.0) on self-baked angular rubble chips & any empty/backfacing pixels!
    empty_nrm = (np.linalg.norm(nrm, axis=2) < 0.15) | (nrm[:, :, 2] < 0.25)
    nrm[empty_nrm] = np.array([0.5, 0.5, 1.0], dtype=np.float32)

    empty_col = np.linalg.norm(col, axis=2) < 0.015
    col[empty_col] = np.array([0.24, 0.225, 0.20], dtype=np.float32)
    rgh = np.clip(np.where(empty_col, 0.96, rgh), 0.72, 0.99)
    ao = np.clip(np.where(empty_col, 1.0, ao), 0.25, 1.0)

    nrm_dx = nrm.copy()
    nrm_dx[:, :, 1] = 1.0 - nrm_dx[:, :, 1]

    nx = nrm[:, :, 0] * 2.0 - 1.0
    ny = nrm[:, :, 1] * 2.0 - 1.0
    curv = np.clip(0.5 + 0.35 * (cv.Sobel(nx, cv.CV_32F, 1, 0, ksize=3) + cv.Sobel(ny, cv.CV_32F, 0, 1, ksize=3)), 0.0, 1.0)
    thick = np.full_like(ao, 0.55)

    def lin_to_srgb(x):
        x = np.clip(x, 0.0, 1.0)
        return np.where(x <= 0.0031308, x * 12.92, 1.055 * (x ** (1.0 / 2.4)) - 0.055)

    col_srgb = lin_to_srgb(col)
    cv.imwrite(str(out_dir / "FloorCrack_C.png"), (col_srgb[:, :, ::-1] * 255).astype(np.uint8))
    cv.imwrite(str(out_dir / "FloorCrack_DX.png"), np.clip(nrm_dx[:, :, ::-1] * 255, 0, 255).astype(np.uint8))
    actr = np.dstack((ao, curv, thick, rgh))
    cv.imwrite(str(out_dir / "FloorCrack_ACTR.png"), np.clip(actr[:, :, [2, 1, 0, 3]] * 255, 0, 255).astype(np.uint8))
    print("Saved 2048x2048 baked maps (C, DX, ACTR).", flush=True)


# ---------------------------------------------------------------------------
# 6. Game Material (Matte Roughness-Attenuated Specular -> ZERO Wet Gloss!), Lighting & Rendering
# ---------------------------------------------------------------------------

def make_game_material(out_dir, mode="Farbe"):
    mat = bpy.data.materials.new("FloorCrack_Game_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    bsdf.inputs["Specular IOR Level"].default_value = 0.16

    if mode == "Draht":
        wire = nt.nodes.new("ShaderNodeWireframe")
        wire.use_pixel_size = True
        wire.inputs[0].default_value = 0.78
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.inputs[1].default_value = (0.44, 0.52, 0.58, 1.0)
        mix.inputs[2].default_value = (0.008, 0.014, 0.018, 1.0)
        nt.links.new(wire.outputs[0], mix.inputs[0])
        nt.links.new(mix.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.88
        return mat

    tex_dx = nt.nodes.new("ShaderNodeTexImage")
    tex_dx.image = bpy.data.images.load(str(out_dir / "FloorCrack_DX.png"), check_existing=True)
    tex_dx.image.colorspace_settings.name = "Non-Color"
    flip_g = nt.nodes.new("ShaderNodeMixRGB")
    flip_g.blend_type = "DIFFERENCE"
    flip_g.inputs[0].default_value = 1.0
    flip_g.inputs[2].default_value = (0.0, 1.0, 0.0, 1.0)
    nt.links.new(tex_dx.outputs["Color"], flip_g.inputs[1])

    uv_node = nt.nodes.new("ShaderNodeTexCoord")
    uv_scale = nt.nodes.new("ShaderNodeVectorMath")
    uv_scale.operation = "SCALE"
    uv_scale.inputs[3].default_value = 11.0
    nt.links.new(uv_node.outputs["UV"], uv_scale.inputs[0])

    micro_dx = nt.nodes.new("ShaderNodeTexImage")
    micro_dx.image = bpy.data.images.load(str(out_dir / "StoneMicro_DX.png"), check_existing=True)
    micro_dx.image.colorspace_settings.name = "Non-Color"
    nt.links.new(uv_scale.outputs[0], micro_dx.inputs["Vector"])
    mflip_g = nt.nodes.new("ShaderNodeMixRGB")
    mflip_g.blend_type = "DIFFERENCE"
    mflip_g.inputs[0].default_value = 1.0
    mflip_g.inputs[2].default_value = (0.0, 1.0, 0.0, 1.0)
    nt.links.new(micro_dx.outputs["Color"], mflip_g.inputs[1])

    # Subtle isotropic micro normal overlay (18% strength on 1:1 UVs -> crisp mineral grit, zero streaking!)
    n_mix = nt.nodes.new("ShaderNodeMixRGB")
    n_mix.blend_type = "OVERLAY"
    n_mix.inputs[0].default_value = 0.18
    nt.links.new(flip_g.outputs[0], n_mix.inputs[1])
    nt.links.new(mflip_g.outputs[0], n_mix.inputs[2])

    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nmap.inputs["Strength"].default_value = 1.0
    nt.links.new(n_mix.outputs[0], nmap.inputs["Color"])

    if mode == "Grau":
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.88
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
        return mat

    if mode == "GrauRoh":
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.88
        return mat

    if mode == "Albedo":
        # Pure unlit albedo check (Emission shader = raw baked color map, zero scene lighting or sky tint!)
        nt.nodes.clear()
        out_n = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        emit.inputs["Strength"].default_value = 1.0
        tex_c = nt.nodes.new("ShaderNodeTexImage")
        tex_c.image = bpy.data.images.load(str(out_dir / "FloorCrack_C.png"), check_existing=True)
        tex_c.image.colorspace_settings.name = "sRGB"
        nt.links.new(tex_c.outputs["Color"], emit.inputs["Color"])
        nt.links.new(emit.outputs["Emission"], out_n.inputs["Surface"])
        return mat

    tex_c = nt.nodes.new("ShaderNodeTexImage")
    tex_c.image = bpy.data.images.load(str(out_dir / "FloorCrack_C.png"), check_existing=True)
    tex_c.image.colorspace_settings.name = "sRGB"

    tex_actr = nt.nodes.new("ShaderNodeTexImage")
    tex_actr.image = bpy.data.images.load(str(out_dir / "FloorCrack_ACTR.png"), check_existing=True)
    tex_actr.image.colorspace_settings.name = "Non-Color"
    tex_actr.image.alpha_mode = "CHANNEL_PACKED"

    sep_actr = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tex_actr.outputs["Color"], sep_actr.inputs["Color"])

    # Gentle baked AO (0.24) so Cycles shadows + baked crevice AO stay natural without crushing dust or splitt!
    ao_mix = nt.nodes.new("ShaderNodeMixRGB")
    ao_mix.blend_type = "MULTIPLY"
    ao_mix.inputs[0].default_value = 0.24
    nt.links.new(tex_c.outputs["Color"], ao_mix.inputs[1])
    nt.links.new(sep_actr.outputs["Red"], ao_mix.inputs[2])

    micro_c = nt.nodes.new("ShaderNodeTexImage")
    micro_c.image = bpy.data.images.load(str(out_dir / "StoneMicro_C.png"), check_existing=True)
    nt.links.new(uv_scale.outputs[0], micro_c.inputs["Vector"])

    det_mix = nt.nodes.new("ShaderNodeMixRGB")
    det_mix.blend_type = "OVERLAY"
    det_mix.inputs[0].default_value = 0.36
    nt.links.new(ao_mix.outputs[0], det_mix.inputs[1])
    nt.links.new(micro_c.outputs["Color"], det_mix.inputs[2])

    # Physically attenuate Specular IOR Level where Roughness is high (0.95+ dry dust/splitt -> 0.05 spec -> ZERO wet gloss!)
    spec_map = nt.nodes.new("ShaderNodeMapRange")
    spec_map.inputs["From Min"].default_value = 0.72
    spec_map.inputs["From Max"].default_value = 0.96
    spec_map.inputs["To Min"].default_value = 0.24
    spec_map.inputs["To Max"].default_value = 0.05
    nt.links.new(tex_actr.outputs["Alpha"], spec_map.inputs["Value"])

    nt.links.new(det_mix.outputs[0], bsdf.inputs["Base Color"])
    nt.links.new(tex_actr.outputs["Alpha"], bsdf.inputs["Roughness"])
    nt.links.new(spec_map.outputs["Result"], bsdf.inputs["Specular IOR Level"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def setup_lighting(scene, scans_dir):
    world = bpy.data.worlds.new("Grove")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    hdr = nt.nodes.new("ShaderNodeTexEnvironment")
    hdr.image = bpy.data.images.load(str(scans_dir / "forest_grove_hdri.hdr"), check_existing=True)
    # Desaturate zenith blue sky of forest_grove_hdri so shadowed crack beds stay warm-neutral dusty stone, never blue!
    hsv_w = nt.nodes.new("ShaderNodeHueSaturation")
    hsv_w.inputs["Saturation"].default_value = 0.18
    hsv_w.inputs["Value"].default_value = 1.0
    nt.links.new(hdr.outputs[0], hsv_w.inputs["Color"])
    warm_w = nt.nodes.new("ShaderNodeMix")
    warm_w.data_type = "RGBA"
    warm_w.blend_type = "MULTIPLY"
    warm_w.inputs["Factor"].default_value = 1.0
    warm_w.inputs["B"].default_value = (1.0, 0.95, 0.87, 1.0)
    nt.links.new(hsv_w.outputs["Color"], warm_w.inputs["A"])
    bg = nt.nodes.get("Background")
    nt.links.new(warm_w.outputs["Result"], bg.inputs[0])
    bg.inputs[1].default_value = 0.65

    sun = bpy.data.lights.new("Sun", "SUN")
    sun.energy = 1.75
    sun.angle = 0.060
    sun.color = (1.0, 0.91, 0.78)
    obj = bpy.data.objects.new("Sun", sun)
    scene.collection.objects.link(obj)
    obj.rotation_euler = Vector((0.52, 0.78, -1.18)).to_track_quat("-Z", "Y").to_euler()


def render_views(root, modes, quick=False):
    out_dir = root / "spiel"
    high_dir = root / "hoch"
    bilder_dir = root / "bilder"
    bilder_dir.mkdir(exist_ok=True)

    bpy.ops.wm.open_mainfile(filepath=str(high_dir / "Bodenriss_Hoch.blend"))
    scene = bpy.context.scene
    setup_lighting(scene, root / "scans")

    low_objs = [o for o in scene.objects if o.name.endswith("_Low")]
    high_objs = [o for o in scene.objects if o.name.endswith("_High")]

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.max_bounces = 5
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = 900 if quick else 1800
    scene.render.resolution_y = scene.render.resolution_x * 9 // 16
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = 0.45

    cam_data = bpy.data.cameras.new("ProbeCam")
    cam_obj = bpy.data.objects.new("ProbeCam", cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj

    cameras = {
        "50cm": ((0.06, -0.34, 0.36), (-0.02, 0.02, -0.008), 35.0),
        "2m": ((0.14, -1.24, 1.56), (0.00, 0.00, -0.005), 42.0),
    }

    for mode in modes:
        is_high_view = mode == "Hoch"
        for o in low_objs:
            o.hide_render = is_high_view
        for o in high_objs:
            o.hide_render = not is_high_view

        mat = make_game_material(out_dir, "GrauRoh" if is_high_view else mode)
        targets = high_objs if is_high_view else low_objs
        for o in targets:
            o.data.materials.clear()
            o.data.materials.append(mat)

        scene.cycles.samples = 4 if mode == "Albedo" else (10 if quick else (16 if mode in ("Draht", "Grau", "Hoch") else 28))
        if mode == "Albedo":
            scene.view_settings.view_transform = "Standard"
            scene.view_settings.look = "None"
            scene.view_settings.exposure = 0.0
        else:
            scene.view_settings.view_transform = "AgX"
            scene.view_settings.look = "AgX - Medium High Contrast"
            scene.view_settings.exposure = 0.45

        view_list = ["50cm"] if is_high_view else ["50cm", "2m"]
        for vname in view_list:
            pos, aim, lens = cameras[vname]
            cam_obj.location = pos
            cam_obj.rotation_euler = (Vector(aim) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
            cam_data.lens = lens
            cam_data.clip_start = 0.005
            out_path = bilder_dir / f"{mode}-{vname}.png"
            scene.render.filepath = str(out_path)
            print(f"Rendering {out_path.name}...", flush=True)
            bpy.ops.render.render(write_still=True)


def verify_and_export(low_objs, high_objs, out_dir):
    bpy.ops.object.select_all(action="DESELECT")
    clones = []
    for o in low_objs:
        c = o.copy()
        c.data = o.data.copy()
        bpy.context.scene.collection.objects.link(c)
        clones.append(c)
    for c in clones:
        c.select_set(True)
    bpy.context.view_layer.objects.active = clones[0]
    bpy.ops.object.join()
    merged = bpy.context.view_layer.objects.active
    merged.name = "SM_Bodenriss_Probe_LOD0"

    mat = bpy.data.materials.new("M_Bodenriss_Probe")
    merged.data.materials.clear()
    merged.data.materials.append(mat)

    fbx_path = out_dir / "SM_Bodenriss_Probe_LOD0.fbx"
    bpy.ops.export_scene.fbx(
        filepath=str(fbx_path),
        use_selection=True,
        apply_scale_options="FBX_SCALE_ALL",
        axis_forward="-Y",
        axis_up="Z",
        mesh_smooth_type="FACE",
        use_mesh_modifiers=True,
        add_leaf_bones=False,
        path_mode="STRIP",
    )

    def count_tris(objs):
        return sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in objs)

    low_tris = count_tris([merged])
    high_tris = count_tris(high_objs)

    mesh = merged.data
    mesh.calc_loop_triangles()
    uvs = mesh.uv_layers["UVMap"].data
    uv_min, uv_max = [1e9, 1e9], [-1e9, -1e9]
    zero_uv_tris = 0
    for lt in mesh.loop_triangles:
        p0, p1, p2 = uvs[lt.loops[0]].uv, uvs[lt.loops[1]].uv, uvs[lt.loops[2]].uv
        for p in (p0, p1, p2):
            uv_min[0], uv_min[1] = min(uv_min[0], p.x), min(uv_min[1], p.y)
            uv_max[0], uv_max[1] = max(uv_max[0], p.x), max(uv_max[1], p.y)
        if abs((p1.x - p0.x) * (p2.y - p0.y) - (p2.x - p0.x) * (p1.y - p0.y)) * 0.5 < 1e-12:
            zero_uv_tris += 1

    bpy.data.objects.remove(merged, do_unlink=True)

    prev_names = set(bpy.data.objects.keys())
    bpy.ops.import_scene.fbx(filepath=str(fbx_path))
    reimported = [bpy.data.objects[n] for n in bpy.data.objects.keys() if n not in prev_names]
    re_tris = count_tris(reimported)
    for o in reimported:
        bpy.data.objects.remove(o, do_unlink=True)

    stats = {
        "size_m": [1.0, 1.0],
        "high_triangles": int(high_tris),
        "low_triangles": int(low_tris),
        "reimported_triangles": int(re_tris),
        "zero_uv_triangles": int(zero_uv_tris),
        "uv_bounds": [[round(uv_min[0], 4), round(uv_min[1], 4)], [round(uv_max[0], 4), round(uv_max[1], 4)]],
        "fbx_bytes": fbx_path.stat().st_size,
        "textures": {p.name: p.stat().st_size for p in sorted(out_dir.glob("*.png"))},
    }
    (out_dir / "bodenriss_probe.json").write_text(json.dumps(stats, indent=2))
    print("VERIFY:", json.dumps(stats, indent=2), flush=True)
    assert re_tris == low_tris, f"Roundtrip mismatch: {re_tris} vs {low_tris}"
    assert zero_uv_tris == 0, f"Zero UV triangles found: {zero_uv_tris}"
    assert uv_min[0] >= 0.0 and uv_min[1] >= 0.0 and uv_max[0] <= 1.0 and uv_max[1] <= 1.0
    return stats


def build_all(root):
    out_dir, high_dir, scans_dir = root / "spiel", root / "hoch", root / "scans"
    out_dir.mkdir(parents=True, exist_ok=True)
    high_dir.mkdir(parents=True, exist_ok=True)

    bpy.ops.wm.read_factory_settings(use_empty=True)

    print("Loading CC0 concrete_floor_damaged_01 scans...", flush=True)
    scans = {
        "diff": load_image_np(scans_dir / "concrete_floor_damaged_01_Diffuse.jpg", "sRGB"),
        "disp": load_image_np(scans_dir / "concrete_floor_damaged_01_Displacement.jpg", "Non-Color")[:, :, 0],
        "rough": load_image_np(scans_dir / "concrete_floor_damaged_01_Rough.jpg", "Non-Color")[:, :, 0],
    }

    make_micro_detail_maps(scans, out_dir)

    print("Building unified master fracture contours (identical Low & High alignment)...", flush=True)
    master_dict, hair_exts = build_master_fractures()
    slabs_low = sample_slabs_from_master(master_dict, crack_step=0.0072)
    slabs_high = sample_slabs_from_master(master_dict, crack_step=0.0014)

    mat_slab = make_high_pixel_material(scans_dir, "slab")
    mat_bed = make_high_pixel_material(scans_dir, "bed")
    mat_rubble = make_high_pixel_material(scans_dir, "rubble")

    low_objs, high_objs, cage_objs = [], [], []
    packer_low, packer_high = WallUVPacker(), WallUVPacker()

    for s_lo, s_hi in zip(slabs_low, slabs_high):
        print(f"Building {s_lo['name']} (Low + Cage & High)...", flush=True)
        m_lo, m_cg = build_slab_mesh(s_lo, scans, False, hair_exts, packer_low)
        o_lo = bpy.data.objects.new(m_lo.name, m_lo)
        bpy.context.scene.collection.objects.link(o_lo)
        low_objs.append(o_lo)
        o_cg = bpy.data.objects.new(m_cg.name, m_cg)
        bpy.context.scene.collection.objects.link(o_cg)
        cage_objs.append(o_cg)

        m_hi, _ = build_slab_mesh(s_hi, scans, True, hair_exts, packer_high)
        m_hi.materials.append(mat_slab)
        o_hi = bpy.data.objects.new(m_hi.name, m_hi)
        bpy.context.scene.collection.objects.link(o_hi)
        high_objs.append(o_hi)

    print("Building sculpted dry dust bed & 81+540 matte angular concrete splitt...", flush=True)
    bed_lo, rub_lo = build_bed_and_rubble(slabs_low, False)
    bed_hi, rub_hi = build_bed_and_rubble(slabs_high, True)
    bed_hi.materials.append(mat_bed)
    rub_hi.materials.append(mat_rubble)

    for m_lo, m_hi in ((bed_lo, bed_hi), (rub_lo, rub_hi)):
        o_lo = bpy.data.objects.new(m_lo.name, m_lo)
        o_hi = bpy.data.objects.new(m_hi.name, m_hi)
        bpy.context.scene.collection.objects.link(o_lo)
        bpy.context.scene.collection.objects.link(o_hi)
        low_objs.append(o_lo)
        high_objs.append(o_hi)
        if "Rubble" in m_lo.name:
            bm_c = bmesh.new()
            bm_c.from_mesh(m_lo)
            bm_c.normal_update()
            for v in bm_c.verts:
                v.co += v.normal * 0.0011
            m_rc = bpy.data.meshes.new("CrackRubble_Cage")
            bm_c.to_mesh(m_rc)
            bm_c.free()
            o_rc = bpy.data.objects.new(m_rc.name, m_rc)
            bpy.context.scene.collection.objects.link(o_rc)
            cage_objs.append(o_rc)
        else:
            cage_objs.append(None)

    bake_all_maps(low_objs, high_objs, cage_objs, mat_rubble, out_dir, tex_size=2048)
    for cg in cage_objs:
        if cg is not None:
            bpy.data.objects.remove(cg, do_unlink=True)
    verify_and_export(low_objs, high_objs, out_dir)

    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(high_dir / "Bodenriss_Hoch.blend"), compress=True)
    print("Saved Bodenriss_Hoch.blend", flush=True)


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1 :]
    workdir = Path(argv[0])
    mode = argv[1]
    extra = argv[2:]

    if mode in ("build", "all"):
        build_all(workdir)
    if mode == "render":
        quick = "test" in extra
        modes = [m for m in extra if m != "test"] or ["Grau", "Farbe", "Albedo", "Draht", "Hoch"]
        render_views(workdir, modes, quick=quick)
    elif mode == "all":
        render_views(workdir, ["Grau", "Farbe", "Albedo", "Draht", "Hoch"], quick="test" in extra)
