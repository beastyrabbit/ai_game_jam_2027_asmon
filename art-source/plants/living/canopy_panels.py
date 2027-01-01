"""Publish the gallery and underside views in family order."""

from pathlib import Path
import sys
from PIL import Image

cache = Path(sys.argv[1])
dest = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
for prefix, indices, name, w in [
    ("Dach", range(1, 11), "Baumkronen", 480),
    ("Detail", (1, 3, 5, 8, 10), "Blattwerk", 720),
]:
    h = w * 13 // 16
    panel = Image.new(
        "RGB", (5 * w + 16, len(indices) // 5 * (h + 4) - 4), (22, 32, 34)
    )
    for j, i in enumerate(indices):
        im = Image.open(cache / f"{prefix}{i}.png").convert("RGB")
        assert im.size == (960, 780)
        panel.paste(
            im.resize((w, h), Image.Resampling.LANCZOS),
            (j % 5 * (w + 4), j // 5 * (h + 4)),
        )
    panel.save(dest / f"{name}.webp", quality=96)
