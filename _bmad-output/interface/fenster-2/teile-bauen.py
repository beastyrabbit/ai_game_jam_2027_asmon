# Schneidet Boxen, Abzeichen und Stoffgrund zu. Aufruf: uv run --no-project --with pillow --with numpy --with scipy python teile-bauen.py
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as nd
D = os.path.dirname(os.path.abspath(__file__)); Z = D + '/teile/'
im = Image.open(D + '/bilder-roh/boxen.png').convert('RGB'); w, h = im.size
fest = Image.fromarray(((np.asarray(im).max(2) > 15) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5)); p = Image.new('L', (w + 2, h + 2), 0); p.paste(fest, (1, 1)); ImageDraw.floodfill(p, (0, 0), 128)
al = Image.fromarray(((np.asarray(p) != 128) * 255).astype('uint8')).crop((1, 1, w + 1, h + 1)).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.GaussianBlur(0.8)); f = im.convert('RGBA'); f.putalpha(al)
for k, name in enumerate(['koffer', 'truhe', 'dose', 'eimer', 'schatulle', 'raute']):
    x, y = (k % 2) * w // 2, (k // 2) * h // 3; o = f.crop((x, y, x + w // 2, y + h // 3)); o = o.crop(o.getchannel('A').point(lambda v: 255 if v > 60 else 0).getbbox()); o.thumbnail((340, 340), Image.LANCZOS); o.save(Z + name + '.webp', quality=88, method=6); print(name, o.size)
t = Image.open(D + '/../ausruestung-2/bilder-roh/kiste.png').convert('RGB').crop((180, 420, 940, 1100)); a = np.asarray(t).astype(float); a *= a.mean((0, 1)) / np.stack([nd.gaussian_filter(a[..., i], 90) for i in range(3)], 2); Image.fromarray((a * 0.5).clip(0, 255).astype('uint8')).resize((560, 501)).save(Z + 'stoff.webp', quality=80, method=6)
