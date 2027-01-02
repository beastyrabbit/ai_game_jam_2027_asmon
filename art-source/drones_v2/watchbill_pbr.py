"""Physically-layered Helldivers-2 PBR map synthesizer & CC0 shared detail-map packer for D12 Watchbill.

Phase 2 Polish improvements:
  - Rich, unmistakably weathered military CARC beige (chalky matte R 0.72-0.92, grime streaks,
    chipped red tactical stripes, multi-layer paint->primer->steel edge chips, weathered stencils!).
  - Vivid titanium heat discoloration (straw -> bronze -> violet -> steel blue), deep matte black
    exhaust soot on throats/petals/flaps, and glossy low-roughness bearing oil streaks (R 0.12-0.20)
    visible even in bright outdoor HDRI daylight from 2 m and 50 cm!
  - Drops unused runtime CT map from export (Curvature & Thickness still baked locally to drive wear!)
    and packs clean 1024px Body + 1024px Drive + 512px shared CC0 detail maps -> Watchbill <= 4.5 MB!
"""

import json
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter


def _load_rgb(path: Path, size=None):
    with Image.open(path) as im:
        im = im.convert("RGB")
        if size is not None and im.size != size:
            im = im.resize(size, Image.Resampling.LANCZOS)
        return np.asarray(im, dtype=np.float32) / 255.0


def _load_gray(path: Path, size=None):
    with Image.open(path) as im:
        if im.mode in ("I;16", "I;16B", "I;16L", "I"):
            arr = np.asarray(im, dtype=np.float32) / 65535.0
            im8 = Image.fromarray(np.clip(np.round(arr * 255.0), 0, 255).astype(np.uint8), mode="L")
        else:
            im8 = im.convert("L")
        if size is not None and im8.size != size:
            im8 = im8.resize(size, Image.Resampling.LANCZOS)
        return np.asarray(im8, dtype=np.float32) / 255.0


def _norm_contrast(arr, lo_p=10.0, hi_p=90.0):
    lo, hi = np.percentile(arr, [lo_p, hi_p])
    return np.clip((arr - lo) / max(hi - lo, 1e-4), 0.0, 1.0)


def _load_baked_npy(path_png: Path, size, gray=False):
    npy = path_png.with_suffix(".npy")
    arr = np.load(str(npy)).astype(np.float32)
    if arr.shape[0] != size[1] or arr.shape[1] != size[0]:
        im = Image.fromarray(np.clip(arr * 255.0, 0, 255).astype(np.uint8), mode="RGB")
        im = im.resize(size, Image.Resampling.LANCZOS)
        arr = np.asarray(im, dtype=np.float32) / 255.0
    if gray:
        return arr[..., 0]
    return arr


def _rasterize_exact_matid(tris_json: Path, size, dilate_px=10):
    w, h = size
    tris = json.loads(tris_json.read_text(encoding="utf-8"))
    im = Image.new("L", (w, h), 255)
    draw = ImageDraw.Draw(im)
    for mat_idx, u0, v0, u1, v1, u2, v2 in tris:
        pts = [
            (u0 * w, (1.0 - v0) * h),
            (u1 * w, (1.0 - v1) * h),
            (u2 * w, (1.0 - v2) * h),
        ]
        draw.polygon(pts, fill=int(mat_idx))
    arr = np.asarray(im, dtype=np.int32)
    for _ in range(dilate_px):
        bg = arr == 255
        if not bg.any():
            break
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            shifted = np.roll(np.roll(arr, dy, axis=0), dx, axis=1)
            fill_mask = bg & (shifted != 255)
            arr[fill_mask] = shifted[fill_mask]
            bg = arr == 255
    arr[arr == 255] = 1
    return arr


def _tile_to(arr, target_hw, repeat):
    th, tw = target_hw
    tile_sz = max(64, int(round(tw / repeat)))
    im = Image.fromarray(np.clip(arr * 255.0, 0, 255).astype(np.uint8))
    im = im.resize((tile_sz, tile_sz), Image.Resampling.BILINEAR)
    a = np.asarray(im, dtype=np.float32) / 255.0
    reps_y = int(np.ceil(th / tile_sz))
    reps_x = int(np.ceil(tw / tile_sz))
    if a.ndim == 3:
        return np.tile(a, (reps_y, reps_x, 1))[:th, :tw, :]
    return np.tile(a, (reps_y, reps_x))[:th, :tw]


