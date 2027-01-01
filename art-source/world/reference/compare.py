"""Exactly two comparison plates, without image grading or retouching."""

import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

src = Path(sys.argv[1])
out = Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)


def pair(title, top, bottom, file):
    images = [
        Image.open(src / f"{shot}-{mode}.png").convert("RGB")
        for shot in (top, bottom)
        for mode in ("old", "new")
    ]
    w, h = images[0].size
    bh = images[2].height
    assert all(im.size == (w, h if i < 2 else bh) for i, im in enumerate(images))
    gap = w // 110
    header = w // 14
    canvas = Image.new("RGB", (2 * w + gap, h + bh + header + gap), "#131819")
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.truetype("DejaVuSans-Bold.ttf", w // 29)
    for i, im in enumerate(images):
        x = i % 2 * (w + gap)
        canvas.paste(im, (x, header + (h + gap if i > 1 else 0)))
        if i < 2:
            draw.text(
                (x + gap * 2, header // 2),
                ("BISHER", "ENTWURF")[i],
                font=font,
                fill=("#D4DAD9", "#FFBC75")[i],
                anchor="lm",
            )
            draw.text((x + w - gap * 2, header // 2), title, font=font, fill="#D4DAD9", anchor="rm")
    canvas.save(out / (file + ".webp"), quality=94, method=6)


pair("Spielersicht", "eye", "rail", "hoch-vergleich-deck")
pair("Nahaufnahme", sys.argv[3], "bank", "nah-vergleich-deck")
