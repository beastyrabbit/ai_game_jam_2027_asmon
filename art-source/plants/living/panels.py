"""Publish original renders at full resolution and a compact visual index."""

from pathlib import Path
import sys
from PIL import Image

cache, trees = map(Path, sys.argv[1:])
dest = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
names = [
    "Sonnenkieme",
    "Flutkelch",
    "Sporenlicht",
    "Sichelfarn",
    "Trichterstern",
    "Perlenbart",
    "Borke",
]


def panel(frames, cols, w, h, key):
    result = Image.new(
        "RGB",
        (cols * (w + 5) - 5, ((len(frames) + cols - 1) // cols) * (h + 5) - 5),
        (17, 23, 23),
    )
    for j, im in enumerate(frames):
        result.paste(
            im.resize((w, h), Image.Resampling.LANCZOS),
            (j % cols * (w + 5), j // cols * (h + 5)),
        )
    result.save(dest / (key + ".webp"), quality=94)


frames = []
for name in names:
    im = Image.open(cache / (name + "new.png")).convert("RGB")
    assert im.size == (1120, 910)
    im.save(dest / (name + ".webp"), quality=96)
    frames.append(im)
panel(frames[:6], 3, 544, 442, "Aufsitzer")
if (trees / "Host10.png").exists():
    panel(
        [Image.open(trees / f"Host{i}.png") for i in range(1, 11)],
        5,
        420,
        360,
        "Baumgarten",
    )
