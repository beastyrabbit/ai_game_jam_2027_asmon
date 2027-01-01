# Bereitet die Szenen vor und löscht die drei Fernlichter auf eigenen Ausschnitten. Aufruf: uv run --no-project --with pillow --with numpy --with scipy python teile-bauen.py
import os
import numpy as np
from PIL import Image
from scipy import ndimage as nd
D = os.path.dirname(os.path.abspath(__file__)); R, Z = D + '/bilder-roh/', D + '/teile/'
lade = lambda n: Image.open(R + n + '.png').convert('RGB').resize((1920, 1080), Image.LANCZOS)
lade('unten').save(Z + 'unten.jpg', quality=84); Image.open(D + '/../gespraech-drohne/bilder-roh/ovid-hof-2.png').convert('RGB').resize((1920, 1080), Image.LANCZOS).save(Z + 'ovid.jpg', quality=90); n = lade('nacht'); n.save(Z + 'nacht.jpg', quality=86); a = np.asarray(n).astype(float)
# Name: Mitte, halbe Größe. Median nimmt dünne helle Ringe und den Punkt im Turm heraus, der Schein über der Grube wird zu Nachthimmel
for name, (cx, cy, rx, ry) in dict(ringe=(429, 318, 92, 74), turm=(1489, 226, 30, 30), grube=(1716, 345, 150, 74)).items():
    x0, x1, y0, y1 = cx - rx, min(1920, cx + rx), cy - ry, cy + ry; t = a[y0:y1, x0:x1].copy()
    if name == 'grube': l = t.mean(2, keepdims=True); k = np.clip((t[..., :1] - t[..., 2:]) / 60 + 0.25, 0, 1); k = nd.gaussian_filter(k[..., 0], 5)[..., None]; t = t * (1 - k) + (np.array([20, 30, 52.]) + l * 0.1) * k
    else: t = np.stack([nd.median_filter(a[y0 - 30:y1 + 30, x0 - 30:x1 + 30, c], 27 if name == 'ringe' else 15)[30:-30, 30:-30] for c in range(3)], 2)
    if name == 'ringe': l = t.mean(2, keepdims=True); k = np.clip((t[..., :1] - t[..., 2:] + 26) / 26, 0, 1); t = t * (1 - k) + np.array([22, 34, 62.]) * (0.7 + l / 130) * k
    h, w = t.shape[:2]; yy, xx = np.mgrid[:h, :w]; r = np.hypot((xx - rx) / rx, (yy - ry) / ry); m = np.clip((1 - r) / 0.28, 0, 1) * 255
    Image.fromarray(np.dstack([t.clip(0, 255), m]).astype('uint8'), 'RGBA').save(Z + name + '.webp', quality=90); print(name, x0, y0, w, h)
s = Image.open(D + '/../../concept-art-figuren/3d/a4/vorlage.webp').convert('RGB'); s.crop((0, 0, 289, 289)).resize((240, 240), Image.LANCZOS).save(Z + 'spucker.webp', quality=88)
n = n.copy()
for name, p in dict(ringe=(337, 244), turm=(1459, 196), grube=(1566, 271)).items(): t = Image.open(Z + name + '.webp'); n.paste(t, p, t)
n.crop((200, 120, 1920, 460)).save('/tmp/dch-ui/dunkel.png')
