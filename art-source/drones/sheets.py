"""Parts, silhouettes and finished combinations from kit.py renders."""

import json
import sys
from itertools import combinations
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFont

source = Path(sys.argv[1])
out = Path(sys.argv[2])
out.mkdir(exist_ok=True, parents=True)
dark = "#161f25"
row = "#202c33"
light = "#f7eddb"
muted = "#c8d6d9"
copper = "#ffb964"
black = "#0c1318"
line = "#45555a"
labels = {
    "F": "Front",
    "A": "Antennen",
    "R": "Antrieb",
    "K": "Rumpf",
    "B": "Fahrwerk",
    "W": "Waffen",
    "G": "Geräte",
    "L": "Fracht",
    "H": "Leitwerk",
    "T": "Flügel",
}


def label(canvas, x, y, t, n, color=light, font="Condensed-Bold", anchor="lm"):
    d = ImageDraw.Draw(canvas)
    face = ImageFont.truetype(f"DejaVuSans{font}.ttf", n)
    d.text((x, y), t, font=face, anchor=anchor, fill=color)


def crop(name, w, h):
    im = Image.open(source / (name + ".png")).convert("RGBA")
    a, b, c, d = im.getbbox()
    assert a and b and c < im.width and d < im.height, name
    im = im.crop((a, b, c, d))
    im.thumbnail((w, h), Image.Resampling.LANCZOS)
    return im


def place(canvas, im, x, y):
    canvas.paste(im, (x - im.width // 2, y - im.height // 2), im)


def index():
    cw, rh, margin, head = 314, 244, 426, 228
    w = margin + cw * 10 + 20
    im = Image.new("RGB", (w, head + rh * 10 + 20), dark)
    draw = ImageDraw.Draw(im)
    label(im, 56, 71, "BAUKASTEN", 74)
    label(im, w - 49, 72, "10 GRUPPEN   /   100 FORMEN", 54, copper, "Mono-Bold", "rm")
    for j in range(10):
        label(
            im,
            margin + j * cw + cw // 2,
            173,
            f"{j + 1:02}",
            58,
            copper,
            "Mono-Bold",
            "mm",
        )
    for i, (code, title) in enumerate(labels.items()):
        y = head + i * rh
        if not i % 2:
            draw.rectangle((0, y, w, y + rh), fill=row)
        draw.line((28, y, w - 28, y), line, 2)
        label(im, 45, y + rh // 2, code, 57, copper, "Mono-Bold")
        label(im, 111, y + rh // 2, title, 54)
        for j in range(10):
            tile = crop(f"{code}{j + 1:02}", cw - 26, rh - 34)
            place(im, tile, margin + j * cw + cw // 2, y + rh // 2)
    im.save(out / "baukasten.webp", quality=92, method=6)


def fleet():
    records = json.loads((source / "fleet.json").read_text())
    assert len(records) == 12
    w, h, top = 1960, 548, 111
    im = Image.new("RGB", (w, h * 6 + top), dark)
    draw = ImageDraw.Draw(im)
    label(im, 44, 55, "DROHNEN", 56)
    label(
        im, w - 51, 55, "CLEMENCY   /   FORMSTUDIEN   02", 31, copper, "Mono-Bold", "rm"
    )
    silhouettes = Image.new("RGB", (4 * 530, 3 * 340), light)
    masks = {}
    for i, (name, record) in enumerate(records.items()):
        x, y = i % 2 * w // 2, top + i // 2 * h
        draw.line((0, y, w, y), line, 3)
        draw.line((w // 2, y, w // 2, y + h), line, 2)
        size = round(max(record["cm"]))
        count = record["rotors"]
        drive = "Tragflächen" if "R10" in record["parts"] else f"{count} Rotoren"
        label(im, x + 45, y + 52, f"{i + 1:02}", 42, copper, "Mono-Bold")
        label(im, x + 126, y + 52, name, 49)
        label(
            im,
            x + w // 2 - 43,
            y + 52,
            f"{drive}  ·  {size} cm",
            34,
            muted,
            "Condensed",
            "rm",
        )
        photo = crop(name, 878, 378)
        place(im, photo, x + w // 4, y + 282)
        keys = list(dict.fromkeys(k.split("_")[0] for k in record["parts"]))
        assert all(k[0] in labels and 1 <= int(k[1:]) <= 10 for k in keys)
        label(im, x + w // 4, y + 508, "   ".join(keys), 30, muted, "Mono", "mm")
        small = crop(name, 478, 258)
        mask = Image.new("L", (480, 260))
        mask.paste(
            small.getchannel("A"), ((480 - small.width) // 2, (260 - small.height) // 2)
        )
        masks[name] = mask.point(lambda p: 255 if p > 127 else 0)
        left, up = i % 4 * 530, i // 4 * 340
        silhouettes.paste(black, (left + 25, up + 16, left + 505, up + 276), mask)
        label(
            silhouettes,
            left + 265,
            up + 310,
            f"{i + 1:02}   {name}",
            27,
            black,
            "Condensed-Bold",
            "mm",
        )
    scores = []
    for a, b in combinations(masks, 2):
        inter = ImageChops.darker(masks[a], masks[b]).histogram()[255]
        union = ImageChops.lighter(masks[a], masks[b]).histogram()[255]
        scores.append((inter / union, a, b))
    print(len(scores), "pairs, largest intersection / union:", max(scores))
    assert max(scores)[0] < 1
    silhouettes.save(out / "umrisse.webp", quality=92, method=6)
    im.save(out / "flotte.webp", quality=93, method=6)


if "index" in sys.argv:
    index()
if "fleet" in sys.argv:
    fleet()

if "swaps" in sys.argv:
    data = json.loads((source / "swaps.json").read_text())
    sheet = Image.new("RGB", (2220, 1120), dark)
    label(sheet, 45, 54, "TEILETAUSCH", 54)
    label(
        sheet,
        2170,
        54,
        "GLEICHER RUMPF   /   GLEICHER LACK",
        32,
        copper,
        "Mono-Bold",
        "rm",
    )
    for i, name in enumerate(
        (
            "Mote",
            "Mote-Slot",
            "Mote-Cage",
            "Watchbill",
            "Watchbill-Line",
            "Watchbill-Pair",
        )
    ):
        x, y = i % 3 * 740, 110 + i // 3 * 505
        ImageDraw.Draw(sheet).line((x, y, x + 740, y), line, 3)
        base = name.split("-")[0]
        if i % 3 == 0:
            label(sheet, x + 34, y + 46, base, 43)
        else:
            changed = [
                k
                for k in data[name]["parts"]
                if k
                not in json.loads((source / "fleet.json").read_text())[base]["parts"]
                and "_" not in k
            ]
            label(sheet, x + 34, y + 46, "  ".join(changed), 34, copper, "Mono-Bold")
        place(sheet, crop(name, 680, 376), x + 370, y + 283)
    sheet.save(out / "tausch.webp", quality=93, method=6)
