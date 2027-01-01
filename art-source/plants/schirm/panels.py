"""Preserve frame scale and identify both subjects without painting over the renders."""

from pathlib import Path
import sys
from PIL import Image

cache = Path(sys.argv[-1])
dest = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
for view in ("Fuss", "Haut"):
    pair = Image.new("RGB", (2246, 910), (22, 28, 21))
    for i, tree in enumerate(("Schirm", "Hohl")):
        pic = Image.open(cache / (tree + view + ".png")).convert("RGB")
        assert pic.size == (1120, 910)
        pair.paste(pic, (1126 * i, 0))
    pair.save(dest / ("Vergleich-" + view + ".webp"), quality=97)
