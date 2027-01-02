"""Points 4 & 5 combined probe: Smooth translucent candles + organic wax seals + chamfered bolts + fibrous notes + PR 04 military stencil.

Fixes all Werkstatt 03 defects on Points 4 & 5 in ONE compact shared-1K-atlas asset:
  - Candles: smooth, waxy, translucent beeswax/tallow (NO sandstone noise!), glossy sunken liquid melt
    pools, smooth organic teardrop wax runs, thick smooth organic wax puddles in chamfered brass cups
    (NO flat faceted decagons!), bent dark charred wicks, gradient blue-to-warm flames + real point lights.
  - Wax seals: irregular organic squeezed outer wax lip + recessed field + raised embossed First Engine
    emblem baked from high-poly (NO 10-sided decagons!).
  - Bolts & tacks: smooth chamfered hex bolts with round 24-seg washers and turned dome-head tacks.
  - Paper notes & PR 04 stencil: solid 0.4 mm curled fibrous paper with uneven fountain-ink handwriting
    and authentic military stencil "PR 04" (with stencil bridges & wear, NO digital 7-segment display!).

Usage (inside Blender 5.3.1):
  blender --background --python-exit-code 1 --threads 6 --python art-source/world/werkstatt/kleinteile_probe.py -- <workdir> <mode> [views...]
"""

import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from prueflicht import apply_view_settings, setup_shared_world_lighting


def smoothstep(a, b, x):
    t = max(0.0, min(1.0, (x - a) / max(b - a, 1e-9)))
    return t * t * (3.0 - 2.0 * t)


# ---------------------------------------------------------------------------
# 1. Generate 1024x1024 Fibrous Notes + Military Stencil "PR 04" Texture
# ---------------------------------------------------------------------------

def make_notes_and_stencil_textures(out_dir):
    """Create crisp 1024x1024 fibrous aged paper + uneven handwritten ink + military stencil PR 04."""
    from PIL import Image, ImageDraw, ImageFilter, ImageFont

    rng = np.random.default_rng(202751)
    W, H = 1024, 1024

    # Base warm fibrous aged paper canvas (top half: two notes; bottom half: weathered steel + PR 04 stencil)
    arr = np.zeros((H, W, 3), dtype=np.float32)

    # Top half [0..512]: two distinct aged paper stocks (left: tan kraft stock, right: pale rag parchment)
    y_g, x_g = np.mgrid[:512, :W]
    noise1 = rng.standard_normal((512, W)).astype(np.float32)
    # Multi-scale paper fibers & uneven damp yellowing
    img_n = Image.fromarray(np.clip(128 + noise1 * 45, 0, 255).astype(np.uint8))
    n_med = np.asarray(img_n.filter(ImageFilter.GaussianBlur(4.0)), dtype=np.float32) / 255.0 - 0.5
    n_big = np.asarray(img_n.filter(ImageFilter.GaussianBlur(24.0)), dtype=np.float32) / 255.0 - 0.5

    # Left note (X in [0..512]): aged kraft/manila field slip
    kraft = np.array([0.74, 0.64, 0.49], dtype=np.float32)
    # Right note (X in [512..1024]): worn pale cotton-rag requisition slip
    rag = np.array([0.81, 0.76, 0.66], dtype=np.float32)

    top = np.zeros((512, W, 3), dtype=np.float32)
    top[:, :512] = kraft[None, None, :] + n_big[:, :512, None] * 0.16 + n_med[:, :512, None] * 0.08 + noise1[:, :512, None] * 0.018
    top[:, 512:] = rag[None, None, :] + n_big[:, 512:, None] * 0.14 + n_med[:, 512:, None] * 0.07 + noise1[:, 512:, None] * 0.016

    # Finger oil/soot smudge near edges & corners of both notes
    for bx0 in (0, 512):
        lx = (np.arange(512)[None, :] - 256.0) / 256.0
        ly = (np.arange(512)[:, None] - 256.0) / 256.0
        edge_d = np.maximum(np.abs(lx), np.abs(ly))
        smudge = np.clip((edge_d - 0.72) / 0.28, 0.0, 1.0) ** 1.6
        top[:, bx0 : bx0 + 512] *= (1.0 - smudge[:, :, None] * 0.22)

    # Subtle warm cellulose fibers blended softly into the paper (NOT dark harsh eyelashes!)
    top_img = Image.fromarray(np.clip(top * 255, 0, 255).astype(np.uint8), "RGB")
    fib_layer = top_img.copy()
    drw = ImageDraw.Draw(fib_layer)
    for _ in range(420):
        fx = int(rng.integers(4, W - 4))
        fy = int(rng.integers(4, 508))
        ang = float(rng.uniform(0, math.tau))
        flen = float(rng.uniform(3, 8))
        col = (145, 128, 102) if rng.random() < 0.55 else (222, 212, 192)
        drw.line((fx, fy, fx + math.cos(ang) * flen, fy + math.sin(ang) * flen), fill=col, width=1)
    top_img = Image.blend(top_img, fib_layer, 0.28)

    def find_font(candidates, size):
        for p in candidates:
            if Path(p).exists():
                return ImageFont.truetype(p, size)
        return ImageFont.load_default(size=size)

    f_note1 = find_font([
        "/usr/share/fonts/gnu-free/FreeSerifBold.otf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
    ], 48)
    f_note1_sm = find_font([
        "/usr/share/fonts/gnu-free/FreeSerifItalic.otf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Italic.ttf",
    ], 38)
    f_note2 = find_font([
        "/usr/share/fonts/gnu-free/FreeMonoBold.otf",
        "/usr/share/fonts/Adwaita/AdwaitaMono-Bold.ttf",
    ], 42)
    f_note2_sm = find_font([
        "/usr/share/fonts/gnu-free/FreeSansOblique.otf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Italic.ttf",
    ], 34)

    def draw_uneven_ink(base_img, x, y, text, font, ink_rgb=(32, 26, 22), tilt_deg=0.0):
        # Render text onto alpha mask, modulate with multi-scale dry-pen pressure noise & gentle ink bleed!
        mask = Image.new("L", (W, 512), 0)
        md = ImageDraw.Draw(mask)
        cx = x
        for ch in text:
            dy = int(rng.integers(-2, 3))
            md.text((cx, y + dy), ch, fill=int(rng.integers(185, 255)), font=font)
            bb = md.textbbox((0, 0), ch, font=font)
            cx += max(12, bb[2] - bb[0] + int(rng.integers(0, 3)))
        if abs(tilt_deg) > 0.1:
            mask = mask.rotate(tilt_deg, resample=Image.Resampling.BICUBIC, center=(x + 120, y + 20))
        # Modulate stroke pressure + micro paper fiber bleed
        m_arr = np.asarray(mask.filter(ImageFilter.GaussianBlur(0.55)), dtype=np.float32) / 255.0
        press = np.clip(0.74 + n_med * 0.55 + noise1 * 0.10, 0.38, 1.0)
        alpha = np.clip(m_arr * press, 0.0, 0.92)
        b_arr = np.asarray(base_img, dtype=np.float32)
        ink = np.array(ink_rgb, dtype=np.float32)[None, None, :]
        out_arr = b_arr * (1.0 - alpha[:, :, None]) + ink * alpha[:, :, None]
        return Image.fromarray(np.clip(out_arr, 0, 255).astype(np.uint8), "RGB")

    # Note 1 (left, kraft paper): handwritten field prayer/petition
    top_img = draw_uneven_ink(top_img, 58, 72, "FOR RELIEF", f_note1, (28, 22, 18), tilt_deg=1.4)
    top_img = draw_uneven_ink(top_img, 68, 148, "Hold nine.", f_note1_sm, (38, 30, 24), tilt_deg=-0.8)
    top_img = draw_uneven_ink(top_img, 64, 212, "Oil the seal,", f_note1_sm, (42, 34, 27), tilt_deg=0.6)
    top_img = draw_uneven_ink(top_img, 76, 276, "keep the bay.", f_note1_sm, (46, 36, 29), tilt_deg=-1.1)
    top_img = draw_uneven_ink(top_img, 185, 345, "-- Cpl. Hale", f_note1_sm, (52, 42, 34), tilt_deg=1.8)

    # Note 2 (right, pale cotton slip): mechanical maintenance tag
    top_img = draw_uneven_ink(top_img, 566, 94, "MEND MY KIT", f_note2, (24, 24, 28), tilt_deg=-1.2)
    top_img = draw_uneven_ink(top_img, 582, 174, "WATCH THREE", f_note2, (32, 30, 32), tilt_deg=0.9)
    top_img = draw_uneven_ink(top_img, 574, 248, "Bearing ring #4", f_note2_sm, (45, 40, 36), tilt_deg=-0.5)
    top_img = draw_uneven_ink(top_img, 578, 302, "re-shim & oil", f_note2_sm, (50, 44, 38), tilt_deg=0.7)

    # Bottom half [512..1024]: Weathered military olive-slate steel workbench fascia with REAL STENCIL "PR 04"!
    bot_n = rng.standard_normal((512, W)).astype(np.float32)
    bn_img = Image.fromarray(np.clip(128 + bot_n * 45, 0, 255).astype(np.uint8))
    bn_med = np.asarray(bn_img.filter(ImageFilter.GaussianBlur(5.0)), dtype=np.float32) / 255.0 - 0.5
    bn_big = np.asarray(bn_img.filter(ImageFilter.GaussianBlur(28.0)), dtype=np.float32) / 255.0 - 0.5
    # Muted military slate-olive enamel steel (strictly non-blue, weathered dark grey-olive!)
    plate = np.array([0.21, 0.215, 0.195], dtype=np.float32)[None, None, :] + bn_big[:, :, None] * 0.10 + bn_med[:, :, None] * 0.05
    plate_img = Image.fromarray(np.clip(plate * 255, 0, 255).astype(np.uint8), "RGB")

    # Authentic Military Stencil "PR 04" (bold sans + dynamically aligned cut stencil bridges + subtle overspray + scuffs!)
    f_sten = find_font([
        "/usr/share/fonts/gnu-free/FreeSansBold.otf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
    ], 225)
    f_sub = find_font([
        "/usr/share/fonts/gnu-free/FreeMonoBold.otf",
        "/usr/share/fonts/Adwaita/AdwaitaMono-Bold.ttf",
    ], 38)

    st_mask = Image.new("L", (W, 512), 0)
    sd = ImageDraw.Draw(st_mask)
    positions = [("P", 118), ("R", 282), ("0", 538), ("4", 706)]
    for ch, px in positions:
        sd.text((px, 118), ch, fill=255, font=f_sten)
        bb = sd.textbbox((px, 118), ch, font=f_sten)
        x0, y0, x1, y1 = bb
        gw, gh = x1 - x0, y1 - y0
        # Real military brass-stencil tie bridges aligned dynamically to each glyph's exact bbox!
        if ch in ("P", "R"):
            bx = int(x0 + gw * 0.34)
            sd.rectangle((bx - 6, y0 - 4, bx + 6, y1 + 4), fill=0)
        elif ch == "0":
            bx = int(0.5 * (x0 + x1))
            sd.rectangle((bx - 7, y0 - 4, bx + 7, int(y0 + gh * 0.32)), fill=0)
            sd.rectangle((bx - 7, int(y1 - gh * 0.32), bx + 7, y1 + 4), fill=0)
        elif ch == "4":
            bx = int(x0 + gw * 0.62)
            sd.rectangle((bx - 6, y0 - 4, bx + 6, y1 + 4), fill=0)

    sd.text((126, 392), "BAY 02 // FIRST ENGINE MAINT", fill=225, font=f_sub)

    # Subtle spray-paint overspray halo + scraped steel chips cutting across the stencil!
    halo = np.asarray(st_mask.filter(ImageFilter.GaussianBlur(5.5)), dtype=np.float32) / 255.0 * 0.20
    crisp = np.asarray(st_mask.filter(ImageFilter.GaussianBlur(0.7)), dtype=np.float32) / 255.0
    # Weather/scrape 22% of stencil paint away unevenly for 11-year field wear!
    wear_chip = np.clip((bn_med + 0.14) * 2.8 + bot_n * 0.18, 0.0, 1.0)
    stencil_alpha = np.clip((crisp * (0.45 + 0.55 * wear_chip) + halo) * 0.88, 0.0, 0.90)

    # Warm off-white aged stencil paint (military cream-chalk, NEVER neon!)
    st_paint = np.array([218.0, 204.0, 174.0], dtype=np.float32)[None, None, :]
    p_arr = np.asarray(plate_img, dtype=np.float32)
    p_out = p_arr * (1.0 - stencil_alpha[:, :, None]) + st_paint * stencil_alpha[:, :, None]

    # Combine top (notes) + bottom (stencil plate) into ONE single 1024x1024 sheet!
    full = np.vstack((np.asarray(top_img, dtype=np.uint8), np.clip(p_out, 0, 255).astype(np.uint8)))
    Image.fromarray(full, "RGB").save(out_dir / "NotesStencil_C.png")

    # Fibrous normal/bump map for notes + paint thickness edge for stencil
    import cv2 as cv
    h_top = (n_med * 0.4 + noise1 * 0.25).astype(np.float32) * 0.00022
    h_bot = (stencil_alpha * 0.00018 + bn_med * 0.00015).astype(np.float32)
    h_all = np.vstack((h_top, h_bot))
    gx = cv.Sobel(h_all, cv.CV_32F, 1, 0, ksize=3) * W / (8.0 * 0.24)
    gy = cv.Sobel(h_all, cv.CV_32F, 0, 1, ksize=3) * H / (8.0 * 0.24)
    vec = np.dstack((-gx, gy, np.ones_like(h_all)))
    vec /= np.linalg.norm(vec, axis=2, keepdims=True)
    dx_img = np.clip(127.5 + 127.5 * vec, 0, 255).astype(np.uint8)
    cv.imwrite(str(out_dir / "NotesStencil_DX.png"), dx_img[:, :, ::-1])
    print("Saved NotesStencil_C.png & NotesStencil_DX.png (1024x1024).", flush=True)


