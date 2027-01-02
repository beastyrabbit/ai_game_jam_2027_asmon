"""Pair large three-quarter views with a second view and an interchangeable prop sheet."""

import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

src, out = map(Path, sys.argv[1:3])
out.mkdir(parents=True, exist_ok=True)
gold = "#ffc27a"
paper = "#f7ead4"
faint = "#b6c8ce"
edge = "#637277"
mono = "Mono-Bold"
bold = "Condensed-Bold"
width = 1920
height = 940
thrust = "thrust" in sys.argv[3:]


def text(im, x, y, s, size, col=paper, font=bold, anchor="lm"):
    face = ImageFont.truetype(f"DejaVuSans{font}.ttf", size)
    draw = ImageDraw.Draw(im)
    assert draw.textbbox((x, y), s, font=face, anchor=anchor)[2] < im.width
    draw.text((x, y), s, col, font=face, anchor=anchor)


def studio(w, h, x0):
    y, x = np.ogrid[0:h, 0:w]
    light = np.exp(-(((x / w - x0) / 0.34) ** 2) - ((y / h - 0.46) / 0.51) ** 2)
    haze = np.exp(-(((x / w - 0.8) / 0.36) ** 2) - ((y / h - 0.57) / 0.44) ** 2)
    grain = np.random.default_rng(2027).normal(0, 0.92, (h, w))
    rgb = np.stack(
        [
            base + k * light + m * haze + grain
            for base, k, m in [(13, 43, 20), (20, 50, 21), (27, 54, 23)]
        ],
        axis=2,
    )
    return Image.fromarray(rgb.astype("uint8"))


def render(im, name, x, y, w, h):
    model = Image.open(src / (name + ".png")).convert("RGBA")
    left, top, right, bottom = model.getbbox()
    assert left and top and right < model.width and bottom < model.height, name
    model = model.crop((left, top, right, bottom))
    model.thumbnail((w, h), Image.Resampling.LANCZOS)
    px, py = x - model.width // 2, y - model.height // 2
    # Keep the original material colours. Only the hottest highlights bloom.
    high = model.convert("L").point(lambda i: max(0, i - 205) * 4)
    glow = Image.new("RGB", im.size)
    glow.paste(model, (px, py), high)
    im.paste(model, (px, py), model)
    for radius, intensity in [(4, 0.24), (18, 0.36)]:
        blur = glow.filter(ImageFilter.GaussianBlur(radius))
        a = np.array(im, dtype="float32")
        a += np.asarray(blur, dtype="float32") * intensity
        im.paste(Image.fromarray(np.minimum(255, a).astype("uint8")))


def plate(name, num, job, detail, second):
    rec = records[name]
    im = studio(width, height, 0.32)
    d = ImageDraw.Draw(im)
    for x in range(60, 1861, 30):
        d.line((x, 18, x, 30 if x % 150 == 0 else 23), edge, 2)
    d.line((60, 44, 1860, 44), edge, 2)
    d.line((60, 44, 162, 44), gold, 5)
    text(im, 57, 105, num, 68, gold, mono)
    text(im, 184, 102, name.upper(), 73)
    text(im, 1860, 105, job, 44, faint, mono, "rm")
    render(im, name, 636, 538, 1190, 742)
    if thrust:
        render(im, "detail/" + name, 1553, 448, 580, 423)
    else:
        render(im, "reverse/" + name, 1553, 448, 601, 441)
    text(im, 1555, 716, second, 42, gold, bold, "mm")
    d.line((1260, 771, 1850, 771), edge, 2)
    cm = round(rec["dimensions"][1])
    text(
        im,
        1555,
        835,
        f"{cm} cm " + ("Spannweite" if name == "Skim" else "Breite"),
        38,
        faint,
        mono,
        "mm",
    )
    text(im, 1555, 183, detail, 39, paper, "Condensed", "mm")
    return im


