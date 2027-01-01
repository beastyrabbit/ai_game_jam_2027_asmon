"""Use the same framing for both versions, with the compact specimen on the left."""

from pathlib import Path
import sys
from PIL import Image

cache = Path(sys.argv[-1])
dest = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
for tree, reference in [("Schirm", "Alt"), ("Hohl", "Bisher")]:
    for view in ("Fuss", "Haut"):
        pair = Image.new("RGB", (2246, 910), (22, 28, 21))
        for i, subject in enumerate((tree, reference)):
            pic = Image.open(cache / (subject + view + ".png")).convert("RGB")
            assert pic.size == (1120, 910)
            pair.paste(pic, (1126 * i, 0))
        pair.save(dest / ("Waldholz-" + tree + "-" + view + ".webp"), quality=97)