# ---------------------------------------------------------------------------
# 2. Smooth Translucent Beeswax Candles, Glossy Melt Pools & Organic Cup Puddles
# ---------------------------------------------------------------------------

def add_loft(bm, uv_layer, mask_layer, rings_pts, rings_v, rings_m, u0, u1, cap_bot=True, cap_top=True):
    n_seg = len(rings_pts[0])
    bm_rings = [[bm.verts.new(p) for p in r] for r in rings_pts]
    for ri in range(len(bm_rings) - 1):
        v0, v1 = rings_v[ri], rings_v[ri + 1]
        m0, m1 = rings_m[ri], rings_m[ri + 1]
        for k in range(n_seg):
            kn = (k + 1) % n_seg
            ua = u0 + (k / n_seg) * (u1 - u0)
            ub = u0 + ((k + 1) / n_seg) * (u1 - u0)
            try:
                f = bm.faces.new((bm_rings[ri][k], bm_rings[ri][kn], bm_rings[ri + 1][kn], bm_rings[ri + 1][k]))
            except ValueError:
                continue
            f.smooth = True
            for lp, uvp, mm in zip(f.loops, ((ua, v0), (ub, v0), (ub, v1), (ua, v1)), (m0[k], m0[kn], m1[kn], m1[k])):
                lp[uv_layer].uv = uvp
                lp[mask_layer] = mm
    if cap_bot:
        c = sum(rings_pts[0], Vector((0, 0, 0))) / n_seg
        vc = bm.verts.new(c)
        vb = rings_v[0]
        uc = 0.5 * (u0 + u1)
        for k in range(n_seg):
            kn = (k + 1) % n_seg
            try:
                f = bm.faces.new((bm_rings[0][kn], bm_rings[0][k], vc))
            except ValueError:
                continue
            f.smooth = True
            for lp, uvp, mm in zip(f.loops, ((u0 + (kn / n_seg) * (u1 - u0), vb), (u0 + (k / n_seg) * (u1 - u0), vb), (uc, max(0.004, vb - 0.003))), (rings_m[0][kn], rings_m[0][k], rings_m[0][k])):
                lp[uv_layer].uv = uvp
                lp[mask_layer] = mm
    if cap_top:
        c = sum(rings_pts[-1], Vector((0, 0, 0))) / n_seg
        vc = bm.verts.new(c)
        vt = rings_v[-1]
        uc = 0.5 * (u0 + u1)
        for k in range(n_seg):
            kn = (k + 1) % n_seg
            try:
                f = bm.faces.new((bm_rings[-1][k], bm_rings[-1][kn], vc))
            except ValueError:
                continue
            f.smooth = True
            for lp, uvp, mm in zip(f.loops, ((u0 + (k / n_seg) * (u1 - u0), vt), (u0 + (kn / n_seg) * (u1 - u0), vt), (uc, min(0.996, vt + 0.003))), (rings_m[-1][k], rings_m[-1][kn], rings_m[-1][k])):
                lp[uv_layer].uv = uvp
                lp[mask_layer] = mm


