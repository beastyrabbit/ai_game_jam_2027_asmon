"""Comparison plates, without image grading or retouching."""

import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

src = Path(sys.argv[1])
out = Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)


def pair(title, paths, file, right="ENTWURF"):
    images = [Image.open(path).convert("RGB") for path in paths]
    w = min(im.width for im in images)
    images = [
        im if im.width == w else im.resize((w, round(im.height * w / im.width)), Image.Resampling.LANCZOS)
        for im in images
    ]
    h = images[0].height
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
                ("BISHER", right)[i],
                font=font,
                fill=("#D4DAD9", "#FFBC75")[i],
                anchor="lm",
            )
            draw.text((x + w - gap * 2, header // 2), title, font=font, fill="#D4DAD9", anchor="rm")
    canvas.save(out / (file + ".webp"), quality=94, method=6)


if sys.argv[3] == "dach":
    for shot, name in (
        ("wide", "nacht"),
        ("shoulder", "gespraech"),
        ("Forbearance", "stadt"),
        ("DeepKindness", "mine"),
        ("SafeArrival", "ringe"),
    ):
        im = Image.open(src / (shot + ".png")).convert("RGB")
        assert im.width * 9 == im.height * 16
        im.save(out / ("hoch-dach-" + name + ".webp"), quality=95, method=6)
elif sys.argv[3] == "kerzen":
    views = [Image.open(src / "after" / f"kerzen-{key}.png").convert("RGB") for key in ("aus", "an")]
    assert views[0].size == views[1].size
    w, h = views[0].size
    canvas = Image.new("RGB", (2 * w + 10, h + 68), "#131819")
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.truetype("DejaVuSans-Bold.ttf", 31)
    for i, im in enumerate(views):
        x = i * (w + 10)
        canvas.paste(im, (x, 68))
        label = ("Nur leuchtende Flammen", "Mit 28 einzelnen Lichtquellen")[i]
        draw.text((x + 20, 34), label, font=font, fill=("#D4DAD9", "#FFBC75")[i], anchor="lm")
    canvas.save(out / "hoch-kerzenlicht.webp", quality=94, method=6)
elif sys.argv[3] == "lampen":
    width, header, gap = 1200, 68, 10
    height = width * 9 // 16
    canvas = Image.new("RGB", (width * 2 + gap, 3 * (height + header)), "#131819")
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.truetype("DejaVuSans-Bold.ttf", 31)
    for row, name in enumerate(("Treppe", "Werkstatt", "Schrein")):
        y = row * (height + header)
        for col, mode in enumerate(("before", "after")):
            x = col * (width + gap)
            photo = Image.open(src / mode / (name.lower() + ".png")).convert("RGB")
            assert photo.width * 9 == photo.height * 16
            canvas.paste(photo.resize((width, height), Image.Resampling.LANCZOS), (x, y + header))
            draw.text((x + 20, y + header // 2), name, font=font, fill="#D4DAD9", anchor="lm")
            draw.text(
                (x + width - 20, y + header // 2),
                ("BISHER", "NEU")[col],
                font=font,
                fill=("#D4DAD9", "#FFBC75")[col],
                anchor="rm",
            )
    canvas.save(out / "hoch-lichtquellen-neu.webp", quality=94, method=6)
elif sys.argv[3] == "area":
    title, key, *shots = sys.argv[4:]
    pair(
        title,
        [src / mode / (shot + ".png") for shot in shots for mode in ("before", "after")],
        "hoch-" + key,
        "NEU",
    )
elif sys.argv[3] == "detail":
    pair(
        "Deck und Quartier",
        [
            src / "before/eye-new.png",
            src / "eye-new.png",
            src / "before/quartier.png",
            src / "after/quartier.png",
        ],
        "hoch-werkstoffe",
        "NEU",
    )
    pair(
        "Lampe und Verschluss",
        [folder / f"{shot}-new.png" for shot in ("bank", "side") for folder in (src / "before", src)],
        "nah-werkstoffe",
        "NEU",
    )
elif sys.argv[3] == "matt":
    pair(
        "Lampe und Deck",
        [folder / f"{shot}-new.png" for shot in ("bank", "eye") for folder in (src / "before", src)],
        "nah-material-lampe",
        "MATT",
    )
    pair(
        "Quartier und Hof",
        [src / mode / f"{shot}.png" for shot in ("quartier", "hof-quartier") for mode in ("before", "after")],
        "hoch-material-quartier",
        "MATT",
    )
else:
    for label, top, bottom, file in (
        ("Spielersicht", "eye", "rail", "hoch-vergleich-deck"),
        ("Nahaufnahme", sys.argv[3], "bank", "nah-vergleich-deck"),
    ):
        pair(label, [src / f"{shot}-{mode}.png" for shot in (top, bottom) for mode in ("old", "new")], file)