def _srgb_encode(lin):
    lin = np.clip(lin, 0.0, 1.0)
    return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * (lin ** (1.0 / 2.4)) - 0.055)


def _save_png(arr01, path: Path, mode="RGB"):
    arr8 = np.clip(np.round(arr01 * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(arr8, mode=mode).save(path, format="PNG", optimize=True, compress_level=9)


def _smoothstep(edge0, edge1, x):
    if edge0 < edge1:
        t = np.clip((x - edge0) / max(edge1 - edge0, 1e-6), 0.0, 1.0)
    else:
        t = np.clip((edge0 - x) / max(edge0 - edge1, 1e-6), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def _soft_band(val, lo, hi, feather=0.008):
    """Anti-aliased smooth band mask (eliminates pixelated staircase edges on diagonal UV islands!)."""
    return _smoothstep(lo - feather, lo + feather, val) * (1.0 - _smoothstep(hi - feather, hi + feather, val))


def _blur_mask(mask01, radius=0.85):
    im = Image.fromarray(np.clip(np.round(mask01 * 255.0), 0, 255).astype(np.uint8), mode="L")
    im = im.filter(ImageFilter.GaussianBlur(radius=radius))
    return np.asarray(im, dtype=np.float32) / 255.0


def _make_stencil_mask(pos, is_drive):
    """Create crisp anti-aliased geometric military stencil hash-marks & warning chevrons."""
    x = pos[..., 0]
    y = pos[..., 1]
    z = pos[..., 2]
    if is_drive:
        band_a = _soft_band(y, 0.242, 0.272, 0.004) * _smoothstep(0.52, 0.56, z) * (1.0 - _smoothstep(0.24, 0.27, np.abs(x - 0.5)))
        ticks = _soft_band(y, 0.478, 0.504, 0.004) * _smoothstep(0.56, 0.60, z) * _soft_band((x * 16.0) % 1.0, 0.15, 0.60, 0.05)
        return _blur_mask(np.maximum(band_a, ticks), radius=0.6)
    else:
        dash_wing = _soft_band(x, 0.162, 0.188, 0.004) * _soft_band(z, 0.62, 0.78, 0.012) * _soft_band((y * 20.0) % 1.0, 0.15, 0.68, 0.05)
        dash_nose = _soft_band(x, 0.712, 0.734, 0.004) * _smoothstep(0.66, 0.70, z) * _soft_band(np.abs(y - 0.5), 0.045, 0.155, 0.005)
        return _blur_mask(np.maximum(dash_wing, dash_nose), radius=0.6)


def build_shared_cc0_details(cc0_dir: Path, out_shared_dir: Path):
    """Pack compact 512x512 DirectX (-Y) normal + roughness detail maps from verified CC0 Poly Haven scans."""
    out_shared_dir.mkdir(parents=True, exist_ok=True)
    mapping = [
        ("plaster_grey_04", "Ceramic"),
        ("rusty_metal_sheet", "Steel"),
        ("green_metal_rust", "WearRust"),
    ]
    created = {}
    for slug, label in mapping:
        nor_gl = _load_rgb(cc0_dir / f"{slug}_nor_gl_1k.png", (512, 512))
        nor_dx = nor_gl.copy()
        nor_dx[..., 1] = 1.0 - nor_dx[..., 1]
        rough = _load_gray(cc0_dir / f"{slug}_rough_1k.png", (512, 512))
        p_n = out_shared_dir / f"T_DroneDetail_{label}_N.png"
        p_r = out_shared_dir / f"T_DroneDetail_{label}_R.png"
        _save_png(nor_dx, p_n, "RGB")
        _save_png(rough, p_r, "L")
        created[label] = {"normal_dx": p_n.name, "roughness": p_r.name}
    return created


def synthesize_atlas(
    prefix: str,
    raw_dir: Path,
    cc0_dir: Path,
    out_dir: Path,
    is_drive: bool = False,
    export_size: int = 1024,
):
    """Synthesize weathered Helldivers-2 PBR textures (BaseColor, DirectX Normal, ORM — CT omitted from export for 10 MB budget!)."""
    out_dir.mkdir(parents=True, exist_ok=True)
    sz = (export_size, export_size)

    nor_gl = _load_baked_npy(raw_dir / f"{prefix}_normal_gl.png", sz, gray=False)
    ao = _load_baked_npy(raw_dir / f"{prefix}_ao.png", sz, gray=True)
    curv = _load_baked_npy(raw_dir / f"{prefix}_curvature.png", sz, gray=True)
    pos = _load_baked_npy(raw_dir / f"{prefix}_pos.png", sz, gray=False)
    h, w = ao.shape

    mid = _rasterize_exact_matid(raw_dir / f"{prefix}_matid_tris.json", sz, dilate_px=10)

    # Real CC0 Poly Haven scans tiled across atlas (16-bit properly decoded, NO diamond tread!)
    cer_raw = _load_gray(cc0_dir / "plaster_grey_04_rough_1k.png")
    stl_raw = _load_gray(cc0_dir / "rusty_metal_sheet_rough_1k.png")
    rst_raw = _load_gray(cc0_dir / "green_metal_rust_rough_1k.png")
    cer_r = _tile_to(_norm_contrast(cer_raw, 8, 92), (h, w), repeat=5.0)
    stl_r = _tile_to(_norm_contrast(stl_raw, 8, 92), (h, w), repeat=4.5)
    rst_r = _tile_to(_norm_contrast(rst_raw, 8, 92), (h, w), repeat=3.5)
    # Coarser organic grime/mottling layer from real CC0 rust scan
    mottle = _tile_to(_norm_contrast(rst_raw, 10, 90), (h, w), repeat=1.5)

    # True sharp-bevel edge mask: uses baked normal gradient gated by convex curvature (>0.48)
    # and interior-of-material mask (prevents false speckles on flat panels OR UV island borders!)
    dnx = np.abs(np.roll(nor_gl, -1, axis=1) - np.roll(nor_gl, 1, axis=1)).sum(axis=-1)
    dny = np.abs(np.roll(nor_gl, -1, axis=0) - np.roll(nor_gl, 1, axis=0)).sum(axis=-1)
    same_mat = (
        (np.roll(mid, -1, axis=1) == mid)
        & (np.roll(mid, 1, axis=1) == mid)
        & (np.roll(mid, -1, axis=0) == mid)
        & (np.roll(mid, 1, axis=0) == mid)
    ).astype(np.float32)
    convex_gate = _smoothstep(0.46, 0.56, curv)
    sharp_convex = np.clip((dnx + dny - 0.14) / 0.42, 0.0, 1.0) * convex_gate * same_mat
    cavity = np.clip((0.88 - ao) / 0.56, 0.0, 1.0)

    # Patchy organic edge chipping on top ~6-10% exposed bevel corners: Paint -> Dark Primer -> Raw Scuffed Steel
    chip_noise = np.clip((rst_r - 0.30) * 2.4, 0.0, 1.0)
    edge_chip = np.clip((sharp_convex * (0.45 + 0.95 * chip_noise) - 0.28) * 2.6, 0.0, 1.0) * (1.0 - cavity * 0.78)
    primer_ring = np.clip((sharp_convex * (0.45 + 0.90 * chip_noise) - 0.12) * 2.4, 0.0, 1.0) * (1.0 - edge_chip) * (1.0 - cavity * 0.65)
    # Sparse localized impact scratches & scuffs across exposed flat panels
    scuff_patch = np.clip((mottle - 0.74) * 4.5, 0.0, 1.0) * np.clip((rst_r - 0.56) * 3.0, 0.0, 1.0) * 0.65

    x_norm, y_norm, z_norm = pos[..., 0], pos[..., 1], pos[..., 2]

    # Ground mud/dust on landing pads & lower struts + top airborne dust + rear exhaust soot plume on pods!
    low_dirt = np.clip((0.22 - z_norm) / 0.22, 0.0, 1.0) * (0.50 + 0.50 * cer_r)
    top_dust = np.clip((z_norm - 0.68) / 0.32, 0.0, 1.0) * np.clip(cer_r - 0.40, 0.0, 1.0) * 0.38
    # Exhaust soot streaking concentrated at outboard/aft nozzle tip (y_norm < 0.32) — kisses aft edge of red stripe without erasing it!
    pod_soot_plume = (
        _smoothstep(0.34, 0.04, y_norm) * (0.48 + 0.52 * mottle) * np.clip(1.15 - z_norm * 0.45, 0.30, 1.0)
        if is_drive
        else np.zeros((h, w), dtype=np.float32)
    )

    grime_col = np.array([0.055, 0.050, 0.042], dtype=np.float32)
    dust_col = np.array([0.32, 0.28, 0.21], dtype=np.float32)
    soot_col = np.array([0.018, 0.017, 0.016], dtype=np.float32)
    oil_col = np.array([0.028, 0.025, 0.020], dtype=np.float32)

    base_lin = np.zeros((h, w, 3), dtype=np.float32)
    rough = np.full((h, w), 0.74, dtype=np.float32)
    metal = np.zeros((h, w), dtype=np.float32)

    # --- 0: M_WB_CeramicBeige (Heavily weathered, chalky-matte military CARC beige + crisp red stripes + stencils!) ---
    m0 = mid == 0
    # Warm sun-weathered desert CARC beige with organic tonal variation (NOT flat plastic and NOT muddy grey!)
    beige = np.array([0.46, 0.385, 0.265], dtype=np.float32)
    beige_var = beige * (0.86 + 0.18 * cer_r[..., None] + 0.12 * (mottle[..., None] - 0.5) - 0.10 * rst_r[..., None])

    # MAIN POINT 1: Crisp anti-aliased military red tactical stripes (ZERO pixelated staircase edges!)
    # broken ONLY by localized, believable battle chips & panel-edge scuffs!
    red_paint = np.array([0.30, 0.044, 0.032], dtype=np.float32) * (0.88 + 0.22 * cer_r[..., None])
    if is_drive:
        stripe_raw = _soft_band(y_norm, 0.315, 0.445, feather=0.0035) * _smoothstep(0.495, 0.515, z_norm)
    else:
        s_fwd = _soft_band(x_norm, 0.582, 0.652, feather=0.0032)
        s_aft = _soft_band(x_norm, 0.218, 0.282, feather=0.0032)
        stripe_raw = np.maximum(s_fwd, s_aft) * _smoothstep(0.625, 0.648, z_norm)
    # Gentle 0.6px Gaussian feather guarantees crisp masked paint borders with ZERO pixel staircase at 1024px & 2048px
    stripe_clean = _blur_mask(stripe_raw, radius=0.60)
    # Crisp localized chips along beveled edges & sparse impact scuffs (NOT noisy jagged edge dithering!)
    localized_chip = np.clip(edge_chip * 1.15 + np.clip((scuff_patch - 0.25) * 3.0, 0.0, 1.0), 0.0, 1.0)
    stripe_f = np.clip(stripe_clean * (1.0 - localized_chip * 0.90), 0.0, 1.0)
    col0 = beige_var * (1.0 - stripe_f[..., None]) + red_paint * stripe_f[..., None]

    # Weathered dark charcoal military stencils / maintenance hazard ticks
    stencil = _make_stencil_mask(pos, is_drive) * np.clip(1.0 - edge_chip * 0.9 - scuff_patch * 0.8, 0.0, 1.0) * 0.72
    col0 = col0 * (1.0 - stencil[..., None]) + np.array([0.055, 0.055, 0.050], dtype=np.float32) * stencil[..., None]

    # Multi-layer battle wear: Paint -> dark olive-grey primer -> exposed raw scuffed steel!
    primer_col = np.array([0.125, 0.122, 0.115], dtype=np.float32)
    bare_steel = np.array([0.34, 0.335, 0.325], dtype=np.float32)
    col0 = col0 * (1.0 - primer_ring[..., None] * 0.80) + primer_col * (primer_ring[..., None] * 0.80)
    col0 = col0 * (1.0 - scuff_patch[..., None] * 0.50) + primer_col * (scuff_patch[..., None] * 0.50)
    col0 = col0 * (1.0 - edge_chip[..., None]) + bare_steel * edge_chip[..., None]

    # Deep seam grime, top dust & visible exhaust soot streaking across rear of pod cowls!
    col0 = col0 * (1.0 - cavity[..., None] * 0.62) + grime_col * (cavity[..., None] * 0.62)
    col0 = col0 * (1.0 - top_dust[..., None] * 0.32) + dust_col * (top_dust[..., None] * 0.32)
    col0 = col0 * (1.0 - pod_soot_plume[..., None] * 0.72) + soot_col * (pod_soot_plume[..., None] * 0.72)

    # Strictly chalky-matte CARC roughness (0.74 - 0.94), dropping ONLY on bare metallic chips!
    r0 = np.clip(0.78 + 0.16 * (cer_r - 0.5) + 0.12 * cavity + 0.10 * pod_soot_plume, 0.72, 0.95)
    r0 = r0 * (1.0 - edge_chip) + 0.32 * edge_chip
    met0 = edge_chip

    base_lin[m0] = col0[m0]
    rough[m0] = r0[m0]
    metal[m0] = met0[m0]

    # --- 1: M_WB_DarkSteel (MAIN POINT 3: Strictly NEUTRAL charcoal rolled steel, rougher + subtle top dust!) ---
    m1 = mid == 1
    steel_base = np.array([0.096, 0.095, 0.092], dtype=np.float32) * (0.76 + 0.36 * stl_r[..., None] + 0.14 * (mottle[..., None] - 0.5))
    steel_edge = np.array([0.34, 0.335, 0.325], dtype=np.float32)
    col1 = steel_base * (1.0 - sharp_convex[..., None] * 0.48) + steel_edge * (sharp_convex[..., None] * 0.48)
    col1 = col1 * (1.0 - cavity[..., None] * 0.68) + grime_col * (cavity[..., None] * 0.68)
    col1 = col1 * (1.0 - low_dirt[..., None] * 0.65) + dust_col * (low_dirt[..., None] * 0.65)
    # Subtle matte dust accumulation on upward-facing steel surfaces (neutralizes cool sky glare!)
    steel_top_dust = np.clip((z_norm - 0.52) / 0.45, 0.0, 1.0) * (0.35 + 0.65 * cer_r) * 0.42
    col1 = col1 * (1.0 - steel_top_dust[..., None]) + dust_col * steel_top_dust[..., None]
    col1 = col1 * (1.0 - pod_soot_plume[..., None] * 0.65) + soot_col * (pod_soot_plume[..., None] * 0.65)
    # Glossy dark bearing oil weeping near deep hinge crevices (R drops to 0.18 only inside joints!)
    oil_weep = np.clip((cavity - 0.48) * 2.1 * (0.4 + 0.6 * mottle), 0.0, 0.72) * (1.0 - low_dirt)
    col1 = col1 * (1.0 - oil_weep[..., None] * 0.55) + oil_col * (oil_weep[..., None] * 0.55)
    # Rougher industrial gunmetal (0.62 - 0.90 on panels, dipping to 0.42 on worn sharp edges & 0.18 in oily joints)
    r1 = np.clip(0.66 + 0.20 * (stl_r - 0.45) + 0.14 * cavity + 0.22 * low_dirt + 0.18 * steel_top_dust - 0.22 * sharp_convex, 0.40, 0.92)
    r1 = r1 * (1.0 - oil_weep) + 0.18 * oil_weep
    met1 = np.clip(0.88 - cavity * 0.38 - low_dirt * 0.80 - steel_top_dust * 0.85 - pod_soot_plume * 0.70, 0.08, 0.94)

    base_lin[m1] = col1[m1]
    rough[m1] = r1[m1]
    metal[m1] = met1[m1]

    # --- 2: M_WB_HeatMetal (VIVID titanium heat discoloration + deep matte soot + bearing oil!) ---
    m2 = mid == 2
    heat_t = np.clip((1.0 - y_norm - 0.02) / 0.58, 0.0, 1.0) if is_drive else np.clip(cavity, 0.0, 1.0)
    ti_base = np.array([0.24, 0.22, 0.20], dtype=np.float32)
    ti_straw = np.array([0.52, 0.32, 0.09], dtype=np.float32)
    ti_bronze = np.array([0.36, 0.16, 0.08], dtype=np.float32)
    ti_viol = np.array([0.26, 0.09, 0.38], dtype=np.float32)
    ti_blue = np.array([0.06, 0.18, 0.42], dtype=np.float32)
    b1 = np.exp(-((heat_t - 0.22) / 0.13) ** 2)[..., None]
    b2 = np.exp(-((heat_t - 0.42) / 0.12) ** 2)[..., None]
    b3 = np.exp(-((heat_t - 0.62) / 0.13) ** 2)[..., None]
    b4 = np.exp(-((heat_t - 0.80) / 0.14) ** 2)[..., None]
    col2 = ti_base * (0.85 + 0.30 * stl_r[..., None])
    col2 = col2 * (1.0 - b1 * 0.82) + ti_straw * (b1 * 0.82)
    col2 = col2 * (1.0 - b2 * 0.78) + ti_bronze * (b2 * 0.78)
    col2 = col2 * (1.0 - b3 * 0.85) + ti_viol * (b3 * 0.85)
    col2 = col2 * (1.0 - b4 * 0.82) + ti_blue * (b4 * 0.82)
    # Heavy matte black carbon soot inside nozzle throat & rear thrust flap lip
    soot = np.clip((heat_t - 0.66) * 1.65 + cavity * 0.88, 0.0, 1.0) * (0.55 + 0.45 * rst_r)
    col2 = col2 * (1.0 - soot[..., None] * 0.88) + soot_col * (soot[..., None] * 0.88)
    # Glossy bearing oil streaks along flap pivot & lower crevices
    oil2 = np.clip(cavity * (1.0 - heat_t) * 1.65 * (0.45 + 0.55 * mottle), 0.0, 0.82)
    col2 = col2 * (1.0 - oil2[..., None] * 0.65) + oil_col * (oil2[..., None] * 0.65)
    r2 = np.clip(0.30 + 0.16 * (stl_r - 0.5) + 0.54 * soot, 0.22, 0.92)
    r2 = r2 * (1.0 - oil2) + 0.13 * oil2
    met2 = np.clip(0.96 - soot * 0.90 - oil2 * 0.35, 0.04, 1.0)

    base_lin[m2] = col2[m2]
    rough[m2] = r2[m2]
    metal[m2] = met2[m2]

    # --- 3: M_WB_MachinedSteel (Chrome oleo piston rods, pushrods, trunnions, recoil rails) ---
    m3 = mid == 3
    chrome_col = np.array([0.56, 0.58, 0.62], dtype=np.float32) * (0.90 + 0.16 * stl_r[..., None])
    oil_smear = np.clip(cavity * 1.45, 0.0, 0.78)
    col3 = chrome_col * (1.0 - oil_smear[..., None] * 0.62) + oil_col * (oil_smear[..., None] * 0.62)
    r3 = np.clip(0.18 + 0.12 * stl_r, 0.14, 0.34) * (1.0 - oil_smear * 0.35) + 0.12 * (oil_smear * 0.35)
    met3 = np.clip(1.0 - oil_smear * 0.28, 0.70, 1.0)

    base_lin[m3] = col3[m3]
    rough[m3] = r3[m3]
    metal[m3] = met3[m3]

    # --- 4: M_WB_Brass (Aged military brass bolts, iris ring, bushings, hose ferrules) ---
    m4 = mid == 4
    brass_col = np.array([0.54, 0.38, 0.14], dtype=np.float32) * (0.86 + 0.24 * stl_r[..., None])
    patina = np.array([0.09, 0.085, 0.045], dtype=np.float32)
    col4 = brass_col * (1.0 - cavity[..., None] * 0.68) + patina * (cavity[..., None] * 0.68)
    r4 = np.clip(0.32 + 0.18 * (stl_r - 0.45) + 0.26 * cavity, 0.24, 0.74)
    met4 = np.clip(1.0 - cavity * 0.35, 0.55, 1.0)

    base_lin[m4] = col4[m4]
    rough[m4] = r4[m4]
    metal[m4] = met4[m4]

    # --- 5: M_WB_Rubber (Dusty matte vulcanized rubber landing skid soles & corrugated armored hose) ---
    m5 = mid == 5
    rub_col = np.array([0.042, 0.044, 0.047], dtype=np.float32) * (0.84 + 0.28 * cer_r[..., None])
    col5 = rub_col * (1.0 - low_dirt[..., None] * 0.72) + dust_col * (low_dirt[..., None] * 0.72)
    r5 = np.clip(0.80 + 0.14 * (cer_r - 0.5) + 0.08 * low_dirt, 0.74, 0.96)

    base_lin[m5] = col5[m5]
    rough[m5] = r5[m5]
    metal[m5] = 0.0

    # --- 6: M_WB_OpticsGlass (Multi-coated AR emerald-teal optical lens glass!) ---
    m6 = mid == 6
    base_lin[m6] = np.array([0.025, 0.095, 0.115], dtype=np.float32)
    rough[m6] = 0.03
    metal[m6] = 0.0

    # --- 7: M_WB_AmberLight (EXACTLY TWO calm amber navigation lights on visor cheeks) ---
    m7 = mid == 7
    base_lin[m7] = np.array([0.92, 0.44, 0.05], dtype=np.float32)
    rough[m7] = 0.16
    metal[m7] = 0.0

    # DirectX (-Y) Normal (flipped ONCE from Blender OpenGL +Y)
    nor_dx = nor_gl.copy()
    nor_dx[..., 1] = 1.0 - nor_dx[..., 1]

    # Pack ORM (Linear: R=AO, G=Roughness, B=Metallic); CT intentionally omitted from game export for 10 MB budget!
    orm = np.stack([ao, rough, metal], axis=-1)
    base_srgb = _srgb_encode(base_lin)

    paths = {
        "BaseColor": out_dir / f"T_{prefix}_BaseColor.png",
        "Normal": out_dir / f"T_{prefix}_Normal.png",
        "ORM": out_dir / f"T_{prefix}_ORM.png",
    }
    # Clean up any legacy CT png if present from earlier run
    old_ct = out_dir / f"T_{prefix}_CT.png"
    if old_ct.exists():
        old_ct.unlink()

    _save_png(base_srgb, paths["BaseColor"], "RGB")
    _save_png(nor_dx, paths["Normal"], "RGB")
    _save_png(orm, paths["ORM"], "RGB")
    return {k: {"file": v.name, "bytes": v.stat().st_size} for k, v in paths.items()}


if __name__ == "__main__":
    import argparse

    ap = argparse.ArgumentParser()
    ap.add_argument("--raw-dir", required=True)
    ap.add_argument("--cc0-dir", required=True)
    ap.add_argument("--tex-dir", required=True)
    ap.add_argument("--shared-dir", required=True)
    ap.add_argument("--body-res", type=int, default=1024)
    ap.add_argument("--drive-res", type=int, default=1024)
    ap.add_argument("--out-json", required=True)
    ap.add_argument("--body-only", action="store_true")
    args = ap.parse_args()

    if args.body_only:
        body_tex = synthesize_atlas("WB_Body", Path(args.raw_dir), Path(args.cc0_dir), Path(args.tex_dir), is_drive=False, export_size=args.body_res)
        res = {"body": body_tex}
    else:
        shared_info = build_shared_cc0_details(Path(args.cc0_dir), Path(args.shared_dir))
        body_tex = synthesize_atlas("WB_Body", Path(args.raw_dir), Path(args.cc0_dir), Path(args.tex_dir), is_drive=False, export_size=args.body_res)
        drive_tex = synthesize_atlas("WB_Drive", Path(args.raw_dir), Path(args.cc0_dir), Path(args.tex_dir), is_drive=True, export_size=args.drive_res)
        res = {"shared": shared_info, "body": body_tex, "drive": drive_tex}
    Path(args.out_json).write_text(json.dumps(res, indent=2), encoding="utf-8")
    print("PBR SYNTHESIS DONE:", json.dumps(res, indent=2), flush=True)