def build_candles_and_holders(high):
    """Build 3 realistic smooth beeswax candles + smooth organic wax puddles + chamfered brass cups.

    SurfMask encoding (BYTE_COLOR):
      R: 0.00 = smooth beeswax body, 0.45 = glossy liquid melt pool, 0.72 = charred wick, 1.00 = weathered brass cup
      G: Subsurface glow intensity near burning rim (0..1)
      B: Soot / patina crevice darkening (0..1)
      A: 1.0
    """
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    mask_layer = bm.loops.layers.color.new("SurfMask")

    # Three candles sitting cleanly in front of back wall (Y near -0.025, back wall at Y=+0.055 -> full 360 deg clear!)
    specs = [
        {"x": -0.245, "y": -0.015, "r": 0.0205, "h": 0.112, "lit": True, "seed": 11, "drips": [(0.4, 0.052, 0.0032), (2.2, 0.036, 0.0026), (4.6, 0.068, 0.0035), (5.5, 0.028, 0.0022)]},
        {"x": -0.150, "y": -0.032, "r": 0.0185, "h": 0.074, "lit": True, "seed": 23, "drips": [(0.9, 0.034, 0.0028), (3.4, 0.045, 0.0032), (5.1, 0.024, 0.0022)]},
        {"x": -0.062, "y": -0.014, "r": 0.0175, "h": 0.045, "lit": False, "seed": 37, "drips": [(1.5, 0.024, 0.0025), (4.2, 0.019, 0.0022)]},
    ]

    n_seg = 48 if high else 28
    thetas = [k * math.tau / n_seg for k in range(n_seg)]
    flame_positions = []

    for ci, sp in enumerate(specs):
        cx, cy, rad, h, lit = sp["x"], sp["y"], sp["r"], sp["h"], sp["lit"]
        rng = np.random.default_rng(sp["seed"])
        u0 = 0.02 + ci * 0.22
        u1 = u0 + 0.195

        # Smooth scalloped melted top rim height h_rim(theta) — organic melted dips, ZERO sharp spikes!
        ph1, ph2, ph3 = rng.uniform(0, math.tau, 3)

        def rim_z(th):
            dip = 0.0055 * math.sin(th + ph1) + 0.0038 * math.cos(2.0 * th + ph2) + 0.0018 * math.sin(3.0 * th + ph3)
            return h + dip

        # Smooth organic candle body: exterior wall -> rounded lip -> inner melted bowl -> sunken flat liquid pool!
        # Radial/vertical stations: (s_type, param)
        z_base = 0.005
        pool_z = h - (0.0105 if lit else 0.0075)
        rings_p, rings_v, rings_m = [], [], []

        # Exterior wall from base to rim (10 smooth rings on High, 6 on Low)
        ext_fracs = np.linspace(0.0, 0.94, 10 if high else 6)
        for ef in ext_fracs:
            pts_r, m_r = [], []
            for th in thetas:
                rz = rim_z(th)
                z = z_base + ef * (rz - z_base)
                # Subtle organic wax taper + gentle smooth wax run ridges built directly into the smooth body!
                dr = 0.0
                for d_ang, d_len, d_bulge in sp["drips"]:
                    da = abs(((th - d_ang + math.pi) % math.tau) - math.pi)
                    dist_from_top = rz - z
                    if 0.0 <= dist_from_top <= d_len and da < 0.26:
                        # Smooth teardrop wax run: wider bulb near bottom end!
                        u_l = dist_from_top / d_len
                        bulb = 0.65 + 0.65 * math.exp(-(((u_l - 0.86) / 0.14) ** 2))
                        end_tap = smoothstep(1.0, 0.90, u_l) * smoothstep(0.0, 0.08, u_l)
                        w_ang = (0.14 + 0.06 * bulb)
                        if da < w_ang:
                            profile_a = (1.0 - (da / w_ang) ** 2) ** 1.4
                            dr += d_bulge * bulb * end_tap * profile_a
                r_loc = rad * (1.01 - 0.025 * ef) + dr
                glow = smoothstep(h - 0.038, h, z) if lit else 0.0
                pts_r.append(Vector((cx + r_loc * math.cos(th), cy + r_loc * math.sin(th), z)))
                m_r.append((0.0, glow, 0.0, 1.0))
            rings_p.append(pts_r)
            rings_v.append(0.02 + 0.42 * float(ef))
            rings_m.append(m_r)

        # Smooth rounded top lip & concave inner bowl curving down into the liquid wax pool!
        lip_steps = [
            (0.99, 0.97, 0.0),   # outer upper rounding
            (1.00, 0.88, 0.0),   # rim crest (smooth rounded top!)
            (0.985, 0.78, 0.0),  # inner lip curve
            (0.93, 0.66, 0.15),  # inner translucent bowl wall
            (0.00, 0.56, 1.00),  # edge of sunken liquid wax pool (at pool_z!)
            (0.00, 0.16, 1.00),  # liquid wax pool near wick
        ]
        for li, (h_f, r_f, is_pool) in enumerate(lip_steps):
            pts_r, m_r = [], []
            for th in thetas:
                rz = rim_z(th)
                z = pool_z + (rz - pool_z) * h_f if h_f > 0.01 else pool_z
                r_loc = rad * r_f
                glow = 1.0 if lit else 0.0
                mat_r = 0.45 if (is_pool > 0.5 and lit) else 0.0
                pts_r.append(Vector((cx + r_loc * math.cos(th), cy + r_loc * math.sin(th), z)))
                m_r.append((mat_r, glow, 0.0, 1.0))
            rings_p.append(pts_r)
            rings_v.append(0.45 + 0.05 * li)
            rings_m.append(m_r)

        add_loft(bm, uv_layer, mask_layer, rings_p, rings_v, rings_m, u0, u1, cap_bot=True, cap_top=True)

        # --- SMOOTH ORGANIC MELTED WAX PUDDLE IN THE BRASS CUP (ZERO faceted decagons!) ---
        puddle_r_base = rad * 1.38
        p_rings, p_v, p_m = [], [], []
        p_ph = rng.uniform(0, math.tau, 4)
        for pi, (rf, zf) in enumerate(((1.00, 0.003), (0.98, 0.0068), (0.86, 0.0092), (0.64, 0.0108))):
            pts_r, m_r = [], []
            for th in thetas:
                # Smooth multi-harmonic organic wax puddle lobe filling cup unevenly!
                lobe = 1.0 + 0.11 * math.sin(3 * th + p_ph[0]) + 0.07 * math.cos(5 * th + p_ph[1]) + 0.04 * math.sin(2 * th + p_ph[2])
                r_p = min(rad * 1.56, puddle_r_base * lobe) * rf
                z_p = zf + 0.0018 * (0.5 + 0.5 * math.sin(3 * th + p_ph[3])) * (1.0 - rf * 0.5)
                pts_r.append(Vector((cx + r_p * math.cos(th), cy + r_p * math.sin(th), z_p)))
                m_r.append((0.0, 0.08, 0.12, 1.0))
            p_rings.append(pts_r)
            p_v.append(0.76 + 0.03 * pi)
            p_m.append(m_r)
        add_loft(bm, uv_layer, mask_layer, p_rings, p_v, p_m, u0, u1, cap_bot=True, cap_top=True)

        # --- CHAMFERED WEATHERED BRASS CUP HOLDER (smooth rounded rim, 32 segs!) ---
        cup_r_in = rad * 1.56
        cup_r_out = rad * 1.76
        cup_h = 0.022
        c_profile = [
            (cup_r_out * 0.96, 0.000, 0.35),
            (cup_r_out, 0.002, 0.25),
            (cup_r_out, cup_h - 0.002, 0.10),
            (cup_r_out - 0.0015, cup_h, 0.00),
            (cup_r_in + 0.0015, cup_h, 0.00),
            (cup_r_in, cup_h - 0.002, 0.20),
            (cup_r_in, 0.003, 0.45),
        ]
        c_rings, c_v, c_m = [], [], []
        for c_i, (cr, cz, pat) in enumerate(c_profile):
            pts_r = [Vector((cx + cr * math.cos(th), cy + cr * math.sin(th), cz)) for th in thetas]
            c_rings.append(pts_r)
            c_v.append(0.89 + 0.015 * c_i)
            c_m.append([(1.0, 0.0, pat, 1.0)] * n_seg)
        add_loft(bm, uv_layer, mask_layer, c_rings, c_v, c_m, u0, u1, cap_bot=True, cap_top=False)

        # --- BENT DARK CHARRED WICK ---
        wick_h = 0.012 if lit else 0.0085
        w_seg = 12 if high else 8
        w_rings, w_v, w_m = [], [], []
        for wi, wf in enumerate((0.0, 0.35, 0.72, 1.0)):
            wz = pool_z - 0.001 + wf * wick_h
            # Gentle realistic wick curl to one side
            bx = cx + (wf ** 1.8) * 0.0026 * math.cos(ph1)
            by = cy + (wf ** 1.8) * 0.0026 * math.sin(ph1)
            wr = 0.00095 * (1.0 - 0.25 * wf)
            pts_r = [Vector((bx + wr * math.cos(k * math.tau / w_seg), by + wr * math.sin(k * math.tau / w_seg), wz)) for k in range(w_seg)]
            w_rings.append(pts_r)
            w_v.append(0.71 + 0.012 * wi)
            w_m.append([(0.72, 1.0 if (lit and wf > 0.7) else 0.0, 0.85, 1.0)] * w_seg)
        add_loft(bm, uv_layer, mask_layer, w_rings, w_v, w_m, u0, u0 + 0.04, cap_bot=False, cap_top=True)

        if lit:
            flame_positions.append((cx + 0.0015 * math.cos(ph1), cy + 0.0015 * math.sin(ph1), pool_z + wick_h + 0.002))

    bm.normal_update()
    mesh = bpy.data.meshes.new("KerzenSatz" + ("_High" if high else "_Low"))
    bm.to_mesh(mesh)
    bm.free()
    return mesh, flame_positions


