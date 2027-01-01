"""Publish clean render pixels and compare the identical rooftop camera."""

from pathlib import Path
import sys
from PIL import Image

cache, previous = map(Path, sys.argv[1:3])
output = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"


def pixels(path):
    img = Image.open(path).convert("RGB")
    assert img.size == (1600, 900)
    return img


def save(image, stem):
    image.save(output / (stem + ".webp"), quality=97 if stem == "Weg-Lehm" else 96)


roads = Image.new("RGB", (2408, 1358), (26, 19, 21))
for j, style in enumerate(("Lehm", "Platten", "Bohlen", "Wurzeln")):
    pic = pixels(cache / ("Weg-" + style + ".png"))
    save(pic, "Weg-" + style)
    roads.paste(
        pic.resize((1200, 675), Image.Resampling.LANCZOS),
        (1208 * (j % 2), 683 * (j // 2)),
    )
save(roads, "Wege")
pair = Image.new("RGB", (3208, 900), (26, 19, 21))
pair.paste(pixels(previous), (0, 0))
roof = pixels(cache / "dach.png")
pair.paste(roof, (1608, 0))
save(pair, "Dachvergleich")
save(roof, "Kernwald-Dach")
save(pixels(cache / "wald.png"), "Kernwald-Wald")

# Compare the verge pass against the same four frames from the previous revision.
if len(sys.argv) > 3:
    prior = Path(sys.argv[3])
    for name, file in (
        ("Weg-Lehm", "Lehm"),
        ("Weg-Platten", "Platten"),
        ("wald", "Wald"),
        ("dach", "Dach"),
    ):
        pair.paste(pixels(prior / (name + ".png")), (0, 0))
        pair.paste(pixels(cache / (name + ".png")), (1608, 0))
        save(pair, "Bodenvergleich-" + file)
