"""Lay distance frames on the same road, retaining the native 1600 px field of view."""

from PIL import Image, ImageDraw, ImageFilter, ImageFont
from pathlib import Path
import sys

forest, frames, out = map(Path, sys.argv[1:])
bg = Image.open(forest).convert("RGBA")
assert bg.size == (1600, 900)
sheet = Image.new("RGB", (934, 3 * 254 + 12), "#141417")
font = ImageFont.truetype("DejaVuSans.ttf", 18)
for row, dist in enumerate([25, 50, 80]):
    ob = Image.open(frames / f"{dist}.png").convert("RGBA")
    l, t, r, b = ob.getbbox()
    print(dist, r - l, b - t)
    x, y = 1368, 695
    ground = bg.copy()
    shadow = Image.new("RGBA", bg.size)
    radius = 23 * 25 / dist
    ImageDraw.Draw(shadow).ellipse(
        (x - radius, y - radius * 0.19, x + radius, y + radius * 0.12),
        fill=(6, 3, 2, 189),
    )
    ground.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(radius * 0.08)))
    ground.alpha_composite(ob, (x - ob.width // 2, y - b))
    if dist == 50:
        ground.convert("RGB").save(frames / "field.webp", quality=96)
    sheet.paste(ground.crop((666, 501, 1600, 755)), (0, 260 * row))
    draw = ImageDraw.Draw(sheet)
    draw.text((22, 260 * row + 19), str(dist) + " m", "#fff2d5", font=font)
sheet.save(out, quality=97, method=6)
