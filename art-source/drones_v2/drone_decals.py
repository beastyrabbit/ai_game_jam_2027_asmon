"""Shared Fleet Trim & Mesh-Decal Atlas Generator for all 6 Down Comes Heaven drones.

Generates a single compact 1024x1024 shared atlas under `art-source/export/drones_v2/shared_decals/`:
  - T_DroneDecal_BaseColor.png  (RGBA: sRGB color + crisp alpha mask)
  - T_DroneDecal_Normal.png     (RGB: DirectX -Y tangent-space normal derived from sub-pixel heightfield)
  - T_DroneDecal_ORM.png        (RGB: R=AO, G=Roughness, B=Metallic)

All symbols, chevrons, hatches, and text are 100% original industrial markings (ZERO third-party logos).
Used as floating Mesh-Decals (1.8-2.2 mm normal offset, CastShadow=False) so 50 cm close-ups stay razor-sharp
even on a 1024 px body atlas while keeping the 6-drone fleet within the 12 MB budget.
"""

import json
import math
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

SZ = 1024

# Exact pixel rectangles (x0, y0, x1, y1) in top-down image coords -> converted to Blender/UE UV (u0, v0, u1, v1)
RECTS_PX = {
    "red_stripe": (0, 20, 1024, 176),
    "hazard_band": (0, 200, 1024, 304),
    "seam_rivets": (0, 328, 1024, 436),
    "hatch_service": (16, 456, 496, 720),
    "hatch_vent": (528, 456, 1008, 720),
    "stencil_nostep": (16, 744, 248, 1004),
    "stencil_exhaust": (268, 744, 500, 1004),
    "stencil_access": (520, 744, 752, 1004),
    "stencil_calib": (772, 744, 1004, 1004),
}


def rect_to_uv(name: str, inset_px: float = 2.0):
    """Return (u0, v0, u1, v1) in standard OpenGL/Blender/UE bottom-up UV coordinates."""
    x0, y0, x1, y1 = RECTS_PX[name]
    ix = 0.0 if (x0 == 0 and x1 == SZ) else inset_px
    u0 = (x0 + ix) / SZ
    u1 = (x1 - ix) / SZ
    v0 = 1.0 - (y1 - inset_px) / SZ
    v1 = 1.0 - (y0 + inset_px) / SZ
    return (u0, v0, u1, v1)


DECAL_UVS = {k: rect_to_uv(k) for k in RECTS_PX}


def _srgb_encode(lin):
    lin = np.clip(lin, 0.0, 1.0)
    return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * (lin ** (1.0 / 2.4)) - 0.055)


def _load_font(size: int):
    for path in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSansMono-Bold.ttf",
    ):
        if Path(path).exists():
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def _make_chip_noise(seed=42):
    """Deterministic multi-octave crisp organic paint-chip noise in [0, 1]."""
    rng = np.random.default_rng(seed)
    acc = np.zeros((SZ, SZ), dtype=np.float32)
    weights = [(64, 0.35), (128, 0.30), (256, 0.22), (512, 0.13)]
    for res, w in weights:
        g = rng.random((res, res), dtype=np.float32)
        im = Image.fromarray((g * 255).astype(np.uint8), mode="L").resize((SZ, SZ), Image.Resampling.BICUBIC)
        acc += (np.asarray(im, dtype=np.float32) / 255.0) * w
    lo, hi = np.percentile(acc, [5, 95])
    return np.clip((acc - lo) / max(hi - lo, 1e-4), 0.0, 1.0)


def _height_to_normal_dx(height: np.ndarray, strength: float = 5.5):
    """Convert scalar heightfield into DirectX (-Y green) tangent-space normal map in [0, 1]."""
    # Central differences with edge clamping
    gx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5 * strength
    gy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5 * strength
    gx[:, 0] = gx[:, -1] = 0.0
    gy[0, :] = gy[-1, :] = 0.0
    # In image coords (x right, y down):
    # OpenGL tangent normal = (-gx, +gy, 1); DirectX flips Y -> (-gx, -gy, 1)!
    nx = -gx
    ny = -gy
    nz = np.ones_like(height)
    inv_len = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    nx *= inv_len
    ny *= inv_len
    nz *= inv_len
    return np.stack([nx * 0.5 + 0.5, ny * 0.5 + 0.5, nz * 0.5 + 0.5], axis=-1)