def pair(file, a, b):
    im = Image.new("RGB", (width, height * 2))
    im.paste(plate(*a))
    im.paste(plate(*b), (0, height))
    im.save(out / (file + ".webp"), quality=94, method=6)


def arsenal():
    data = json.loads((src / "rack/rack.json").read_text())
    w, h = width, 1690
    im = Image.new("RGB", (w, h), "#10181f")
    d = ImageDraw.Draw(im)
    text(im, 53, 71, "WATCHBILL", 66)
    text(im, 1853, 71, "WECHSELLAFETTE", 43, gold, mono, "rm")
    for idx, (code, name) in enumerate(
        [
            ("05", "Patience"),
            ("09", "Meridian"),
            ("01", "Linie"),
            ("10", "Brennofen"),
            ("04", "Schleuse"),
            ("03", "Fernwacht"),
        ]
    ):
        x = idx % 2 * 960
        y = 137 + idx // 2 * 514
        tile = studio(960, 513, 0.46)
        length = data[name]["dimensions"][0]
        render(tile, "rack/" + name, 480, 291, round(7.21 * length), 400)
        im.paste(tile, (x, y))
        d.line((x + 44, y, x + 916, y), edge, 2)
        text(im, x + 53, y + 59, code, 46, gold, mono)
        text(im, x + 146, y + 57, name, 52)
    im.save(out / "lafette.webp", quality=93, method=6)


