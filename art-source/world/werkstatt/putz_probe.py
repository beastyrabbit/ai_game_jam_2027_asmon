"""1x1 m damaged Orisune plaster wall probe (Punkt 2, rev 04):
Organic flaked lime plaster (no grid cross) + beveled break & lifted flake + coarse sandy undercoat +
real 3D individual protruding stone blocks in recessed mortar bed + irregular hairlines & through-wall crack.

Fixes incorporated for putz04 (after Main review of putz03):
  1. Real 3D individual stone blocks in MasonryCore: staggered running-bond hewn Orisune stones (~15-20 cm
     wide x 9.5 cm tall) protruding 5-10 mm individually from a deep recessed sandy mortar bed, with
     individual tilt, chipped/rounded bevelled corners, broken edges, and varied stone shades.
  2. Organic flaked plaster break edge (NO cookie-cutter scallops): mixed straight flat-shear segments and
     crumbled jagged sections, varying oblique bevel angles, one subtly lifted hollow plaster flake with
     a parallel delamination crack behind it.
  3. Irregular, unequal branched hairlines (NO symmetric star!) + one independent diagonal crack running
     across the wall with NO connection to the hole.
  4. Right-angle architectural panel joint cross completely removed -> continuous troweled lime plaster.

Usage (inside Blender 5.3.1):
  blender --background --python-exit-code 1 --threads 8 --python art-source/world/werkstatt/putz_probe.py -- <workdir> <mode> [views...]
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

sys.path.insert(0, str(Path(__file__).resolve().parent))
from prueflicht import (
    apply_view_settings,
    load_approved_floor_slab,
    make_approved_floor_material,
    setup_shared_world_lighting,
)


# ---------------------------------------------------------------------------
# 1. Deterministic 3D Noise & Mineral Helpers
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
    return np.sqrt(f1), np.sqrt(f2) - np.sqrt(f1), cid, rx, ry, rz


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
# 2. Organic Flaked Plaster Contours (Flat Slabs + Crumbled Sections, NO Scallops!)
# ---------------------------------------------------------------------------

def ensure_ccw(poly):
    area = 0.5 * np.sum(poly[:, 0] * np.roll(poly[:, 1], -1) - poly[:, 1] * np.roll(poly[:, 0], -1))
    return poly if area > 0 else poly[::-1]


def subdivide_slab_fracture_closed(ctrl_with_roughness, rng):
    """Build organic plaster flake fracture: alternates flat sheared slab edges with crumbled jagged stretches!

    Each item is (x, z, edge_roughness) where edge_roughness controls how straight (0.04) vs crumbled (0.18)
    the segment to the next vertex breaks. Eliminates repetitive cookie-cutter arcs & star spikes!
    """
    pts = []
    n = len(ctrl_with_roughness)
    for i in range(n):
        x0, z0, rough = ctrl_with_roughness[i]
        x1, z1, _ = ctrl_with_roughness[(i + 1) % n]
        seg = [np.array([x0, z0], dtype=np.float64), np.array([x1, z1], dtype=np.float64)]
        # 4 levels of asymmetric fracture detail tuned per segment!
        for lvl in range(4):
            nxt = [seg[0]]
            # Straight sheared stretches stay nearly linear at coarse levels and only micro-chip at fine levels
            amp = rough * (0.62 ** lvl) if lvl > 0 else rough * 0.85
            for a, b in zip(seg[:-1], seg[1:]):
                d = b - a
                L = float(np.linalg.norm(d))
                if L < 0.0025:
                    nxt.append(b)
                    continue
                perp = np.array([-d[1], d[0]]) / L
                t = rng.uniform(0.36, 0.64)
                off = rng.uniform(-1.0, 1.0) * amp * L
                nxt.append(a + d * t + perp * off)
                nxt.append(b)
            seg = nxt
        pts.extend(seg[:-1])
    return np.array(pts, dtype=np.float64)


def subdivide_jagged_open(pts, depth=4, amp=0.075, rng=None):
    if rng is None:
        rng = np.random.default_rng(7)
    arr = [np.array(p, dtype=np.float64) for p in pts]
    for level in range(depth):
        out = [arr[0]]
        local_amp = amp * (0.66 ** level)
        for a, b in zip(arr[:-1], arr[1:]):
            d = b - a
            L = float(np.linalg.norm(d))
            if L < 0.002:
                out.append(b)
                continue
            perp = np.array([-d[1], d[0]]) / L
            t = rng.uniform(0.35, 0.65)
            off = rng.uniform(-1.0, 1.0) * local_amp * L
            out.append(a + d * t + perp * off)
            out.append(b)
        arr = out
    return np.array(arr, dtype=np.float64)


def resample_closed(pts, step):
    closed = np.vstack((pts, pts[0:1]))
    diffs = np.diff(closed, axis=0)
    seg_lens = np.linalg.norm(diffs, axis=1)
    cum = np.r_[0.0, np.cumsum(seg_lens)]
    total = float(cum[-1])
    n = max(12, int(math.ceil(total / step)))
    s_new = np.linspace(0.0, total, n, endpoint=False)
    out = np.column_stack((np.interp(s_new, cum, closed[:, 0]), np.interp(s_new, cum, closed[:, 1])))
    return out, s_new, total


def remove_close_pts(poly, min_dist=0.0018):
    out = [poly[0]]
    for p in poly[1:]:
        if np.linalg.norm(p - out[-1]) >= min_dist:
            out.append(p)
    if len(out) > 2 and np.linalg.norm(out[-1] - out[0]) < min_dist:
        out.pop()
    return np.array(out, dtype=np.float64)


def point_in_poly(px, pz, poly):
    x = np.asarray(px, dtype=np.float64)
    z = np.asarray(pz, dtype=np.float64)
    inside = np.zeros(x.shape, dtype=bool)
    n = len(poly)
    x1, z1 = poly[:, 0], poly[:, 1]
    x2, z2 = np.roll(x1, -1), np.roll(z1, -1)
    for i in range(n):
        cond = ((z1[i] > z) != (z2[i] > z)) & (
            x < (x2[i] - x1[i]) * (z - z1[i]) / ((z2[i] - z1[i]) + 1e-18) + x1[i]
        )
        inside ^= cond
    return inside


def dist_to_segments(pts_xz, seg_a, seg_b):
    m = len(pts_xz)
    out = np.full(m, 1e9, dtype=np.float64)
    ab = seg_b - seg_a
    ab2 = np.maximum(np.sum(ab * ab, axis=1), 1e-15)
    chunk = 4096
    for i in range(0, m, chunk):
        p = pts_xz[i : i + chunk]
        ap = p[:, None, :] - seg_a[None, :, :]
        t = np.clip(np.sum(ap * ab[None, :, :], axis=2) / ab2[None, :], 0.0, 1.0)
        proj = seg_a[None, :, :] + t[:, :, None] * ab[None, :, :]
        d2 = np.sum((p[:, None, :] - proj) ** 2, axis=2)
        out[i : i + chunk] = np.sqrt(np.min(d2, axis=1))
    return out


def build_master_plaster_layout():
    """Organic flat-slab plaster delamination contours (NO cookie-cutter arcs, NO star hairlines!).

    - h_top: Asymmetric diagonal plaster loss with long nearly-straight sheared segments (following mortar
      lines & flat cleavage) alternating with crumbled angular steps — no uniform scalloped arcs!
    - h_sat: Small elongated flat-sheared chip in lower-left.
    - h_under: Asymmetric inner undercoat loss exposing staggered 3D stone courses (tight rim on left/top,
      wide rough sandy basecoat shelf on right/bottom).
    - Hairlines (NON-star!):
        * 1 short crooked branched crack leaving lower-right corner of hole (15 cm + 7 cm side fork)
        * 1 long crooked crack climbing up-left from top of hole (28 cm)
        * 1 parallel delamination crack hugging ~2.2 cm behind the slightly lifted hollow flake on the right!
        * 1 completely INDEPENDENT through-wall settlement crack running diagonally across the entire wall
          from (-0.49, 0.78) to (+0.49, 0.92) with a subtle fork — ZERO connection to the hole!
    """
    rng = np.random.default_rng(202794)

    # Outer finish-plaster loss: flat sheared slabs + stepped ledges (roughness alternates 0.04 straight vs 0.14 crumbled!)
    ctrl_top = [
        (-0.23, 0.27, 0.05),   # long straight bottom-left shear
        (-0.07, 0.24, 0.13),   # crumbled step
        (0.03, 0.21, 0.04),    # straight horizontal fracture along stone course!
        (0.19, 0.22, 0.14),    # jagged corner
        (0.25, 0.30, 0.05),    # straight steep right fracture
        (0.23, 0.43, 0.04),    # straight stepped shelf (next to hollow lifted flake!)
        (0.27, 0.48, 0.12),    # angular step out
        (0.24, 0.62, 0.05),    # flat diagonal shear up-left
        (0.12, 0.72, 0.14),    # crumbled top ridge
        (-0.03, 0.75, 0.04),   # flat top fracture
        (-0.18, 0.71, 0.13),   # stepped corner
        (-0.21, 0.56, 0.05),   # straight vertical shear along brick edge
        (-0.18, 0.44, 0.12),   # crumbled notch
        (-0.26, 0.36, 0.06),   # flat diagonal return
    ]
    h_top = ensure_ccw(remove_close_pts(subdivide_slab_fracture_closed(ctrl_top, rng)))

    # Small irregular flat-sheared flake in lower-left (NOT a geometric pentagon)
    ctrl_sat = [
        (-0.34, 0.14, 0.05),
        (-0.25, 0.13, 0.12),
        (-0.23, 0.19, 0.04),
        (-0.27, 0.23, 0.13),
        (-0.33, 0.20, 0.06),
    ]
    h_sat = ensure_ccw(remove_close_pts(subdivide_slab_fracture_closed(ctrl_sat, rng)))

    # Inner undercoat loss exposing staggered 3D stone courses (asymmetric: hugs top-left, wide shelf bottom-right)
    ctrl_under = [
        (-0.16, 0.35, 0.05),   # straight horizontal base along stone mortar course
        (0.01, 0.34, 0.13),    # crumbled turn
        (0.09, 0.39, 0.05),    # diagonal stone-corner break
        (0.13, 0.50, 0.12),    # jagged step
        (0.10, 0.62, 0.04),    # flat upper-right shear
        (-0.02, 0.67, 0.13),   # crumbled top
        (-0.14, 0.65, 0.05),   # straight top-left drop
        (-0.17, 0.49, 0.11),   # irregular vertical break
    ]
    h_under = ensure_ccw(remove_close_pts(subdivide_slab_fracture_closed(ctrl_under, rng)))

    # Core structural crack running through exposed masonry stones (steps partially along mortar!)
    c_core = subdivide_jagged_open(
        [(-0.07, 0.26), (-0.04, 0.39), (-0.01, 0.48), (-0.03, 0.57), (0.01, 0.69)],
        depth=4,
        amp=0.07,
        rng=rng,
    )

    # 1. Irregular unequal cracks from hole (only 2, NOT a symmetric star!)
    hl_up = subdivide_jagged_open(
        [(-0.08, 0.72), (-0.11, 0.81), (-0.16, 0.88), (-0.14, 0.94)], depth=4, amp=0.09, rng=rng
    )
    hl_up_fork = subdivide_jagged_open(
        [(-0.11, 0.81), (-0.05, 0.86), (-0.01, 0.88)], depth=3, amp=0.08, rng=rng
    )
    hl_down = subdivide_jagged_open(
        [(0.17, 0.23), (0.22, 0.15), (0.20, 0.08)], depth=4, amp=0.09, rng=rng
    )
    hl_down_fork = subdivide_jagged_open(
        [(0.22, 0.15), (0.28, 0.12), (0.31, 0.10)], depth=3, amp=0.08, rng=rng
    )

    # 2. Parallel delamination crack ~2.2 cm behind the slightly lifted hollow flake on the right edge!
    hl_parallel = subdivide_jagged_open(
        [(0.27, 0.29), (0.285, 0.38), (0.305, 0.47), (0.285, 0.57), (0.26, 0.63)],
        depth=4,
        amp=0.06,
        rng=rng,
    )

    # 3. COMPLETELY INDEPENDENT diagonal settlement crack crossing the ENTIRE wall (ZERO connection to hole!)
    hl_through = subdivide_jagged_open(
        [
            (-0.495, 0.76),
            (-0.34, 0.80),
            (-0.19, 0.85),
            (-0.02, 0.87),
            (0.16, 0.85),
            (0.33, 0.89),
            (0.495, 0.92),
        ],
        depth=4,
        amp=0.085,
        rng=rng,
    )
    hl_through_fork = subdivide_jagged_open(
        [(0.16, 0.85), (0.24, 0.79), (0.30, 0.75)], depth=3, amp=0.08, rng=rng
    )

    return {
        "h_top": h_top,
        "h_sat": h_sat,
        "h_under": h_under,
        "core_crack": c_core,
        "hairlines": [hl_up, hl_up_fork, hl_down, hl_down_fork, hl_parallel, hl_through, hl_through_fork],
        "hollow_flake_center": np.array([0.265, 0.45], dtype=np.float64),
    }


# ---------------------------------------------------------------------------
# 3. Layered Wall Geometry (Continuous Lime Plaster + Hollow Flake + Varying Oblique Rim)
# ---------------------------------------------------------------------------

def build_outer_square(step=0.040):
    corners = [(-0.50, 0.00), (0.50, 0.00), (0.50, 1.00), (-0.50, 1.00)]
    pts = []
    for i in range(4):
        a = np.array(corners[i], dtype=np.float64)
        b = np.array(corners[(i + 1) % 4], dtype=np.float64)
        n = max(1, int(round(np.linalg.norm(b - a) / step)))
        for k in range(n):
            pts.append(a + (b - a) * (k / n))
    return np.array(pts, dtype=np.float64)


class RimUVPacker:
    """Strict 1:1 isotropic UV strip packer for plaster & undercoat broken edge walls."""

    def __init__(self, max_depth=0.015):
        self.u_cur = 0.014
        self.row = 0
        self.u_max = 0.986
        self.scale = 0.39
        self.row_height = max_depth * self.scale + 0.009

    def __call__(self, length_m):
        span_u = length_m * self.scale
        if span_u > (self.u_max - 0.028):
            local_scale = (self.u_max - 0.028) / length_m
            if self.u_cur > 0.02:
                self.row += 1
                self.u_cur = 0.014
            u0, v0 = self.u_cur, 0.014 + self.row * (self.row_height + 0.008)
            self.row += 1
            self.u_cur = 0.014
            return u0, v0, local_scale
        if self.u_cur + span_u > self.u_max:
            self.row += 1
            self.u_cur = 0.014
        u0, v0 = self.u_cur, 0.014 + self.row * (self.row_height + 0.008)
        self.u_cur += span_u + 0.016
        return u0, v0, self.scale


def build_perforated_layer(
    name,
    y_front,
    thickness,
    holes_master,
    hairlines,
    hollow_center,
    scans,
    high,
    uv_rect,
    rim_packer,
    layer_id,
    clip_outer_poly=None,
):
    """Build a standing continuous plaster layer (NO prefab panel grid!) with oblique sheared fracture rims."""
    edge_step = 0.0014 if high else 0.0045
    outer = (
        resample_closed(clip_outer_poly, edge_step)[0]
        if clip_outer_poly is not None
        else build_outer_square(0.020 if high else 0.042)
    )
    outer = ensure_ccw(outer)

    holes = [ensure_ccw(resample_closed(h, edge_step)[0]) for h in holes_master]
    hole_a = np.vstack([h for h in holes])
    hole_b = np.vstack([np.roll(h, -1, axis=0) for h in holes])

    xmin, zmin = outer.min(axis=0)
    xmax, zmax = outer.max(axis=0)

    if high:
        step_g = 0.0022
        gx = np.arange(xmin + step_g, xmax, step_g)
        gz = np.arange(zmin + step_g, zmax, step_g)
        xx, zz = np.meshgrid(gx, gz)
        cand = np.column_stack((xx.ravel(), zz.ravel()))
        keep = point_in_poly(cand[:, 0], cand[:, 1], outer)
        for h in holes:
            keep &= ~point_in_poly(cand[:, 0], cand[:, 1], h)
        cand = cand[keep]
        d_h = dist_to_segments(cand, hole_a, hole_b)
        d_hair = np.full(len(cand), 1.0)
        if hairlines and layer_id < 0.25:
            ha = np.vstack([e[:-1] for e in hairlines])
            hb = np.vstack([e[1:] for e in hairlines])
            d_hair = dist_to_segments(cand, ha, hb)
        near = (d_h < 0.042) | (d_hair < 0.012)
        ix = np.round((cand[:, 0] - xmin) / step_g).astype(np.int64)
        iz = np.round((cand[:, 1] - zmin) / step_g).astype(np.int64)
        far_keep = ((ix % 2) == 0) & ((iz % 2) == 0)
        d_out = dist_to_segments(cand, outer, np.roll(outer, -1, axis=0))
        inner_pts = cand[(near | far_keep) & (d_h > 0.0010) & (d_out > 0.0015)]
    else:
        step_g = 0.020
        gx = np.arange(xmin + 0.015, xmax, step_g)
        gz = np.arange(zmin + 0.015, zmax, step_g)
        xx, zz = np.meshgrid(gx, gz)
        cand = np.column_stack((xx.ravel(), zz.ravel()))
        keep = point_in_poly(cand[:, 0], cand[:, 1], outer)
        for h in holes:
            keep &= ~point_in_poly(cand[:, 0], cand[:, 1], h)
        cand = cand[keep]
        d_h = dist_to_segments(cand, hole_a, hole_b)
        d_out = dist_to_segments(cand, outer, np.roll(outer, -1, axis=0))
        ix = np.round((cand[:, 0] - xmin) / step_g).astype(np.int64)
        iz = np.round((cand[:, 1] - zmin) / step_g).astype(np.int64)
        coarse = ((ix % 2) == 0) & ((iz % 2) == 0)
        inner_pts = cand[((d_h < 0.038) | coarse) & (d_h > 0.0038) & (d_out > 0.005)]

    verts_2d = list(outer)
    edges_2d = [(i, (i + 1) % len(outer)) for i in range(len(outer))]
    for h in holes:
        off = len(verts_2d)
        verts_2d.extend(h)
        edges_2d.extend([(off + i, off + (i + 1) % len(h)) for i in range(len(h))])

    # Continuous CDT-constrained hairlines on High-Poly Top Plaster (zero dotted stitches!)
    if high and hairlines and layer_id < 0.25:
        hair_segs = []
        for hl in hairlines:
            diffs = np.diff(hl, axis=0)
            cum = np.r_[0.0, np.cumsum(np.linalg.norm(diffs, axis=1))]
            if cum[-1] < 1e-4:
                continue
            n_hl = max(12, int(cum[-1] / 0.0028))
            s_hl = np.linspace(0.0, cum[-1], n_hl)
            pts_hl = np.column_stack((np.interp(s_hl, cum, hl[:, 0]), np.interp(s_hl, cum, hl[:, 1])))
            ok = point_in_poly(pts_hl[:, 0], pts_hl[:, 1], outer)
            for h in holes:
                ok &= ~point_in_poly(pts_hl[:, 0], pts_hl[:, 1], h)
            ok &= (dist_to_segments(pts_hl, hole_a, hole_b) > 0.0024) & (
                dist_to_segments(pts_hl, outer, np.roll(outer, -1, axis=0)) > 0.0024
            )
            run = []
            for p_i, valid in enumerate(ok):
                if valid:
                    run.append(pts_hl[p_i])
                else:
                    if len(run) >= 2:
                        hair_segs.append(np.array(run, dtype=np.float64))
                    run = []
            if len(run) >= 2:
                hair_segs.append(np.array(run, dtype=np.float64))
        for seg in hair_segs:
            off = len(verts_2d)
            verts_2d.extend(seg)
            edges_2d.extend([(off + i, off + i + 1) for i in range(len(seg) - 1)])
            t = np.zeros_like(seg)
            t[1:-1] = seg[2:] - seg[:-2]
            t[0], t[-1] = seg[1] - seg[0], seg[-1] - seg[-2]
            tl = np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
            n_v = np.column_stack((-t[:, 1] / tl[:, 0], t[:, 0] / tl[:, 0]))
            for side in (-0.0014, 0.0014):
                fl = seg + n_v * side
                ok_f = point_in_poly(fl[:, 0], fl[:, 1], outer)
                for h in holes:
                    ok_f &= ~point_in_poly(fl[:, 0], fl[:, 1], h)
                ok_f &= (dist_to_segments(fl, hole_a, hole_b) > 0.0018) & (
                    dist_to_segments(fl, outer, np.roll(outer, -1, axis=0)) > 0.0018
                )
                verts_2d.extend(fl[ok_f])

    verts_2d.extend(inner_pts)

    cdt_v = [Vector((float(p[0]), float(p[1]))) for p in verts_2d]
    out_v, _, out_f, _, _, _ = delaunay_2d_cdt(cdt_v, edges_2d, [list(range(len(outer)))], 3, 1e-6)
    face_xz = np.array([(v.x, v.y) for v in out_v], dtype=np.float64)

    valid_faces, centroids = [], []
    for f in out_f:
        if len(f) < 3:
            continue
        cx = sum(face_xz[i, 0] for i in f) / len(f)
        cz = sum(face_xz[i, 1] for i in f) / len(f)
        centroids.append((cx, cz))
        valid_faces.append(f)
    if centroids:
        c_arr = np.array(centroids, dtype=np.float64)
        in_hole = np.zeros(len(c_arr), dtype=bool)
        for h in holes:
            in_hole |= point_in_poly(c_arr[:, 0], c_arr[:, 1], h)
        valid_faces = [f for f, ih in zip(valid_faces, in_hole) if not ih]

    fx, fz = face_xz[:, 0], face_xz[:, 1]
    u_s = (fx + 0.5) / 1.15 + 0.37
    v_s = fz / 1.15 + 0.22
    d_scan = (sample_tile(scans["disp"], u_s, v_s) - 0.5) * 2.0
    n_med = fbm_3d(fx, np.zeros_like(fx), fz, base_scale=9.5, octaves=3, seed=511 + int(layer_id * 20))
    n_fine = fbm_3d(fx, np.zeros_like(fx), fz, base_scale=72.0, octaves=3, seed=512 + int(layer_id * 20))
    d_hole = dist_to_segments(face_xz, hole_a, hole_b)

    hair_g = np.zeros_like(fx, dtype=np.float32)
    if layer_id < 0.25:
        if hairlines:
            ha = np.vstack([e[:-1] for e in hairlines])
            hb = np.vstack([e[1:] for e in hairlines])
            dh = dist_to_segments(face_xz, ha, hb)
            # Slightly variable width along cracks (0.7 to 1.4 mm)
            w_hair = np.clip(0.00125 + n_med * 0.00035, 0.00075, 0.00155)
            hair_g = np.clip(1.0 - dh / w_hair, 0.0, 1.0).astype(np.float32)
        trowel_top = fbm_3d(fx * 1.4, np.zeros_like(fx), fz * 0.7, base_scale=5.2, octaves=3, seed=521)
        # Subtle general edge lift + distinct HOLLOW LIFTED FLAKE (~2.1 mm bulge) along right break edge!
        d_flake = np.hypot((fx - hollow_center[0]) / 0.075, (fz - hollow_center[1]) / 0.16)
        hollow_lift = np.exp(-(d_flake ** 2)) * np.exp(-((d_hole / 0.055) ** 2)) * 0.0021
        edge_lift = np.exp(-((d_hole / 0.016) ** 2)) * 0.00055 + hollow_lift
        if high:
            fy = (
                y_front
                - edge_lift
                + trowel_top * 0.00080
                + d_scan * 0.00045
                + n_fine * 0.00022
                + hair_g * 0.0021
            )
        else:
            fy = y_front - edge_lift * 0.85
    else:
        f1_s, _, cid_s, *_ = worley_3d(fx, np.zeros_like(fx), fz, scale=195.0, seed=533)
        peb = np.clip(1.0 - (f1_s / 0.32) ** 2.0, 0.0, 1.0) * (cid_s > 0.38).astype(np.float32)
        trowel_u = fbm_3d(fx * 0.55, np.zeros_like(fx), fz * 2.1, base_scale=16.0, octaves=3, seed=534)
        crumb_dip = np.exp(-((d_hole / 0.014) ** 2)) * 0.0014
        if high:
            fy = y_front + crumb_dip + d_scan * 0.0018 + trowel_u * 0.0016 + n_fine * 0.00095 - peb * 0.0015
        else:
            fy = y_front + crumb_dip * 0.5 + trowel_u * 0.0009

    # SurfMask: R=layer_id, G=0 (no panel grid!), B=hairline, A=edge_wear
    rim_wear = np.clip(1.0 - (d_hole + n_med * 0.003) / 0.015, 0.0, 1.0) * 0.42
    front_mask = np.column_stack((np.full_like(fx, layer_id), np.zeros_like(fx), hair_g, rim_wear)).astype(np.float32)

    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    mask_layer = bm.loops.layers.color.new("SurfMask")
    bm_verts = [bm.verts.new((float(fx[i]), float(fy[i]), float(fz[i]))) for i in range(len(fx))]
    bm.verts.ensure_lookup_table()

    u0_r, v0_r, u1_r, v1_r = uv_rect
    x_span = max(xmax - xmin, 1e-6)
    z_span = max(zmax - zmin, 1e-6)

    def front_uv(x, z):
        if clip_outer_poly is not None:
            return (float(u0_r + (x - xmin) / x_span * (u1_r - u0_r)), float(v0_r + (z - zmin) / z_span * (v1_r - v0_r)))
        return (float(u0_r + (x + 0.5) * (u1_r - u0_r)), float(v0_r + z * (v1_r - v0_r)))

    for f_idx in valid_faces:
        f_verts = [bm_verts[i] for i in f_idx]
        v0, v1, v2 = f_verts[0].co, f_verts[1].co, f_verts[2].co
        if (v1 - v0).cross(v2 - v0).y > 0:
            f_verts.reverse()
            f_idx = list(reversed(f_idx))
        try:
            face = bm.faces.new(f_verts)
        except ValueError:
            continue
        face.smooth = True
        for loop, vi in zip(face.loops, f_idx):
            loop[uv_layer].uv = front_uv(fx[vi], fz[vi])
            m = front_mask[vi]
            loop[mask_layer] = (float(m[0]), float(m[1]), float(m[2]), float(m[3]))

    # Dedicated fractured rim walls with VARYING oblique shear splay (real plaster breaks obliquely in stretches!)
    depth_fracs = (
        np.concatenate((np.array([0.0, 0.06, 0.16]), np.linspace(0.28, 1.0, 12)))
        if high
        else np.array([0.0, 0.15, 0.55, 1.0])
    )
    n_rings = len(depth_fracs)

    for h in holes:
        m = len(h)
        closed_h = np.vstack((h, h[0:1]))
        seg_lens = np.linalg.norm(np.diff(closed_h, axis=0), axis=1)
        s_along = np.r_[0.0, np.cumsum(seg_lens)]
        total_len = float(s_along[-1])
        uv_u0, uv_v0, uv_scale = rim_packer(total_len)

        nx = np.zeros(m, dtype=np.float64)
        nz = np.zeros(m, dtype=np.float64)
        for i in range(m):
            t = h[(i + 1) % m] - h[(i - 1) % m]
            tl = math.hypot(t[0], t[1])
            if tl > 1e-9:
                nx[i] = -t[1] / tl
                nz[i] = t[0] / tl

        h_front_idx = [int(np.argmin((fx - h[i, 0]) ** 2 + (fz - h[i, 1]) ** 2)) for i in range(m)]
        bx, bz = h[:, 0], h[:, 1]
        by = np.array([fy[idx] for idx in h_front_idx], dtype=np.float64)

        # Vary oblique shear splay along perimeter (0.15 steep -> 0.85 shallow oblique fracture bevel!)
        # Under the hollow lifted flake on right, undercut slightly backward (-0.18) so a dark hollow gap forms!
        splay_noise = fbm_3d(bx, np.zeros_like(bx), bz, base_scale=5.5, octaves=2, seed=777 + int(layer_id * 10))
        d_fl = np.hypot((bx - hollow_center[0]) / 0.08, (bz - hollow_center[1]) / 0.15)
        is_hollow = np.exp(-(d_fl ** 2)) if layer_id < 0.25 else np.zeros_like(bx)
        splay_slope = np.clip(0.42 + splay_noise * 0.45, 0.14, 0.88) * (1.0 - is_hollow) - 0.22 * is_hollow

        ring_verts, ring_masks = [], []
        for r_i, df in enumerate(depth_fracs):
            d = df * thickness
            py = by + d
            _, edge_m, cid_m, rx_m, _, rz_m = worley_3d(bx, py, bz, scale=95.0, seed=701 + int(layer_id * 10))
            f1_g, _, cid_g, *_ = worley_3d(bx, py, bz, scale=260.0, seed=702 + int(layer_id * 10))
            scan_e = (sample_tile(scans["disp"], (bx + bz) * 3.2 + 0.1, py * 3.2 + 0.2) - 0.5) * 2.0
            lip_ramp = np.clip(d / 0.0009, 0.0, 1.0)
            splay = splay_slope * d
            if high:
                facet = ((cid_m - 0.5) * 0.0014 + (rx_m - rz_m) * 0.0007) * (0.4 + 0.6 * np.clip(edge_m / 0.10, 0.0, 1.0))
                has_gr = (cid_g < 0.38) | (cid_g > 0.75)
                gr_p = np.clip(1.0 - (f1_g / 0.32) ** 2.1, 0.0, 1.0) * has_gr.astype(np.float32)
                gr_s = np.where(cid_g < 0.38, 1.0, -0.85).astype(np.float32)
                agg = gr_p * gr_s * 0.0010
                off = np.clip(splay + lip_ramp * (facet + agg + scan_e * 0.0004), -0.0038, 0.0075)
            else:
                off = splay
            px = bx + nx * off
            pz = bz + nz * off
            if r_i == 0:
                verts_row = [bm_verts[idx] for idx in h_front_idx]
            else:
                verts_row = [bm.verts.new((float(px[k]), float(py[k]), float(pz[k]))) for k in range(m)]
            verts_row.append(verts_row[0])
            ring_verts.append(verts_row)
            agg_sig = np.clip(0.5 + 0.45 * (gr_p * gr_s) if high else np.full(m, 0.5), 0.0, 1.0)
            wmask = np.column_stack((
                np.full(m, 0.90 if layer_id < 0.25 else 0.96, dtype=np.float32),
                agg_sig.astype(np.float32),
                np.full(m, df, dtype=np.float32),
                np.ones(m, dtype=np.float32),
            ))
            wmask = np.vstack((wmask, wmask[0:1]))
            ring_masks.append(wmask)

        for r_i in range(n_rings - 1):
            for k in range(m):
                v00, v01 = ring_verts[r_i][k], ring_verts[r_i][k + 1]
                v11, v10 = ring_verts[r_i + 1][k + 1], ring_verts[r_i + 1][k]
                if len({v00, v01, v11, v10}) < 3:
                    continue
                n_est = (v10.co - v00.co).cross(v01.co - v00.co)
                dot_in = n_est.x * nx[k % m] + n_est.z * nz[k % m]
                quad = (v00, v10, v11, v01) if dot_in >= 0 else (v00, v01, v11, v10)
                u0, u1 = uv_u0 + s_along[k] * uv_scale, uv_u0 + s_along[k + 1] * uv_scale
                vv0 = uv_v0 + depth_fracs[r_i] * thickness * uv_scale
                vv1 = uv_v0 + depth_fracs[r_i + 1] * thickness * uv_scale
                uvs = [(u0, vv0), (u0, vv1), (u1, vv1), (u1, vv0)] if dot_in >= 0 else [(u0, vv0), (u1, vv0), (u1, vv1), (u0, vv1)]
                ms = (
                    [ring_masks[r_i][k], ring_masks[r_i + 1][k], ring_masks[r_i + 1][k + 1], ring_masks[r_i][k + 1]]
                    if dot_in >= 0
                    else [ring_masks[r_i][k], ring_masks[r_i][k + 1], ring_masks[r_i + 1][k + 1], ring_masks[r_i + 1][k]]
                )
                try:
                    face = bm.faces.new(quad)
                except ValueError:
                    continue
                face.smooth = True
                for loop, uv_p, mm in zip(face.loops, uvs, ms):
                    loop[uv_layer].uv = (float(uv_p[0]), float(uv_p[1]))
                    loop[mask_layer] = (float(mm[0]), float(mm[1]), float(mm[2]), float(mm[3]))

    # Clean outward-facing side skirts on the 1x1 m outer sample block
    if layer_id < 0.25 and clip_outer_poly is None:
        n_o = len(outer)
        o_front_idx = [int(np.argmin((fx - outer[i, 0]) ** 2 + (fz - outer[i, 1]) ** 2)) for i in range(n_o)]
        back_verts = [bm.verts.new((float(outer[i, 0]), y_front + 0.042, float(outer[i, 1]))) for i in range(n_o)]
        for i in range(n_o):
            j = (i + 1) % n_o
            v00, v01 = bm_verts[o_front_idx[i]], bm_verts[o_front_idx[j]]
            v10, v11 = back_verts[i], back_verts[j]
            mid_x = 0.5 * (outer[i, 0] + outer[j, 0])
            mid_z = 0.5 * (outer[i, 1] + outer[j, 1]) - 0.5
            n_est = (v01.co - v00.co).cross(v10.co - v00.co)
            dot_out = n_est.x * mid_x + n_est.z * mid_z
            quad = (v00, v01, v11, v10) if dot_out >= 0 else (v00, v10, v11, v01)
            try:
                face = bm.faces.new(quad)
            except ValueError:
                continue
            face.smooth = False
            s0 = 0.28 + outer[i, 1] * 0.65
            s1 = 0.28 + outer[j, 1] * 0.65
            if abs(s1 - s0) < 1e-4:
                s0 = 0.28 + (outer[i, 0] + 0.5) * 0.65
                s1 = 0.28 + (outer[j, 0] + 0.5) * 0.65
            for loop, uvp in zip(face.loops, [(0.002, s0), (0.002, s1), (0.012, s1), (0.012, s0)]):
                loop[uv_layer].uv = uvp
                loop[mask_layer] = (0.90, 0.5, 0.3, 1.0)

    bm.normal_update()
    mesh = bpy.data.meshes.new(name + ("_High" if high else "_Low"))
    bm.to_mesh(mesh)

    cage_mesh = None
    if not high:
        cage_bm = bm.copy()
        cage_bm.normal_update()
        for v in cage_bm.verts:
            v.co += v.normal * 0.0032
        cage_mesh = bpy.data.meshes.new(name + "_Cage")
        cage_bm.to_mesh(cage_mesh)
        cage_bm.free()

    bm.free()
    return mesh, cage_mesh


# ---------------------------------------------------------------------------
# 3b. REAL 3D Individual Protruding Stone Blocks in Recessed Mortar Bed!
# ---------------------------------------------------------------------------

def generate_stone_courses():
    """Deterministic staggered coursed Orisune stone blocks covering the exposed opening [-0.26, 0.24] x [0.24, 0.76].

    Each stone has its own width (12-19 cm), height (~9.5 cm), individual protrusion (5-10 mm out of the
    recessed mortar bed!), slight face tilt, and individual stone tone (0.0..1.0)!
    """
    rng = np.random.default_rng(202766)
    stones = []
    z_cur = 0.21
    row_i = 0
    while z_cur < 0.79:
        course_h = float(rng.uniform(0.088, 0.104))
        x_cur = -0.34 + (0.075 if (row_i % 2) == 1 else 0.0) + float(rng.uniform(-0.015, 0.015))
        while x_cur < 0.26:
            bw = float(rng.uniform(0.125, 0.185))
            # Joint width 9-13 mm (clear visible mortar bed around every single stone!)
            jx = float(rng.uniform(0.009, 0.013))
            jz = float(rng.uniform(0.009, 0.013))
            stones.append({
                "x0": x_cur + jx * 0.5,
                "x1": x_cur + bw - jx * 0.5,
                "z0": z_cur + jz * 0.5,
                "z1": z_cur + course_h - jz * 0.5,
                "protrude": float(rng.uniform(0.0055, 0.0105)),  # 5.5 to 10.5 mm 3D relief above mortar bed!
                "tilt_x": float(rng.uniform(-0.022, 0.022)),
                "tilt_z": float(rng.uniform(-0.022, 0.022)),
                "tone": float(rng.uniform(0.08, 0.94)),          # individual stone color variation!
                "seed": int(rng.integers(100, 99999)),
            })
            x_cur += bw
        z_cur += course_h
        row_i += 1
    return stones


def evaluate_3d_stones(fx, fz, stones, crack_pts, scans, high):
    """Evaluate real 3D individual protruding stone blocks + recessed sandy mortar bed + structural crack!"""
    n_pts = len(fx)
    y_mortar_bed = 0.0105  # Mortar bed sits 10.5 mm behind the front of the core!

    # Rough mortar bed base surface
    n_med = fbm_3d(fx, np.zeros_like(fx), fz, base_scale=22.0, octaves=3, seed=801)
    n_fine = fbm_3d(fx, np.zeros_like(fx), fz, base_scale=120.0, octaves=3, seed=802)
    _, _, cid_chip, *_ = worley_3d(fx, np.zeros_like(fx), fz, scale=65.0, seed=803)
    d_scan = (sample_tile(scans["disp"], (fx + 0.5) * 1.45 + 0.12, fz * 1.45 + 0.08) - 0.5) * 2.0

    # Accumulate individual 3D stone plateau height (0 = mortar bed, >0 = protruding stone block!)
    stone_h = np.zeros(n_pts, dtype=np.float32)
    stone_mask = np.zeros(n_pts, dtype=np.float32)
    stone_tone = np.full(n_pts, 0.5, dtype=np.float32)

    # Corner-chip noise so stone edges look naturally worn/chipped, NOT machine-perfect rectangles!
    edge_warp_x = fbm_3d(fx, np.zeros_like(fx), fz, base_scale=28.0, octaves=3, seed=841) * 0.0042
    edge_warp_z = fbm_3d(fx, np.zeros_like(fx), fz, base_scale=28.0, octaves=3, seed=842) * 0.0038
    wx = fx + edge_warp_x
    wz = fz + edge_warp_z

    for st in stones:
        # Broad bounding box check for speed
        in_bb = (fx >= st["x0"] - 0.018) & (fx <= st["x1"] + 0.018) & (fz >= st["z0"] - 0.018) & (fz <= st["z1"] + 0.018)
        if not np.any(in_bb):
            continue
        idx = np.where(in_bb)[0]
        lx = wx[idx]
        lz = wz[idx]
        cx = 0.5 * (st["x0"] + st["x1"])
        cz = 0.5 * (st["z0"] + st["z1"])
        hx = 0.5 * (st["x1"] - st["x0"])
        hz = 0.5 * (st["z1"] - st["z0"])

        # Rounded-corner SDF for individual hewn stone block (corner radius ~9 mm!)
        r_cor = 0.009
        qx = np.abs(lx - cx) - (hx - r_cor)
        qz = np.abs(lz - cz) - (hz - r_cor)
        sdf = np.hypot(np.maximum(qx, 0.0), np.maximum(qz, 0.0)) + np.minimum(np.maximum(qx, qz), 0.0) - r_cor

        # Positive inside stone, 0 at stone foot in mortar bed!
        # Steep rounded-bevel flank over ~7 mm -> unmistakable 3D protruding stone block with real bevel highlight!
        bevel_w = 0.0075
        u = np.clip(-sdf / bevel_w, 0.0, 1.0)
        # Convex rounded stone shoulder profile (steep rise from mortar bed, rounded chipped arris!)
        prof = np.sqrt(np.maximum(1.0 - (1.0 - u) ** 2, 0.0))

        # Per-stone chipped corner bites (Voronoi cleavage along stone border)
        border = (u > 0.05) & (u < 0.98)
        chip = np.where(border, np.clip((cid_chip[idx] - 0.62) * 2.2, 0.0, 0.45), 0.0)
        prof = np.maximum(prof - chip * 0.45, 0.0)

        # Individual protrusion + slight face tilt + natural rough hewn stone face relief
        tilt = (fx[idx] - cx) * st["tilt_x"] + (fz[idx] - cz) * st["tilt_z"]
        face_rough = (d_scan[idx] * 0.0016 + (cid_chip[idx] - 0.5) * 0.0014 + n_fine[idx] * 0.0006) if high else (d_scan[idx] * 0.0006)
        h_val = prof * (st["protrude"] + tilt + face_rough)

        better = h_val > stone_h[idx]
        sel = idx[better]
        stone_h[sel] = h_val[better]
        stone_mask[sel] = np.clip(u[better] * 1.4, 0.0, 1.0)
        stone_tone[sel] = st["tone"]

    # Deep structural masonry crack cutting through mortar & splitting stone blocks cleanly
    d_crack = dist_to_segments(np.column_stack((fx, fz)), crack_pts[:-1], crack_pts[1:])
    w_loc = 0.0040 * (0.50 + 0.70 * np.exp(-(((fz - 0.50) / 0.18) ** 2)))
    crack_open = np.clip(1.0 - d_crack / np.maximum(w_loc, 0.0012), 0.0, 1.0)
    crack_depth = (crack_open ** 0.85) * 0.017

    mortar_rough = (n_med * 0.0014 + n_fine * 0.0009 + d_scan * 0.0010) if high else (n_med * 0.0008)
    # Final Y offset from y_core (smaller Y = closer to camera = protruding stone!)
    y_rel = y_mortar_bed + mortar_rough * (1.0 - stone_mask) - stone_h + crack_depth
    return y_rel, stone_mask, crack_open, stone_tone


def build_masonry_core(y_core, layout, scans, high):
    """Layer 3: Real 3D individual protruding Orisune stones embedded in deep recessed sandy mortar bed!"""
    stones = generate_stone_courses()
    c = layout["core_crack"]

    # Resample crack centerline densely for crisp CDT crack alignment
    diffs = np.diff(c, axis=0)
    cum = np.r_[0.0, np.cumsum(np.linalg.norm(diffs, axis=1))]
    n_c = max(14, int(cum[-1] / (0.0020 if high else 0.0065)))
    s_c = np.linspace(0.0, cum[-1], n_c)
    c_pts = np.column_stack((np.interp(s_c, cum, c[:, 0]), np.interp(s_c, cum, c[:, 1])))

    t = np.zeros_like(c_pts)
    t[1:-1] = c_pts[2:] - c_pts[:-2]
    t[0], t[-1] = c_pts[1] - c_pts[0], c_pts[-1] - c_pts[-2]
    tl = np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
    n_c_vec = np.column_stack((-t[:, 1] / tl[:, 0], t[:, 0] / tl[:, 0]))
    hw = 0.0038 * (0.50 + 0.70 * np.exp(-(((c_pts[:, 1] - 0.50) / 0.18) ** 2)))
    flank_l = c_pts + n_c_vec * hw[:, None]
    flank_r = c_pts - n_c_vec * hw[:, None]

    # Tight core box behind cutouts [-0.26, 0.24] x [0.24, 0.76] (0.50 x 0.52 m)
    outer = np.array([(-0.26, 0.24), (0.24, 0.24), (0.24, 0.76), (-0.26, 0.76)], dtype=np.float64)
    outer = resample_closed(outer, 0.012 if high else 0.025)[0]

    # High: 2.0 mm grid (every stone edge & 10 mm mortar bed is razor-sharp 3D geometry!)
    # Low:  7.5 mm grid -> real protruding 3D stone silhouettes + deep recessed mortar joints in Low-Poly too!
    step_g = 0.0020 if high else 0.0075
    gx = np.arange(-0.252, 0.236, step_g)
    gz = np.arange(0.248, 0.756, step_g)
    xx, zz = np.meshgrid(gx, gz)
    grid = np.column_stack((xx.ravel(), zz.ravel()))
    d_c_grid = dist_to_segments(grid, c_pts[:-1], c_pts[1:])
    grid = grid[d_c_grid > (0.0018 if high else 0.0055)]

    verts_2d = list(outer)
    edges_2d = [(i, (i + 1) % len(outer)) for i in range(len(outer))]
    for poly_line in (c_pts, flank_l, flank_r):
        off = len(verts_2d)
        verts_2d.extend(poly_line)
        edges_2d.extend([(off + i, off + i + 1) for i in range(len(poly_line) - 1)])
    verts_2d.extend(grid)

    cdt_v = [Vector((float(p[0]), float(p[1]))) for p in verts_2d]
    out_v, _, out_f, _, _, _ = delaunay_2d_cdt(cdt_v, edges_2d, [list(range(len(outer)))], 3, 1e-6)
    face_xz = np.array([(v.x, v.y) for v in out_v], dtype=np.float64)
    fx, fz = face_xz[:, 0], face_xz[:, 1]

    y_rel, stone_mask, crack_open, stone_tone = evaluate_3d_stones(fx, fz, stones, c_pts, scans, high)
    fy = y_core + y_rel

    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    mask_layer = bm.loops.layers.color.new("SurfMask")
    bm_v = [bm.verts.new((float(fx[i]), float(fy[i]), float(fz[i]))) for i in range(len(fx))]

    def core_uv(x, z):
        u = 0.702 + (x + 0.26) / 0.50 * 0.282
        v = 0.582 + (z - 0.24) / 0.52 * 0.400
        return (float(u), float(v))

    for f_idx in out_f:
        if len(f_idx) < 3:
            continue
        fv = [bm_v[i] for i in f_idx]
        if (fv[1].co - fv[0].co).cross(fv[2].co - fv[0].co).y > 0:
            fv.reverse()
            f_idx = list(reversed(f_idx))
        try:
            face = bm.faces.new(fv)
        except ValueError:
            continue
        face.smooth = True
        for loop, vi in zip(face.loops, f_idx):
            loop[uv_layer].uv = core_uv(fx[vi], fz[vi])
            # SurfMask for core: R=1.0, G=stone_mask (1=stone, 0=recessed mortar bed), B=crack_open, A=stone_tone
            loop[mask_layer] = (1.0, float(stone_mask[vi]), float(crack_open[vi]), float(stone_tone[vi]))

    bm.normal_update()
    mesh = bpy.data.meshes.new("MasonryCore" + ("_High" if high else "_Low"))
    bm.to_mesh(mesh)

    cage_mesh = None
    if not high:
        cage_bm = bm.copy()
        cage_bm.normal_update()
        for v in cage_bm.verts:
            v.co += v.normal * 0.0045
        cage_mesh = bpy.data.meshes.new("MasonryCore_Cage")
        cage_bm.to_mesh(cage_mesh)
        cage_bm.free()

    bm.free()
    return mesh, cage_mesh


def build_ledge_crumbs(layout, high):
    """42 matte angular plaster & sandy mortar crumbs resting on upward-facing break ledges."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    mask_layer = bm.loops.layers.color.new("SurfMask")

    rng = np.random.default_rng(202755)
    spots = []
    for h_pts, y_base in ((layout["h_top"], 0.0042), (layout["h_under"], 0.0115)):
        m = len(h_pts)
        for i in range(m):
            a, b = h_pts[i], h_pts[(i + 1) % m]
            t = b - a
            tl = math.hypot(t[0], t[1])
            if tl < 1e-5:
                continue
            nz = t[0] / tl
            if nz > 0.55:
                mid = 0.5 * (a + b)
                spots.append((mid[0], y_base, mid[1], nz))

    chosen = []
    if spots:
        for si in rng.permutation(len(spots)):
            sx, sy, sz, _ = spots[si]
            if any(math.hypot(sx - ox, sz - oz) < 0.011 for ox, _, oz, *_ in chosen):
                continue
            rad = rng.uniform(0.0018, 0.0046)
            chosen.append((sx, sy + rng.uniform(-0.001, 0.0015), sz + rad * 0.42, rad, rng.uniform(0, math.tau), rng.uniform(0.25, 0.90)))
            if len(chosen) >= 42:
                break

    cols, rows = 7, 6
    u_min, u_max, v_min, v_max = 0.702, 0.986, 0.145, 0.285
    cw, ch = (u_max - u_min) / cols, (v_max - v_min) / rows

    for k, (cx, cy, cz, rad, rot, tone) in enumerate(chosen):
        temp = bmesh.new()
        bmesh.ops.create_icosphere(temp, subdivisions=2 if high else 1, radius=1.0)
        prng = np.random.default_rng(k * 97 + 19)
        planes = []
        for _ in range(6):
            n = prng.normal(0.0, 1.0, 3)
            n /= max(np.linalg.norm(n), 1e-6)
            planes.append((n, prng.uniform(0.48, 0.78)))
        rx, ry, rz = rad * prng.uniform(0.9, 1.35), rad * prng.uniform(0.65, 1.05), rad * prng.uniform(0.45, 0.78)
        ca, sa = math.cos(rot), math.sin(rot)
        for v in temp.verts:
            p = np.array([v.co.x, v.co.y, v.co.z], dtype=np.float64)
            for n, dl in planes:
                proj = float(np.dot(p, n))
                if proj > dl:
                    p -= n * (proj - dl) * 0.92
            px, py, pz = p[0] * rx, p[1] * ry, p[2] * rz
            v.co = Vector((cx + px * ca - py * sa, cy + px * sa + py * ca, cz + pz))

        gi, gj = k % cols, k // cols
        u0, v0 = u_min + gi * cw + 0.0018, v_min + gj * ch + 0.0018
        u1, v1 = u_min + (gi + 1) * cw - 0.0018, v_min + (gj + 1) * ch - 0.0018
        cell_w, cell_h = (u1 - u0) / 3.0, (v1 - v0) / 2.0
        center_v = Vector((cx, cy, cz))
        inv_r = 1.0 / max(max(rx, ry, rz) * 2.2, 1e-5)

        v_copy = [bm.verts.new(v.co) for v in temp.verts]
        for f in temp.faces:
            nf = bm.faces.new([v_copy[v.index] for v in f.verts])
            nf.smooth = False
            nf.normal_update()
            n_v = nf.normal
            nx_a, ny_a, nz_a = abs(n_v.x), abs(n_v.y), abs(n_v.z)
            if nz_a >= nx_a and nz_a >= ny_a:
                ci, ri = 0, (0 if n_v.z >= 0 else 1)
                t_u = Vector((1, 0, 0)) if n_v.z >= 0 else Vector((-1, 0, 0))
                t_v = Vector((0, 1, 0))
            elif nx_a >= ny_a:
                ci, ri = 1, (0 if n_v.x >= 0 else 1)
                t_u = Vector((0, 1, 0)) if n_v.x >= 0 else Vector((0, -1, 0))
                t_v = Vector((0, 0, 1))
            else:
                ci, ri = 2, (0 if n_v.y >= 0 else 1)
                t_u = Vector((-1, 0, 0)) if n_v.y >= 0 else Vector((1, 0, 0))
                t_v = Vector((0, 0, 1))
            su0, su1 = u0 + ci * cell_w + cell_w * 0.06, u0 + (ci + 1) * cell_w - cell_w * 0.06
            sv0, sv1 = v0 + ri * cell_h + cell_h * 0.06, v0 + (ri + 1) * cell_h - cell_h * 0.06
            for loop in nf.loops:
                rel = loop.vert.co - center_v
                lu = max(0.02, min(0.98, rel.dot(t_u) * inv_r + 0.5))
                lv = max(0.02, min(0.98, rel.dot(t_v) * inv_r + 0.5))
                loop[uv_layer].uv = (su0 + lu * (su1 - su0), sv0 + lv * (sv1 - sv0))
                loop[mask_layer] = (0.75, float(tone), 0.0, 0.0)
        temp.free()

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new("PlasterCrumbs" + ("_High" if high else "_Low"))
    bm.to_mesh(mesh)
    bm.free()
    return mesh


