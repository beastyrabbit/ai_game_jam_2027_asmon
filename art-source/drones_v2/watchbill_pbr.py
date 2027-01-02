"""Physically-layered PBR map synthesizer & CC0 shared detail-map packer for D12 Watchbill.

Takes isolated high-poly -> game-mesh baked channels (Normal GL, AO, Curvature, Thickness,
MaterialID, WorldPos) + verified CC0 Poly Haven scanned surfaces (`plaster_grey_04`,
`metal_plate`, `green_metal_rust`) and outputs Unreal-ready texture sets:
  - BaseColor (sRGB, 8-bit PNG)
  - Normal    (Linear, DirectX -Y green flipped once, 8-bit PNG)
  - ORM       (Linear: R=AO, G=Roughness, B=Metallic, 8-bit PNG)
  - CT        (Linear: R=Curvature, G=Thickness, B=WearMask, 8-bit PNG)
Plus compact 512x512 shared tiling CC0 detail maps for the 10-MB drone fleet budget!
"""

import json
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw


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


def _rasterize_exact_matid(tris_json: Path, size, dilate_px=8):
    """Rasterize exact integer material_index per UV triangle (ZERO gamma, ZERO antialiasing!).
    Applies island dilation padding so bilinear filtering at UV seams NEVER crosses material boundaries!
    """
    w, h = size
    tris = json.loads(tris_json.read_text(encoding="utf-8"))
    # Sentinel 255 = background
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
    # Fast nearest-neighbor dilation into background margin (255) so UV seam padding inherits true island ID!
    for _ in range(dilate_px):
        bg = arr == 255
        if not bg.any():
            break
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            shifted = np.roll(np.roll(arr, dy, axis=0), dx, axis=1)
            fill_mask = bg & (shifted != 255)
            arr[fill_mask] = shifted[fill_mask]
            bg = arr == 255
    # Any remaining empty corners default to DarkSteel (1) so retrofit corner [0.815..0.995] gets clean steel!
    arr[arr == 255] = 1
    return arr


def _load_rgb(path: Path, size=None):
    with Image.open(path) as im:
        im = im.convert("RGB")
        if size is not None and im.size != size:
            im = im.resize(size, Image.Resampling.LANCZOS)
        return np.asarray(im, dtype=np.float32) / 255.0


def _load_gray(path: Path, size=None):
    with Image.open(path) as im:
        im = im.convert("L")
        if size is not None and im.size != size:
            im = im.resize(size, Image.Resampling.LANCZOS)
        return np.asarray(im, dtype=np.float32) / 255.0


def _tile_to(arr, target_hw, repeat):
    """Tile a square scan array seamlessly across target_hw (H, W) with `repeat` tiles."""
    th, tw = target_hw
    tile_sz = max(64, int(round(tw / repeat)))
    im = Image.fromarray(np.clip(arr * 255.0, 0, 255).astype(np.uint8))
    im = im.resize((tile_sz, tile_sz), Image.Resampling.BILINEAR)
    a = np.asarray(im, dtype=np.float32) / 255.0
    reps_y = int(np.ceil(th / tile_sz))
    reps_x = int(np.ceil(tw / tile_sz))
    if a.ndim == 3:
        tiled = np.tile(a, (reps_y, reps_x, 1))[:th, :tw, :]
    else:
        tiled = np.tile(a, (reps_y, reps_x))[:th, :tw]
    return tiled


def _srgb_encode(lin):
    lin = np.clip(lin, 0.0, 1.0)
    return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * (lin ** (1.0 / 2.4)) - 0.055)


