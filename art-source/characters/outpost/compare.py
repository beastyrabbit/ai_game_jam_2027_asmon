"""Approved concept crops beside the two Blender costumes, no retouching."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

source = Path(sys.argv[1])
folder = Path(__file__).resolve().parents[3] / "_bmad-output/welt-modelle/pruefbilder"


def backdrop(name):
    fg = Image.open(source / (name + ".png")).convert("RGBA")
    y, x = np.indices((fg.height, fg.width), dtype=np.float32)
    d = np.hypot((x / fg.width - 0.64) * 1.13, y / fg.height - 0.43)
    f = np.exp(-3.1 * d * d)
    f += np.random.default_rng(77).normal(0, 0.009, f.shape)
    bg = Image.fromarray(
        np.uint8(np.clip(np.dstack([34 + 94 * f, 36 + 80 * f, 36 + 68 * f]), 0, 255))
    )
    bg.paste(fg, mask=fg.getchannel("A"))
    return bg


def save(image, name):
    image.save(folder / ("hoch-" + name + ".webp"), quality=94, method=6)


for character, reference, crop in [
    ("hobday", sys.argv[2], (2, 7, 310, 428)),
    ("lowe", sys.argv[3], (0, 125, 281, 510)),
]:
    design = Image.open(reference).convert("RGB").crop(crop)
    portrait = backdrop(character + "-portrait")
    plate = Image.new("RGB", (2350, 1600), (40, 35, 30))
    plate.paste(ImageOps.fit(design, (1170, 1600), Image.Resampling.LANCZOS))
    plate.paste(portrait, (1180, 0))
    save(plate, character + "-vergleich")
    for tag in ("detail", "side"):
        save(backdrop(character + "-" + tag), character + "-" + tag)
