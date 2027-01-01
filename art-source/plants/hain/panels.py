"""Publish only the visible pixels from the renders."""

from pathlib import Path
import sys, json
from PIL import Image

cache = Path(sys.argv[-1])
root = Path(__file__).resolve().parents[3]
dest = root / "_bmad-output/pflanzen/bilder"
names = json.loads((root / "art-source/export/plants/hain/Rinde.json").read_text())
sheet = Image.new("RGB", (2296, 996), (21, 26, 32))
for j, name in enumerate(names):
    im = Image.open(cache / (name + "-skin.png")).convert("RGB")
    assert im.size == (456, 496)
    sheet.paste(im, (460 * (j % 5), 500 * (j // 5)))
sheet.save(dest / "Hain-Rinde.webp", quality=96)
for name, label in [("eye", "Wald"), ("roof", "Dach")]:
    im = Image.open(cache / (name + ".png")).convert("RGB")
    assert im.size == (1600, 900)
    im.save(dest / ("Hain-" + label + ".webp"), quality=96)