def drive_board():
    names = [
        ("detail/Watchbill", "Vektordüse"),
        ("detail/Sextant", "Gebetstrommel"),
        ("detail/Skim", "Feldsegel"),
        ("detail/Towline", "Hubkammer"),
        ("Coil", "Schwebespule"),
        ("Relic", "Splitterkern"),
        ("Bellows", "Faltenbalg"),
        ("Rails", "Magnetschienen"),
        ("Bell", "Schwebeglocke"),
        ("Prism", "Spaltprisma"),
    ]
    board = Image.new("RGB", (1680, 5 * 546))
    for i, (name, title) in enumerate(names):
        im = studio(840, 546, 0.5)
        draw = ImageDraw.Draw(im)
        draw.line((38, 14, 802, 14), edge, 2)
        draw.line((38, 14, 140, 14), gold, 4)
        text(im, 38, 66, f"R{i + 1:02}", 43, gold, mono)
        text(im, 156, 62, title, 50)
        if name.startswith("detail/") and len(sys.argv) > 4:
            name = str(Path(sys.argv[4]).resolve() / Path(name).name)
        render(im, name, 420, 315, 746, 400)
        board.paste(im, (840 * (i % 2), 546 * (i // 2)))
    board.save(out / "antriebe.webp", quality=92, method=6)


def flight_board():
    board = studio(1560, 1700, 0.48)
    draw = ImageDraw.Draw(board)
    text(board, 60, 74, "06", 66, gold, mono)
    text(board, 176, 72, "WATCHBILL", 76)
    text(board, 1500, 74, "8 VEKTORDÜSEN", 42, faint, mono, "rm")
    draw.line((60, 140, 1500, 140), edge, 2)
    draw.line((60, 140, 150, 140), gold, 5)
    render(board, "Flight", 780, 553, 1430, 775)
    for i, (name, title) in enumerate([("Bank", "Kurvenflug"), ("Park", "Gelandet")]):
        x = 408 + i * 744
        draw.line((x - 348, 1012, x + 348, 1012), edge, 2)
        text(board, x, 1078, title, 46, gold, bold, "mm")
        render(board, name, x, 1388, 692, 484)
    board.save(out / "watchbill.webp", quality=94, method=6)


def scouts():
    w, h = 1460, 1000
    im = Image.new("RGB", (w, 2 * h))
    for j, (num, name, job, size, label) in enumerate(
        [
            ("01", "Mote", "Arbeitslicht", "24 cm breit", "4 Schwebespulen"),
            ("02", "Telltale", "Erzsuche", "75 cm lang", "3 Magnetschienenpaare"),
        ]
    ):
        tile = studio(w, h, 0.42)
        draw = ImageDraw.Draw(tile)
        draw.line((55, 34, w - 55, 34), edge, 2)
        draw.line((55, 34, 152, 34), gold, 5)
        text(tile, 54, 104, num, 61, gold, mono)
        text(tile, 168, 101, name.upper(), 69)
        text(tile, w - 55, 101, job.upper(), 41, faint, mono, "rm")
        render(tile, name + "/Flight", w // 2, 530, 1340, 725)
        text(tile, 55, 944, label, 42, gold)
        text(tile, w - 55, 944, size, 38, faint, mono, "rm")
        im.paste(tile, (0, j * h))
    im.save(out / "kleine-helfer.webp", quality=94, method=6)


def shortlist():
    models = [
        ("D03", "Lamplighter", "Weglicht", "56 cm"),
        ("D14", "Gleaner", "Beute sammeln", "108 cm"),
        ("D09", "Longhand", "Vorsprünge finden", "240 cm"),
        ("D23", "Loom", "Fangnetz", "308 cm"),
        ("D24", "Warden", "Deckung geben", "254 cm"),
        ("D30", "Night Ferry", "Rückweg markieren", "540 cm"),
    ]
    w, h = 1024, 883
    board = Image.new("RGB", (2 * w, 3 * h))
    for j, (num, name, job, size) in enumerate(models):
        im = studio(w, h, 0.42)
        draw = ImageDraw.Draw(im)
        draw.line((49, 28, w - 49, 28), edge, 2)
        draw.line((49, 28, 155, 28), gold, 5)
        text(im, 48, 98, num, 54, gold, mono)
        text(im, 192, 93, name.upper(), 61)
        render(im, name.replace(" ", ""), w // 2, 464, 948, 625)
        text(im, 48, 826, job, 47)
        text(im, w - 49, 826, size, 42, faint, mono, "rm")
        board.paste(im, (w * (j % 2), h * (j // 2)))
    board.save(out / "zweite-gruppe.webp", quality=94, method=6)


if "second" in sys.argv:
    shortlist()
    sys.exit(0)
if "scouts" in sys.argv:
    scouts()
    sys.exit(0)
if "flight" in sys.argv:
    flight_board()
    sys.exit(0)
records = json.loads((src / "hangar.json").read_text())
if "series" in sys.argv:
    drive_board()
elif thrust:
    pair(
        "duesen-und-trommeln",
        ("Watchbill", "06", "8 VEKTORDÜSEN", "Patience am Schwenkarm", "Schubklappen"),
        (
            "Sextant",
            "04",
            "6 GEBETSTROMMELN",
            "Messkuppel im Zentrum",
            "Trommel im Käfig",
        ),
    )
    pair(
        "segel-und-kolben",
        ("Skim", "10", "2 FELDSEGEL", "Drei Lamellen je Seite", "Geöffnetes Segel"),
        ("Towline", "09", "6 HUBKAMMERN", "Winde und Erzbehälter", "Kettenkolben"),
    )
else:
    arsenal()
    pair(
        "wache-und-sonde",
        (
            "Watchbill",
            "06",
            "BEGLEITSCHUTZ",
            "Sie deckt Spare mit Patience.",
            "Mit Meridian",
        ),
        (
            "Sextant",
            "04",
            "ARTENSUCHE",
            "Sie spürt neue Arten auf.",
            "Messkranz von hinten",
        ),
    )
    pair(
        "fluegel-und-fracht",
        ("Skim", "10", "AUFKLÄRUNG", "Sie meldet Feindbewegungen.", "Zwei Schubdüsen"),
        (
            "Towline",
            "09",
            "ERZTRANSPORT",
            "Sie bringt Erz zum Ofen.",
            "Last an vier Seilen",
        ),
    )
