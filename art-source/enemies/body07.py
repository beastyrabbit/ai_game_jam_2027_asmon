"""High-poly (S=6, ~2.5M tris) & exact matched low-poly (S=1, ~68k tris) Runner 07 body.

Uses the approved 07b silhouette/masses and the exact 51-bone runner.skeleton()
contract (same bone names, rest positions, 13 clips, 8 breakable parts).
All surface relief uses true 3D centimetres (triplanar CC0 scans from Runner05,
zero bark_platanus, zero stretched UV lines) matching RunnerHead06f seamlessly:
  - Carapace: layered calcified growth steps, flaking chalk crust, 3D Worley
    beetle punctation pores, chipped lamellae edges (predominantly matte/dry).
  - Neck collar: exact same palette, crust & pore scale as RunnerHead06f.
  - Muscle / hide: sculpted directional sinew bundles, tendon cords & leather
    folds, transitioning smoothly into gritty matte-damp swamp mud below Z=42 cm.
  - Joints: 3 concentric corrugated dark hip rings & knotted knee/ankle creases.
  - Claws: grooved worn horn with swamp grime at roots & burnished tips.
  - Amber core: deeply embedded cellular/faceted golden-ochre sac (ZERO red).
  - Dynamic moss potential stored separately in channel 4 (kept out of BaseColor
    so Unreal can vary/toggle moss dynamically per instance from 0.0 to 1.0).

Usage:
  python3 art-source/enemies/body07.py /tmp/runner07_bake [S=6]
"""

from pathlib import Path
from functools import lru_cache
import json
import math
import sys
import numpy as np

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib"), str(HERE.parent / "beetles")]

import meshkit as mk
import runner
from relief05 import sat, unit, smooth, tone, remap, band, height

pi = math.pi
sin, cos = np.sin, np.cos
V = lambda *a: np.array(a, float)
MIR = V(1.0, -1.0, 1.0)

SCANS = REPO / "art-source/enemies/.local/Runner05"


def bump(x):
    return np.exp(-x * x)


