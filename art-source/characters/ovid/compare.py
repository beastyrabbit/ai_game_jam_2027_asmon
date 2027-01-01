"""Compose only the studio backdrop and the crop from the approved design."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

source = Path(sys.argv[1])
folder = Path(__file__).resolve().parents[3] / "_bmad-output/welt-modelle/pruefbilder"
design = Image.open(sys.argv[2]).convert("RGB").crop((484, 10, 871, 510))


def studio(name):
    fg = Image.open(source / (name + ".png")).convert("RGBA")
    y, x = np.indices((fg.height, fg.width), dtype=np.float32)
    d = np.hypot((x / fg.width - 0.64) * 1.17, y / fg.height - 0.42)
    f = np.exp(-3.1 * d * d)
    f += np.random.default_rng(77).normal(0, 0.009, f.shape)
    bg = Image.fromarray(
        np.uint8(np.clip(np.dstack([31 + 85 * f, 32 + 74 * f, 32 + 61 * f]), 0, 255))
    )
    bg.paste(fg, mask=fg.getchannel("A"))
    return bg


def save(image, name):
    image.save(folder / ("hoch-ovid-" + name + ".webp"), quality=94, method=6)


portrait = studio("portrait")
plate = Image.new("RGB", (2486, 1600), (40, 35, 30))
plate.paste(ImageOps.contain(design, (1240, 1600), Image.Resampling.LANCZOS))
plate.paste(portrait, (1250, 0))
save(plate, "vergleich")
for name in ["hands", "fan", "waist"]:
    save(studio(name), name)
