# Verkleinert die Bilder und stellt die Drohne frei. Aufruf: uv run --no-project --with pillow --with numpy python teile-bauen.py
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
D = os.path.dirname(os.path.abspath(__file__)); R, Z = D + '/bilder-roh/', D + '/teile/'
for n, q in (('hobday', 'hobday-2'), ('garrity', 'garrity'), ('lowe', 'lowe-2'), ('ovid-nah', 'ovid-nah-2'), ('weg', 'weg'), ('serum', 'serum')): Image.open(R + q + '.png').convert('RGB').resize((1920, 1080), Image.LANCZOS).save(Z + n + '.jpg', quality=84)
i = Image.open(R + 'drohne.png').convert('RGB'); w, h = i.size; p = Image.new('L', (w + 2, h + 2), 0); p.paste(Image.fromarray(((np.asarray(i).max(2) > 15) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5)), (1, 1)); ImageDraw.floodfill(p, (0, 0), 128)
a = Image.fromarray(((np.asarray(p) != 128) * 255).astype('uint8')).crop((1, 1, w + 1, h + 1)).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.GaussianBlur(0.9)); o = i.convert('RGBA'); o.putalpha(a); o = o.crop(a.point(lambda v: 255 if v > 60 else 0).getbbox()); o.thumbnail((760, 760), Image.LANCZOS); o.save(Z + 'drohne.webp', quality=90, method=6); print(o.size)
b = Image.open(Z + 'weg.jpg').convert('RGBA'); q = o.copy(); q.thumbnail((620, 620)); b.alpha_composite(q, (650, 620)); b.convert('RGB').save('/tmp/dch-ui/flugtest.png')