def _sm(x, a, b):
    t = np.clip((x - a) / max(b - a, 1e-6), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


@lru_cache(None)
def source(key):
    a = height(SCANS, key)
    if key == "rock_07":
        a = a[117:677, 126:377].T.copy()
    if key == "lambis_shell":
        a = a[103:272, 173:563]
    return a


@lru_cache(None)
def freq(key, s, l):
    return band(source(key), s, l)


def tri3d(key, s, l, x, y, z, n, scale, ox=0.0, oy=0.0):
    """Seamless 3D triplanar CC0 scan sampler in true centimetres (zero stretch)."""
    wx = n[..., 0] ** 4
    wy = n[..., 1] ** 4
    wz = n[..., 2] ** 4
    inv = 1.0 / (wx + wy + wz + 1e-8)
    wx, wy, wz = wx * inv, wy * inv, wz * inv
    f = freq(key, s, l)
    tz = remap(f, ox + scale * x, oy + scale * y)
    ty = remap(f, ox + 137.0 + scale * x, oy + 73.0 + scale * z)
    tx = remap(f, ox + 263.0 + scale * y, oy + 191.0 + scale * z)
    return wz * tz + wy * ty + wx * tx


def punctation_3d(x, y, z, cell_cm, rad_frac, seed=0.0):
    """True 3D jittered beetle/crab chitin pits in centimetres (exact head06f recipe)."""
    c1, s1 = 0.88, 0.475
    rx = c1 * x - s1 * y
    ry = s1 * x + c1 * y
    rz = 0.92 * z + 0.39 * rx
    qx = rx / cell_cm + seed * 3.17
    qy = ry / cell_cm + seed * 5.41
    qz = rz / cell_cm + seed * 2.73
    ix, iy, iz = np.floor(qx), np.floor(qy), np.floor(qz)
    fx, fy, fz = qx - ix, qy - iy, qz - iz
    h1 = (sin(ix * 127.1 + iy * 311.7 + iz * 74.7 + seed * 19.1) * 43758.5453) % 1.0
    h2 = (sin(ix * 269.5 + iy * 183.3 + iz * 246.1 + seed * 37.3) * 43758.5453) % 1.0
    h3 = (sin(ix * 113.5 + iy * 271.9 + iz * 124.6 + seed * 53.7) * 43758.5453) % 1.0
    h4 = (sin(ix * 419.2 + iy * 371.9 + iz * 193.4 + seed * 71.9) * 43758.5453) % 1.0
    cx = 0.27 + 0.46 * h1
    cy = 0.27 + 0.46 * h2
    cz = 0.27 + 0.46 * h3
    rad = rad_frac * (0.62 + 0.68 * h4)
    alive = (h4 > 0.28).astype("f")
    d = np.sqrt((fx - cx) ** 2 + (fy - cy) ** 2 + (fz - cz) ** 2)
    return alive * smooth((1.0 - d / np.maximum(rad, 1e-4)) * 1.45) ** 1.25


def chitin_pores_3d(x, y, z, n, seed=0.0):
    cluster = smooth(0.35 + 0.75 * tri3d("rock_07", 4.5, 28, x, y, z, n, 8.5, 85 + 19 * seed, 115))
    p_big = punctation_3d(x, y, z, 1.85, 0.22, seed=1.3 + seed * 0.7)
    p_med = punctation_3d(x + 0.63, y - 0.37, z + 0.49, 1.15, 0.21, seed=4.9 + seed * 1.1)
    p_scan = tri3d("coral_ground_02", 0.9, 5.2, x, y, z, n, 15.0, 175 + 37 * seed, 215)
    pits = np.maximum(p_big * (0.55 + 0.45 * cluster), 0.75 * p_med * (0.45 + 0.55 * cluster))
    pits = sat(pits + 0.22 * smooth((-p_scan - 0.88) * 2.2) * cluster)
    gran = tri3d("Leather037", 0.7, 5.2, x, y, z, n, 17.0, 95 + 41 * seed, 185)
    granule = smooth((gran - 0.42) * 2.2) * (0.35 + 0.65 * cluster)
    return pits, granule, cluster


def swamp_mud_factor(x, y, z, n, seed=0.0):
    """Natural swamp mud & grime concentrated below Z=44 cm, stronger in downward/side crevices."""
    height_w = 1.0 - _sm(z, 10.0, 46.0)
    splash = tri3d("coral_ground_02", 3.0, 24.0, x, y, z, n, 10.0, 45 + 29 * seed, 110)
    clump = smooth(height_w * 1.35 + 0.28 * splash - 0.16) * _sm(52.0 - z, 0.0, 24.0)
    # Extra grit near feet / ground contact Z < 22 cm
    foot_cake = (1.0 - _sm(z, 6.0, 26.0)) * (0.65 + 0.35 * smooth(splash + 0.3))
    mud = sat(np.maximum(clump * 0.88, foot_cake))
    grit = tri3d("mud_cracked_dry_03", 0.7, 6.0, x, y, z, n, 18.0, 210 + 17 * seed, 88)
    return mud, grit


def moss_potential(x, y, z, n, is_vane=False, seed=0.0):
    """Dynamic moss mask potential (stored separately, NOT baked into BaseColor).
    Concentrated on upward-facing dorsal wing-plate ridges & upper crevices (vorlage.webp!)."""
    if not is_vane:
        # Trace moss possible only on high dorsal neck/tail crests (Z > 78)
        up = _sm(n[..., 2], 0.45, 0.85) * _sm(z, 74.0, 96.0)
        patch = smooth(0.15 + 0.85 * tri3d("rock_07", 4.0, 26.0, x, y, z, n, 5.5, 31 + seed * 19, 77))
        return sat(0.45 * up * patch)
    up = _sm(n[..., 2], 0.18, 0.76) * _sm(z, 86.0, 128.0)
    # Organic creeping moss bands along upper outer wing ridges & grooves (matching vorlage.webp & oben.webp)
    macro = tri3d("rock_07", 5.0, 34.0, x, y, z, n, 3.8, 12 + seed * 23, 64)
    clump = tri3d("coral_ground_02", 1.8, 14.0, x, y, z, n, 9.5, 88 + seed * 13, 142)
    mask = smooth(0.42 + 0.78 * macro + 0.38 * clump) * up
    return sat(mask)


def shade_carapace(P, N, u, v, seed=0.0, is_vane=False, is_neck=False, edge_fade=None):
    """Exact RunnerHead06f calcified carapace relief & pigment recipe adapted to 3D cm.
    Returns (disp_cm, rgba_f32 [RGB+Roughness], moss_f32)."""
    x, y, z = P[..., 0], P[..., 1], P[..., 2]
    ay = np.abs(y)

    g = tri3d("coral_ground_02", 0.5, 6.5, x, y, z, N, 18.0, 130 + 27 * seed, 456 + 103 * seed)
    rock = tri3d("rock_boulder_cracked", 1.5, 32.0, x, y, z, N, 13.0, 135, 192 + seed * 138)
    shell = tri3d("lambis_shell", 2.0, 18.0, x, y, z, N, 6.5, 20, 20 + seed * 41)
    surf = tri3d("rock_07", 1.2, 20.0, x, y, z, N, 7.5, 26, 20 + seed * 57)
    scuff = tri3d("coral_ground_02", 5.0, 40.0, x, y, z, N, 10.0, 165, seed * 96)
    layer = tri3d("rock_boulder_cracked", 0.9, 8.0, x, y, z, N, 18.0, 121, 154 + seed * 79)
    crack = tri3d("mud_cracked_dry_03", 0.7, 9.0, x, y, z, N, 14.0, 301 + 19 * seed, 105)
    pits, granule, p_cluster = chitin_pores_3d(x, y, z, N, seed=seed)

    # Stepped growth terraces sweeping organically across plates (zero wood grain!)
    coord = (0.12 * x + 0.09 * z + 0.05 * ay) if is_vane else (0.16 * x + 0.11 * z + 0.08 * ay)
    d = coord + 0.48 * shell + 0.32 * surf + 0.22 * rock + 0.42 * sin(0.08 * x + 0.06 * ay)
    terrace = np.tanh(3.2 * sin(d * 1.45)) * 0.5 + 0.5
    terrace2 = np.tanh(2.8 * sin(d * 2.9 + 0.8 * rock)) * 0.5 + 0.5
    step_edge = bump(sin(d * 1.45) / 0.28)

    # Thick flaking pale chalk crust islands (exact Head06f Crown/Brow recipe!)
    crust_noise = (
        0.58 * surf + 0.42 * rock + 0.24 * scuff + 0.32 * (terrace - 0.5)
        + (0.18 * _sm(z, 65.0, 145.0) if not is_neck else 0.14)
    )
    crust = smooth((crust_noise + 0.18) * 2.8)
    crust_edge = crust * (1.0 - crust) * 4.0

    # Deep fractures & chipped spalling along exposed plate rims
    fiss = smooth((-crack - 0.52) * 3.8) * sat(0.55 + 0.45 * scuff)
    chip_zone = _sm(v, 0.72, 0.96) if is_vane else _sm(np.abs(v - 0.5), 0.32, 0.48)
    chip = chip_zone * smooth((rock - 0.22) * 2.8)

    amp = 1.65 if is_vane else (0.95 if is_neck else 1.10)
    disp = (
        amp * (0.42 * (terrace - 0.5) + 0.22 * (terrace2 - 0.5) + 0.30 * crust)
        + 0.26 * shell + 0.22 * surf + 0.14 * rock + 0.05 * g
        + 0.14 * granule
        - (0.48 if is_vane else 0.34) * pits
        - (0.65 if is_vane else 0.42) * fiss
        - (1.15 if is_vane else 0.65) * chip
    )
    if edge_fade is not None:
        disp = disp * edge_fade

    # Exact Head06f dry chitin & calcified chalk palette (seamless across neck!)
    horn = tone(
        [44, 34, 26],
        [96, 74, 51],
        0.44 + 0.18 * terrace + 0.12 * scuff + 0.09 * rock + 0.06 * g,
    )
    chalk_w = sat(0.24 + 0.56 * crust + 0.16 * step_edge + 0.08 * g - 0.22 * chip - 0.35 * fiss)
    color = tone(horn, [168, 154, 124], chalk_w)
    # Abraded pale ridge highlights on terrace lips & crust rims
    rub = sat(0.45 * step_edge + 0.38 * crust_edge + 0.12 * rock)
    color = tone(color, [180, 163, 130], 0.42 * rub)
    # Darker horn exposed inside chipped areas, fissures & deep 3D pores
    color = tone(color, tone([58, 42, 30], [136, 114, 84], 0.45 + 0.18 * layer), sat(0.75 * chip + 0.55 * fiss))
    color = tone(color, [34, 27, 21], sat(0.62 * pits + 0.38 * fiss))
    rough = sat(0.81 + 0.05 * rock + 0.04 * crust - 0.22 * rub - 0.10 * chip + 0.07 * pits)

    # Swamp mud & abrasion on lower leg plates (Z < 44 cm)
    mud, grit = swamp_mud_factor(x, y, z, N, seed=seed)
    if np.any(mud > 1e-3):
        mud_col = tone([36, 33, 24], [62, 53, 38], 0.45 + 0.28 * grit + 0.18 * g)
        color = tone(color, mud_col, 0.85 * mud)
        rough = rough * (1.0 - mud) + sat(0.74 - 0.16 * smooth(grit) + 0.10 * g) * mud
        disp = disp + (0.28 * grit * mud) * (1.0 if edge_fade is None else edge_fade)

    moss = moss_potential(x, y, z, N, is_vane=is_vane, seed=seed) * (1.0 - mud)
    rgba = np.concatenate([sat(color / 255.0), rough[..., None]], axis=-1).astype("f")
    return disp.astype("f"), rgba, moss.astype("f")


def shade_muscle(P, N, u, v, seed=0.0, fiber_dir="u"):
    """Deeply sculpted muscular hide, sinew cords, leather pores & lower swamp mud (NO red)."""
    x, y, z = P[..., 0], P[..., 1], P[..., 2]
    soft = tri3d("brown_leather", 2.5, 36.0, x, y, z, N, 11.0, 91 * seed, 155)
    cell = tri3d("Leather037", 0.5, 10.0, x, y, z, N, 16.0, 80 * seed, 90)
    fine = tri3d("brown_leather", 0.5, 7.0, x, y, z, N, 22.0, 83 * seed, 142)

    # Anatomical directional sinew bundles & muscular striation cords
    coord = u if fiber_dir == "u" else v
    cross = v if fiber_dir == "u" else u
    bundle = sin(cross * 2.0 * pi * 7.0 + 1.4 * soft + 0.9 * sin(coord * pi * 3.0))
    cord = np.abs(bundle) ** 0.72 - 0.55
    crease = smooth((-sin(coord * pi * 9.0 + 1.6 * soft) - 0.35) * 2.5) * 0.45

    disp = 0.62 * cord + 0.30 * soft + 0.14 * cell + 0.05 * fine - 0.32 * crease

    # Dark leathery beetle-hide palette matching RunnerHead06f Temple (ZERO red!)
    base = tone([42, 33, 25], [84, 66, 51], 0.42 + 0.28 * cord + 0.18 * soft + 0.10 * cell)
    color = tone(base, [28, 22, 17], sat(0.55 * crease + 0.25 * smooth(-soft)))
    rough = sat(0.68 + 0.09 * cell - 0.14 * smooth(cord) - 0.08 * crease)

    # Heavy swamp mud & grit on lower belly, knees, forearms & feet (Z < 44 cm)
    mud, grit = swamp_mud_factor(x, y, z, N, seed=seed + 3.1)
    mud_col = tone([34, 31, 22], [58, 50, 36], 0.45 + 0.30 * grit + 0.18 * cell)
    color = tone(color, mud_col, 0.88 * mud)
    rough = rough * (1.0 - mud) + sat(0.76 - 0.18 * smooth(grit)) * mud
    disp = disp + 0.26 * grit * mud

    rgba = np.concatenate([sat(color / 255.0), rough[..., None]], axis=-1).astype("f")
    return disp.astype("f"), rgba, np.zeros_like(x, dtype="f")


def shade_joint(P, N, u, v, seed=0.0):
    """Dark corrugated arthrodial joint rings & knotted tendon folds."""
    x, y, z = P[..., 0], P[..., 1], P[..., 2]
    soft = tri3d("brown_leather", 1.5, 22.0, x, y, z, N, 14.0, 55 * seed, 120)
    cell = tri3d("Leather037", 0.5, 8.0, x, y, z, N, 19.0, 33 * seed, 70)
    fold = sin(u * pi * 6.0 + 0.8 * soft) * 0.32 + 0.16 * soft + 0.08 * cell
    disp = fold
    color = tone([24, 21, 18], [52, 43, 36], 0.45 + 0.26 * fold + 0.18 * soft)
    rough = sat(0.52 + 0.08 * cell - 0.10 * smooth(fold))
    mud, grit = swamp_mud_factor(x, y, z, N, seed=seed + 7.2)
    mud_col = tone([34, 31, 23], [56, 48, 35], 0.48 + 0.25 * grit)
    color = tone(color, mud_col, 0.78 * mud)
    rough = rough * (1.0 - mud) + 0.72 * mud
    rgba = np.concatenate([sat(color / 255.0), rough[..., None]], axis=-1).astype("f")
    return disp.astype("f"), rgba, np.zeros_like(x, dtype="f")


def shade_horn(P, N, u, v, seed=0.0):
    """Grooved keratin digging claws: sharp grooves, mud at root, burnished wear at tip."""
    x, y, z = P[..., 0], P[..., 1], P[..., 2]
    # u goes 0 (root) -> 1 (tip)
    g = tri3d("coral_ground_02", 0.5, 6.0, x, y, z, N, 20.0, 62 * seed, 118)
    rock = tri3d("rock_boulder_cracked", 0.8, 12.0, x, y, z, N, 16.0, 41 * seed, 92)
    # Longitudinal horn grooves sharper near root/mid, worn smooth & scratched at tip
    groove = sin(v * 2.0 * pi * 11.0 + 0.45 * rock) * (1.0 - 0.55 * _sm(u, 0.55, 0.95))
    growth_ring = sin(u * pi * 14.0 + 0.6 * g) * 0.22
    wear_tip = _sm(u, 0.52, 0.94)
    disp = (0.34 * groove + 0.14 * growth_ring + 0.08 * rock) * np.sin(u * pi) ** 0.45

    base = tone([42, 32, 23], [116, 94, 68], 0.32 + 0.48 * wear_tip + 0.14 * groove + 0.10 * g)
    # Dark swamp grime near root (u < 0.38)
    root_mud = (1.0 - _sm(u, 0.10, 0.48))
    mud, grit = swamp_mud_factor(x, y, z, N, seed=seed + 5.0)
    grime = sat(np.maximum(0.75 * root_mud, 0.65 * mud * (1.0 - 0.6 * wear_tip)))
    color = tone(base, [34, 30, 22], grime)
    rough = sat(0.58 - 0.20 * wear_tip + 0.18 * grime + 0.06 * g)
    rgba = np.concatenate([sat(color / 255.0), rough[..., None]], axis=-1).astype("f")
    return disp.astype("f"), rgba, np.zeros_like(x, dtype="f")


def shade_amber(P, N, u, v, seed=0.0):
    """Deeply sculpted cellular/faceted golden-ochre weakspot organ (focal point, NOT a smooth egg, ZERO red!)."""
    x, y, z = P[..., 0], P[..., 1], P[..., 2]
    rock = tri3d("rock_07", 2.0, 24.0, x, y, z, N, 6.0, 18, 92)
    cell = tri3d("coral_ground_02", 1.2, 12.0, x, y, z, N, 10.0, 74, 41)
    # Bold organic overlapping amber sac segments + dorsal keel + branching recessed resin veins (vorlage.webp!)
    seg = np.abs(sin(u * pi * 6.5 + 0.42 * rock)) ** 0.55
    ridge = np.exp(-((np.abs(y) / 9.5) ** 2)) * (0.45 + 0.55 * seg)
    vein = smooth((np.abs(sin(v * 2.0 * pi * 5.0 + 1.1 * rock + 0.8 * sin(u * pi * 4.0))) - 0.68) * 5.0)
    plate_step = np.tanh(3.6 * sin(u * pi * 6.5 + 0.35 * rock)) * 0.5 + 0.5
    # Taper displacement smoothly where the amber sac roots into the dark sinew cradle (no drippy overhang)
    root_fade = _sm(z, 92.0, 110.0) * 0.72 + 0.28
    disp = (1.55 * (seg - 0.45) + 0.88 * ridge + 0.50 * (plate_step - 0.5) + 0.42 * rock + 0.22 * cell - 0.62 * vein) * root_fade
    # Luminous honey-gold & ochre amber (strictly golden-amber, NEVER red!)
    amber = tone([138, 78, 8], [252, 192, 36], sat(0.36 + 0.40 * seg + 0.18 * cell + 0.14 * rock))
    amber = tone(amber, [255, 224, 96], sat(0.42 * ridge * plate_step))
    amber = tone(amber, [68, 38, 5], sat(0.68 * vein + 0.36 * (1.0 - seg)))
    rough = sat(0.20 + 0.16 * (1.0 - seg) + 0.12 * vein)
    rgba = np.concatenate([sat(amber / 255.0), rough[..., None]], axis=-1).astype("f")
    return disp.astype("f"), rgba, np.zeros_like(x, dtype="f")


# =============================================================================
# PARAMETRIC SURFACE BUILDERS (EXACT S=6 HIGH & S=1 LOW CORRESPONDENCE!)
# =============================================================================

def _jagged_vane_lower(u):
    """Sharp, angular cleaved teeth along the lower wing-plate edge (stone/chitin fracture, NOT soft cloth)."""
    # Piecewise-linear angular fracture scallops with crisp vertices & chipped notches
    kn = np.array([0.00, 0.03, 0.11, 0.19, 0.24, 0.31, 0.36, 0.43, 0.49, 0.56, 0.61, 0.67, 0.72, 0.79, 0.86, 1.00])
    kv = np.array([0.00, 0.00, 0.18, 0.15, 0.00, 0.20, 0.27, 0.17, 0.00, 0.19, 0.26, 0.16, 0.00, 0.14, 0.06, 0.00])
    return np.clip(np.interp(u, kn, kv), 0.0, 0.32)


def _sharp_fracture_edge(v, kind=0):
    """Hard, angular chipped stone/chitin fracture profile (piecewise-linear shards, ZERO wavy sine curves)."""
    if kind == 0:
        kn = np.array([0.00, 0.10, 0.21, 0.33, 0.44, 0.54, 0.68, 0.79, 0.90, 1.00])
        kv = np.array([0.02, 0.16, 0.05, 0.22, 0.14, 0.03, 0.19, 0.09, 0.15, 0.02])
    else:
        kn = np.array([0.00, 0.09, 0.19, 0.29, 0.42, 0.53, 0.65, 0.76, 0.88, 1.00])
        kv = np.array([0.03, 0.21, 0.08, 0.02, 0.24, 0.11, 0.26, 0.06, 0.17, 0.03])
    return np.interp(v, kn, kv)


def _grid_normals(P, flip=False):
    du = np.gradient(P, axis=0)
    dv = np.gradient(P, axis=1)
    N = unit(np.cross(du, dv))
    return -N if flip else N


def _eval_shell(S, thickness_fn, nu_low, nv_low, S_sub, v1_fn=None, u0_fn=None, u1_fn=None, out_hint=(0, 1, 0.35), relief_fn=None, crisp_edge=False):
    """Build watertight thick plate as 6 charts with exact S_sub subdivision so [::S_sub, ::S_sub] matches low."""
    nu = (nu_low - 1) * S_sub + 1
    nv = (nv_low - 1) * S_sub + 1
    u = np.linspace(0.0, 1.0, nu)[:, None]
    v = np.linspace(0.0, 1.0, nv)[None, :]
    uu = np.broadcast_to(u, (nu, nv)).copy()
    vv = np.broadcast_to(v, (nu, nv)).copy()
    if v1_fn is not None:
        vv = vv * (1.0 - v1_fn(uu))
    if u0_fn is not None:
        uu = uu + (1.0 - uu) * u0_fn(vv)
    if u1_fn is not None:
        uu = uu * (1.0 - u1_fn(vv))
    P, N, _ = S.frame(uu, vv, out_hint)
    if relief_fn is not None:
        P = P + N * relief_fn(uu, vv)[..., None]
    th = thickness_fn(uu, vv) if callable(thickness_fn) else np.full((nu, nv), float(thickness_fn))
    th = th[..., None]
    edge_u = np.minimum(u, 1.0 - u)
    edge_v = np.minimum(v, 1.0 - v)
    if crisp_edge:
        # Sharp cleaved stone/chitin slab edge: thick right up to the fractured edge, steep 45-deg micro-chamfer!
        bevel = np.clip(np.minimum(edge_u * 26.0, edge_v * 22.0), 0.0, 1.0)[..., None]
        P_out = P + N * (0.64 * th * (0.86 + 0.14 * bevel))
        P_in = P - N * (0.36 * th * (0.82 + 0.18 * bevel))
    else:
        bevel = _sm(np.minimum(edge_u * 9.0, edge_v * 8.0), 0.0, 1.0)[..., None]
        P_out = P + N * (0.60 * th * (0.72 + 0.28 * bevel))
        P_in = P - N * (0.40 * th * (0.65 + 0.35 * bevel))
    # Edge fade vanishes strictly on perimeter so stitched rims never crack open when displaced
    fade = (_sm(edge_u, 0.0, 0.04) * _sm(edge_v, 0.0, 0.05)).astype("f")
    return P_out, P_in, N, uu, vv, fade


def _stitch_rims(P_out, P_in, c_out, c_in, m_out, m_in, S_sub, fractured_rim=False):
    """Build 4 watertight boundary rim charts with 2*S_sub+1 rows.
    fractured_rim=True sculpts rough cleaved stone/chitin fracture strata into the edge thickness
    (vanishing strictly at t=0 and t=1 so every plate remains 100% watertight)."""
    t = np.linspace(0.0, 1.0, 2 * S_sub + 1, dtype="f")[:, None, None]
    env = np.sin(t * pi)
    rims = []
    for tag, (po, pi_, co, ci, mo, mi, flp) in [
        ("u0", (P_out[0], P_in[0], c_out[0], c_in[0], m_out[0], m_in[0], True)),
        ("u1", (P_out[-1], P_in[-1], c_out[-1], c_in[-1], m_out[-1], m_in[-1], False)),
        ("v0", (P_out[:, 0], P_in[:, 0], c_out[:, 0], c_in[:, 0], m_out[:, 0], m_in[:, 0], False)),
        ("v1", (P_out[:, -1], P_in[:, -1], c_out[:, -1], c_in[:, -1], m_out[:, -1], m_in[:, -1], True)),
    ]:
        Pr = po[None] * (1.0 - t) + pi_[None] * t
        cr = co[None] * (1.0 - t) + ci[None] * t
        if fractured_rim:
            # Compute outward rim normal perpendicular to edge tangent & thickness vector
            tang = np.gradient(po, axis=0)
            thick_v = po - pi_
            rn = unit(np.cross(tang, thick_v))
            if flp:
                rn = -rn
            x, y, z = Pr[..., 0], Pr[..., 1], Pr[..., 2]
            rn_b = np.broadcast_to(rn[None], Pr.shape)
            r_chip = tri3d("rock_boulder_cracked", 1.2, 18.0, x, y, z, rn_b, 14.0, 88, 173)
            r_grit = tri3d("coral_ground_02", 0.5, 6.0, x, y, z, rn_b, 20.0, 41, 219)
            strata = 0.45 * np.tanh(3.5 * sin(t[..., 0] * pi * 3.0 + 1.2 * r_chip))
            Pr = Pr + rn_b * (env[..., 0] * (0.55 * r_chip + 0.18 * r_grit + 0.25 * strata))[..., None]
            # Subtle layered inner horn exposure along fractured thickness
            edge_dark = (env[..., 0] * sat(0.28 + 0.18 * r_chip))[..., None]
            cr = cr.copy()
            cr[..., :3] = sat(cr[..., :3] * (1.0 - edge_dark))
            cr[..., 3] = sat(cr[..., 3] + 0.08 * env[..., 0])
        mr = mo[None] * (1.0 - t[..., 0]) + mi[None] * t[..., 0]
        rims.append((tag, Pr, cr, mr, flp))
    return rims


def _eval_tube(pts, radii, nu_low, nv_low, S_sub, shape_fn=None):
    """Closed organic muscular tube with exact S_sub grid & collapsed cap rings."""
    nu = (nu_low - 1) * S_sub + 1
    nv = (nv_low - 1) * S_sub + 1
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
    # Taper ends smoothly to a clean tiny pole radius (0.04 cm) so the grid stays smooth & closed
    cap_env = np.sin(pi * t) ** 0.22
    R = R * cap_env[:, None]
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
    ang = np.linspace(0.0, 2.0 * pi, nv)
    ca, sa = np.cos(ang)[None, :], np.sin(ang)[None, :]
    mod = np.ones((nu, nv), float)
    if shape_fn is not None:
        mod = mod + shape_fn(t[:, None], ang[None, :])
    P = (
        C[:, None, :]
        + (R[:, 0:1] * ca * mod)[..., None] * Y[:, None, :]
        + (R[:, 1:2] * sa * mod)[..., None] * Z[:, None, :]
    )
    # Ensure exact seam closure at ang = 0 == 2*pi
    P[:, -1] = P[:, 0]
    uu = np.broadcast_to(t[:, None], (nu, nv))
    vv = np.broadcast_to(np.linspace(0.0, 1.0, nv)[None, :], (nu, nv))
    # Fade displacement smoothly to zero at exact closed poles (t=0, t=1)
    pole_fade = _sm(np.minimum(t, 1.0 - t), 0.0, 0.06)[:, None]
    return P, uu, vv, pole_fade


def _eval_ellipsoid(center, axes, nu_low, nv_low, S_sub, sculpt_fn=None):
    nu = (nu_low - 1) * S_sub + 1
    nv = (nv_low - 1) * S_sub + 1
    u_rad = np.linspace(-0.5 * pi, 0.5 * pi, nu)[:, None]
    v_rad = np.linspace(0.0, 2.0 * pi, nv)[None, :]
    cu, su = np.cos(u_rad), np.sin(u_rad)
    cv, sv = np.cos(v_rad), np.sin(v_rad)
    mod = 1.0 if sculpt_fn is None else (1.0 + sculpt_fn(u_rad, v_rad))
    c = np.asarray(center, float)
    a0, a1, a2 = [np.asarray(x, float) for x in axes]
    P = c + (cu * cv * mod)[..., None] * a0 + (cu * sv * mod)[..., None] * a1 + (su * mod)[..., None] * a2
    P[:, -1] = P[:, 0]
    uu = np.broadcast_to(np.linspace(0.0, 1.0, nu)[:, None], (nu, nv))
    vv = np.broadcast_to(np.linspace(0.0, 1.0, nv)[None, :], (nu, nv))
    pole_fade = (cu ** 0.7).astype("f")
    return P, uu, vv, pole_fade


def _xform(P, M):
    return P @ M[:3, :3].T + M[:3, 3]


def build_all(out_dir: Path, S_sub: int = 6):
    data_dir = out_dir / "data"
    data_dir.mkdir(parents=True, exist_ok=True)
    charts_meta = []

    def emit(name, mat, P, rgba, moss, flip, bone, group, closed_v=False, pole_u=False, both=False):
        sides = [("L", False), ("R", True)] if both else [("", False)]
        for suf, mir in sides:
            cname = name + suf
            Pm = (P * MIR).astype("f") if mir else P.astype("f")
            flp = (not flip) if mir else flip
            bm = (bone[:-2] + "_r") if (mir and isinstance(bone, str) and bone.endswith("_l")) else bone
            gm = (group[:-2] + "_r") if (mir and group.endswith("_l")) else group
            # Exact seam closure on periodic V
            if closed_v:
                Pm[:, -1] = Pm[:, 0]
                rgba[:, -1] = rgba[:, 0]
                moss[:, -1] = moss[:, 0]
            # Exact pole collapse if pole_u
            if pole_u:
                Pm[0] = Pm[0, :-1].mean(0)
                Pm[-1] = Pm[-1, :-1].mean(0)
            np.savez(
                data_dir / f"{cname}.npz",
                xyz=Pm,
                rgba=rgba.astype("f"),
                moss=moss.astype("f"),
            )
            nu_l = (Pm.shape[0] - 1) // S_sub + 1
            nv_l = (Pm.shape[1] - 1) // S_sub + 1
            charts_meta.append(
                {
                    "name": cname,
                    "mat": mat,
                    "flip": bool(flp),
                    "bone": bm,
                    "group": gm,
                    "closed_v": bool(closed_v),
                    "pole_u": bool(pole_u),
                    "low_shape": [int(nu_l), int(nv_l)],
                    "high_shape": [int(Pm.shape[0]), int(Pm.shape[1])],
                }
            )

    def emit_carapace_shell(name, S_surf, thick_fn, nu_l, nv_l, bone, group, seed,
                            v1_fn=None, u0_fn=None, u1_fn=None, out_hint=(0, 1, 0.35), relief_fn=None,
                            is_vane=False, is_neck=False, crisp_edge=False, both=False, M=None):
        Po, Pi, N0, uu, vv, fade = _eval_shell(
            S_surf, thick_fn, nu_l, nv_l, S_sub,
            v1_fn=v1_fn, u0_fn=u0_fn, u1_fn=u1_fn, out_hint=out_hint, relief_fn=relief_fn, crisp_edge=crisp_edge,
        )
        if M is not None:
            Po = _xform(Po, M)
            Pi = _xform(Pi, M)
            Nref = unit(N0 @ M[:3, :3].T)
        else:
            Nref = N0
        No = _grid_normals(Po, False)
        if float(np.mean(np.sum(No * Nref, axis=-1))) < 0.0:
            No = -No
        Ni = _grid_normals(Pi, True)
        if float(np.mean(np.sum(Ni * (-Nref), axis=-1))) < 0.0:
            Ni = -Ni
        do, co, mo = shade_carapace(Po, No, uu, vv, seed=seed, is_vane=is_vane, is_neck=is_neck, edge_fade=fade)
        di, ci, mi = shade_carapace(Pi, Ni, uu, vv, seed=seed + 0.37, is_vane=False, is_neck=is_neck, edge_fade=fade)
        # Inner underside is slightly darker/smoother & less mossy
        ci[..., :3] *= 0.72
        mi *= 0.0
        Po = Po + No * do[..., None]
        Pi = Pi + Ni * (0.45 * di[..., None])
        # Verify outward triangle winding for Blender/Embree
        flip_o = float(np.mean(np.sum(_grid_normals(Po, False) * Nref, axis=-1))) < 0.0
        emit(name + "_out", "Carapace", Po, co, mo, flip_o, bone, group, both=both)
        emit(name + "_in", "Carapace", Pi, ci, mi, not flip_o, bone, group, both=both)
        for tag, Pr, cr, mr, flp in _stitch_rims(Po, Pi, co, ci, mo, mi, S_sub, fractured_rim=crisp_edge):
            emit(f"{name}_rim_{tag}", "Carapace", Pr, cr, mr, (not flp) if flip_o else flp, bone, group, both=both)

    def emit_organic(name, mat, P, uu, vv, pole_fade, bone, group, seed, both=False, M=None, fiber_dir="u"):
        if M is not None:
            P = _xform(P, M)
        N = _grid_normals(P, False)
        if mat == "Muscle":
            d, c, m = shade_muscle(P, N, uu, vv, seed=seed, fiber_dir=fiber_dir)
        elif mat == "Joint":
            d, c, m = shade_joint(P, N, uu, vv, seed=seed)
        elif mat == "Horn":
            d, c, m = shade_horn(P, N, uu, vv, seed=seed)
        elif mat == "Amber":
            d, c, m = shade_amber(P, N, uu, vv, seed=seed)
        else:
            raise ValueError(mat)
        P = P + N * (d * pole_fade)[..., None]
        emit(name, mat, P, c, m, False, bone, group, closed_v=True, pole_u=True, both=both)

    # =========================================================================
    # 1. TOWERING +25% DORSAL WING-PLATES (vane_l / vane_r) — wider trough framing bigger amber core!
    # =========================================================================
    vane_ctrl = np.array(
        [
            [(50, 16.5, 88), (48, 28.5, 82), (44, 39.5, 74), (38, 47.0, 65)],
            [(16, 31.5, 130), (12, 52.5, 115), (6, 70.0, 93), (0, 77.5, 69)],
            [(-28, 37.0, 162), (-33, 60.0, 144), (-40, 76.5, 113), (-46, 83.5, 76)],
            [(-76, 32.5, 185), (-82, 55.5, 166), (-90, 71.0, 134), (-98, 77.0, 90)],
            [(-124, 25.5, 198), (-130, 43.0, 181), (-137, 54.5, 152), (-142, 58.0, 120)],
            [(-166, 19.0, 205), (-169, 28.0, 195), (-169, 33.5, 180), (-166, 35.5, 163)],
            [(-204, 15.0, 208), (-204, 16.8, 206.0), (-203, 18.2, 203.5), (-201, 19.0, 200.5)],
        ],
        float,
    )
    S_vane = mk.Surface(vane_ctrl)
    vane_th = lambda u, v: (2.6 + 5.2 * (1.0 - v) ** 1.75) * (
        0.26 + 0.74 * np.sin(pi * np.clip(u * 0.94 + 0.03, 0.0, 1.0)) ** 0.55
    )
    vane_relief = lambda u, v: (
        2.8 * np.sin(pi * u) * np.exp(-(((v - 0.24) / 0.16) ** 2))
        + 1.8 * np.sin(pi * u) * np.exp(-(((v - 0.58) / 0.14) ** 2))
        - 2.0 * np.sin(pi * u) * np.exp(-(((v - 0.40) / 0.11) ** 2))
    )
    # Break the front vertical wing edge organically with subtle chipped taper (not a cut board!)
    vane_u0 = lambda v: 0.035 * _sharp_fracture_edge(v, 0)
    emit_carapace_shell(
        "vane", S_vane, vane_th, 54, 24, "vane_l", "vane_l", seed=1.1,
        v1_fn=_jagged_vane_lower, u0_fn=vane_u0, out_hint=(0, 1, 0.34), relief_fn=vane_relief,
        is_vane=True, crisp_edge=True, both=True,
    )

    u_r = np.linspace(0.05, 0.90, 11)[:, None]
    v_r = np.array([[0.03, 0.15, 0.30]])
    Pr, Nr, _ = S_vane.frame(np.repeat(u_r, 3, 1), np.repeat(v_r, 11, 0), (0, 1, 0.34))
    step_wave = 1.0 + 0.28 * np.sin(np.linspace(0.0, 5.0 * pi, 11))[:, None, None]
    lift_r = np.sin(pi * np.linspace(0.04, 0.96, 11))[:, None, None] * np.array([1.2, 4.0, 0.8])[None, :, None] * step_wave
    S_ridge = mk.Surface(Pr + Nr * (lift_r + 1.4))
    emit_carapace_shell(
        "vane_ridge", S_ridge, 2.4, 28, 8, "vane_l", "vane_l", seed=2.4,
        out_hint=(0, 1, 0.42), is_vane=True, crisp_edge=True, both=True,
    )

    # =========================================================================
    # 2. MUSCULAR TORSO, SHOULDERS, SEAMLESS NECK COLLAR, AMBER CORE & TAIL
    # =========================================================================
    torso_pts = [
        (52, 0, 53),
        (38, 0, 56),
        (16, 0, 61),
        (-16, 0, 66),
        (-52, 0, 70),
        (-82, 0, 68),
        (-106, 0, 60),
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
    torso_muscle = lambda t, a: (
        0.08 * np.sin(pi * t) * np.sin(5.0 * pi * t + 1.8 * np.abs(np.cos(a))) * (np.cos(a) ** 2)
        - 0.05 * np.maximum(0.0, -np.sin(a)) * np.sin(pi * t)
    )
    emit_organic("torso", "Muscle", *_eval_tube(torso_pts, torso_rad, 44, 34, S_sub, torso_muscle),
                 "body_weights", "body", seed=3.1, fiber_dir="u")

    emit_organic(
        "shoulder_deltoid", "Muscle",
        *_eval_ellipsoid(
            (28, 34, 56),
            [V(22.0, 8.0, -4.0), V(-6.0, 20.5, -2.0), V(3.0, 3.0, 19.5)],
            19, 22, S_sub, lambda u, v: 0.09 * np.cos(3.0 * v) * np.cos(u),
        ),
        "chest", "body", seed=4.2, both=True, fiber_dir="v",
    )
    emit_organic(
        "shoulder_pectoral", "Muscle",
        *_eval_ellipsoid(
            (26, 28, 41),
            [V(19.0, 6.0, 2.0), V(-4.0, 16.5, 0.0), V(0.0, 0.0, 14.5)],
            15, 18, S_sub,
        ),
        "chest", "body", seed=4.9, both=True, fiber_dir="v",
    )
    # Folded leathery neck collar cushion sealing seamlessly between RunnerHead06f & amber cradle
    emit_organic(
        "collar_pad", "Muscle",
        *_eval_ellipsoid(
            (25, 0, 70),
            [V(24.0, 0, -3.0), V(0, 26.5, 0), V(2.0, 0, 13.5)],
            18, 22, S_sub, lambda u, v: 0.06 * np.sin(8.0 * u) * np.cos(u),
        ),
        "chest", "body", seed=5.4, fiber_dir="v",
    )

    # Deep sinew cradle + LARGER, MORE VISIBLE faceted amber core (front pole tucked cleanly inside cradle/neck1!)
    emit_organic(
        "cradle", "Joint",
        *_eval_ellipsoid(
            (-11, 0, 98),
            [V(-0.90, 0, 0.43) * 68.0, V(0, 42.0, 0), V(-0.43, 0, -0.90) * 30.0],
            20, 26, S_sub, lambda u, v: 0.05 * np.sin(10.0 * v) * np.cos(u),
        ),
        "body", "body", seed=6.1,
    )
    # Orient ellipsoid poles laterally (Y-axis!) so the front/top dome facing the camera has ZERO pole pinch!
    emit_organic(
        "organ", "Amber",
        *_eval_ellipsoid(
            (-13, 0, 113),
            [V(-0.88, 0, 0.47) * 58.0, V(-0.47, 0, -0.88) * 34.0, V(0, 34.5, 0)],
            30, 34, S_sub, lambda u, v: 0.055 * np.sin(6.5 * v) * np.cos(u) + 0.035 * np.cos(4.0 * u) * np.cos(u),
        ),
        "organ", "organ", seed=6.7,
    )

    def dorsal_band(name, x0, x1, w0, w1, z0, z1, drop, point, thick, bone, nu_l, nv_l, seed, arch=2.2, is_neck=False):
        ys = np.array([-1.0, -0.75, -0.40, 0.0, 0.40, 0.75, 1.0])
        rows = []
        for t in np.linspace(0.0, 1.0, 3):
            x = x0 + (x1 - x0) * t
            w = w0 + (w1 - w0) * t
            z = z0 + (z1 - z0) * t + arch * math.sin(pi * t)
            sgn = 1.0 if x0 > x1 else -1.0
            rows.append([(x - point * t * (1.0 - abs(y)) * sgn, y * w, z - drop * (abs(y) ** 1.75)) for y in ys])
        S = mk.Surface(np.array(rows, float))
        emit_carapace_shell(name, S, thick, nu_l, nv_l, bone, "body", seed=seed, out_hint=(0, 0, 1), is_neck=is_neck, crisp_edge=True)

    # Seamless arched chitin neck plates sitting prominently over collar_pad & matching RunnerHead06f Crown
    dorsal_band("neck2", 47.0, 27.0, 18.0, 24.0, 80.5, 90.0, 21.0, 4.0, 3.2, "chest", 12, 19, seed=7.1, arch=2.6, is_neck=True)
    dorsal_band("neck1", 31.0, 7.0, 23.5, 28.0, 89.5, 100.0, 20.0, 5.0, 3.2, "chest", 12, 19, seed=7.7, arch=2.6, is_neck=True)

    # Rear overlapping V-pointed chevron armor bands
    dorsal_band("tail0", -46.0, -76.0, 32.0, 39.0, 112.0, 102.0, 31.0, 13.5, 3.5, "body", 13, 19, seed=8.1, arch=3.5)
    dorsal_band("tail1", -68.0, -96.0, 36.5, 34.0, 99.0, 80.0, 32.0, 13.5, 3.5, "tail", 13, 19, seed=8.6, arch=3.5)
    dorsal_band("tail2", -86.0, -112.0, 31.0, 21.0, 80.0, 54.0, 28.0, 12.0, 3.2, "tail", 12, 16, seed=9.1, arch=2.8)

    # =========================================================================
    # 3. SIX MUSCULAR LEGS WITH KNOTTED JOINTS & BROKEN FRONT-ONLY ARMOR
    # =========================================================================
    def broken_front_surface(rows, keel=0.18):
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
        return mk.Surface(np.array(ctrl, float))

    for li, (leg_name, L) in enumerate(runner.LEGS.items()):
        front = leg_name == "front"
        s = 1.42 if front else 1.04
        # Richer mesh on foreground hero front legs, balanced on mid/rear to hit ~56-62k body tris (total <= 145k!)
        d_mul = 1.32 if front else 1.00
        n_ = lambda k, lo=5: max(lo, int(round(k * d_mul)))

        g = L["girth"] * (1.02 if front else (1.08 if leg_name == "rear" else 0.94))
        f = L["foot"] * (1.04 if front else (1.00 if leg_name == "rear" else 0.92))
        fd = L["knee"] - L["hip"]
        td = L["ankle"] - L["knee"]
        out = L["knee"] - (L["hip"] + L["ankle"]) * 0.5
        lf = np.linalg.norm(fd) / runner.FEMUR
        lt = np.linalg.norm(td) / runner.TIBIA
        t_dir = L["toe"] / np.linalg.norm(L["toe"])
        M_fem = mk.frame_matrix(L["hip"], fd, (0, 0, 1), (lf, g, g))
        M_tib = mk.frame_matrix(L["knee"], td, out, (lt, g, g))
        M_foot = mk.frame_matrix(L["ankle"] - V(0, 0, 1.0), t_dir, (0, 0, 1), (f, f, f))
        grp = f"{leg_name}_leg_l"
        sd0 = 10.0 + li * 7.3

        # 3 concentric dark corrugated hip joint rings (dismemberment seam)
        for ri, rx in enumerate((-4.0, -0.5, 3.0)):
            rr = (10.5 if front else 9.2) - ri * 0.4
            emit_organic(
                f"{leg_name}_hip_ring{ri}", "Joint",
                *_eval_tube(
                    [(rx - 1.3, 0, 0), (rx, 0, 0), (rx + 1.3, 0, 0)],
                    [(rr * 0.80, rr * 0.80), (rr, rr), (rr * 0.80, rr * 0.80)],
                    5, n_(12, 9), S_sub,
                ),
                f"{leg_name}_femur_l", grp, seed=sd0 + 0.3 * ri, both=True, M=M_fem,
            )

        # Femur muscle packs + broken front-only dorsal armor plate
        fem_sh = lambda t, a: 0.16 * np.sin(pi * t) * np.cos(2.0 * a - 0.3) + 0.10 * np.sin(2.0 * pi * t) * np.sin(a)
        emit_organic(
            f"{leg_name}_femur_muscle", "Muscle",
            *_eval_tube(
                [(2, 0, 0), (11, 0, 1.8 * s), (22, 0, 1.4 * s), (33, 0, 0)],
                [(8.6 * s, 9.2 * s), (11.2 * s, 12.2 * s), (9.8 * s, 10.6 * s), (6.8 * s, 7.2 * s)],
                n_(11, 8), n_(14, 10), S_sub, fem_sh,
            ),
            f"{leg_name}_femur_l", grp, seed=sd0 + 1.1, both=True, M=M_fem,
        )
        emit_organic(
            f"{leg_name}_femur_lobe", "Muscle",
            *_eval_ellipsoid(
                (14.5, 2.2 * s, -3.2 * s),
                [V(13.5, 0.0, 1.2), V(0.0, 7.8 * s, 0.0), V(0.0, 0.0, 7.6 * s)],
                n_(9, 6), n_(12, 8), S_sub, lambda u, v: 0.09 * np.sin(3.0 * v) * np.cos(u),
            ),
            f"{leg_name}_femur_l", grp, seed=sd0 + 1.7, both=True, M=M_fem,
        )
        # Seat broken leg armor plates FLUSH onto the bulging muscles (zero floating air-gap underneath!)
        S_fa = broken_front_surface(
            [
                (6.0, 58, 10.0 * s, 10.4 * s, 0.7 * s),
                (15.5, 70, 11.4 * s, 11.9 * s, 0.9 * s),
                (25.5, 64, 10.3 * s, 10.8 * s, 0.5 * s),
                (33.5, 46, 8.6 * s, 9.2 * s, 0.4 * s),
            ],
            keel=0.18,
        )
        jag_fa = lambda v: _sharp_fracture_edge(v, 0)
        jag_fa_end = lambda v: 0.55 * _sharp_fracture_edge(1.0 - v, 1)
        rel_fa = lambda u, v: 1.5 * np.sin(pi * v) * np.tanh(4.5 * np.sin(3.0 * pi * u))
        emit_carapace_shell(
            f"{leg_name}_femur_armor", S_fa, 2.2 * s, n_(9, 6), n_(10, 7),
            f"{leg_name}_femur_l", grp, seed=sd0 + 2.3,
            u0_fn=jag_fa, u1_fn=jag_fa_end, relief_fn=rel_fa, crisp_edge=True, both=True, M=M_fem,
        )

        # Knotted knee joint + lateral condyles + muscular forearm + 2 stepped broken front shields
        emit_organic(
            f"{leg_name}_knee_core", "Joint",
            *_eval_ellipsoid(
                (0, 0, 0),
                [V(8.2 * s, 0, 0), V(0, 8.6 * s, 0), V(0, 0, 8.8 * s)],
                n_(9, 6), n_(12, 8), S_sub, lambda u, v: 0.14 * np.cos(3.0 * v) * np.cos(u),
            ),
            f"{leg_name}_tibia_l", grp, seed=sd0 + 2.9, both=True, M=M_tib,
        )
        for cs, ctag in ((-1.0, "n"), (1.0, "p")):
            emit_organic(
                f"{leg_name}_condyle_{ctag}", "Muscle",
                *_eval_ellipsoid(
                    (-1.5, cs * 6.8 * s, 1.5 * s),
                    [V(6.5 * s, 0, 0), V(0, 4.4 * s, 0), V(0, 0, 5.4 * s)],
                    6, 8, S_sub,
                ),
                f"{leg_name}_tibia_l", grp, seed=sd0 + 3.2 + 0.2 * cs, both=True, M=M_tib,
            )
        tib_sh = lambda t, a: 0.14 * np.sin(pi * t) * np.cos(2.0 * a) - 0.10 * np.sin(pi * t) * np.sin(a)
        emit_organic(
            f"{leg_name}_tibia_muscle", "Muscle",
            *_eval_tube(
                [(2, 0, 0), (16, 0, -1.0 * s), (34, 0, -0.5 * s), (51, 0, 0)],
                [(8.5 * s, 8.9 * s), (10.7 * s, 11.4 * s), (9.0 * s, 9.5 * s), (7.5 * s, 7.9 * s)],
                n_(11, 8), n_(14, 10), S_sub, tib_sh,
            ),
            f"{leg_name}_tibia_l", grp, seed=sd0 + 3.8, both=True, M=M_tib,
        )
        S_tu = broken_front_surface(
            [
                (-7.0, 50, 8.6 * s, 9.8 * s, 1.4 * s),
                (3.0, 68, 10.5 * s, 11.2 * s, 0.5 * s),
                (16.0, 74, 10.9 * s, 11.4 * s, 0.0 * s),
                (31.0, 60, 9.8 * s, 10.3 * s, -0.3 * s),
            ],
            keel=0.22,
        )
        emit_carapace_shell(
            f"{leg_name}_tibia_upper", S_tu, 2.3 * s, n_(9, 6), n_(10, 7),
            f"{leg_name}_tibia_l", grp, seed=sd0 + 4.3,
            u0_fn=jag_fa, u1_fn=jag_fa_end, relief_fn=rel_fa, crisp_edge=True, both=True, M=M_tib,
        )
        # Overlap tibia_lower cleanly flush over the bulging muscle (no hollow black gap between plates!)
        S_tl = broken_front_surface(
            [
                (20.0, 62, 8.9 * s, 9.5 * s, -0.3 * s),
                (34.0, 76, 9.8 * s, 10.2 * s, 0.0 * s),
                (46.5, 84, 11.0 * s, 11.2 * s, 0.2 * s),
            ],
            keel=0.20,
        )
        jag_tl = lambda v: _sharp_fracture_edge(v, 1)
        emit_carapace_shell(
            f"{leg_name}_tibia_lower", S_tl, 2.3 * s, n_(8, 6), n_(10, 7),
            f"{leg_name}_tibia_l", grp, seed=sd0 + 4.9,
            u0_fn=jag_tl, u1_fn=jag_fa_end, relief_fn=rel_fa, crisp_edge=True, both=True, M=M_tib,
        )

        # Wrist, palm, broken dorsal hand shield & 3 massive clawed toes
        emit_organic(
            f"{leg_name}_ankle", "Joint",
            *_eval_ellipsoid(
                (0, 0, 0),
                [V(7.4 * s, 0, 0), V(0, 8.0 * s, 0), V(0, 0, 7.2 * s)],
                n_(8, 6), n_(10, 8), S_sub, lambda u, v: 0.12 * np.cos(3.0 * v) * np.cos(u),
            ),
            f"{leg_name}_foot_l", grp, seed=sd0 + 5.3, both=True, M=M_foot,
        )
        emit_organic(
            f"{leg_name}_palm", "Muscle",
            *_eval_tube(
                [(0, 0, 0), (8.0, 0, -3.5), (17.0, 0, -6.5)],
                [(8.4 * s, 7.4 * s), (10.6 * s, 6.8 * s), (9.8 * s, 5.2 * s)],
                6, n_(12, 9), S_sub,
            ),
            f"{leg_name}_foot_l", grp, seed=sd0 + 5.8, both=True, M=M_foot,
        )
        S_hp = broken_front_surface(
            [
                (-2.0, 62, 9.6 * s, 8.6 * s, 1.8 * s),
                (6.5, 72, 11.4 * s, 8.0 * s, -1.6),
                (15.5, 62, 10.6 * s, 6.6 * s, -4.4),
            ],
            keel=0.16,
        )
        emit_carapace_shell(
            f"{leg_name}_hand_plate", S_hp, 2.0 * s, n_(7, 5), n_(9, 6),
            f"{leg_name}_foot_l", grp, seed=sd0 + 6.2,
            u0_fn=jag_fa, u1_fn=jag_fa_end, crisp_edge=True, both=True, M=M_foot,
        )

        toe_specs = [(26.0, 0.92, 6.2 * s), (0.0, 1.12, 0.0), (-26.0, 0.92, -6.2 * s)]
        for ti, (yaw, ln, y0) in enumerate(toe_specs):
            c_, sn_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
            R = np.eye(4)
            R[:3, :3] = np.array([[c_, -sn_, 0], [sn_, c_, 0], [0, 0, 1]]) * ln
            R[:3, 3] = (11.5, y0, -5.0)
            Mt = M_foot @ R
            emit_organic(
                f"{leg_name}_t{ti}_toe", "Muscle",
                *_eval_tube(
                    [(-4.0, 0, 0.8), (3.0, 0, 1.4), (10.5, 0, 0.0), (14.5, 0, -1.8)],
                    [(4.2 * s, 4.2 * s), (5.0 * s, 4.6 * s), (4.5 * s, 4.0 * s), (3.6 * s, 3.4 * s)],
                    6, n_(10, 8), S_sub,
                ),
                f"{leg_name}_toe{ti}_l", grp, seed=sd0 + 6.5 + 0.1 * ti, both=True, M=Mt,
            )
            emit_organic(
                f"{leg_name}_t{ti}_claw", "Horn",
                *_eval_tube(
                    [(10.5, 0, 0.4), (17.5, 0, 1.2), (25.5, 0, -1.6), (33.5, 0, -6.6)],
                    [(4.0 * s, 4.5 * s), (3.5 * s, 4.0 * s), (2.2 * s, 2.5 * s), (0.30, 0.30)],
                    n_(8, 6), n_(10, 8), S_sub,
                    lambda t, a: 0.14 * np.cos(3.0 * (a - pi / 2)) * np.sin(pi * t),
                ),
                f"{leg_name}_toe{ti}_l", grp, seed=sd0 + 6.9 + 0.1 * ti, both=True, M=Mt,
            )

    low_tris = sum(2 * (c["low_shape"][0] - 1) * (c["low_shape"][1] - 1) for c in charts_meta)
    high_tris = sum(2 * (c["high_shape"][0] - 1) * (c["high_shape"][1] - 1) for c in charts_meta)
    info = {
        "samples": int(S_sub),
        "charts": charts_meta,
        "body_low_tris_raw": int(low_tris),
        "body_high_tris_raw": int(high_tris),
    }
    (data_dir / "parts.json").write_text(json.dumps(info, indent=2))
    print(f"BODY07 DONE: charts={len(charts_meta)} low_tris={low_tris} high_tris={high_tris}", flush=True)


if __name__ == "__main__":
    out_dir = Path(sys.argv[1]).resolve()
    S_sub = int(sys.argv[2]) if len(sys.argv) > 2 else 6
    build_all(out_dir, S_sub)