def _draw_countersunk_bolt(draw_h, draw_a, draw_c, draw_m, draw_r, draw_ao, cx, cy, r=9.5, brass=False):
    """Draw a crisp machined countersunk Torx/hex fastener across height/alpha/color/ORM layers."""
    # Outer dark countersink bevel ring
    draw_h.ellipse([cx - r - 2, cy - r - 2, cx + r + 2, cy + r + 2], fill=82)
    draw_ao.ellipse([cx - r - 3, cy - r - 3, cx + r + 3, cy + r + 3], fill=125)
    draw_a.ellipse([cx - r - 2.5, cy - r - 2.5, cx + r + 2.5, cy + r + 2.5], fill=245)
    # Raised machined bolt head cap
    draw_h.ellipse([cx - r + 1.5, cy - r + 1.5, cx + r - 1.5, cy + r - 1.5], fill=178)
    col = (158, 118, 52) if brass else (105, 104, 102)
    draw_c.ellipse([cx - r - 1.5, cy - r - 1.5, cx + r + 1.5, cy + r + 1.5], fill=col)
    draw_m.ellipse([cx - r - 1.5, cy - r - 1.5, cx + r + 1.5, cy + r + 1.5], fill=240)
    draw_r.ellipse([cx - r - 1.5, cy - r - 1.5, cx + r + 1.5, cy + r + 1.5], fill=88 if brass else 108)
    # Dark recessed hex/cross drive socket in center
    ri = r * 0.44
    draw_h.ellipse([cx - ri, cy - ri, cx + ri, cy + ri], fill=42)
    draw_c.ellipse([cx - ri, cy - ri, cx + ri, cy + ri], fill=(28, 28, 27))
    draw_ao.ellipse([cx - ri, cy - ri, cx + ri, cy + ri], fill=65)
    draw_r.ellipse([cx - ri, cy - ri, cx + ri, cy + ri], fill=190)
    draw_m.ellipse([cx - ri, cy - ri, cx + ri, cy + ri], fill=90)


