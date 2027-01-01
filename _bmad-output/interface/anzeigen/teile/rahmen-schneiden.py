# Schneidet die fünf gemalten Rahmen aus rahmen.png aus. Aufruf: uv run --no-project --with pillow --with numpy python rahmen-schneiden.py
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
d = os.path.dirname(os.path.abspath(__file__)); src = Image.open(d + '/rahmen.png').convert('RGB')
box = dict(feld=(104, 116, 532, 532), ring=(682, 76, 1162, 562), balken=(40, 686, 1214, 822), platte=(54, 978, 764, 1108), schild=(870, 978, 1202, 1108))
for n, b in box.items():
    im = src.crop(b); w, h = im.size
    solid = Image.fromarray(((np.asarray(im).max(2) > 24) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5))
    pad = Image.new('L', (w + 2, h + 2), 0); pad.paste(solid, (1, 1)); ImageDraw.floodfill(pad, (0, 0), 128)
    al = Image.fromarray(((np.asarray(pad) != 128) * 255).astype('uint8')).crop((1, 1, w + 1, h + 1)).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.GaussianBlur(0.8))
    o = im.convert('RGBA'); o.putalpha(al); o.save(f'{d}/rahmen-{n}.webp', quality=88, method=6); print(n, o.size, al.getbbox())
