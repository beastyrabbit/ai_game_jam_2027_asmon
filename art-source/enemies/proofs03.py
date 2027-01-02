"""Generate layout checks and the side-by-side proof from local renders."""

import sys, json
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

            # One matching section at a time with the same crop in all six channels.
            patch = (1460, 3462, 1853, 3962) if not row else (105, 1560, 445, 1994)
            tile = im.crop(patch).convert("RGB")
            tile = tile.resize((267, 340), Image.Resampling.LANCZOS)
            charts.paste(tile, (x, y + 51))
            draw.text((x, y + 406), subtitle, font=small, fill="#b9ccbd")
    save(charts, "-karten")


def resolution_proof():
    # Keep one full-frame render plus unscaled, corresponding crops per column.
    frame = Image.new("RGB", (2136, 1166), "#131918")
    draw = ImageDraw.Draw(frame)
    export = here.parent / "export/enemies/Runner03"
    files = list(export.glob("*.png")) + [export / "SK_Runner03.fbx"]
    for x, res, name in [(16, 4096, "two"), (1076, 2048, "2048-two")]:
        im = Image.open(src / (name + ".png")).convert("RGB")
        assert im.size == (1536, 1024)
        total = sum(
            (
                (src / "2048" / p.name)
                if res == 2048 and p.name.startswith("Runner_Plate_")
                else p
            )
            .stat()
            .st_size
            for p in files
        )
        cost = f"{total / 1e6:.2f}".replace(".", ",")
        draw.text(
            (x + 4, 16),
            f"Panzer {res}   ·   Körper 2048   ·   {cost} MB   ·   2 m",
            font=font,
            fill="#efecd6",
        )
        frame.paste(im.resize((1044, 696), Image.Resampling.LANCZOS), (x, 58))
        draw.text(
            (x + 4, 770),
            "Ausschnitte in Originalgröße    /    Kopf und Beinplatte",
            font=small,
            fill="#b9ccbd",
        )
        for i, (left, top) in enumerate([(313, 478), (1005, 482)]):
            frame.paste(im.crop((left, top, left + 516, top + 340)), (x + 528 * i, 809))
    save(frame, "-aufloesung")


if "maps" in sys.argv:
    sheet()
elif "resolution" in sys.argv:
    resolution_proof()
else:
    if "compare" not in sys.argv:
        resolution_proof()
    for name, suffix in [
        ("day-full", "-tag"),
        ("2048-two", "-2m-2048"),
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
    triangles = json.loads((src / "Runner03/Runner03.json").read_text())["lods"]["LOD0"]
    frame = Image.new("RGB", (2440, 868), "#141918")
    draw = ImageDraw.Draw(frame)
    for x, label, name in [
        (12, "02    /    19.980 Dreiecke", "old-full"),
        (1228, f"03    /    {triangles:,} Dreiecke".replace(",", "."), "full"),
    ]:
        im = (
            Image.open(src / (name + ".png"))
            .convert("RGB")
            .resize((1200, 800), Image.Resampling.LANCZOS)
        )
        frame.paste(im, (x, 55))
        draw.text((x + 10, 14), label, font=font, fill="#efecd6")
    save(frame, "-vergleich")