def generate_shared_decal_atlas(out_dir: Path):
    """Build 1024x1024 T_DroneDecal_{BaseColor,Normal,ORM}.png with razor-sharp stencil edges & micro-chips."""
    out_dir.mkdir(parents=True, exist_ok=True)
    noise = _make_chip_noise(seed=2027)
    fine_noise = _make_chip_noise(seed=7331)

    # PIL working canvases (linear-ish working layers converted cleanly to sRGB/Linear at save)
    im_col = Image.new("RGB", (SZ, SZ), (48, 48, 46))
    im_alpha = Image.new("L", (SZ, SZ), 0)
    im_height = Image.new("L", (SZ, SZ), 128)
    im_ao = Image.new("L", (SZ, SZ), 255)
    im_rough = Image.new("L", (SZ, SZ), 205)  # matte CARC default ~0.80
    im_metal = Image.new("L", (SZ, SZ), 0)

    dc = ImageDraw.Draw(im_col)
    da = ImageDraw.Draw(im_alpha)
    dh = ImageDraw.Draw(im_height)
    dao = ImageDraw.Draw(im_ao)
    dr = ImageDraw.Draw(im_rough)
    dm = ImageDraw.Draw(im_metal)

    # Colors in 8-bit linear-proxy (will be converted properly via numpy below)
    RED_PAINT = (154, 46, 36)       # crisp oxidized military crimson (sRGB-ready)
    CHARCOAL = (44, 44, 42)         # razor-sharp military dark charcoal stencil
    PRIMER = (72, 71, 68)           # exposed undercoat primer
    BARE_STEEL = (158, 156, 152)    # bright metallic edge chip
    SEAM_DARK = (24, 24, 22)        # recessed panel gap grime

    # =========================================================================
    # ZONE 1: RAZOR-SHARP STENCILED CRIMSON TACTICAL STRIPE + PIN-LINE (y 20..176)
    # =========================================================================
    # Main crimson band (y 34..136) + crisp 10px charcoal accent pinstripe (y 148..162)
    dc.rectangle([0, 34, SZ, 136], fill=RED_PAINT)
    da.rectangle([0, 34, SZ, 136], fill=255)
    dh.rectangle([0, 34, SZ, 136], fill=135)
    dr.rectangle([0, 34, SZ, 136], fill=200)

    dc.rectangle([0, 148, SZ, 162], fill=CHARCOAL)
    da.rectangle([0, 148, SZ, 162], fill=255)
    dh.rectangle([0, 148, SZ, 162], fill=133)
    dr.rectangle([0, 148, SZ, 162], fill=215)

    # Subtle vertical panel-seam break & fasteners crossing the stripe every 256 px
    for sx in (128, 384, 640, 896):
        dh.rectangle([sx - 2, 34, sx + 2, 162], fill=72)
        dc.rectangle([sx - 2, 34, sx + 2, 162], fill=SEAM_DARK)
        dao.rectangle([sx - 4, 34, sx + 4, 162], fill=140)
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, sx - 18, 52, r=6.5, brass=False)
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, sx + 18, 52, r=6.5, brass=False)
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, sx - 18, 118, r=6.5, brass=False)
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, sx + 18, 118, r=6.5, brass=False)

    # =========================================================================
    # ZONE 2: CRISP STENCILED CHARCOAL HAZARD / MAINTENANCE BAND (y 200..304)
    # =========================================================================
    dc.rectangle([0, 212, SZ, 234], fill=CHARCOAL)
    da.rectangle([0, 212, SZ, 234], fill=255)
    dh.rectangle([0, 212, SZ, 234], fill=133)
    dr.rectangle([0, 212, SZ, 234], fill=216)

    # Crisp segmented stencil hash bars below top solid bar (y 246..292)
    for hx in range(12, SZ - 12, 48):
        poly = [(hx, 290), (hx + 24, 290), (hx + 34, 248), (hx + 10, 248)]
        dc.polygon(poly, fill=CHARCOAL)
        da.polygon(poly, fill=255)
        dh.polygon(poly, fill=133)
        dr.polygon(poly, fill=216)

    # =========================================================================
    # ZONE 3: RECESSED SHEET-METAL SEAM + COUNTERSUNK RIVET/SCREW ROW (y 328..436)
    # =========================================================================
    # Deep V-grooved horizontal sheet-metal seam at y = 382 (transparent background outside!)
    dh.rectangle([0, 376, SZ, 388], fill=95)
    dh.rectangle([0, 379, SZ, 385], fill=42)
    dc.rectangle([0, 378, SZ, 386], fill=SEAM_DARK)
    da.rectangle([0, 376, SZ, 388], fill=235)
    dao.rectangle([0, 374, SZ, 390], fill=95)
    dr.rectangle([0, 376, SZ, 388], fill=235)
    # Subtle raised chamfer lip highlight beside seam
    dh.rectangle([0, 371, SZ, 376], fill=140)
    dh.rectangle([0, 388, SZ, 393], fill=140)
    da.rectangle([0, 372, SZ, 376], fill=65)
    da.rectangle([0, 388, SZ, 392], fill=65)
    # Double row of 16 crisp countersunk fasteners along both sides of the sheet-metal seam
    for bx in range(32, SZ, 64):
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, bx, 354, r=8.0, brass=(bx % 256 == 32))
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, bx, 410, r=8.0, brass=(bx % 256 == 160))

    # =========================================================================
    # ZONE 4A: BOLTED RECESSED SERVICE INSPECTION HATCH (x 16..496, y 456..720)
    # =========================================================================
    def _chamfer_rect(x0, y0, x1, y1, ch=22):
        return [
            (x0 + ch, y0), (x1 - ch, y0),
            (x1, y0 + ch), (x1, y1 - ch),
            (x1 - ch, y1), (x0 + ch, y1),
            (x0, y1 - ch), (x0, y0 + ch),
        ]

    hx0, hy0, hx1, hy1 = 36, 476, 476, 700
    outer_p = _chamfer_rect(hx0, hy0, hx1, hy1, 24)
    inner_p = _chamfer_rect(hx0 + 9, hy0 + 9, hx1 - 9, hy1 - 9, 20)
    # Subtle semi-transparent grime halo inside perimeter + crisp recessed V-seam
    da.polygon(outer_p, fill=240)
    dc.polygon(outer_p, fill=SEAM_DARK)
    dh.polygon(outer_p, fill=48)
    dao.polygon(outer_p, fill=90)
    # Keep inner hatch plate transparent (alpha=0) so it inherits underlying CARC beige / primer / steel color!
    da.polygon(inner_p, fill=0)
    dh.polygon(inner_p, fill=140)
    dao.polygon(inner_p, fill=255)
    # Recessed pry-slot latch on right inner edge
    dc.rounded_rectangle([hx1 - 44, 562, hx1 - 18, 614], radius=5, fill=SEAM_DARK)
    da.rounded_rectangle([hx1 - 44, 562, hx1 - 18, 614], radius=5, fill=248)
    dh.rounded_rectangle([hx1 - 44, 562, hx1 - 18, 614], radius=5, fill=35)
    dao.rounded_rectangle([hx1 - 46, 560, hx1 - 16, 616], radius=6, fill=85)
    dc.rectangle([hx1 - 36, 574, hx1 - 24, 602], fill=(125, 123, 118))
    dm.rectangle([hx1 - 36, 574, hx1 - 24, 602], fill=235)
    dh.rectangle([hx1 - 36, 574, hx1 - 24, 602], fill=162)
    # 8 perimeter countersunk fasteners around hatch
    hatch_bolts = [
        (hx0 + 34, hy0 + 26), (256, hy0 + 24), (hx1 - 34, hy0 + 26),
        (hx0 + 24, 588), (hx1 - 62, 588),
        (hx0 + 34, hy1 - 26), (256, hy1 - 24), (hx1 - 34, hy1 - 26),
    ]
    for i, (bx, by) in enumerate(hatch_bolts):
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, bx, by, r=8.5, brass=(i in (1, 6)))
    # Crisp micro-stencil inside hatch corner
    f_sm = _load_font(22)
    f_xs = _load_font(17)
    for target_d, fill_v in ((dc, CHARCOAL), (da, 238), (dh, 132), (dr, 220)):
        target_d.text((hx0 + 48, hy0 + 46), "SRV // 04", fill=fill_v, font=f_sm)
        target_d.text((hx0 + 48, hy1 - 64), "TORQ 18 NM", fill=fill_v, font=f_xs)

    # =========================================================================
    # ZONE 4B: RECESSED LOUVERED COOLING / VENT HATCH (x 528..1008, y 456..720)
    # =========================================================================
    vx0, vy0, vx1, vy1 = 548, 476, 988, 700
    v_out = _chamfer_rect(vx0, vy0, vx1, vy1, 20)
    v_in = _chamfer_rect(vx0 + 8, vy0 + 8, vx1 - 8, vy1 - 8, 16)
    da.polygon(v_out, fill=245)
    dc.polygon(v_out, fill=SEAM_DARK)
    dh.polygon(v_out, fill=48)
    dao.polygon(v_out, fill=95)
    da.polygon(v_in, fill=0)
    dh.polygon(v_in, fill=138)
    dao.polygon(v_in, fill=255)
    # 6 crisp angled ventilation louvre slots inside hatch
    for k in range(6):
        sy0 = vy0 + 36 + k * 27
        sy1 = sy0 + 16
        dc.rounded_rectangle([vx0 + 46, sy0, vx1 - 46, sy1], radius=4, fill=(22, 22, 21))
        da.rounded_rectangle([vx0 + 46, sy0, vx1 - 46, sy1], radius=4, fill=252)
        dh.rounded_rectangle([vx0 + 46, sy0, vx1 - 46, sy1], radius=4, fill=28)
        dao.rounded_rectangle([vx0 + 44, sy0 - 2, vx1 - 44, sy1 + 2], radius=5, fill=70)
        # Beveled upper metal lip catching skylight above each louvre slot
        dc.rectangle([vx0 + 48, sy0 - 4, vx1 - 48, sy0 + 1], fill=(96, 95, 92))
        da.rectangle([vx0 + 48, sy0 - 4, vx1 - 48, sy0 + 1], fill=210)
        dh.rectangle([vx0 + 48, sy0 - 4, vx1 - 48, sy0 + 1], fill=178)
        dm.rectangle([vx0 + 48, sy0 - 4, vx1 - 48, sy0 + 1], fill=200)
        dr.rectangle([vx0 + 48, sy0 - 4, vx1 - 48, sy0 + 1], fill=125)
    for bx, by in (
        (vx0 + 24, vy0 + 24), (vx1 - 24, vy0 + 24),
        (vx0 + 24, 588), (vx1 - 24, 588),
        (vx0 + 24, vy1 - 24), (vx1 - 24, vy1 - 24),
    ):
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, bx, by, r=7.5, brass=False)

    # =========================================================================
    # ZONE 5A: ORIGINAL STENCIL "NO STEP / D-12" (x 16..248, y 744..1004)
    # =========================================================================
    f_md = _load_font(28)
    f_lg = _load_font(34)
    for target_d, fill_v in ((dc, CHARCOAL), (da, 245), (dh, 132), (dr, 222)):
        # Crisp geometric corner brackets (100% original)
        target_d.rectangle([28, 760, 236, 770], fill=fill_v)
        target_d.rectangle([28, 980, 236, 990], fill=fill_v)
        target_d.rectangle([28, 760, 38, 808], fill=fill_v)
        target_d.rectangle([226, 760, 236, 808], fill=fill_v)
        target_d.rectangle([28, 942, 38, 990], fill=fill_v)
        target_d.rectangle([226, 942, 236, 990], fill=fill_v)
        target_d.text((54, 792), "NO STEP", fill=fill_v, font=f_md)
        target_d.text((48, 842), "LIFT PT", fill=fill_v, font=f_md)
        # Original double alignment chevron
        target_d.polygon([(86, 908), (132, 942), (178, 908), (166, 908), (132, 932), (98, 908)], fill=fill_v)
        target_d.polygon([(98, 934), (132, 960), (166, 934), (154, 934), (132, 950), (110, 934)], fill=fill_v)

    # =========================================================================
    # ZONE 5B: ORIGINAL STENCIL "EXHAUST // HOT" HAZARD BOX (x 268..500, y 744..1004)
    # =========================================================================
    for target_d, fill_v in ((dc, RED_PAINT), (da, 248), (dh, 133), (dr, 206)):
        target_d.rectangle([280, 760, 488, 774], fill=fill_v)
        target_d.rectangle([280, 976, 488, 990], fill=fill_v)
        # 4 razor-sharp diagonal crimson hazard bars
        for bx in range(286, 466, 46):
            target_d.polygon([(bx, 964), (bx + 24, 964), (bx + 42, 916), (bx + 18, 916)], fill=fill_v)
    for target_d, fill_v in ((dc, CHARCOAL), (da, 248), (dh, 132), (dr, 222)):
        target_d.text((314, 790), "EXHAUST", fill=fill_v, font=f_md)
        target_d.text((302, 832), "JET BLAST", fill=fill_v, font=f_md)
        target_d.text((322, 874), "CLEAR 3M", fill=fill_v, font=f_sm)

    # =========================================================================
    # ZONE 5C: RECESSED CIRCULAR DIAGNOSTIC / DZUS PORT (x 520..752, y 744..1004)
    # =========================================================================
    pcx, pcy = 636, 858
    # Outer recessed circular groove
    da.ellipse([pcx - 66, pcy - 66, pcx + 66, pcy + 66], fill=250)
    dc.ellipse([pcx - 66, pcy - 66, pcx + 66, pcy + 66], fill=SEAM_DARK)
    dh.ellipse([pcx - 66, pcy - 66, pcx + 66, pcy + 66], fill=45)
    dao.ellipse([pcx - 68, pcy - 68, pcx + 68, pcy + 68], fill=95)
    # Machined steel collar + brass slotted quick-release core
    dc.ellipse([pcx - 56, pcy - 56, pcx + 56, pcy + 56], fill=(92, 91, 88))
    dh.ellipse([pcx - 56, pcy - 56, pcx + 56, pcy + 56], fill=165)
    dm.ellipse([pcx - 56, pcy - 56, pcx + 56, pcy + 56], fill=235)
    dr.ellipse([pcx - 56, pcy - 56, pcx + 56, pcy + 56], fill=125)
    dc.ellipse([pcx - 32, pcy - 32, pcx + 32, pcy + 32], fill=(154, 114, 48))
    dh.ellipse([pcx - 32, pcy - 32, pcx + 32, pcy + 32], fill=182)
    dm.ellipse([pcx - 32, pcy - 32, pcx + 32, pcy + 32], fill=245)
    dr.ellipse([pcx - 32, pcy - 32, pcx + 32, pcy + 32], fill=92)
    # Crisp driver slot across brass cap
    dc.rectangle([pcx - 24, pcy - 5, pcx + 24, pcy + 5], fill=(24, 24, 22))
    dh.rectangle([pcx - 24, pcy - 5, pcx + 24, pcy + 5], fill=42)
    dao.rectangle([pcx - 24, pcy - 5, pcx + 24, pcy + 5], fill=75)
    for ang_deg in (45, 135, 225, 315):
        ar = math.radians(ang_deg)
        _draw_countersunk_bolt(dh, da, dc, dm, dr, dao, pcx + math.cos(ar) * 44, pcy + math.sin(ar) * 44, r=6.0, brass=False)
    for target_d, fill_v in ((dc, CHARCOAL), (da, 242), (dh, 132), (dr, 222)):
        target_d.text((572, 944), "PORT // 02", fill=fill_v, font=f_sm)

    # =========================================================================
    # ZONE 5D: SENSOR CALIBRATION CROSSHAIR & MICRO-INSPECTION BLOCK (x 772..1004)
    # =========================================================================
    ccx, ccy = 888, 848
    for target_d, fill_v in ((dc, CHARCOAL), (da, 245), (dh, 132), (dr, 222)):
        target_d.ellipse([ccx - 52, ccy - 52, ccx + 52, ccy + 52], outline=fill_v, width=6)
        target_d.rectangle([ccx - 74, ccy - 3, ccx - 22, ccy + 3], fill=fill_v)
        target_d.rectangle([ccx + 22, ccy - 3, ccx + 74, ccy + 3], fill=fill_v)
        target_d.rectangle([ccx - 3, ccy - 74, ccx + 3, ccy - 22], fill=fill_v)
        target_d.rectangle([ccx - 3, ccy + 22, ccx + 3, ccy + 74], fill=fill_v)
        target_d.text((814, 932), "CALIB +X", fill=fill_v, font=f_sm)
        target_d.text((824, 964), "AUX-01", fill=fill_v, font=f_xs)
    # Small crimson alignment dot in center of crosshair
    dc.ellipse([ccx - 8, ccy - 8, ccx + 8, ccy + 8], fill=RED_PAINT)
    da.ellipse([ccx - 8, ccy - 8, ccx + 8, ccy + 8], fill=250)

    # =========================================================================
    # LOCALIZED CRISP EDGE-ONLY PAINT CHIPPING ON STENCIL STRIPES (NO BLUR!)
    # =========================================================================
    col_arr = np.asarray(im_col, dtype=np.float32) / 255.0
    alp_arr = np.asarray(im_alpha, dtype=np.float32) / 255.0
    hgt_arr = np.asarray(im_height, dtype=np.float32) / 255.0
    ao_arr = np.asarray(im_ao, dtype=np.float32) / 255.0
    rgh_arr = np.asarray(im_rough, dtype=np.float32) / 255.0
    met_arr = np.asarray(im_metal, dtype=np.float32) / 255.0

    # Subtle chalky texture variation inside painted areas (never blurs edges!)
    paint_mask = (alp_arr > 0.5) & (met_arr < 0.3)
    col_arr[paint_mask] *= (0.90 + 0.18 * fine_noise[paint_mask, None])
    rgh_arr[paint_mask] = np.clip(rgh_arr[paint_mask] + 0.10 * (fine_noise[paint_mask] - 0.5), 0.70, 0.94)

    # Crisp localized edge chips ONLY punctually near vertical panel seams, bolts & sparse corner nicks
    # (85%+ of the stripe edge stays a RAZOR-SHARP unbroken factory stencil edge!)
    ys = np.arange(SZ, dtype=np.float32)[:, None]
    xs = np.arange(SZ, dtype=np.float32)[None, :]
    edge_dist = np.minimum.reduce([
        np.abs(ys - 34.0),
        np.abs(ys - 136.0),
        np.abs(ys - 148.0),
        np.abs(ys - 162.0),
        np.abs(ys - 212.0),
        np.abs(ys - 234.0),
    ])
    seam_dist = np.minimum.reduce([np.abs(xs - sx) for sx in (128.0, 384.0, 640.0, 896.0)])
    near_seam = np.clip((38.0 - seam_dist) / 38.0, 0.0, 1.0)
    near_edge = np.clip((9.0 - edge_dist) / 9.0, 0.0, 1.0)
    # Punctual chipping hotspots: strong at seam/bolt corners, very sparse elsewhere along stencil edge
    chip_spot = np.maximum(near_seam * near_edge * 1.15, near_edge * np.clip((noise - 0.68) * 3.2, 0.0, 1.0))
    chip_cutout = (chip_spot * (0.55 + 0.65 * fine_noise) > 0.56) & (alp_arr > 0.5) & (met_arr < 0.3)
    bare_chip = (chip_spot * fine_noise > 0.72) & chip_cutout
    alp_arr[chip_cutout & ~bare_chip] = 0.0
    col_arr[bare_chip] = np.array([0.58, 0.57, 0.55], dtype=np.float32)
    rgh_arr[bare_chip] = 0.34
    met_arr[bare_chip] = 0.92
    hgt_arr[chip_cutout] = 0.46

    # Also add tiny punctual scuffs around bolt heads on Zone 1 (where mechanics turn wrenches)
    bolt_ring = (near_seam > 0.45) & (ys > 34) & (ys < 136) & (fine_noise > 0.84) & (noise > 0.62) & (met_arr < 0.3)
    alp_arr[bolt_ring] = 0.0

    # Also apply sparse crisp micro-scratches on bottom stencils (Zone 5) so they look field-worn
    st_zone = (ys >= 744) & (alp_arr > 0.5) & (met_arr < 0.3)
    st_scratch = st_zone & (noise > 0.78) & (fine_noise > 0.68)
    alp_arr[st_scratch] = 0.0

    # Derive crisp DirectX (-Y) Normal from smoothed sub-pixel heightfield
    h_im = Image.fromarray(np.clip(hgt_arr * 255.0, 0, 255).astype(np.uint8), mode="L").filter(
        ImageFilter.GaussianBlur(radius=0.65)
    )
    h_smooth = np.asarray(h_im, dtype=np.float32) / 255.0
    nor_dx = _height_to_normal_dx(h_smooth, strength=5.2)

    # Save RGBA BaseColor (sRGB already in col_arr), DirectX Normal, Linear ORM
    rgba = np.concatenate([np.clip(col_arr, 0.0, 1.0), np.clip(alp_arr[..., None], 0.0, 1.0)], axis=-1)
    orm = np.stack([np.clip(ao_arr, 0.0, 1.0), np.clip(rgh_arr, 0.0, 1.0), np.clip(met_arr, 0.0, 1.0)], axis=-1)

    p_bc = out_dir / "T_DroneDecal_BaseColor.png"
    p_no = out_dir / "T_DroneDecal_Normal.png"
    p_orm = out_dir / "T_DroneDecal_ORM.png"
    Image.fromarray(np.round(rgba * 255).astype(np.uint8), mode="RGBA").save(p_bc, optimize=True, compress_level=9)
    Image.fromarray(np.round(nor_dx * 255).astype(np.uint8), mode="RGB").save(p_no, optimize=True, compress_level=9)
    Image.fromarray(np.round(orm * 255).astype(np.uint8), mode="RGB").save(p_orm, optimize=True, compress_level=9)

    manifest = {
        "resolution": SZ,
        "uv_rects": DECAL_UVS,
        "maps": {
            "BaseColor": {"file": p_bc.name, "colorspace": "sRGB_RGBA", "bytes": p_bc.stat().st_size},
            "Normal": {"file": p_no.name, "colorspace": "Linear", "normal_y": "DirectX_-Y", "bytes": p_no.stat().st_size},
            "ORM": {"file": p_orm.name, "colorspace": "Linear", "bytes": p_orm.stat().st_size},
        },
    }
    (out_dir / "DroneDecal_atlas.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest


if __name__ == "__main__":
    out = Path("art-source/export/drones_v2/shared_decals")
    info = generate_shared_decal_atlas(out)
    print("SHARED FLEET DECAL ATLAS BUILT:", json.dumps(info["maps"], indent=2))
