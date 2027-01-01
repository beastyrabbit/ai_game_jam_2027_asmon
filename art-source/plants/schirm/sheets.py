"""Both sheets follow the family numbers in the catalogue."""

from pathlib import Path
import sys
from PIL import Image

cache = Path(sys.argv[-1])
dest = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
order = [
    "Schirm",
    "Hohl",
    "Wickelbaum",
    "Zwillingskrone",
    "Schleierbaum",
    "Stelzknolle",
    "Stufenstamm",
    "Windtreppe",
    "Netzbogen",
    "Segelbaum",
]
for suffix, label in [("full", "Baumgarten"), ("wood", "Staemme")]:
    sheet = Image.new("RGB", (3616, 1284), (12, 20, 27))
    for j, key in enumerate(order):
        pic = Image.open(cache / (key + "-" + suffix + ".png")).convert("RGB")
        assert pic.size == (720, 640)
        sheet.paste(pic, (724 * (j % 5), 644 * (j // 5)))
    sheet.save(dest / ("Waldholz-" + label + ".webp"), quality=95)
