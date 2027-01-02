"""Generate layout checks and the side-by-side proof from local renders."""

import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

here = Path(__file__).resolve().parent
out = here.parents[1] / "_bmad-output/gegner-3d"
src = Path(sys.argv[1])
font = ImageFont.truetype("DejaVuSans.ttf", 23)
small = ImageFont.truetype("DejaVuSans.ttf", 18)
prefix = "laeufer-03"


def save(im, suffix):
    im.convert("RGB").save(out / (prefix + suffix + ".webp"), quality=95, method=5)


def sheet():
    charts = Image.new("RGB", (1740, 984), "#131918")
    draw = ImageDraw.Draw(charts)
    for row, (asset, label) in enumerate(
        [("Plate", "Panzer und Horn   ·   4096 px"), ("Body", "Körper   ·   2048 px")]
    ):
        y = 24 + row * 486
        draw.text((24, y), label, font=font, fill="#efecd6")
        files = [
            Image.open(src / ("Runner_" + asset + "_" + k + ".png"))
            for k in ("Color", "Normal", "ARCT")
        ]
        colors, normals, packed = files
        for i, (im, subtitle) in enumerate(
            zip(
                [colors, normals, *packed.split()],
                [
                    "Grundfarbe",
                    "Normalen",
                    "Abschattung",
                    "Rauheit",
                    "Krümmung",
                    "Dicke",
                ],
            )
        ):
            x = 24 + i * 285
            k = im.width / 4096
            # One matching section at a time with the same crop in all six channels.
            patch = (535, 2610, 890, 3060) if not row else (34, 2660, 410, 3140)
            tile = im.crop(tuple(round(j * k) for j in patch)).convert("RGB")
            tile = tile.resize((267, 340), Image.Resampling.LANCZOS)
            charts.paste(tile, (x, y + 51))
            draw.text((x, y + 406), subtitle, font=small, fill="#b9ccbd")
    save(charts, "-karten")


if "maps" in sys.argv:
    sheet()
else:
    for name, suffix in [
        ("full", ""),
        ("two", "-2m"),
        ("head", "-kopf"),
        ("back", "-panzer"),
        ("amber", "-bernstein"),
        ("mouth", "-maul"),
        ("clay", "-grau"),
        ("wire", "-netz"),
    ]:
        if "compare" not in sys.argv or name == "full":
            save(Image.open(src / (name + ".png")), suffix)
    frame = Image.new("RGB", (2440, 868), "#141918")
    draw = ImageDraw.Draw(frame)
    for x, label, name in [
        (12, "02    /    19.980 Dreiecke", "old-full"),
        (1228, "03    /    99.489 Dreiecke", "full"),
    ]:
        im = (
            Image.open(src / (name + ".png"))
            .convert("RGB")
            .resize((1200, 800), Image.Resampling.LANCZOS)
        )
        frame.paste(im, (x, 55))
        draw.text((x + 10, 14), label, font=font, fill="#efecd6")
    save(frame, "-vergleich")
