"""Combine the two orthographic views per study, retaining scale in the lower strip."""

import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

source = Path(sys.argv[1])
output = Path(sys.argv[2])
records = json.loads((source / "sizes.json").read_text())
descriptions = {
    "Mote": "Leuchtet bis in die kleinste Ecke.",
    "Telltale": "Klopft mit zwei Fühlern nach Erz.",
    "Gleaner": "Greift deine Beute und verstaut sie.",
    "Sextant": "Spürt unbekannte Arten auf.",
    "Longhand": "Zeigt begehbare Vorsprünge an.",
    "Watchbill": "Folgt dir und feuert mit dem MG.",
    "Broadside": "Knackt Panzer mit einer Doppelsalve.",
    "Loom": "Spannt ein Netz gegen Springer.",
    "Towline": "Fliegt deine Erzkiste zum Ofen.",
    "Skim": "Meldet, wohin sich Gegner bewegen.",
}
assert set(records) == set(descriptions) | {"Spare"}
width, row, header, footer = 1960, 612, 114, 385
base = header + row * 5
board = Image.new("RGB", (width, base + footer), "#161e23")
draw = ImageDraw.Draw(board)
amber, ivory, grey, rule = "#ffb965", "#f1eee4", "#c2cfd2", "#43545b"


def text(x, y, value, size, color=ivory, font="Condensed", anchor="lm"):
    face = ImageFont.truetype(f"DejaVuSans{font}.ttf", size)
    draw.text((x, y), value, font=face, fill=color, anchor=anchor)


def render(name):
    im = Image.open(source / (name + ".png")).convert("RGBA")
    box = im.getbbox()
    assert box[0] > 0 and box[1] > 0 and box[2] < im.width and box[3] < im.height, name
    return im.crop(box)


text(50, 56, "DROHNEN", 60, ivory, "Condensed-Bold")
text(width - 50, 57, "CLEMENCY   /   FORMSTUDIEN   01", 33, amber, "Mono-Bold", "rm")
draw.line((0, header - 1, width, header - 1), rule, 3)
draw.line((width // 2, header, width // 2, base), rule, 2)
for i, (name, desc) in enumerate(descriptions.items()):
    x, y = (i % 2) * width // 2, header + i // 2 * row
    rec = records[name]
    cm = round(max(rec["cm"]))
    fans = rec["rotors"]
    label = f"{fans} Rotoren" if fans else "Tragflächen"
    text(x + 50, y + 58, f"{i + 1:02d}", 43, amber, "Mono-Bold")
    text(x + 134, y + 56, name, 52, ivory, "Condensed-Bold")
    text(
        x + width // 2 - 48, y + 58, f"{label}  ·  {cm} cm", 35, grey, "Condensed", "rm"
    )
    im = render(name)
    im.thumbnail((840, 408), Image.Resampling.LANCZOS)
    px = x + (width // 2 - im.width) // 2
    py = y + 315 - im.height // 2
    shadow = Image.new("L", (im.width + 100, im.height + 100))
    shadow.paste(im.getchannel("A"), (50, 50))
    shadow = shadow.filter(ImageFilter.GaussianBlur(17)).point(lambda v: v * 0.62)
    board.paste(
        "#060b0f", (px - 50, py - 29, px + im.width + 50, py + im.height + 71), shadow
    )
    board.paste(im, (px, py), im)
    text(x + width // 4, y + 559, desc, 37, grey, "Condensed", "mm")
    draw.line((x, y + row - 1, x + width // 2, y + row - 1), rule, 2)

text(50, base + 54, "Größenvergleich", 43, ivory, "Condensed-Bold")
text(width - 48, base + 54, "Spare mit Helm  ·  192 cm", 35, grey, "Condensed", "rm")
names = ["Spare", *descriptions]
sizes = [max(records[n]["cm"][:2]) for n in names]
gap = 28
ratio = (width - 92 - (len(names) - 1) * gap) / sum(sizes)
x = 46
floor = base + 306
draw.line((38, floor + 1, width - 38, floor + 1), rule, 3)
for i, (name, size) in enumerate(zip(names, sizes)):
    im = render(name + "_scale")
    factor = records[name]["cm_per_pixel"] * ratio
    im = im.resize(tuple(round(d * factor) for d in im.size), Image.Resampling.LANCZOS)
    center = round(x + size * ratio / 2)
    board.paste(im, (center - im.width // 2, floor - im.height), im)
    text(
        center,
        floor + 37,
        f"{i:02d}" if i else name,
        29,
        amber if i else ivory,
        "Mono-Bold",
        "mm",
    )
    x += size * ratio + gap
board.save(output, quality=93, method=6)