def _save_png(arr01, path: Path, mode="RGB"):
    arr8 = np.clip(np.round(arr01 * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(arr8, mode=mode).save(path, format="PNG", optimize=True, compress_level=9)


def _blend_normals_rnm(n_base_01, n_detail_01, strength=0.35):
    """Reoriented Normal Mapping blend of base OpenGL normal + tiling OpenGL detail normal."""
    b = n_base_01 * 2.0 - 1.0
    d = n_detail_01 * 2.0 - 1.0
    d[..., :2] *= strength
    # Normalize detail
    d_len = np.maximum(1e-5, np.linalg.norm(d, axis=-1, keepdims=True))
    d = d / d_len
    # RNM blend
    t = b + np.array([0.0, 0.0, 1.0], dtype=np.float32)
    u = d * np.array([-1.0, -1.0, 1.0], dtype=np.float32)
    dot_tu = np.sum(t * u, axis=-1, keepdims=True)
    r = t * (dot_tu / np.maximum(1e-5, t[..., 2:3])) - u
    r_len = np.maximum(1e-5, np.linalg.norm(r, axis=-1, keepdims=True))
    r = r / r_len
    return np.clip(r * 0.5 + 0.5, 0.0, 1.0)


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
        # Flip green channel ONCE for Unreal DirectX (-Y) convention!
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
    export_size: int = 2048,
):
    """Synthesize physically-layered Helldivers-2 PBR textures for one Watchbill atlas (Body or Drive)."""
    out_dir.mkdir(parents=True, exist_ok=True)
    sz = (export_size, export_size)

    # Load exact linear float high-poly baked maps (ZERO sRGB gamma shift!)
    nor_gl = _load_baked_npy(raw_dir / f"{prefix}_normal_gl.png", sz, gray=False)
    ao = _load_baked_npy(raw_dir / f"{prefix}_ao.png", sz, gray=True)
    curv = _load_baked_npy(raw_dir / f"{prefix}_curvature.png", sz, gray=True)
    thick = _load_baked_npy(raw_dir / f"{prefix}_thickness.png", sz, gray=True)
    pos = _load_baked_npy(raw_dir / f"{prefix}_pos.png", sz, gray=False)

    h, w = ao.shape

    # Exact per-triangle rasterized integer material ID (ZERO gamma / ZERO antialias yellow-edge artifacts!)
    mid = _rasterize_exact_matid(raw_dir / f"{prefix}_matid_tris.json", sz, dilate_px=10)

    # Load real CC0 Poly Haven scans tiled seamlessly across atlas (NO diamond floor tread!)
    cer_n = _tile_to(_load_rgb(cc0_dir / "plaster_grey_04_nor_gl_1k.png"), (h, w), repeat=6.0)
    cer_r = _tile_to(_load_gray(cc0_dir / "plaster_grey_04_rough_1k.png"), (h, w), repeat=6.0)
    stl_n = _tile_to(_load_rgb(cc0_dir / "rusty_metal_sheet_nor_gl_1k.png"), (h, w), repeat=5.0)
    stl_r = _tile_to(_load_gray(cc0_dir / "rusty_metal_sheet_rough_1k.png"), (h, w), repeat=5.0)
    rst_n = _tile_to(_load_rgb(cc0_dir / "green_metal_rust_nor_gl_1k.png"), (h, w), repeat=4.0)
    rst_r = _tile_to(_load_gray(cc0_dir / "green_metal_rust_rough_1k.png"), (h, w), repeat=4.0)

    # Extract true sharp-bevel edge mask from tangent-normal gradient + high pointiness (isolates ONLY ~4-7% exposed edges!)
    dnx = np.abs(np.roll(nor_gl, -1, axis=1) - np.roll(nor_gl, 1, axis=1)).sum(axis=-1)
    dny = np.abs(np.roll(nor_gl, -1, axis=0) - np.roll(nor_gl, 1, axis=0)).sum(axis=-1)
    normal_edge = np.clip((dnx + dny - 0.14) * 3.8, 0.0, 1.0)
    # Only extreme convex peaks on pointiness (> 0.84) + sharp normal bends count as exposed edges!
    sharp_convex = np.maximum(normal_edge, np.clip((curv - 0.82) / 0.16, 0.0, 1.0))
    cavity = np.clip((0.86 - ao) / 0.58, 0.0, 1.0)
    # Organic break-up via CC0 rust roughness scan so edge wear is patchy and localized, NEVER full-panel stripping!
    chip_noise = np.clip((rst_r - 0.42) * 2.6, 0.0, 1.0)
    edge_chip = np.clip((sharp_convex * (0.35 + 0.95 * chip_noise) - 0.42) * 2.6, 0.0, 1.0) * (1.0 - cavity * 0.85)
    primer_ring = np.clip((sharp_convex * (0.35 + 0.90 * chip_noise) - 0.24) * 2.4, 0.0, 1.0) * (1.0 - edge_chip) * (1.0 - cavity * 0.7)

    # World-space height (pos[..., 2]) & fore-aft (pos[..., 0]) normalized [0,1]
    z_norm = pos[..., 2]
    x_norm = pos[..., 0]
    y_norm = pos[..., 1]

    # Ground mud/dust near Z=0 (bottom of legs & skids) + subtle top dust on upper panels
    low_dirt = np.clip((0.20 - z_norm) / 0.20, 0.0, 1.0) * (0.55 + 0.45 * cer_r)
    top_dust = np.clip((z_norm - 0.65) / 0.35, 0.0, 1.0) * np.clip(cer_r - 0.35, 0.0, 1.0) * 0.42

    # Initialize Linear BaseColor, Roughness, Metallic, DetailNormal
    base_lin = np.zeros((h, w, 3), dtype=np.float32)
    rough = np.full((h, w), 0.72, dtype=np.float32)
    metal = np.zeros((h, w), dtype=np.float32)
    det_nor = np.zeros_like(nor_gl)
    det_nor[..., 0] = 0.5
    det_nor[..., 1] = 0.5
    det_nor[..., 2] = 1.0
    det_str = np.zeros((h, w), dtype=np.float32)

    # --- 0: M_WB_CeramicBeige (Matte worn military CARC desert beige + red tactical stripes) ---
    m0 = mid == 0
    # Warm matte desert beige harmonizing with Patience's ceramic beige (NOT white — white stays Ovid's!)
    beige = np.array([0.46, 0.39, 0.27], dtype=np.float32)
    beige_var = beige * (0.91 + 0.16 * cer_r[..., None] - 0.12 * rst_r[..., None])

    # Crisp tactical military red paint stripes (oxidized matte crimson matching Patience's red!)
    red_paint = np.array([0.30, 0.048, 0.036], dtype=np.float32)
    if is_drive:
        # Red tactical stripe across upper pod cowling near mid-outboard band
        stripe_mask = (y_norm > 0.30) & (y_norm < 0.44) & (z_norm > 0.50)
    else:
        # Red tactical recognition bands on forward brow shoulder & dorsal carapace
        stripe_mask = (((x_norm > 0.58) & (x_norm < 0.66)) | ((x_norm > 0.22) & (x_norm < 0.28))) & (z_norm > 0.64)
    # Break up stripe edges slightly with paint wear
    stripe_f = (stripe_mask.astype(np.float32)) * np.clip(1.15 - edge_chip * 0.85 - (1.0 - cer_r) * 0.25, 0.0, 1.0)
    col0 = beige_var * (1.0 - stripe_f[..., None]) + red_paint * stripe_f[..., None]
    # Layering: Paint -> dark grey primer -> bare chipped steel on sharp exposed edges!
    primer_col = np.array([0.14, 0.14, 0.13], dtype=np.float32)
    bare_steel = np.array([0.36, 0.38, 0.40], dtype=np.float32)
    col0 = col0 * (1.0 - primer_ring[..., None] * 0.75) + primer_col * (primer_ring[..., None] * 0.75)
    col0 = col0 * (1.0 - edge_chip[..., None]) + bare_steel * edge_chip[..., None]
    # Grime in seams & dust on top/bottom
    grime_col = np.array([0.075, 0.068, 0.058], dtype=np.float32)
    dust_col = np.array([0.34, 0.30, 0.23], dtype=np.float32)
    col0 = col0 * (1.0 - cavity[..., None] * 0.62) + grime_col * (cavity[..., None] * 0.62)
    col0 = col0 * (1.0 - top_dust[..., None] * 0.35) + dust_col * (top_dust[..., None] * 0.35)
    # Matte CARC ceramic roughness (0.68 - 0.88), dropping ONLY on bare chipped metal edges!
    r0 = np.clip(0.72 + 0.16 * (cer_r - 0.5) + 0.10 * cavity, 0.64, 0.90)
    r0 = r0 * (1.0 - edge_chip) + 0.32 * edge_chip
    met0 = edge_chip

    base_lin[m0] = col0[m0]
    rough[m0] = r0[m0]
    metal[m0] = met0[m0]
    det_nor[m0] = cer_n[m0]
    det_str[m0] = 0.28

    # --- 1: M_WB_DarkSteel (Structural gunmetal cast/rolled steel) ---
    m1 = mid == 1
    steel_base = np.array([0.095, 0.108, 0.122], dtype=np.float32) * (0.84 + 0.32 * stl_r[..., None])
    steel_edge = np.array([0.32, 0.34, 0.37], dtype=np.float32)
    col1 = steel_base * (1.0 - sharp_convex[..., None] * 0.42) + steel_edge * (sharp_convex[..., None] * 0.42)
    col1 = col1 * (1.0 - cavity[..., None] * 0.58) + grime_col * (cavity[..., None] * 0.58)
    col1 = col1 * (1.0 - low_dirt[..., None] * 0.55) + dust_col * (low_dirt[..., None] * 0.55)
    r1 = np.clip(0.46 + 0.20 * (stl_r - 0.45) + 0.18 * cavity + 0.22 * low_dirt - 0.16 * sharp_convex, 0.26, 0.86)
    met1 = np.clip(1.0 - cavity * 0.45 - low_dirt * 0.75, 0.15, 1.0)

    base_lin[m1] = col1[m1]
    rough[m1] = r1[m1]
    metal[m1] = met1[m1]
    det_nor[m1] = stl_n[m1]
    det_str[m1] = 0.28

    # --- 2: M_WB_HeatMetal (Titanium/Inconel exhaust throat & thrust flaps: thermal bluing + soot + bearing oil!) ---
    m2 = mid == 2
    # Thermal gradient along outboard exhaust axis (y_norm on Drive)
    heat_t = np.clip((1.0 - y_norm - 0.05) / 0.55, 0.0, 1.0) if is_drive else np.clip(cavity, 0.0, 1.0)
    # Rich titanium straw-gold -> bronze -> violet -> heat-blue temper bands
    ti_base = np.array([0.22, 0.21, 0.20], dtype=np.float32)
    ti_straw = np.array([0.42, 0.28, 0.10], dtype=np.float32)
    ti_viol = np.array([0.20, 0.10, 0.28], dtype=np.float32)
    ti_blue = np.array([0.07, 0.15, 0.30], dtype=np.float32)
    band1 = np.exp(-((heat_t - 0.30) / 0.16) ** 2)[..., None]
    band2 = np.exp(-((heat_t - 0.55) / 0.15) ** 2)[..., None]
    band3 = np.exp(-((heat_t - 0.78) / 0.15) ** 2)[..., None]
    col2 = ti_base * (0.85 + 0.30 * stl_r[..., None])
    col2 = col2 * (1.0 - band1 * 0.75) + ti_straw * (band1 * 0.75)
    col2 = col2 * (1.0 - band2 * 0.75) + ti_viol * (band2 * 0.75)
    col2 = col2 * (1.0 - band3 * 0.72) + ti_blue * (band3 * 0.72)
    # Heavy matte black carbon soot inside nozzle throat & exhaust lip (dielectric!)
    soot = np.clip((heat_t - 0.62) * 1.5 + cavity * 0.85, 0.0, 1.0) * (0.55 + 0.45 * rst_r)
    soot_col = np.array([0.022, 0.021, 0.020], dtype=np.float32)
    col2 = col2 * (1.0 - soot[..., None] * 0.84) + soot_col * (soot[..., None] * 0.84)
    # Glossy dark bearing oil streaks near lower flap pivot / cavities
    oil = np.clip(cavity * (1.0 - heat_t) * 1.45 * (0.4 + 0.6 * stl_r), 0.0, 0.78)
    r2 = np.clip(0.34 + 0.18 * (stl_r - 0.5) + 0.46 * soot - 0.22 * oil, 0.15, 0.90)
    met2 = np.clip(0.95 - soot * 0.88 - oil * 0.35, 0.05, 1.0)

    base_lin[m2] = col2[m2]
    rough[m2] = r2[m2]
    metal[m2] = met2[m2]
    det_nor[m2] = rst_n[m2]
    det_str[m2] = 0.26

    # --- 3: M_WB_MachinedSteel (Chrome oleo piston rods, pushrods, trunnions, recoil rails) ---
    m3 = mid == 3
    chrome_col = np.array([0.58, 0.60, 0.63], dtype=np.float32) * (0.90 + 0.16 * stl_r[..., None])
    # Dark oil-film collar right next to seal crevices
    oil_smear = np.clip(cavity * 1.25, 0.0, 0.7)
    col3 = chrome_col * (1.0 - oil_smear[..., None] * 0.55) + np.array([0.08, 0.075, 0.065], dtype=np.float32) * (oil_smear[..., None] * 0.55)
    r3 = np.clip(0.18 + 0.12 * stl_r + 0.10 * oil_smear, 0.14, 0.42)
    met3 = np.clip(1.0 - oil_smear * 0.25, 0.7, 1.0)

    base_lin[m3] = col3[m3]
    rough[m3] = r3[m3]
    metal[m3] = met3[m3]
    det_nor[m3] = stl_n[m3]
    det_str[m3] = 0.12

    # --- 4: M_WB_Brass (Aged military brass bolts, bushings, hose ferrules) ---
    m4 = mid == 4
    brass_col = np.array([0.52, 0.36, 0.13], dtype=np.float32) * (0.86 + 0.24 * stl_r[..., None])
    patina = np.array([0.10, 0.09, 0.05], dtype=np.float32)
    col4 = brass_col * (1.0 - cavity[..., None] * 0.68) + patina * (cavity[..., None] * 0.68)
    r4 = np.clip(0.32 + 0.18 * (stl_r - 0.45) + 0.26 * cavity, 0.24, 0.74)
    met4 = np.clip(1.0 - cavity * 0.4, 0.5, 1.0)

    base_lin[m4] = col4[m4]
    rough[m4] = r4[m4]
    metal[m4] = met4[m4]
    det_nor[m4] = stl_n[m4]
    det_str[m4] = 0.18

    # --- 5: M_WB_Rubber (Matte vulcanized rubber skid treads, braided hose jacket, seals) ---
    m5 = mid == 5
    rub_col = np.array([0.045, 0.047, 0.050], dtype=np.float32) * (0.85 + 0.28 * cer_r[..., None])
    col5 = rub_col * (1.0 - low_dirt[..., None] * 0.60) + dust_col * (low_dirt[..., None] * 0.60)
    r5 = np.clip(0.78 + 0.14 * (cer_r - 0.5) + 0.08 * low_dirt, 0.70, 0.94)

    base_lin[m5] = col5[m5]
    rough[m5] = r5[m5]
    metal[m5] = 0.0
    det_nor[m5] = cer_n[m5]
    det_str[m5] = 0.24

    # --- 6: M_WB_OpticsGlass (Deep dark AR-coated optical lens glass) ---
    m6 = mid == 6
    base_lin[m6] = np.array([0.015, 0.032, 0.042], dtype=np.float32)
    rough[m6] = 0.06
    metal[m6] = 0.0

    # --- 7: M_WB_AmberLight (EXACTLY TWO calm amber navigation lights on visor cheeks) ---
    m7 = mid == 7
    base_lin[m7] = np.array([0.92, 0.44, 0.05], dtype=np.float32)
    rough[m7] = 0.16
    metal[m7] = 0.0

    # Keep baked High-Poly Normal clean (micro-detail comes from shared 512px CC0 tiling detail maps per detailkarten.md!),
    # flipping Green ONCE for Unreal DirectX (-Y) convention!
    nor_dx = nor_gl.copy()
    nor_dx[..., 1] = 1.0 - nor_dx[..., 1]  # DirectX -Y for Unreal Engine

    # Pack ORM (Linear: R=AO, G=Roughness, B=Metallic) & CT (Linear: R=Curvature, G=Thickness, B=EdgeChipMask)
    orm = np.stack([ao, rough, metal], axis=-1)
    ct = np.stack([curv, thick, edge_chip], axis=-1)
    base_srgb = _srgb_encode(base_lin)

    paths = {
        "BaseColor": out_dir / f"T_{prefix}_BaseColor.png",
        "Normal": out_dir / f"T_{prefix}_Normal.png",
        "ORM": out_dir / f"T_{prefix}_ORM.png",
        "CT": out_dir / f"T_{prefix}_CT.png",
    }
    _save_png(base_srgb, paths["BaseColor"], "RGB")
    _save_png(nor_dx, paths["Normal"], "RGB")
    _save_png(orm, paths["ORM"], "RGB")
    _save_png(ct, paths["CT"], "RGB")
    return {k: {"file": v.name, "bytes": v.stat().st_size} for k, v in paths.items()}


if __name__ == "__main__":
    import argparse
    import json

    ap = argparse.ArgumentParser()
    ap.add_argument("--raw-dir", required=True)
    ap.add_argument("--cc0-dir", required=True)
    ap.add_argument("--tex-dir", required=True)
    ap.add_argument("--shared-dir", required=True)
    ap.add_argument("--body-res", type=int, default=2048)
    ap.add_argument("--drive-res", type=int, default=1024)
    ap.add_argument("--out-json", required=True)
    args = ap.parse_args()

    shared_info = build_shared_cc0_details(Path(args.cc0_dir), Path(args.shared_dir))
    body_tex = synthesize_atlas("WB_Body", Path(args.raw_dir), Path(args.cc0_dir), Path(args.tex_dir), is_drive=False, export_size=args.body_res)
    drive_tex = synthesize_atlas("WB_Drive", Path(args.raw_dir), Path(args.cc0_dir), Path(args.tex_dir), is_drive=True, export_size=args.drive_res)
    res = {"shared": shared_info, "body": body_tex, "drive": drive_tex}
    Path(args.out_json).write_text(json.dumps(res, indent=2), encoding="utf-8")
    print("PBR SYNTHESIS DONE:", json.dumps(res, indent=2), flush=True)
