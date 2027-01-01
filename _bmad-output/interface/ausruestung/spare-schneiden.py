# Stellt Spare aus dem Trupp-Bild frei. Nur Platzhalter, im Spiel steht dort die echte 3D-Figur.
# Aufruf: uv run --no-project --with pillow --with numpy --with scipy python spare-schneiden.py
import os
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage as nd
d = os.path.dirname(os.path.abspath(__file__)); im = Image.open(d + '/../../concept-art-figuren/trupp-06.png').convert('RGB').crop((0, 122, 260, 752))
a = np.asarray(im).astype(float); bg = np.median(a[:60, :60].reshape(-1, 3), 0); hell = a.min(2)
frei = (np.abs(a - bg).max(2) < 20) & (hell > 205); lab, n = nd.label(frei); gr = nd.sum(frei, lab, range(1, n + 1)); weg = np.isin(lab, [i + 1 for i, s in enumerate(gr) if s > 260])
weg[588:] |= (hell[588:] > 120) & (a[588:].max(2) - hell[588:] < 34); fig = nd.binary_opening(~weg, iterations=2); lab, n = nd.label(fig); fig = lab == (np.argmax(nd.sum(fig, lab, range(1, n + 1))) + 1); fig[618:] = False
al = Image.fromarray((fig * 255).astype('uint8')).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(0.8)); o = im.convert('RGBA'); o.putalpha(al); o = o.crop(al.getbbox()); o.save(d + '/spare.webp', quality=90, method=6); print(o.size)
