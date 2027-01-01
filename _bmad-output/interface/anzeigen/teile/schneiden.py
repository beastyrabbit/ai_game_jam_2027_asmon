# Schneidet die vier gemalten Teile aus bogen.png aus und rechnet je eine dunkle Fassung ohne Leuchten.
# Aufruf: uv run --no-project --with pillow --with numpy python schneiden.py <flammenbogen.png>
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
d = os.path.dirname(os.path.abspath(__file__)); src = Image.open(d + '/bogen.png').convert('RGB')
box = dict(zeichen=(46, 2, 588, 572), laterne=(688, 14, 1184, 560), kammer=(160, 584, 472, 1174), turbine=(648, 594, 1212, 1170))
for n, b in box.items():
    im = src.crop(b); w, h = im.size
    bright = np.asarray(im).max(2); solid = Image.fromarray(((bright > 17) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5))
    pad = Image.new('L', (w + 2, h + 2), 0); pad.paste(solid, (1, 1)); ImageDraw.floodfill(pad, (0, 0), 128)
    al = Image.fromarray(((np.asarray(pad) != 128) * 255).astype('uint8')).crop((1, 1, w + 1, h + 1)).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.GaussianBlur(0.9))
    a = np.asarray(im).astype(float); r, g, bl = a[..., 0], a[..., 1], a[..., 2]; yy, xx = np.mgrid[0:h, 0:w]
    warm = (r > 100) & ((r - bl) / np.maximum(r, 1) > 0.55) & (g / np.maximum(r, 1) > 0.26)
    if n == 'zeichen': reg = np.hypot(xx - 270, yy - 285) > 156
    elif n == 'kammer': reg = (xx > 64) & (xx < 250) & (yy > 84) & (yy < 502); warm = reg
    elif n == 'turbine': q = np.hypot(xx - 284, yy - 282); reg = ((q > 198) & (q < 272)) | ((q > 74) & (q < 190))
    else: reg = np.zeros((h, w), bool)
    m = np.asarray(Image.fromarray(((warm & reg) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(1.6))).astype(float)[..., None] / 255
    grey = a.mean(2, keepdims=True); off = a * (1 - m) + (grey * 0.17 + np.array([10, 8, 7])) * m
    for name, arr in (('an', a), ('aus', off)):
        o = Image.fromarray(arr.clip(0, 255).astype('uint8')).convert('RGBA'); o.putalpha(al); o.save(f'{d}/{n}-{name}.webp', quality=88, method=6)
    if n == 'zeichen':  # Hände liegen vor der Flamme
        sel = (np.hypot(xx - 270, yy - 285) < 150) & (yy > 275) & (np.abs(xx - 270) < 92) & (bright > 62)
        k = Image.fromarray((sel * 255).astype('uint8')).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(0.8)); o = im.convert('RGBA'); o.putalpha(k); o.save(f'{d}/zeichen-vorn.webp', quality=88, method=6)
fl = Image.open(sys.argv[1]).convert('RGBA'); a = np.asarray(fl).astype(float); rgb = a[..., :3] * (a[..., 3:] / 255)
Image.fromarray(rgb.clip(0, 255).astype('uint8')).save(d + '/flamme.webp', quality=82, method=6)