def build_flames(flame_positions):
    """Smooth teardrop candle flames with UV.y gradient (0=transparent blue base -> 0.35=orange -> 0.75=bright core -> 1=soft tip)."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    n_seg = 18
    for fx, fy, fz in flame_positions:
        rings = []
        # Smooth teardrop profile (no horizontal bands, soft pointed apex)
        prof = [
            (0.00, 0.0012),
            (0.14, 0.0038),
            (0.32, 0.0046),
            (0.55, 0.0036),
            (0.78, 0.0018),
            (0.94, 0.0006),
            (1.00, 0.0001),
        ]
        fh = 0.025
        for vf, fr in prof:
            r_v = [bm.verts.new((fx + fr * math.cos(k * math.tau / n_seg), fy + fr * math.sin(k * math.tau / n_seg), fz - 0.003 + vf * fh)) for k in range(n_seg)]
            rings.append((vf, r_v))
        for i in range(len(rings) - 1):
            v0, r0 = rings[i]
            v1, r1 = rings[i + 1]
            for k in range(n_seg):
                kn = (k + 1) % n_seg
                f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
                f.smooth = True
                for lp, uvp in zip(f.loops, ((k / n_seg, v0), ((k + 1) / n_seg, v0), ((k + 1) / n_seg, v1), (k / n_seg, v1))):
                    lp[uv_layer].uv = uvp
    bm.normal_update()
    mesh = bpy.data.meshes.new("KerzenFlammen")
    bm.to_mesh(mesh)
    return mesh


# ---------------------------------------------------------------------------
# 3. Organic Stamped Red Wax Seals + Chamfered Hex Bolts + Solid Curled Fibrous Notes + Stencil Plate
# ---------------------------------------------------------------------------

def build_wax_seals_and_bolts(high):
    """Build 2 real embossed red wax seals + 2 round dome tacks + 3 chamfered hex bolts with washers!

    Placed cleanly on the right-hand sample panel (Y near 0, facing -Y!).
    SurfMask encoding:
      R: 0.00 = red sealing wax, 0.50 = dark oiled iron/steel bolts & washers, 1.00 = brass dome tack
      G: Raised emboss / chamfer highlight (0..1)
      B: Recess crevice darkening (0..1)
    """
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    mask_layer = bm.loops.layers.color.new("SurfMask")

    # 1. TWO ORGANIC EMBOSSED RED WAX SEALS seated proudly in front of the curled paper (cy = -0.0062 -> ZERO paper poke-through!)
    seal_specs = [
        (0.116, -0.0062, 0.144, 0.0125, 71, 0.68),  # on left kraft note
        (0.236, -0.0054, 0.136, 0.0118, 83, 0.83),  # on right rag note
    ]
    n_ang = 48 if high else 28
    n_rad = 14 if high else 8
    for cx, cy, cz, r_nom, seed, u0 in seal_specs:
        rng = np.random.default_rng(seed)
        ph = rng.uniform(0, math.tau, 5)
        u1 = u0 + 0.13
        # Build concentric smooth rings from wavy outer squeezed-out wax rim into recessed stamped face + raised First Engine emblem!
        rings_p, rings_v, rings_m = [], [], []
        for ri in range(n_rad):
            # frac goes from 1.0 (outer base on paper) -> 0.86 (thick squeezed bead) -> 0.68 (inner recessed well) -> 0.04 (center emblem)
            t = ri / (n_rad - 1)
            pts_r, m_r = [], []
            for k in range(n_ang):
                th = k * math.tau / n_ang
                # Irregular organic squeezed-out outer wax blob contour!
                wavy = 1.0 + 0.10 * math.sin(2 * th + ph[0]) + 0.07 * math.cos(3 * th + ph[1]) + 0.05 * math.sin(5 * th + ph[2])
                # Outer rim is wavy; inner stamped die impression (r < 0.72) is strictly circular!
                rf = 1.0 - t * 0.94
                r_loc = r_nom * rf * (1.0 + (wavy - 1.0) * smoothstep(0.68, 0.95, rf))
                # Height profile (outward toward -Y):
                #   Outer bead peaks at rf ~ 0.84 (thick 2.6 mm rolled wax rim!)
                #   Stamped inner flat field sits recessed at 1.45 mm
                #   Raised embossed inner ring at rf ~ 0.56 + raised Cult First Engine seam/cog motif in center!
                bead = 0.0030 * math.exp(-(((rf - 0.83) / 0.14) ** 2))
                base_h = 0.0018 * smoothstep(1.0, 0.88, rf)
                inner_ring = 0.00085 * math.exp(-(((rf - 0.56) / 0.06) ** 2))
                lx, lz = r_loc * math.cos(th), r_loc * math.sin(th)
                emb = 0.0
                if rf < 0.46:
                    d_seam = abs(lx * 0.92 + lz * 0.38)
                    emb = max(emb, 0.00085 * (1.0 - smoothstep(0.0004, 0.0014, d_seam)))
                    for sb in (-0.0026, 0.0, 0.0026):
                        d_bar = abs(-lx * 0.38 + lz * 0.92 - sb)
                        if d_seam < 0.0032:
                            emb = max(emb, 0.00075 * (1.0 - smoothstep(0.0003, 0.0011, d_bar)))
                h_y = max(0.0, base_h + bead + inner_ring + emb)
                if ri == 0:
                    h_y = 0.0
                pts_r.append(Vector((cx + lx, cy - h_y, cz + lz)))
                crev = 0.75 * math.exp(-(((rf - 0.68) / 0.06) ** 2))
                hi_e = min(1.0, (bead / 0.0027) * 0.5 + (inner_ring + emb) / 0.0006)
                m_r.append((0.0, hi_e, crev, 1.0))
            rings_p.append(pts_r)
            rings_v.append(0.02 + 0.30 * t)
            rings_m.append(m_r)
        add_loft(bm, uv_layer, mask_layer, rings_p, rings_v, rings_m, u0, u1, cap_bot=False, cap_top=True)

    # 2. TWO ROUND TURNED IRON/BRASS DOME-HEAD TACKS PINNING THE NOTES
    tack_specs = [
        (0.110, -0.0038, 0.256, 0.0052, 0.68),
        (0.234, -0.0028, 0.244, 0.0050, 0.83),
    ]
    n_t = 32 if high else 20
    for cx, cy, cz, tr, u0 in tack_specs:
        rings_p, rings_v, rings_m = [], [], []
        for ti, (rf, hy) in enumerate(((1.00, 0.0), (1.00, 0.0012), (0.90, 0.0026), (0.65, 0.0038), (0.30, 0.0044))):
            pts_r = [Vector((cx + tr * rf * math.cos(k * math.tau / n_t), cy - hy, cz + tr * rf * math.sin(k * math.tau / n_t))) for k in range(n_t)]
            rings_p.append(pts_r)
            rings_v.append(0.36 + 0.03 * ti)
            rings_m.append([(1.0, 0.4 + 0.4 * (1.0 - rf), 0.2 * rf, 1.0)] * n_t)
        add_loft(bm, uv_layer, mask_layer, rings_p, rings_v, rings_m, u0, u0 + 0.12, cap_bot=False, cap_top=True)

    # 3. THREE CHAMFERED HEAVY HEX BOLTS WITH ROUND 24-SEG WASHERS ON RIGHT STEEL FLANGE (cleanly framed!)
    bolt_z = (0.245, 0.175, 0.105)
    n_b = 36 if high else 24
    for bi, bz in enumerate(bolt_z):
        bx, by = 0.304, -0.001
        rot_b = bi * 0.42 + 0.15
        # Round chamfered steel washer (Ø 22 mm, 2.2 mm thick)
        w_rings, w_v, w_m = [], [], []
        for wi, (wr, wy) in enumerate(((0.0112, 0.0), (0.0112, 0.0018), (0.0104, 0.0024), (0.0068, 0.0024))):
            pts_r = [Vector((bx + wr * math.cos(k * math.tau / n_b), by - wy, bz + wr * math.sin(k * math.tau / n_b))) for k in range(n_b)]
            w_rings.append(pts_r)
            w_v.append(0.55 + 0.025 * wi)
            w_m.append([(0.50, 0.55 if wi == 2 else 0.15, 0.35 if wi == 0 else 0.0, 1.0)] * n_b)
        add_loft(bm, uv_layer, mask_layer, w_rings, w_v, w_m, 0.68, 0.82, cap_bot=False, cap_top=False)

        # True chamfered hex bolt head (14 mm across flats, crowned top chamfer!)
        b_rings, b_v, b_m = [], [], []
        r_flat = 0.0072
        for hi, (sc, hy, is_round_top) in enumerate(((1.00, 0.0022, False), (1.00, 0.0076, False), (0.94, 0.0092, True), (0.55, 0.0097, True))):
            pts_r, m_r = [], []
            for k in range(n_b):
                th = k * math.tau / n_b + rot_b
                a6 = ((th + math.pi / 6.0) % (math.pi / 3.0)) - math.pi / 6.0
                r_hex = (r_flat / math.cos(a6)) * sc
                r_loc = min(r_hex, r_flat * 1.03 * sc) if is_round_top else r_hex
                cor = smoothstep(math.radians(18.0), math.radians(30.0), abs(a6))
                pts_r.append(Vector((bx + r_loc * math.cos(th), by - hy, bz + r_loc * math.sin(th))))
                m_r.append((0.50, 0.85 if hi == 2 else 0.35 * cor, 0.25 if hi == 0 else 0.0, 1.0))
            b_rings.append(pts_r)
            b_v.append(0.68 + 0.05 * hi)
            b_m.append(m_r)
        add_loft(bm, uv_layer, mask_layer, b_rings, b_v, b_m, 0.83, 0.97, cap_bot=False, cap_top=True)

    bm.normal_update()
    mesh = bpy.data.meshes.new("SiegelUndBolzen" + ("_High" if high else "_Low"))
    bm.to_mesh(mesh)
    bm.free()
    return mesh


def build_curled_notes_and_stencil_plate():
    """Two solid 0.45 mm thick curled/creased fibrous paper notes + weathered steel PR 04 stencil fascia."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")

    def add_paper_sheet(cx, cy, cz, w, h, tilt_deg, uv_box, curl_corner=True):
        nx, nz = 12, 14
        ca, sa = math.cos(math.radians(tilt_deg)), math.sin(math.radians(tilt_deg))
        u0, v0, u1, v1 = uv_box
        grid = []
        for iz in range(nz + 1):
            row = []
            fz = iz / nz  # 0 bottom -> 1 top
            for ix in range(nx + 1):
                fx = ix / nx  # 0 left -> 1 right
                lx = (fx - 0.5) * w
                lz = (fz - 0.5) * h
                # Natural paper wave & dog-ear corner curl at bottom-right!
                wave = 0.0014 * math.sin(fx * math.pi) * math.sin(fz * math.pi * 1.4)
                curl = 0.0
                if curl_corner:
                    d_cor = math.hypot(1.0 - fx, fz)
                    if d_cor < 0.32:
                        curl = ((0.32 - d_cor) / 0.32) ** 2.2 * 0.0075
                # Bottom edge hangs gently forward from top pin!
                hang = (1.0 - fz) ** 1.6 * 0.0022
                px = cx + lx * ca - lz * sa
                pz = cz + lx * sa + lz * ca
                py = cy - (wave + curl + hang)
                row.append((bm.verts.new((px, py, pz)), u0 + fx * (u1 - u0), v0 + fz * (v1 - v0)))
            grid.append(row)
        for iz in range(nz):
            for ix in range(nx):
                p00, u00, v00 = grid[iz][ix]
                p10, u10, v10 = grid[iz][ix + 1]
                p11, u11, v11 = grid[iz + 1][ix + 1]
                p01, u01, v01 = grid[iz + 1][ix]
                f = bm.faces.new((p00, p10, p11, p01))
                f.smooth = True
                for lp, uv_p in zip(f.loops, ((u00, v00), (u10, v10), (u11, v11), (u01, v01))):
                    lp[uv_layer].uv = uv_p

    # Note 1 (kraft, slightly tilted & curled bottom-right corner) -> UV top-left [0.02..0.48, 0.52..0.98]
    add_paper_sheet(0.116, -0.0022, 0.196, 0.108, 0.148, 5.5, (0.02, 0.52, 0.48, 0.98), curl_corner=True)
    # Note 2 (pale cotton slip, slightly overlapping behind/right) -> UV top-right [0.52..0.98, 0.52..0.98]
    add_paper_sheet(0.238, -0.0014, 0.188, 0.096, 0.136, -3.8, (0.52, 0.52, 0.98, 0.98), curl_corner=False)

    # Give paper notes real physical thickness (0.45 mm) with crisp FLAT-shaded rim edges (NO dark normal bend!)
    bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=0.00045)
    bmesh.ops.split_edges(bm, edges=[e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > 0.6])
    for f in bm.faces:
        if len(f.loops) >= 3:
            p0, p1, p2 = f.loops[0][uv_layer].uv, f.loops[1][uv_layer].uv, f.loops[2][uv_layer].uv
            area = abs((p1.x - p0.x) * (p2.y - p0.y) - (p2.x - p0.x) * (p1.y - p0.y)) * 0.5
            if area < 1e-9:
                f.smooth = False
                u_base = min(0.97, max(0.02, p0.x))
                v_base = min(0.97, max(0.52, p0.y))
                offs = ((0.0, 0.0), (0.003, 0.0), (0.003, 0.003), (0.0, 0.003))
                for li, lp in enumerate(f.loops):
                    ox, oy = offs[li % 4]
                    lp[uv_layer].uv = (u_base + ox, v_base + oy)

    # Military Stencil Steel Plate "PR 04" sitting right below the notes (X in [0.05, 0.34], Z in [0.015, 0.110])!
    p00 = bm.verts.new((0.052, -0.001, 0.016))
    p10 = bm.verts.new((0.336, -0.001, 0.016))
    p11 = bm.verts.new((0.336, -0.001, 0.108))
    p01 = bm.verts.new((0.052, -0.001, 0.108))
    fp = bm.faces.new((p00, p10, p11, p01))
    fp.smooth = False
    for lp, uv_p in zip(fp.loops, ((0.02, 0.02), (0.98, 0.02), (0.98, 0.48), (0.02, 0.48))):
        lp[uv_layer].uv = uv_p

    bm.normal_update()
    mesh = bpy.data.meshes.new("ZettelUndSchablone")
    bm.to_mesh(mesh)
    bm.free()
    return mesh


