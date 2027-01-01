# Seitenansichten der Waffen aus jam/modelle für die Tasche zuschneiden. Aufruf: uv run --no-project --with pillow python waffenbilder.py <Checkout>
import sys, os
from PIL import Image
Z = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'teile')
for nr, n in ((1, 'karabiner'), (2, 'maschinenpistole'), (3, 'scharfschuetze'), (4, 'schrotflinte'), (5, 'patience'), (6, 'pistole')):
    i = Image.open(f'{sys.argv[1]}/_bmad-output/modelle/bilder/waffen-{nr:02d}-1.webp').convert('RGBA'); i = i.crop(i.getchannel('A').point(lambda v: 255 if v > 40 else 0).getbbox()); i.thumbnail((620, 620), Image.LANCZOS); i.save(f'{Z}/{n}.webp', quality=88, method=6); print(n, i.size)
