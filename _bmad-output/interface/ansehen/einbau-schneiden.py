# Schneidet die Einbauteile aus. Aufruf: uv run --no-project --with pillow --with numpy --with scipy python einbau-schneiden.py
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as nd
D = os.path.dirname(os.path.abspath(__file__)); im = Image.open(D + '/bilder-roh/einbau.png').convert('RGB'); w, h = im.size
p = Image.new('L', (w + 2, h + 2), 0); p.paste(Image.fromarray(((np.asarray(im).max(2) > 15) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5)), (1, 1)); ImageDraw.floodfill(p, (0, 0), 128)
al = Image.fromarray(((np.asarray(p) != 128) * 255).astype('uint8')).crop((1, 1, w + 1, h + 1)).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.GaussianBlur(0.8)); f = im.convert('RGBA'); f.putalpha(al); m = np.asarray(al) > 90; lab, n = nd.label(nd.binary_dilation(m, iterations=9)); c = w / 3; teil = {}
for i in range(1, n + 1):
    if (lab == i).sum() < 2500: continue
    y, x = nd.center_of_mass(lab == i); teil.setdefault((int(y // c), int(x // c)), []).append(i)
for k, name in enumerate(['e-linse', 'e-horn', 'e-daempfer', 'e-gitter', 'e-riegel', 'e-kolben', 'e-federn', 'e-sohlen', 'e-glas']):
    a = np.asarray(f).copy(); a[~np.isin(lab, teil[(k // 3, k % 3)]), 3] = 0; o = Image.fromarray(a); o = o.crop(o.getbbox()); o.thumbnail((220, 220), Image.LANCZOS); o.save(f'{D}/teile/{name}.webp', quality=88, method=6)
