"""Combine the two study views on a neutral backdrop."""

from pathlib import Path
import sys
from PIL import Image

cache = Path(sys.argv[1])
species = sys.argv[2]
dest = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
panel = Image.new("RGB", (1444, 720), (149, 165, 166))
for i, view in enumerate(("Tree", "Root")):
    pic = Image.open(cache / f"{species}{view}.png").convert("RGBA")
    assert pic.size == (720, 720) and pic.getchannel("A").getbbox()
    panel.paste(pic, (724 * i, 0), pic)
panel.save(dest / f"Holz-{species}.webp", quality=95)
