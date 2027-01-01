# Schneidet Zusatzgegenstände und Fensterrahmen zu. Aufruf: uv run --no-project --with pillow --with numpy --with scipy python teile-bauen.py
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as nd
D = os.path.dirname(os.path.abspath(__file__)); R = D + '/bilder-roh/'; Z = D + '/teile/'
def frei(im, punkte=((0, 0),)):
    w, h = im.size; fest = Image.fromarray(((np.asarray(im).max(2) > 15) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5)); p = Image.new('L', (w + 2, h + 2), 0); p.paste(fest, (1, 1))
    for q in punkte: ImageDraw.floodfill(p, q, 128)
    al = Image.fromarray(((np.asarray(p) != 128) * 255).astype('uint8')).crop((1, 1, w + 1, h + 1)).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.GaussianBlur(0.8)); o = im.convert('RGBA'); o.putalpha(al); return o
im = Image.open(R + 'zusatz.png').convert('RGB'); f = frei(im); al = np.asarray(f.getchannel('A')) > 90; lab, n = nd.label(nd.binary_dilation(al, iterations=9)); c = im.width / 3; teil = {}
for i in range(1, n + 1):
    if (lab == i).sum() < 2500: continue
    y, x = nd.center_of_mass(lab == i); teil.setdefault((int(y // c), int(x // c)), []).append(i)
for k, name in enumerate(['marken', 'marke-naht', 'abzeichen', 'abzeichen-band', 'nachtsicht', 'staubbrille', 'laterne', 'puppe', 'funk']):
    a = np.asarray(f).copy(); a[~np.isin(lab, teil[(k // 3, k % 3)]), 3] = 0; o = Image.fromarray(a); o = o.crop(o.getbbox()); o.thumbnail((240, 240), Image.LANCZOS); o.save(Z + name + '.webp', quality=88, method=6)
r = Image.open(R + 'rahmen.png').convert('RGB'); o = frei(r, ((0, 0), (r.width // 2, r.height // 2))); o = o.crop(o.getbbox()); o = o.resize((700, round(700 * o.height / o.width)), Image.LANCZOS); o.save(Z + 'rahmen.webp', quality=88, method=6); print('rahmen', o.size)
