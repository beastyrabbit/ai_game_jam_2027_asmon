"""Verify the baked channels and collect clean, full-size stills for the art review."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image

root = Path(sys.argv[1])
output = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
for key in (
    "Faltenblatt",
    "Nessel",
    "Lanzette",
    "Huelle",
    "Jute",
    "Schalung",
    "Boden",
    "Platten",
    "Borke",
):
    n = 4096 if key in ("Boden", "Platten", "Borke") else 2048
    field = np.load(root / "assets" / (key + ".npy"), mmap_mode="r")
    assert field.shape == (n, n) and np.isfinite(field).all(), key
    for channel, mode in [("Color", "RGB"), ("ACTR", "RGBA"), ("NormalDX", "RGB")]:
        with Image.open(root / "assets" / (key + "_" + channel + ".png")) as im:
            assert im.mode == mode and im.size == (n, n)
            assert all(a < b for a, b in im.getextrema()), (
                key,
                channel,
                im.getextrema(),
            )
            if channel == "NormalDX":
                normal = np.asarray(im)[::8, ::8].astype("f") / 127.5 - 1
                assert np.max(abs(np.linalg.norm(normal, axis=-1) - 1)) < 0.015
    print(key, n, flush=True)
for name in [
    "Auge",
    "Abend",
    "Sperre",
    "Spur",
    "Profil",
    "Bruch",
    "Rinde",
    "Blatt",
    "ZweiMeter",
    "Kapsel",
    "Ganz",
    "Grau",
    "Draht",
]:
    if len(sys.argv) > 2 and name not in sys.argv[2:]:
        continue
    with Image.open(root / (name + ".png")) as im:
        assert im.size == (1440, 900)
        clean = Image.fromarray(np.asarray(im.convert("RGB")))
        clean.save(output / ("Bruchstelle-" + name + ".webp"), quality=97, method=6)
