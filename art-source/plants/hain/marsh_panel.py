"""Combine clean pixels from the two cameras, reference and bark study."""

import sys
from pathlib import Path
from PIL import Image, ImageOps

cache = Path(sys.argv[-1])
dest = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
sheet = Image.new("RGB", (2408, 1358), (26, 19, 21))
for j, (name, label) in enumerate([("eye", "Weg"), ("over", "Ufer")]):
    im = Image.open(cache / (name + ".png")).convert("RGB")
    assert im.size == (1600, 900)
    im.save(dest / ("Sumpf-" + label + ".webp"), quality=96)
    sheet.paste(im.resize((1200, 675), Image.Resampling.LANCZOS), (0, j * 683))
ref = Image.open(cache / "ref.webp").convert("RGB")
sheet.paste(ImageOps.contain(ref, (1200, 675), Image.Resampling.LANCZOS), (1208, 0))
bark = Image.open(dest / "Hain-Rinde.webp").convert("RGB")
for i, x in enumerate([1380, 460]):
    swatch = bark.crop((x, 500, x + 456, 996))
    sheet.paste(ImageOps.fit(swatch, (596, 675)), (1208 + 604 * i, 683))
sheet.save(dest / "Sumpf-Probe.webp", quality=96)

for name, label in [("wald", "Wald"), ("dach", "Dach")]:
    path = cache / (name + ".png")
    if path.exists():
        im = Image.open(path).convert("RGB")
        assert im.size == (1600, 900)
        im.save(dest / ("Kernwald-" + label + ".webp"), quality=96)