# ---------------------------------------------------------------------------
# 4. Seamless 512x512 Sharp Quartz-Sand & Lime-Plaster Detail Map
# ---------------------------------------------------------------------------

def make_plaster_sand_detail_maps(scans, out_dir):
    """Crisp seamless 512x512 sand-plaster & quartz-grit detail map (~8.8 cm tile, strictly neutral Non-Color)."""
    import cv2 as cv

    n = 512
    rng = np.random.default_rng(202777)

    d_512 = cv.resize(scans["disp"], (n, n), interpolation=cv.INTER_AREA).astype(np.float32)
    c_512 = cv.resize(scans["diff"][:, :, :3], (n, n), interpolation=cv.INTER_AREA).astype(np.float32)

    def wrap_blur(img, sigma):
        pad = int(sigma * 3) + 2
        if img.ndim == 2:
            p = np.pad(img, ((pad, pad), (pad, pad)), mode="wrap")
            return cv.GaussianBlur(p, (0, 0), sigma)[pad:-pad, pad:-pad]
        p = np.pad(img, ((pad, pad), (pad, pad), (0, 0)), mode="wrap")
        return cv.GaussianBlur(p, (0, 0), sigma)[pad:-pad, pad:-pad, :]

    hp_d = d_512 - wrap_blur(d_512, 9.0)
    hp_c = c_512 - wrap_blur(c_512, 10.0)

    sand_h = np.zeros((n, n), dtype=np.float32)
    sand_c = np.zeros((n, n), dtype=np.float32)

    fine1 = rng.standard_normal((n, n)).astype(np.float32)
    fine2 = cv.resize(rng.standard_normal((n // 2, n // 2)).astype(np.float32), (n, n), interpolation=cv.INTER_CUBIC)
    fine4 = cv.resize(rng.standard_normal((n // 4, n // 4)).astype(np.float32), (n, n), interpolation=cv.INTER_CUBIC)
    sand_field = 0.45 * wrap_blur(fine1, 0.7) + 0.35 * wrap_blur(fine2, 1.1) + 0.20 * wrap_blur(fine4, 1.6)
    sand_field /= max(float(sand_field.std()), 1e-5)

    for _ in range(3200):
        cx, cy = int(rng.integers(0, n)), int(rng.integers(0, n))
        rad = float(rng.uniform(1.0, 2.5))
        amp = float(rng.uniform(0.35, 1.0))
        tone = float(rng.uniform(-0.35, 0.45))
        r_i = int(math.ceil(rad)) + 1
        for dy in range(-r_i, r_i + 1):
            for dx in range(-r_i, r_i + 1):
                d2 = (dx * dx + dy * dy) / (rad * rad)
                if d2 < 1.0:
                    w = (1.0 - d2) ** 1.4
                    py, px = (cy + dy) % n, (cx + dx) % n
                    if w * amp > sand_h[py, px]:
                        sand_h[py, px] = w * amp
                        sand_c[py, px] = tone * w

    for _ in range(260):
        cx, cy = int(rng.integers(0, n)), int(rng.integers(0, n))
        rad = float(rng.uniform(1.1, 2.4))
        r_i = int(math.ceil(rad)) + 1
        for dy in range(-r_i, r_i + 1):
            for dx in range(-r_i, r_i + 1):
                d2 = (dx * dx + dy * dy) / (rad * rad)
                if d2 < 1.0:
                    w = (1.0 - d2) ** 1.6
                    py, px = (cy + dy) % n, (cx + dx) % n
                    sand_h[py, px] -= 0.95 * w
                    sand_c[py, px] -= 0.45 * w

    hp_luma = 0.299 * hp_c[:, :, 0] + 0.587 * hp_c[:, :, 1] + 0.114 * hp_c[:, :, 2]
    albedo_det = np.clip(0.5 + hp_luma * 0.72 + sand_field * 0.045 + sand_c * 0.14, 0.0, 1.0)
    cv.imwrite(str(out_dir / "PlasterSand_C.png"), (np.dstack((albedo_det, albedo_det, albedo_det)) * 255).astype(np.uint8))

    h_m = hp_d * 0.00024 + sand_field * 0.00010 + sand_h * 0.00026
    pad = 2
    hp_pad = np.pad(h_m, ((pad, pad), (pad, pad)), mode="wrap")
    gx = cv.Sobel(hp_pad, cv.CV_32F, 1, 0, ksize=3)[pad:-pad, pad:-pad] * n / (8.0 * 0.088)
    gy = cv.Sobel(hp_pad, cv.CV_32F, 0, 1, ksize=3)[pad:-pad, pad:-pad] * n / (8.0 * 0.088)
    vec = np.dstack((-gx, gy, np.ones_like(h_m)))
    vec /= np.linalg.norm(vec, axis=2, keepdims=True)
    dx_img = np.clip(127.5 + 127.5 * vec, 0, 255).astype(np.uint8)
    cv.imwrite(str(out_dir / "PlasterSand_DX.png"), dx_img[:, :, ::-1])


# ---------------------------------------------------------------------------
# 5. Pixel-Level High-Poly Shaders (Varied 3D Stones, Recessed Mortar, Lime Plaster)
# ---------------------------------------------------------------------------

def make_high_plaster_material(scans_dir, role="plaster"):
    """Warm, strictly non-blue palette clearly separating finish plaster, coarse undercoat, varied stones & mortar."""
    mat = bpy.data.materials.new("HighPlasterMat_" + role)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    link = nt.links.new

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Specular IOR Level"].default_value = 0.12
    link(bsdf.outputs["BSDF"], out.inputs["Surface"])

    tcoord = nt.nodes.new("ShaderNodeTexCoord")
    sep_xyz = nt.nodes.new("ShaderNodeSeparateXYZ")
    link(tcoord.outputs["Object"], sep_xyz.inputs["Vector"])

    vmsk = nt.nodes.new("ShaderNodeVertexColor")
    vmsk.layer_name = "SurfMask"
    sep_m = nt.nodes.new("ShaderNodeSeparateColor")
    link(vmsk.outputs["Color"], sep_m.inputs["Color"])

    map_scan = nt.nodes.new("ShaderNodeMapping")
    map_scan.inputs["Scale"].default_value = (1.15, 1.15, 1.15)
    map_scan.inputs["Location"].default_value = (0.43, 0.0, 0.27)
    link(tcoord.outputs["Object"], map_scan.inputs["Vector"])

    img_diff = nt.nodes.new("ShaderNodeTexImage")
    img_diff.image = bpy.data.images.load(str(scans_dir / "concrete_floor_damaged_01_Diffuse.jpg"), check_existing=True)
    img_diff.image.colorspace_settings.name = "sRGB"
    img_diff.projection = "BOX"
    img_diff.projection_blend = 0.25
    link(map_scan.outputs["Vector"], img_diff.inputs["Vector"])

    img_disp = nt.nodes.new("ShaderNodeTexImage")
    img_disp.image = bpy.data.images.load(str(scans_dir / "concrete_floor_damaged_01_Displacement.jpg"), check_existing=True)
    img_disp.image.colorspace_settings.name = "Non-Color"
    img_disp.projection = "BOX"
    img_disp.projection_blend = 0.25
    link(map_scan.outputs["Vector"], img_disp.inputs["Vector"])

    img_rough = nt.nodes.new("ShaderNodeTexImage")
    img_rough.image = bpy.data.images.load(str(scans_dir / "concrete_floor_damaged_01_Rough.jpg"), check_existing=True)
    img_rough.image.colorspace_settings.name = "Non-Color"
    img_rough.projection = "BOX"
    img_rough.projection_blend = 0.25
    link(map_scan.outputs["Vector"], img_rough.inputs["Vector"])

    noise_macro = nt.nodes.new("ShaderNodeTexNoise")
    noise_macro.inputs["Scale"].default_value = 3.2
    noise_macro.inputs["Detail"].default_value = 6.0
    noise_macro.inputs["Roughness"].default_value = 0.62
    link(tcoord.outputs["Object"], noise_macro.inputs["Vector"])

    noise_sand = nt.nodes.new("ShaderNodeTexNoise")
    noise_sand.inputs["Scale"].default_value = 360.0
    noise_sand.inputs["Detail"].default_value = 12.0
    noise_sand.inputs["Roughness"].default_value = 0.78
    link(tcoord.outputs["Object"], noise_sand.inputs["Vector"])

    vor_grit = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_grit.feature = "F1"
    vor_grit.inputs["Scale"].default_value = 250.0
    link(tcoord.outputs["Object"], vor_grit.inputs["Vector"])

    if role == "crumbs":
        r_c = nt.nodes.new("ShaderNodeValToRGB")
        r_c.color_ramp.elements[0].position = 0.15
        r_c.color_ramp.elements[0].color = (0.24, 0.214, 0.175, 1.0)
        r_c.color_ramp.elements[1].position = 0.85
        r_c.color_ramp.elements[1].color = (0.44, 0.402, 0.335, 1.0)
        link(sep_m.outputs["Green"], r_c.inputs["Fac"])
        link(r_c.outputs["Color"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.97
        return mat

    if role == "core":
        # INDIVIDUAL VARIED STONE COLORS driven by SurfMask.Alpha (ash-taupe, warm buff sandstone, reddish-brown stone!)
        stone_palette = nt.nodes.new("ShaderNodeValToRGB")
        stone_palette.color_ramp.elements[0].position = 0.10
        stone_palette.color_ramp.elements[0].color = (0.42, 0.37, 0.31, 1.0)   # darker grey-taupe stone
        e_mid = stone_palette.color_ramp.elements.new(0.48)
        e_mid.color = (0.64, 0.55, 0.44, 1.0)                                   # warm ochre sandstone
        stone_palette.color_ramp.elements[-1].position = 0.90
        stone_palette.color_ramp.elements[-1].color = (0.76, 0.69, 0.57, 1.0)   # pale weathered limestone
        link(vmsk.outputs["Alpha"], stone_palette.inputs["Fac"])

        hsv_c = nt.nodes.new("ShaderNodeHueSaturation")
        hsv_c.inputs["Saturation"].default_value = 0.42
        hsv_c.inputs["Value"].default_value = 2.25
        link(img_diff.outputs["Color"], hsv_c.inputs["Color"])

        stone_col = nt.nodes.new("ShaderNodeMix")
        stone_col.data_type = "RGBA"
        stone_col.blend_type = "MULTIPLY"
        stone_col.inputs["Factor"].default_value = 0.82
        link(hsv_c.outputs["Color"], stone_col.inputs["A"])
        link(stone_palette.outputs["Color"], stone_col.inputs["B"])

        # Deep recessed sandy mortar bed (clearly rougher, darker dusty ochre-grey mortar!)
        mortar_col = nt.nodes.new("ShaderNodeValToRGB")
        mortar_col.color_ramp.elements[0].position = 0.2
        mortar_col.color_ramp.elements[0].color = (0.088, 0.079, 0.065, 1.0)
        mortar_col.color_ramp.elements[1].position = 0.8
        mortar_col.color_ramp.elements[1].color = (0.148, 0.133, 0.110, 1.0)
        link(noise_sand.outputs["Fac"], mortar_col.inputs["Fac"])

        # SurfMask.G = stone_mask (0 in mortar bed, 1 on protruding stone face!)
        # Sharpen transition so stone edges read cleanly against mortar bed
        st_fac = nt.nodes.new("ShaderNodeMapRange")
        st_fac.inputs["From Min"].default_value = 0.04
        st_fac.inputs["From Max"].default_value = 0.24
        st_fac.inputs["To Min"].default_value = 0.0
        st_fac.inputs["To Max"].default_value = 1.0
        link(sep_m.outputs["Green"], st_fac.inputs["Value"])

        mix_ms = nt.nodes.new("ShaderNodeMix")
        mix_ms.data_type = "RGBA"
        link(st_fac.outputs["Result"], mix_ms.inputs["Factor"])
        link(mortar_col.outputs["Color"], mix_ms.inputs["A"])
        link(stone_col.outputs["Result"], mix_ms.inputs["B"])

        # Deep structural crack dark interior (SurfMask.B)
        mix_k = nt.nodes.new("ShaderNodeMix")
        mix_k.data_type = "RGBA"
        link(sep_m.outputs["Blue"], mix_k.inputs["Factor"])
        link(mix_ms.outputs["Result"], mix_k.inputs["A"])
        mix_k.inputs["B"].default_value = (0.028, 0.025, 0.020, 1.0)

        link(mix_k.outputs["Result"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.96

        h_c = nt.nodes.new("ShaderNodeMath")
        h_c.operation = "MULTIPLY_ADD"
        h_c.inputs[1].default_value = 0.65
        link(img_disp.outputs["Color"], h_c.inputs[0])
        link(noise_sand.outputs["Fac"], h_c.inputs[2])
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.95
        bump.inputs["Distance"].default_value = 0.0018
        link(h_c.outputs["Value"], bump.inputs["Height"])
        link(bump.outputs["Normal"], bsdf.inputs["Normal"])
        return mat

    # --- LAYER 1: CONTINUOUS AGED CHALKY ORISUNE LIME FINISH PLASTER (NO panel grid!) ---
    lime_ramp = nt.nodes.new("ShaderNodeValToRGB")
    lime_ramp.color_ramp.elements[0].position = 0.20
    lime_ramp.color_ramp.elements[0].color = (0.29, 0.264, 0.220, 1.0)
    lime_ramp.color_ramp.elements[1].position = 0.80
    lime_ramp.color_ramp.elements[1].color = (0.46, 0.422, 0.360, 1.0)
    link(noise_macro.outputs["Fac"], lime_ramp.inputs["Fac"])

    hsv_p = nt.nodes.new("ShaderNodeHueSaturation")
    hsv_p.inputs["Saturation"].default_value = 0.48
    hsv_p.inputs["Value"].default_value = 2.75
    link(img_diff.outputs["Color"], hsv_p.inputs["Color"])

    plaster_base = nt.nodes.new("ShaderNodeMix")
    plaster_base.data_type = "RGBA"
    plaster_base.inputs["Factor"].default_value = 0.38
    link(lime_ramp.outputs["Color"], plaster_base.inputs["A"])
    link(hsv_p.outputs["Color"], plaster_base.inputs["B"])

    map_streak = nt.nodes.new("ShaderNodeMapping")
    map_streak.inputs["Scale"].default_value = (14.0, 2.0, 1.8)
    link(tcoord.outputs["Object"], map_streak.inputs["Vector"])
    noise_streak = nt.nodes.new("ShaderNodeTexNoise")
    noise_streak.inputs["Scale"].default_value = 1.0
    noise_streak.inputs["Detail"].default_value = 5.0
    link(map_streak.outputs["Vector"], noise_streak.inputs["Vector"])

    streak_ramp = nt.nodes.new("ShaderNodeMapRange")
    streak_ramp.inputs["From Min"].default_value = 0.48
    streak_ramp.inputs["From Max"].default_value = 0.72
    streak_ramp.inputs["To Min"].default_value = 0.0
    streak_ramp.inputs["To Max"].default_value = 0.24
    link(noise_streak.outputs["Fac"], streak_ramp.inputs["Value"])

    m_streak = nt.nodes.new("ShaderNodeMix")
    m_streak.data_type = "RGBA"
    m_streak.blend_type = "MULTIPLY"
    link(streak_ramp.outputs["Result"], m_streak.inputs["Factor"])
    link(plaster_base.outputs["Result"], m_streak.inputs["A"])
    m_streak.inputs["B"].default_value = (0.64, 0.59, 0.51, 1.0)

    z_damp = nt.nodes.new("ShaderNodeMapRange")
    z_damp.inputs["From Min"].default_value = 0.0
    z_damp.inputs["From Max"].default_value = 0.28
    z_damp.inputs["To Min"].default_value = 0.42
    z_damp.inputs["To Max"].default_value = 0.0
    link(sep_xyz.outputs["Z"], z_damp.inputs["Value"])

    m_damp = nt.nodes.new("ShaderNodeMix")
    m_damp.data_type = "RGBA"
    m_damp.blend_type = "MULTIPLY"
    link(z_damp.outputs["Result"], m_damp.inputs["Factor"])
    link(m_streak.outputs["Result"], m_damp.inputs["A"])
    m_damp.inputs["B"].default_value = (0.65, 0.60, 0.52, 1.0)

    m_r = nt.nodes.new("ShaderNodeMix")
    m_r.data_type = "RGBA"
    m_r.blend_type = "MULTIPLY"
    link(vmsk.outputs["Alpha"], m_r.inputs["Factor"])
    link(m_damp.outputs["Result"], m_r.inputs["A"])
    m_r.inputs["B"].default_value = (0.82, 0.79, 0.73, 1.0)

    m_h = nt.nodes.new("ShaderNodeMix")
    m_h.data_type = "RGBA"
    m_h.blend_type = "MULTIPLY"
    link(sep_m.outputs["Blue"], m_h.inputs["Factor"])
    link(m_r.outputs["Result"], m_h.inputs["A"])
    m_h.inputs["B"].default_value = (0.14, 0.13, 0.11, 1.0)

    # --- LAYER 2: COARSE SANDY BASECOAT / UNDERCOAT ---
    under_base = nt.nodes.new("ShaderNodeValToRGB")
    under_base.color_ramp.elements[0].position = 0.18
    under_base.color_ramp.elements[0].color = (0.165, 0.144, 0.114, 1.0)
    under_base.color_ramp.elements[1].position = 0.82
    under_base.color_ramp.elements[1].color = (0.295, 0.262, 0.210, 1.0)
    link(noise_sand.outputs["Fac"], under_base.inputs["Fac"])

    speck_col = nt.nodes.new("ShaderNodeValToRGB")
    speck_col.color_ramp.elements[0].position = 0.15
    speck_col.color_ramp.elements[0].color = (0.105, 0.094, 0.075, 1.0)
    speck_col.color_ramp.elements[1].position = 0.80
    speck_col.color_ramp.elements[1].color = (0.42, 0.382, 0.315, 1.0)
    link(vor_grit.outputs["Color"], speck_col.inputs["Fac"])

    speck_m = nt.nodes.new("ShaderNodeMapRange")
    speck_m.inputs["From Min"].default_value = 0.10
    speck_m.inputs["From Max"].default_value = 0.36
    speck_m.inputs["To Min"].default_value = 0.58
    speck_m.inputs["To Max"].default_value = 0.0
    link(vor_grit.outputs["Distance"], speck_m.inputs["Value"])

    under_mix = nt.nodes.new("ShaderNodeMix")
    under_mix.data_type = "RGBA"
    link(speck_m.outputs["Result"], under_mix.inputs["Factor"])
    link(under_base.outputs["Color"], under_mix.inputs["A"])
    link(speck_col.outputs["Color"], under_mix.inputs["B"])

    rim_col = nt.nodes.new("ShaderNodeMix")
    rim_col.data_type = "RGBA"
    rim_col.inputs["Factor"].default_value = 0.52
    link(under_mix.outputs["Result"], rim_col.inputs["A"])
    rim_col.inputs["B"].default_value = (0.39, 0.356, 0.296, 1.0)

    is_under = nt.nodes.new("ShaderNodeMath")
    is_under.operation = "GREATER_THAN"
    is_under.inputs[1].default_value = 0.25
    link(sep_m.outputs["Red"], is_under.inputs[0])

    is_rim = nt.nodes.new("ShaderNodeMath")
    is_rim.operation = "GREATER_THAN"
    is_rim.inputs[1].default_value = 0.62
    link(sep_m.outputs["Red"], is_rim.inputs[0])

    c1 = nt.nodes.new("ShaderNodeMix")
    c1.data_type = "RGBA"
    link(is_under.outputs["Value"], c1.inputs["Factor"])
    link(m_h.outputs["Result"], c1.inputs["A"])
    link(under_mix.outputs["Result"], c1.inputs["B"])

    c2 = nt.nodes.new("ShaderNodeMix")
    c2.data_type = "RGBA"
    link(is_rim.outputs["Value"], c2.inputs["Factor"])
    link(c1.outputs["Result"], c2.inputs["A"])
    link(rim_col.outputs["Result"], c2.inputs["B"])

    link(c2.outputs["Result"], bsdf.inputs["Base Color"])

    r_top = nt.nodes.new("ShaderNodeMapRange")
    r_top.inputs["To Min"].default_value = 0.85
    r_top.inputs["To Max"].default_value = 0.94
    link(img_rough.outputs["Color"], r_top.inputs["Value"])

    r_out = nt.nodes.new("ShaderNodeMix")
    r_out.data_type = "FLOAT"
    link(is_under.outputs["Value"], r_out.inputs["Factor"])
    link(r_top.outputs["Result"], r_out.inputs["A"])
    r_out.inputs["B"].default_value = 0.97
    link(r_out.outputs["Result"], bsdf.inputs["Roughness"])

    h_p = nt.nodes.new("ShaderNodeMath")
    h_p.operation = "MULTIPLY_ADD"
    h_p.inputs[1].default_value = 0.50
    link(img_disp.outputs["Color"], h_p.inputs[0])
    link(noise_sand.outputs["Fac"], h_p.inputs[2])

    b_str = nt.nodes.new("ShaderNodeMix")
    b_str.data_type = "FLOAT"
    link(is_under.outputs["Value"], b_str.inputs["Factor"])
    b_str.inputs["A"].default_value = 0.45
    b_str.inputs["B"].default_value = 0.98

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.0012
    link(b_str.outputs["Result"], bump.inputs["Strength"])
    link(h_p.outputs["Value"], bump.inputs["Height"])
    link(bump.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


# ---------------------------------------------------------------------------
# 6. Baking, Game Shader, Rendering (Shared Light + Kombi with Floor) & Export
# ---------------------------------------------------------------------------

def bake_all_maps(low_objs, high_objs, cage_objs, mat_crumbs, out_dir, tex_size=2048):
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

    crumb_self_mat = mat_crumbs.copy()
    crumb_self_mat.name = "CrumbSelfBake"
    c_nt = crumb_self_mat.node_tree
    c_tex_node = c_nt.nodes.new("ShaderNodeTexImage")
    c_nt.nodes.active = c_tex_node

    for obj in low_objs:
        obj.data.materials.clear()
        obj.data.materials.append(crumb_self_mat if "Crumbs" in obj.name else bake_mat)

    def run_bake_pass(bake_type, target_img, samples, group_isolated, pass_filter=None):
        scene.cycles.samples = samples
        tex_node.image = target_img
        c_tex_node.image = target_img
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
                if "Crumbs" in lo.name:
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
                        scene.render.bake.max_ray_distance = 0.014
                    else:
                        scene.render.bake.use_cage = False
                        scene.render.bake.cage_object = None
                        scene.render.bake.cage_extrusion = 0.0055
                        scene.render.bake.max_ray_distance = 0.014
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
                if "Crumbs" in lo.name:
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
                        scene.render.bake.max_ray_distance = 0.014
                    else:
                        scene.render.bake.use_cage = False
                        scene.render.bake.cage_object = None
                        scene.render.bake.cage_extrusion = 0.0055
                        scene.render.bake.max_ray_distance = 0.014
                    bpy.ops.object.bake(type=bake_type)

        scene.render.bake.use_cage = False
        scene.render.bake.cage_object = None
        for o in low_objs + high_objs:
            o.hide_render = False

    print("Baking Plaster NORMAL...", flush=True)
    run_bake_pass("NORMAL", img_nrm, samples=4, group_isolated=True)
    print("Baking Plaster DIFFUSE...", flush=True)
    run_bake_pass("DIFFUSE", img_col, samples=4, group_isolated=True, pass_filter={"COLOR"})
    print("Baking Plaster ROUGHNESS...", flush=True)
    run_bake_pass("ROUGHNESS", img_rgh, samples=4, group_isolated=True)
    print("Baking Plaster AO...", flush=True)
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

    empty_nrm = (np.linalg.norm(nrm, axis=2) < 0.15) | (nrm[:, :, 2] < 0.25)
    nrm[empty_nrm] = np.array([0.5, 0.5, 1.0], dtype=np.float32)

    empty_col = np.linalg.norm(col, axis=2) < 0.015
    col[empty_col] = np.array([0.34, 0.308, 0.255], dtype=np.float32)
    rgh = np.clip(np.where(empty_col, 0.94, rgh), 0.82, 0.99)
    ao = np.clip(np.where(empty_col, 1.0, ao), 0.20, 1.0)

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
    cv.imwrite(str(out_dir / "PlasterWall_C.png"), (col_srgb[:, :, ::-1] * 255).astype(np.uint8))
    cv.imwrite(str(out_dir / "PlasterWall_DX.png"), np.clip(nrm_dx[:, :, ::-1] * 255, 0, 255).astype(np.uint8))
    actr = np.dstack((ao, curv, thick, rgh))
    cv.imwrite(str(out_dir / "PlasterWall_ACTR.png"), np.clip(actr[:, :, [2, 1, 0, 3]] * 255, 0, 255).astype(np.uint8))
    print("Saved 2048x2048 plaster maps (C, DX, ACTR).", flush=True)


def make_game_material(out_dir, mode="Farbe"):
    mat = bpy.data.materials.new("PlasterWall_Game_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    bsdf.inputs["Specular IOR Level"].default_value = 0.12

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

    if mode == "Albedo":
        nt.nodes.clear()
        out_n = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        emit.inputs["Strength"].default_value = 1.0
        tex_c = nt.nodes.new("ShaderNodeTexImage")
        tex_c.image = bpy.data.images.load(str(out_dir / "PlasterWall_C.png"), check_existing=True)
        tex_c.image.colorspace_settings.name = "sRGB"
        nt.links.new(tex_c.outputs["Color"], emit.inputs["Color"])
        nt.links.new(emit.outputs["Emission"], out_n.inputs["Surface"])
        return mat

    tex_dx = nt.nodes.new("ShaderNodeTexImage")
    tex_dx.image = bpy.data.images.load(str(out_dir / "PlasterWall_DX.png"), check_existing=True)
    tex_dx.image.colorspace_settings.name = "Non-Color"
    flip_g = nt.nodes.new("ShaderNodeMixRGB")
    flip_g.blend_type = "DIFFERENCE"
    flip_g.inputs[0].default_value = 1.0
    flip_g.inputs[2].default_value = (0.0, 1.0, 0.0, 1.0)
    nt.links.new(tex_dx.outputs["Color"], flip_g.inputs[1])

    uv_node = nt.nodes.new("ShaderNodeTexCoord")
    uv_scale = nt.nodes.new("ShaderNodeVectorMath")
    uv_scale.operation = "SCALE"
    uv_scale.inputs[3].default_value = 17.0
    nt.links.new(uv_node.outputs["UV"], uv_scale.inputs[0])

    sand_dx = nt.nodes.new("ShaderNodeTexImage")
    sand_dx.image = bpy.data.images.load(str(out_dir / "PlasterSand_DX.png"), check_existing=True)
    sand_dx.image.colorspace_settings.name = "Non-Color"
    nt.links.new(uv_scale.outputs[0], sand_dx.inputs["Vector"])
    sflip_g = nt.nodes.new("ShaderNodeMixRGB")
    sflip_g.blend_type = "DIFFERENCE"
    sflip_g.inputs[0].default_value = 1.0
    sflip_g.inputs[2].default_value = (0.0, 1.0, 0.0, 1.0)
    nt.links.new(sand_dx.outputs["Color"], sflip_g.inputs[1])

    n_mix = nt.nodes.new("ShaderNodeMixRGB")
    n_mix.blend_type = "OVERLAY"
    n_mix.inputs[0].default_value = 0.45
    nt.links.new(flip_g.outputs[0], n_mix.inputs[1])
    nt.links.new(sflip_g.outputs[0], n_mix.inputs[2])

    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nmap.inputs["Strength"].default_value = 1.0
    nt.links.new(n_mix.outputs[0], nmap.inputs["Color"])

    if mode == "Grau":
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.90
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
        return mat

    if mode == "GrauRoh":
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.90
        return mat

    tex_c = nt.nodes.new("ShaderNodeTexImage")
    tex_c.image = bpy.data.images.load(str(out_dir / "PlasterWall_C.png"), check_existing=True)
    tex_c.image.colorspace_settings.name = "sRGB"

    tex_actr = nt.nodes.new("ShaderNodeTexImage")
    tex_actr.image = bpy.data.images.load(str(out_dir / "PlasterWall_ACTR.png"), check_existing=True)
    tex_actr.image.colorspace_settings.name = "Non-Color"
    tex_actr.image.alpha_mode = "CHANNEL_PACKED"

    sep_actr = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tex_actr.outputs["Color"], sep_actr.inputs["Color"])

    ao_mix = nt.nodes.new("ShaderNodeMixRGB")
    ao_mix.blend_type = "MULTIPLY"
    ao_mix.inputs[0].default_value = 0.28
    nt.links.new(tex_c.outputs["Color"], ao_mix.inputs[1])
    nt.links.new(sep_actr.outputs["Red"], ao_mix.inputs[2])

    sand_c = nt.nodes.new("ShaderNodeTexImage")
    sand_c.image = bpy.data.images.load(str(out_dir / "PlasterSand_C.png"), check_existing=True)
    sand_c.image.colorspace_settings.name = "Non-Color"
    nt.links.new(uv_scale.outputs[0], sand_c.inputs["Vector"])

    det_mix = nt.nodes.new("ShaderNodeMixRGB")
    det_mix.blend_type = "OVERLAY"
    det_mix.inputs[0].default_value = 0.42
    nt.links.new(ao_mix.outputs[0], det_mix.inputs[1])
    nt.links.new(sand_c.outputs["Color"], det_mix.inputs[2])

    spec_map = nt.nodes.new("ShaderNodeMapRange")
    spec_map.inputs["From Min"].default_value = 0.80
    spec_map.inputs["From Max"].default_value = 0.96
    spec_map.inputs["To Min"].default_value = 0.14
    spec_map.inputs["To Max"].default_value = 0.05
    nt.links.new(tex_actr.outputs["Alpha"], spec_map.inputs["Value"])

    nt.links.new(det_mix.outputs[0], bsdf.inputs["Base Color"])
    nt.links.new(tex_actr.outputs["Alpha"], bsdf.inputs["Roughness"])
    nt.links.new(spec_map.outputs["Result"], bsdf.inputs["Specular IOR Level"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def render_views(root, modes, quick=False):
    out_dir, high_dir, bilder_dir = root / "spiel", root / "hoch", root / "bilder"
    bilder_dir.mkdir(exist_ok=True)

    bpy.ops.wm.open_mainfile(filepath=str(high_dir / "Putz_Hoch.blend"))
    scene = bpy.context.scene
    setup_shared_world_lighting(scene, root / "scans")

    low_objs = [o for o in scene.objects if o.name.endswith("_Low")]
    high_objs = [o for o in scene.objects if o.name.endswith("_High")]

    floor_spiel_dir = root.parent / "bodenriss08" / "spiel"
    floor_objs = load_approved_floor_slab(floor_spiel_dir) if floor_spiel_dir.exists() else []
    for fo in floor_objs:
        fo.hide_render = True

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

    cam_data = bpy.data.cameras.new("ProbeCam")
    cam_obj = bpy.data.objects.new("ProbeCam", cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj

    # 50cm: oblique close-up showcasing protruding 3D stone courses, recessed mortar bed, organic oblique plaster
    #       break, hollow lifted flake with parallel delamination crack, sandy undercoat & ledge crumbs!
    cameras = {
        "50cm": ((-0.12, -0.46, 0.39), (0.04, 0.014, 0.46), 34.0),
        "2m": ((-0.24, -1.96, 0.52), (0.00, 0.01, 0.50), 44.0),
        "Kombi-2m": ((-0.88, -2.74, 1.32), (0.00, -0.28, 0.36), 31.0),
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

        if floor_objs and not is_high_view:
            fmat = make_approved_floor_material(floor_spiel_dir, mode)
            for fo in floor_objs:
                if fo.type == "MESH":
                    fo.data.materials.clear()
                    fo.data.materials.append(fmat)

        scene.cycles.samples = 4 if mode == "Albedo" else (10 if quick else (16 if mode in ("Draht", "Grau", "Hoch") else 28))
        apply_view_settings(scene, mode)

        view_list = ["50cm"] if is_high_view else (["50cm", "2m", "Kombi-2m"] if floor_objs else ["50cm", "2m"])
        for vname in view_list:
            show_floor = (vname == "Kombi-2m") and (not is_high_view)
            for fo in floor_objs:
                fo.hide_render = not show_floor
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
    merged.name = "SM_Putz_Probe_LOD0"

    mat = bpy.data.materials.new("M_Putz_Probe")
    merged.data.materials.clear()
    merged.data.materials.append(mat)

    fbx_path = out_dir / "SM_Putz_Probe_LOD0.fbx"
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
    (out_dir / "putz_probe.json").write_text(json.dumps(stats, indent=2))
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

    print("Generating sharp 512x512 tiling sand & quartz grit detail maps...", flush=True)
    make_plaster_sand_detail_maps(scans, out_dir)

    layout = build_master_plaster_layout()
    mat_plaster = make_high_plaster_material(scans_dir, "plaster")
    mat_core = make_high_plaster_material(scans_dir, "core")
    mat_crumbs = make_high_plaster_material(scans_dir, "crumbs")

    low_objs, high_objs, cage_objs = [], [], []
    rim_lo, rim_hi = RimUVPacker(), RimUVPacker()

    # Layer 1: 7 mm Continuous Top Finish Lime Plaster (no grid cross, oblique edges, lifted hollow flake!)
    print("Building Layer 1: 7 mm Continuous Top Finish Plaster (Low + Cage & High)...", flush=True)
    m_top_lo, cg_top = build_perforated_layer(
        "PlasterTop", 0.0, 0.007, [layout["h_top"], layout["h_sat"]], layout["hairlines"],
        layout["hollow_flake_center"], scans, False, (0.022, 0.295, 0.688, 0.961), rim_lo, layer_id=0.0,
    )
    m_top_hi, _ = build_perforated_layer(
        "PlasterTop", 0.0, 0.007, [layout["h_top"], layout["h_sat"]], layout["hairlines"],
        layout["hollow_flake_center"], scans, True, (0.022, 0.295, 0.688, 0.961), rim_hi, layer_id=0.0,
    )
    m_top_hi.materials.append(mat_plaster)

    # Layer 2: 9 mm Coarse Sandy Undercoat behind cutouts
    under_box = np.array([(-0.38, 0.10), (0.32, 0.10), (0.32, 0.80), (-0.38, 0.80)], dtype=np.float64)
    print("Building Layer 2: 9 mm Coarse Sandy Undercoat (Low + Cage & High)...", flush=True)
    m_und_lo, cg_und = build_perforated_layer(
        "Undercoat", 0.007, 0.009, [layout["h_under"]], [],
        layout["hollow_flake_center"], scans, False, (0.702, 0.295, 0.985, 0.568), rim_lo, layer_id=0.68, clip_outer_poly=under_box,
    )
    m_und_hi, _ = build_perforated_layer(
        "Undercoat", 0.007, 0.009, [layout["h_under"]], [],
        layout["hollow_flake_center"], scans, True, (0.702, 0.295, 0.985, 0.568), rim_hi, layer_id=0.68, clip_outer_poly=under_box,
    )
    m_und_hi.materials.append(mat_plaster)

    # Layer 3: Real 3D Individual Protruding Stone Blocks in Deep Recessed Sandy Mortar Bed!
    print("Building Layer 3: Real 3D Individual Stone Blocks & Recessed Mortar (Low + Cage & High)...", flush=True)
    m_cor_lo, cg_cor = build_masonry_core(0.017, layout, scans, False)
    m_cor_hi, _ = build_masonry_core(0.017, layout, scans, True)
    m_cor_hi.materials.append(mat_core)

    # Ledge mortar/plaster crumbs
    print("Building 42 matte plaster/mortar crumbs on break ledges...", flush=True)
    m_cr_lo = build_ledge_crumbs(layout, False)
    m_cr_hi = build_ledge_crumbs(layout, True)
    m_cr_hi.materials.append(mat_crumbs)

    for m_lo, m_hi, cg in (
        (m_top_lo, m_top_hi, cg_top),
        (m_und_lo, m_und_hi, cg_und),
        (m_cor_lo, m_cor_hi, cg_cor),
        (m_cr_lo, m_cr_hi, None),
    ):
        o_lo = bpy.data.objects.new(m_lo.name, m_lo)
        o_hi = bpy.data.objects.new(m_hi.name, m_hi)
        bpy.context.scene.collection.objects.link(o_lo)
        bpy.context.scene.collection.objects.link(o_hi)
        low_objs.append(o_lo)
        high_objs.append(o_hi)
        if cg is not None:
            o_cg = bpy.data.objects.new(cg.name, cg)
            bpy.context.scene.collection.objects.link(o_cg)
            cage_objs.append(o_cg)
        else:
            cage_objs.append(None)

    bake_all_maps(low_objs, high_objs, cage_objs, mat_crumbs, out_dir, tex_size=2048)
    for cg in cage_objs:
        if cg is not None:
            bpy.data.objects.remove(cg, do_unlink=True)
    verify_and_export(low_objs, high_objs, out_dir)

    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(high_dir / "Putz_Hoch.blend"), compress=True)
    print("Saved Putz_Hoch.blend", flush=True)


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