# ---------------------------------------------------------------------------
# 4. Materials (Smooth Translucent Beeswax, Glossy Melt Pool, Waxy Red Seal, Steel)
# ---------------------------------------------------------------------------

def make_candle_wax_material(mode="Farbe"):
    """True smooth translucent beeswax + glossy melt pool + darkened brass cups (ZERO sandstone noise!)."""
    mat = bpy.data.materials.new("KerzenMat_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")

    if mode == "Draht":
        wire = nt.nodes.new("ShaderNodeWireframe")
        wire.use_pixel_size = True
        wire.inputs[0].default_value = 0.78
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.inputs[1].default_value = (0.44, 0.52, 0.58, 1.0)
        mix.inputs[2].default_value = (0.008, 0.014, 0.018, 1.0)
        nt.links.new(wire.outputs[0], mix.inputs[0])
        nt.links.new(mix.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.85
        return mat

    if mode in ("Grau", "GrauRoh"):
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.52
        return mat

    tcoord = nt.nodes.new("ShaderNodeTexCoord")
    vmsk = nt.nodes.new("ShaderNodeVertexColor")
    vmsk.layer_name = "SurfMask"
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(vmsk.outputs["Color"], sep.inputs["Color"])

    # Very subtle waxy mottling (NOT coarse sandstone!)
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 42.0
    noise.inputs["Detail"].default_value = 3.0
    nt.links.new(tcoord.outputs["Object"], noise.inputs["Vector"])

    # Warm natural tallow/beeswax cream (0.64, 0.54, 0.36 linear) -> glowing warm amber near top rim!
    wax_base = nt.nodes.new("ShaderNodeValToRGB")
    wax_base.color_ramp.elements[0].position = 0.25
    wax_base.color_ramp.elements[0].color = (0.58, 0.48, 0.32, 1.0)
    wax_base.color_ramp.elements[1].position = 0.78
    wax_base.color_ramp.elements[1].color = (0.72, 0.61, 0.42, 1.0)
    nt.links.new(noise.outputs["Fac"], wax_base.inputs["Fac"])

    # Liquid melt pool: slightly deeper warm golden amber
    pool_col = (0.52, 0.34, 0.14, 1.0)
    # Charred wick: near-black carbon
    wick_col = (0.025, 0.020, 0.018, 1.0)
    # Weathered military brass cup: warm antique bronze-brass darkened in crevices
    brass_base = nt.nodes.new("ShaderNodeMix")
    brass_base.data_type = "RGBA"
    nt.links.new(sep.outputs["Blue"], brass_base.inputs["Factor"])
    brass_base.inputs["A"].default_value = (0.48, 0.33, 0.12, 1.0)
    brass_base.inputs["B"].default_value = (0.14, 0.095, 0.040, 1.0)

    # BYTE_COLOR sRGB->Linear: 0.0=wax, 0.45->0.17 (pool), 0.72->0.48 (wick), 1.0=brass
    is_pool = nt.nodes.new("ShaderNodeMapRange")
    is_pool.inputs["From Min"].default_value = 0.06
    is_pool.inputs["From Max"].default_value = 0.16
    nt.links.new(sep.outputs["Red"], is_pool.inputs["Value"])

    is_wick = nt.nodes.new("ShaderNodeMapRange")
    is_wick.inputs["From Min"].default_value = 0.30
    is_wick.inputs["From Max"].default_value = 0.44
    nt.links.new(sep.outputs["Red"], is_wick.inputs["Value"])

    is_brass = nt.nodes.new("ShaderNodeMapRange")
    is_brass.inputs["From Min"].default_value = 0.72
    is_brass.inputs["From Max"].default_value = 0.90
    nt.links.new(sep.outputs["Red"], is_brass.inputs["Value"])

    c1 = nt.nodes.new("ShaderNodeMix")
    c1.data_type = "RGBA"
    nt.links.new(is_pool.outputs["Result"], c1.inputs["Factor"])
    nt.links.new(wax_base.outputs["Color"], c1.inputs["A"])
    c1.inputs["B"].default_value = pool_col

    c2 = nt.nodes.new("ShaderNodeMix")
    c2.data_type = "RGBA"
    nt.links.new(is_wick.outputs["Result"], c2.inputs["Factor"])
    nt.links.new(c1.outputs["Result"], c2.inputs["A"])
    c2.inputs["B"].default_value = wick_col

    c3 = nt.nodes.new("ShaderNodeMix")
    c3.data_type = "RGBA"
    nt.links.new(is_brass.outputs["Result"], c3.inputs["Factor"])
    nt.links.new(c2.outputs["Result"], c3.inputs["A"])
    nt.links.new(brass_base.outputs["Result"], c3.inputs["B"])

    if mode == "Albedo":
        nt.nodes.clear()
        out_n = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        # Rebuild simple unlit vertex-color albedo cleanly
        vc2 = nt.nodes.new("ShaderNodeVertexColor")
        vc2.layer_name = "SurfMask"
        s2 = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(vc2.outputs["Color"], s2.inputs["Color"])
        r_al = nt.nodes.new("ShaderNodeValToRGB")
        r_al.color_ramp.elements[0].position = 0.0
        r_al.color_ramp.elements[0].color = (0.64, 0.54, 0.36, 1.0)
        e1 = r_al.color_ramp.elements.new(0.18)
        e1.color = (0.50, 0.34, 0.16, 1.0)
        e2 = r_al.color_ramp.elements.new(0.48)
        e2.color = (0.04, 0.035, 0.03, 1.0)
        r_al.color_ramp.elements[-1].position = 0.90
        r_al.color_ramp.elements[-1].color = (0.40, 0.28, 0.10, 1.0)
        nt.links.new(s2.outputs["Red"], r_al.inputs["Fac"])
        nt.links.new(r_al.outputs["Color"], emit.inputs["Color"])
        nt.links.new(emit.outputs["Emission"], out_n.inputs["Surface"])
        return mat

    nt.links.new(c3.outputs["Result"], bsdf.inputs["Base Color"])
    nt.links.new(is_brass.outputs["Result"], bsdf.inputs["Metallic"])

    # Smooth waxy roughness: 0.28 on solid beeswax, 0.07 glossy on liquid melt pool, 0.92 on charred wick, 0.38 on brass!
    r1 = nt.nodes.new("ShaderNodeMix")
    r1.data_type = "FLOAT"
    nt.links.new(is_pool.outputs["Result"], r1.inputs["Factor"])
    r1.inputs["A"].default_value = 0.29
    r1.inputs["B"].default_value = 0.07

    r2 = nt.nodes.new("ShaderNodeMix")
    r2.data_type = "FLOAT"
    nt.links.new(is_wick.outputs["Result"], r2.inputs["Factor"])
    nt.links.new(r1.outputs["Result"], r2.inputs["A"])
    r2.inputs["B"].default_value = 0.92

    r3 = nt.nodes.new("ShaderNodeMix")
    r3.data_type = "FLOAT"
    nt.links.new(is_brass.outputs["Result"], r3.inputs["Factor"])
    nt.links.new(r2.outputs["Result"], r3.inputs["A"])
    r3.inputs["B"].default_value = 0.38
    nt.links.new(r3.outputs["Result"], bsdf.inputs["Roughness"])

    # REAL SUBSURFACE SCATTERING on wax (0 on wick & brass!) -> upper candle rim glows warm translucent amber!
    inv_wb = nt.nodes.new("ShaderNodeMath")
    inv_wb.operation = "SUBTRACT"
    inv_wb.inputs[0].default_value = 1.0
    nt.links.new(is_wick.outputs["Result"], inv_wb.inputs[1])

    sss_w = nt.nodes.new("ShaderNodeMath")
    sss_w.operation = "MULTIPLY"
    sss_w.inputs[1].default_value = 0.85
    nt.links.new(inv_wb.outputs["Value"], sss_w.inputs[0])
    nt.links.new(sss_w.outputs["Value"], bsdf.inputs["Subsurface Weight"])
    bsdf.inputs["Subsurface Scale"].default_value = 0.014
    bsdf.inputs["Subsurface Radius"].default_value = (1.0, 0.48, 0.16)
    bsdf.inputs["Coat Weight"].default_value = 0.25
    bsdf.inputs["Coat Roughness"].default_value = 0.18

    # Subtle internal warm transmission glow at top translucent lip of lit candles (NEVER blows out to white!)
    em_str = nt.nodes.new("ShaderNodeMath")
    em_str.operation = "MULTIPLY"
    em_str.inputs[1].default_value = 0.14
    nt.links.new(sep.outputs["Green"], em_str.inputs[0])
    em_only_wax = nt.nodes.new("ShaderNodeMath")
    em_only_wax.operation = "MULTIPLY"
    nt.links.new(em_str.outputs["Value"], em_only_wax.inputs[0])
    nt.links.new(inv_wb.outputs["Value"], em_only_wax.inputs[1])
    bsdf.inputs["Emission Color"].default_value = (1.0, 0.42, 0.08, 1.0)
    nt.links.new(em_only_wax.outputs["Value"], bsdf.inputs["Emission Strength"])
    return mat


def make_flame_material(mode="Farbe"):
    mat = bpy.data.materials.new("FlameMat_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    if mode in ("Grau", "GrauRoh", "Draht", "Albedo"):
        transp = nt.nodes.new("ShaderNodeBsdfTransparent")
        nt.links.new(transp.outputs["BSDF"], out.inputs["Surface"])
        return mat

    uv = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(uv.outputs["UV"], sep.inputs["Vector"])

    # Smooth continuous flame spectrum: transparent blue base -> rich orange -> bright yellow-white heart -> warm tip!
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = "B_SPLINE"
    ramp.color_ramp.elements[0].position = 0.06
    ramp.color_ramp.elements[0].color = (0.08, 0.28, 0.96, 1.0)
    e1 = ramp.color_ramp.elements.new(0.24)
    e1.color = (1.0, 0.36, 0.04, 1.0)
    e2 = ramp.color_ramp.elements.new(0.56)
    e2.color = (1.0, 0.85, 0.40, 1.0)
    ramp.color_ramp.elements[-1].position = 0.94
    ramp.color_ramp.elements[-1].color = (1.0, 0.48, 0.08, 1.0)
    nt.links.new(sep.outputs["Y"], ramp.inputs["Fac"])

    emit = nt.nodes.new("ShaderNodeEmission")
    emit.inputs["Strength"].default_value = 4.5
    nt.links.new(ramp.outputs["Color"], emit.inputs["Color"])

    # Soft transparent feather at base & top tip + grazing Fresnel fade!
    lw = nt.nodes.new("ShaderNodeLayerWeight")
    lw.inputs["Blend"].default_value = 0.45
    inv_f = nt.nodes.new("ShaderNodeMath")
    inv_f.operation = "SUBTRACT"
    inv_f.inputs[0].default_value = 1.0
    nt.links.new(lw.outputs["Facing"], inv_f.inputs[1])

    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(inv_f.outputs["Value"], mix.inputs["Fac"])
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(emit.outputs["Emission"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat


def make_seal_bolt_material(mode="Farbe"):
    mat = bpy.data.materials.new("SiegelBolzenMat_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")

    if mode == "Draht":
        wire = nt.nodes.new("ShaderNodeWireframe")
        wire.use_pixel_size = True
        wire.inputs[0].default_value = 0.78
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.inputs[1].default_value = (0.44, 0.52, 0.58, 1.0)
        mix.inputs[2].default_value = (0.008, 0.014, 0.018, 1.0)
        nt.links.new(wire.outputs[0], mix.inputs[0])
        nt.links.new(mix.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.85
        return mat

    if mode in ("Grau", "GrauRoh"):
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.55
        return mat

    vmsk = nt.nodes.new("ShaderNodeVertexColor")
    vmsk.layer_name = "SurfMask"
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(vmsk.outputs["Color"], sep.inputs["Color"])

    # Sealing wax: rich vermilion-oxblood red with darker recessed ring crevices!
    wax_col = nt.nodes.new("ShaderNodeMix")
    wax_col.data_type = "RGBA"
    nt.links.new(sep.outputs["Blue"], wax_col.inputs["Factor"])
    wax_col.inputs["A"].default_value = (0.30, 0.028, 0.018, 1.0)
    wax_col.inputs["B"].default_value = (0.11, 0.010, 0.007, 1.0)

    # Worn oiled steel bolts with bright chamfer wear (G)!
    bolt_col = nt.nodes.new("ShaderNodeMix")
    bolt_col.data_type = "RGBA"
    nt.links.new(sep.outputs["Green"], bolt_col.inputs["Factor"])
    bolt_col.inputs["A"].default_value = (0.14, 0.136, 0.128, 1.0)
    bolt_col.inputs["B"].default_value = (0.46, 0.445, 0.418, 1.0)

    # Turned weathered brass dome tacks
    tack_col = (0.42, 0.31, 0.13, 1.0)

    is_bolt = nt.nodes.new("ShaderNodeMapRange")
    is_bolt.inputs["From Min"].default_value = 0.10
    is_bolt.inputs["From Max"].default_value = 0.25
    nt.links.new(sep.outputs["Red"], is_bolt.inputs["Value"])

    is_tack = nt.nodes.new("ShaderNodeMapRange")
    is_tack.inputs["From Min"].default_value = 0.65
    is_tack.inputs["From Max"].default_value = 0.90
    nt.links.new(sep.outputs["Red"], is_tack.inputs["Value"])

    c1 = nt.nodes.new("ShaderNodeMix")
    c1.data_type = "RGBA"
    nt.links.new(is_bolt.outputs["Result"], c1.inputs["Factor"])
    nt.links.new(wax_col.outputs["Result"], c1.inputs["A"])
    nt.links.new(bolt_col.outputs["Result"], c1.inputs["B"])

    c2 = nt.nodes.new("ShaderNodeMix")
    c2.data_type = "RGBA"
    nt.links.new(is_tack.outputs["Result"], c2.inputs["Factor"])
    nt.links.new(c1.outputs["Result"], c2.inputs["A"])
    c2.inputs["B"].default_value = tack_col

    if mode == "Albedo":
        nt.nodes.clear()
        out_n = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        vc2 = nt.nodes.new("ShaderNodeVertexColor")
        vc2.layer_name = "SurfMask"
        s2 = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(vc2.outputs["Color"], s2.inputs["Color"])
        r_al = nt.nodes.new("ShaderNodeValToRGB")
        r_al.color_ramp.elements[0].position = 0.0
        r_al.color_ramp.elements[0].color = (0.28, 0.026, 0.017, 1.0)
        e1 = r_al.color_ramp.elements.new(0.22)
        e1.color = (0.24, 0.23, 0.22, 1.0)
        r_al.color_ramp.elements[-1].position = 0.90
        r_al.color_ramp.elements[-1].color = (0.42, 0.31, 0.13, 1.0)
        nt.links.new(s2.outputs["Red"], r_al.inputs["Fac"])
        nt.links.new(r_al.outputs["Color"], emit.inputs["Color"])
        nt.links.new(emit.outputs["Emission"], out_n.inputs["Surface"])
        return mat

    nt.links.new(c2.outputs["Result"], bsdf.inputs["Base Color"])
    # Wax = dielectric (0.0), bolts & brass tacks = metallic (0.88)!
    m_val = nt.nodes.new("ShaderNodeMath")
    m_val.operation = "MULTIPLY"
    m_val.inputs[1].default_value = 0.88
    nt.links.new(is_bolt.outputs["Result"], m_val.inputs[0])
    nt.links.new(m_val.outputs["Value"], bsdf.inputs["Metallic"])

    r_val = nt.nodes.new("ShaderNodeMix")
    r_val.data_type = "FLOAT"
    nt.links.new(is_bolt.outputs["Result"], r_val.inputs["Factor"])
    r_val.inputs["A"].default_value = 0.30  # waxy satin sheen on red sealing wax
    r_val.inputs["B"].default_value = 0.40  # brushed oiled steel bolts
    nt.links.new(r_val.outputs["Result"], bsdf.inputs["Roughness"])

    inv_b = nt.nodes.new("ShaderNodeMath")
    inv_b.operation = "SUBTRACT"
    inv_b.inputs[0].default_value = 1.0
    nt.links.new(is_bolt.outputs["Result"], inv_b.inputs[1])
    sss = nt.nodes.new("ShaderNodeMath")
    sss.operation = "MULTIPLY"
    sss.inputs[1].default_value = 0.35
    nt.links.new(inv_b.outputs["Value"], sss.inputs[0])
    nt.links.new(sss.outputs["Value"], bsdf.inputs["Subsurface Weight"])
    bsdf.inputs["Subsurface Scale"].default_value = 0.004
    return mat


def make_notes_stencil_material(out_dir, mode="Farbe"):
    mat = bpy.data.materials.new("NotesStencilMat_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")

    if mode == "Draht":
        wire = nt.nodes.new("ShaderNodeWireframe")
        wire.use_pixel_size = True
        wire.inputs[0].default_value = 0.78
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.inputs[1].default_value = (0.44, 0.52, 0.58, 1.0)
        mix.inputs[2].default_value = (0.008, 0.014, 0.018, 1.0)
        nt.links.new(wire.outputs[0], mix.inputs[0])
        nt.links.new(mix.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.85
        return mat

    if mode == "Albedo":
        nt.nodes.clear()
        out_n = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        tex_c = nt.nodes.new("ShaderNodeTexImage")
        tex_c.image = bpy.data.images.load(str(out_dir / "NotesStencil_C.png"), check_existing=True)
        tex_c.image.colorspace_settings.name = "sRGB"
        nt.links.new(tex_c.outputs["Color"], emit.inputs["Color"])
        nt.links.new(emit.outputs["Emission"], out_n.inputs["Surface"])
        return mat

    tex_dx = nt.nodes.new("ShaderNodeTexImage")
    tex_dx.image = bpy.data.images.load(str(out_dir / "NotesStencil_DX.png"), check_existing=True)
    tex_dx.image.colorspace_settings.name = "Non-Color"
    flip_g = nt.nodes.new("ShaderNodeMixRGB")
    flip_g.blend_type = "DIFFERENCE"
    flip_g.inputs[0].default_value = 1.0
    flip_g.inputs[2].default_value = (0.0, 1.0, 0.0, 1.0)
    nt.links.new(tex_dx.outputs["Color"], flip_g.inputs[1])
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(flip_g.outputs[0], nmap.inputs["Color"])

    if mode in ("Grau", "GrauRoh"):
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.85
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
        return mat

    tex_c = nt.nodes.new("ShaderNodeTexImage")
    tex_c.image = bpy.data.images.load(str(out_dir / "NotesStencil_C.png"), check_existing=True)
    tex_c.image.colorspace_settings.name = "sRGB"
    nt.links.new(tex_c.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.84
    bsdf.inputs["Specular IOR Level"].default_value = 0.14
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def build_context_stage():
    """Minimal dark steel shrine tray + stepped steel backing panels (ZERO intersection with candles or notes!)."""
    bm = bmesh.new()
    # Left shelf tray under candles (X in [-0.34, 0.02], Y in [-0.085, 0.045], Z in [-0.016, 0.0])
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(0.36, 0.13, 0.016), verts=bm.verts)
    bmesh.ops.translate(bm, vec=(-0.16, -0.020, -0.008), verts=bm.verts)
    # Left shrine back wall strictly BEHIND candles at Y = +0.055 (front face at +0.045 -> 3.5 cm clear air behind candles!)
    ret1 = bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(0.38, 0.020, 0.36), verts=ret1["verts"])
    bmesh.ops.translate(bm, vec=(-0.16, 0.055, 0.16), verts=ret1["verts"])
    # Right mounting steel panel cleanly behind notes & bolts (front face at Y = +0.001!)
    ret2 = bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(0.34, 0.020, 0.36), verts=ret2["verts"])
    bmesh.ops.translate(bm, vec=(0.195, 0.011, 0.16), verts=ret2["verts"])
    mesh = bpy.data.meshes.new("ContextStage")
    bm.to_mesh(mesh)
    bm.free()
    return mesh


def verify_and_export(export_objs, high_objs, out_dir):
    bpy.ops.object.select_all(action="DESELECT")
    clones = []
    for o in export_objs:
        c = o.copy()
        c.data = o.data.copy()
        bpy.context.scene.collection.objects.link(c)
        clones.append(c)
    for c in clones:
        c.select_set(True)
    bpy.context.view_layer.objects.active = clones[0]
    bpy.ops.object.join()
    merged = bpy.context.view_layer.objects.active
    merged.name = "SM_Werkstatt_Kleinteile_LOD0"

    fbx_path = out_dir / "SM_Werkstatt_Kleinteile_LOD0.fbx"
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
    zero_uv = sum(
        1
        for lt in mesh.loop_triangles
        if abs(
            (uvs[lt.loops[1]].uv.x - uvs[lt.loops[0]].uv.x) * (uvs[lt.loops[2]].uv.y - uvs[lt.loops[0]].uv.y)
            - (uvs[lt.loops[2]].uv.x - uvs[lt.loops[0]].uv.x) * (uvs[lt.loops[1]].uv.y - uvs[lt.loops[0]].uv.y)
        )
        * 0.5
        < 1e-12
    )
    bpy.data.objects.remove(merged, do_unlink=True)

    prev = set(bpy.data.objects.keys())
    bpy.ops.import_scene.fbx(filepath=str(fbx_path))
    reimp = [bpy.data.objects[n] for n in bpy.data.objects.keys() if n not in prev]
    re_tris = count_tris(reimp)
    for o in reimp:
        bpy.data.objects.remove(o, do_unlink=True)

    stats = {
        "high_triangles": int(high_tris),
        "low_triangles": int(low_tris),
        "reimported_triangles": int(re_tris),
        "zero_uv_triangles": int(zero_uv),
        "fbx_bytes": fbx_path.stat().st_size,
        "textures": {p.name: p.stat().st_size for p in sorted(out_dir.glob("*.png"))},
    }
    (out_dir / "kleinteile_probe.json").write_text(json.dumps(stats, indent=2))
    print("VERIFY:", json.dumps(stats, indent=2), flush=True)
    assert re_tris == low_tris
    assert zero_uv == 0
    return stats


def build_and_render_all(root, quick=False):
    out_dir, high_dir, bilder_dir, scans_dir = root / "spiel", root / "hoch", root / "bilder", root / "scans"
    for d in (out_dir, high_dir, bilder_dir):
        d.mkdir(parents=True, exist_ok=True)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    make_notes_and_stencil_textures(out_dir)

    m_c_lo, flames = build_candles_and_holders(False)
    m_c_hi, _ = build_candles_and_holders(True)
    m_fl = build_flames(flames)
    m_s_lo = build_wax_seals_and_bolts(False)
    m_s_hi = build_wax_seals_and_bolts(True)
    m_ns = build_curled_notes_and_stencil_plate()
    m_stage = build_context_stage()

    o_c_lo = bpy.data.objects.new("Kerzen_Low", m_c_lo)
    o_c_hi = bpy.data.objects.new("Kerzen_High", m_c_hi)
    o_fl = bpy.data.objects.new("Flammen", m_fl)
    o_s_lo = bpy.data.objects.new("Siegel_Low", m_s_lo)
    o_s_hi = bpy.data.objects.new("Siegel_High", m_s_hi)
    o_ns = bpy.data.objects.new("NotesStencil", m_ns)
    o_st = bpy.data.objects.new("ContextStage", m_stage)
    for o in (o_c_lo, o_c_hi, o_fl, o_s_lo, o_s_hi, o_ns, o_st):
        bpy.context.scene.collection.objects.link(o)

    verify_and_export([o_c_lo, o_fl, o_s_lo, o_ns], [o_c_hi, o_fl, o_s_hi, o_ns], out_dir)

    scene = bpy.context.scene
    setup_shared_world_lighting(scene, scans_dir)

    # Calibrated warm candle point lights (0.18 W -> warm realistic glow without white clipping!)
    candle_lights = []
    for fi, (fx, fy, fz) in enumerate(flames):
        ld = bpy.data.lights.new(f"CandleLight_{fi}", "POINT")
        ld.energy = 0.18
        ld.shadow_soft_size = 0.014
        ld.color = (1.0, 0.56, 0.18)
        lo = bpy.data.objects.new(f"CandleLight_{fi}", ld)
        lo.location = (fx, fy, fz + 0.012)
        scene.collection.objects.link(lo)
        candle_lights.append(lo)

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.max_bounces = 6
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = 900 if quick else 1800
    scene.render.resolution_y = scene.render.resolution_x * 9 // 16
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"

    cam_d = bpy.data.cameras.new("ProbeCam")
    cam_o = bpy.data.objects.new("ProbeCam", cam_d)
    scene.collection.objects.link(cam_o)
    scene.camera = cam_o

    # Kerzen: elevated 3/4 view looking INTO glossy liquid melt pools, smooth drips & organic wax puddles in brass cups!
    # Siegel: crisp close-up framing BOTH curled fibrous notes, BOTH embossed red wax seals, ALL 3 chamfered bolts & PR 04 stencil!
    # Kombi: complete uncropped ensemble!
    cameras = {
        "Kerzen": ((-0.160, -0.285, 0.215), (-0.152, -0.020, 0.062), 40.0),
        "Siegel": ((0.185, -0.365, 0.150), (0.192, 0.000, 0.145), 38.0),
        "Kombi": ((0.020, -0.720, 0.220), (0.015, 0.000, 0.135), 38.0),
    }

    st_mat_cache = {}
    for mode in ("Grau", "Farbe", "Albedo", "Draht", "Hoch"):
        is_hi = mode == "Hoch"
        for o in (o_c_lo, o_s_lo):
            o.hide_render = is_hi
        for o in (o_c_hi, o_s_hi):
            o.hide_render = not is_hi
        for cl in candle_lights:
            cl.hide_render = (mode != "Farbe")

        c_mat = make_candle_wax_material("GrauRoh" if is_hi else mode)
        s_mat = make_seal_bolt_material("GrauRoh" if is_hi else mode)
        f_mat = make_flame_material("GrauRoh" if is_hi else mode)
        n_mat = make_notes_stencil_material(out_dir, "GrauRoh" if is_hi else mode)

        for o, m in ((o_c_hi if is_hi else o_c_lo, c_mat), (o_s_hi if is_hi else o_s_lo, s_mat), (o_fl, f_mat), (o_ns, n_mat)):
            o.data.materials.clear()
            o.data.materials.append(m)

        st_m = bpy.data.materials.new("Stage_" + mode)
        st_m.use_nodes = True
        st_b = st_m.node_tree.nodes.get("Principled BSDF")
        if mode == "Albedo":
            st_m.node_tree.nodes.clear()
            out_s = st_m.node_tree.nodes.new("ShaderNodeOutputMaterial")
            em_s = st_m.node_tree.nodes.new("ShaderNodeEmission")
            em_s.inputs["Color"].default_value = (0.11, 0.105, 0.098, 1.0)
            st_m.node_tree.links.new(em_s.outputs["Emission"], out_s.inputs["Surface"])
        else:
            st_b.inputs["Base Color"].default_value = (0.10, 0.096, 0.090, 1.0) if mode == "Farbe" else (0.24, 0.24, 0.24, 1.0)
            st_b.inputs["Metallic"].default_value = 0.65 if mode == "Farbe" else 0.0
            st_b.inputs["Roughness"].default_value = 0.62
        o_st.data.materials.clear()
        o_st.data.materials.append(st_m)

        scene.cycles.samples = 4 if mode == "Albedo" else (12 if quick else (18 if mode in ("Draht", "Grau", "Hoch") else 36))
        apply_view_settings(scene, mode)

        vlist = ["Kerzen", "Siegel"] if is_hi else ["Kerzen", "Siegel", "Kombi"]
        for vname in vlist:
            pos, aim, lens = cameras[vname]
            cam_o.location = pos
            cam_o.rotation_euler = (Vector(aim) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
            cam_d.lens = lens
            cam_d.clip_start = 0.005
            out_path = bilder_dir / f"{mode}-{vname}.png"
            scene.render.filepath = str(out_path)
            print(f"Rendering {out_path.name}...", flush=True)
            bpy.ops.render.render(write_still=True)

    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(high_dir / "Kleinteile_Hoch.blend"), compress=True)
    print("Saved Kleinteile_Hoch.blend", flush=True)


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1 :]
    workdir = Path(argv[0])
    quick = "test" in argv[2:]
    build_and_render_all(workdir, quick=quick)
