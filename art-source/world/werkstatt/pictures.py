"""Measure the lamp control first, then make metadata-free WebPs for review."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image

root = Path(sys.argv[1]) / "bilder"
dest = Path(sys.argv[2])
prefix = sys.argv[3]
for mode in ("Kontrolle", "Farbe"):
    with Image.open(root / f"{mode}-Auge.png") as im:
        assert im.size == (1800, 1012)
        luminance = np.asarray(im.convert("RGB")) @ [0.2126, 0.7152, 0.0722]
        print(
            mode,
            [
                round(luminance[y0:y1, x0:x1].mean().item(), 1)
                for x0, y0, x1, y1 in (
                    (250, 340, 860, 495),
                    (1180, 531, 1580, 668),
                    (898, 911, 980, 993),
                )
            ],
        )

for file in sorted(root.glob("*.png")):
    with Image.open(file) as im:
        assert im.size == (1800, 1012), file.name
        rgba = im.convert("RGBA")
        pic = Image.new("RGB", im.size, (23, 27, 28))
        pic.paste(rgba, mask=rgba.getchannel("A"))
    group, view = file.stem.split("-")
    key = view if group == "Farbe" else file.stem if group == "Grau" and view != "Auge" else group
    pic.save(dest / f"{prefix}-{key}.webp", method=6, quality=94)
