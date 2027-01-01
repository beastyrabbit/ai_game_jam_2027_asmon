"""Measure transport costs independently from any cooked Unreal build."""

import json
from pathlib import Path
from PIL import Image

src = Path(__file__).resolve().parent
out = src.parent / "export/plants"
docs = src.parents[1] / "_bmad-output/pflanzen"


def read(p):
    return json.loads(p.read_text())


stats = read(docs / "models.json")
counts = read(docs / "species.json")
from catalog import catalog

data = catalog(out)
for name, r in data.items():
    if name not in counts:
        counts[name] = {
            "triangles": [
                sum(stats[p["mesh"]]["triangles"][l] for p in r["parts"])
                for l in range(3)
            ]
            + stats[r["far"]]["triangles"]
        }
rows = [
    "# Messwerte der Pflanzen",
    "",
    "Dateigrößen in Byte. Die Teilgröße pro Zeile zählt jeden benötigten Baustein genau einmal. Die gleichen Teile liegen auch bei mehreren Arten nur einmal auf Platte. Dreiecke ohne Kollision in der Reihenfolge nah bis fern. Die Fernform wird pro Familie geteilt. Die sechs fertigen Modelle enthalten eine Kopie ihrer Fernform für den direkten Import.",
    "",
    "| Nr. | Modell | Teile | verschiedene | Teile in Byte | Fernform | Fertigmodell | Dreiecke |",
    "|---|---|---:|---:|---:|---:|---:|---|",
]
for name, r in sorted(data.items(), key=lambda x: x[1]["number"]):
    ids = {part["mesh"] for part in r["parts"]}
    total = sum(stats[k]["bytes"] for k in ids)
    tr = " / ".join(map(str, counts[name]["triangles"]))
    rows.append(
        f"| {r['number']:02d} | {name[3:]} | {len(r['parts'])} | {len(ids)} | {total} | {stats[r['far']]['bytes']} | {stats.get(name, {}).get('bytes', '–')} | {tr} |"
    )
rows += [
    "",
    "## Baumsturz A1",
    "",
    "| Modell | Anzahl | Byte je Datei | Dreiecke |",
    "|---|---:|---:|---|",
]
for name, entry in read(docs / "A1.json").items():
    tr = " / ".join(map(str, entry["triangles"]))
    rows.append(
        f"| {name} | {4 if name.endswith('Ast') else 1} | {entry['bytes']} | {tr} |"
    )
sizes = {
    k: sum(f.stat().st_size for f in out.glob(p))
    for k, p in [
        ("Teile", "parts/*.fbx"),
        ("Luft", "Luft/*"),
        ("Wahrzeichen", "Wahrzeichen/*"),
        ("Fernformen", "far/*.fbx"),
        ("Fertigmodelle", "*.fbx"),
        ("Baumsturz mit Platzierungen", "A1/*"),
        ("Farbe und Relief", "*.png"),
        ("Bauanleitungen", "plants.json"),
        ("Zusätzliche Formen", "variants.json.gz"),
        ("Waldplatzierung", "kern.json"),
    ]
}
rows += (
    ["", "## Gesamter Export", ""]
    + [f"- {k} {v} Byte" for k, v in sizes.items()]
    + [
        "",
        f"Zusammen {sum(sizes.values())} Byte vor dem Unreal-Import. Davon entfallen {sum(sizes.values()) - sizes['Wahrzeichen']} Byte auf Pflanzen und Baumsturz und {sizes['Wahrzeichen']} Byte auf den toten Baum. Die Angaben umfassen 140 Formen, darunter 102 im komprimierten Zusatzkatalog. Sie messen weder die Größe des Spiels noch die Bildrate.",
    ]
)
(docs / "messwerte.md").write_text("\n".join(rows) + "\n")
for p in (docs / "bilder").glob("*.png"):
    Image.open(p).convert("RGB").save(p.with_suffix(".webp"), quality=92, method=6)

# Numbered contact sheet with the same 1.80 m figure in every frame.
from PIL import ImageDraw, ImageFont
import subprocess

folder = docs / "bilder"
names = sorted(
    {folder / f"{r['number']:02d}-{r['family']}.webp" for r in data.values()}
)
if len(names) == 25 and all(p.exists() for p in names):
    sheet = Image.new("RGB", (2500, 1840), "#1c2020")
    font = ImageFont.truetype(
        subprocess.check_output(
            ["fc-match", "FreeSans:bold", "-f", "%{file}"], text=True
        ),
        25,
    )
    draw = ImageDraw.Draw(sheet)
    for i, p in enumerate(names):
        image = Image.open(p)
        image.thumbnail((497, 321), Image.Resampling.LANCZOS)
        x, y = i % 5 * 500, i // 5 * 368
        sheet.paste(
            image, (x + (500 - image.width) // 2, y + 41 + (321 - image.height) // 2)
        )
        title = (
            p.stem[3:]
            .replace("Roeh", "Röh")
            .replace("Tuer", "Tür")
            .replace("Sae", "Sä")
            .replace("faecher", "fächer")
            .replace("Hae", "Hä")
        )
        draw.text((x + 15, y + 8), p.stem[:2], font=font, fill="#efb562")
        draw.text((x + 66, y + 8), title, font=font, fill="#fdf1d9")
    sheet.save(folder / "Arten.webp", quality=92, method=6)

# Compare with the internally painted boards, never with a rendered substitute.
from io import BytesIO

concept = docs.parent / "concept-art-welt/3d"
board = Image.open(concept / "01-pflanzen.webp")
path = concept / "arten/arten.webp"
if path.exists():
    species = Image.open(path)
else:
    species = Image.open(
        BytesIO(
            subprocess.check_output(
                [
                    "git",
                    "show",
                    "42c8cb5:_bmad-output/concept-art-welt/3d/arten/arten.webp",
                ]
            )
        )
    )
for num, ref in [
    ("01", board.crop((5, 5, 541, 437))),
    ("05", species.crop((1135, 51, 1414, 326))),
    ("11", board.crop((14, 463, 483, 924))),
]:
    if num == "01":
        ImageDraw.Draw(ref).rectangle(
            (435, 318, 535, 432), fill=ref.getpixel((402, 356))
        )
    if num == "11":
        ref = ref.crop((0, 0, 446, ref.height))
    path = folder / (num + "-Nah.webp")
    if not path.exists():
        continue
    view = Image.open(path)
    panel = Image.new("RGB", (1740, 828), "#fff5e7")
    ref = ref.resize(
        (538, round(ref.height * 538 / ref.width)), Image.Resampling.LANCZOS
    )
    panel.paste(ref, ((540 - ref.width) // 2, (828 - ref.height) // 2))
    panel.paste(view, (540, 0))
    panel.save(folder / (num + "-Vergleich.webp"), quality=94, method=6)

# Compare the two views of the same marsh with the approved painting.
if (folder / "Sumpf-Dach.webp").exists():
    landscape = Image.open(concept.parent / "17-sumpfland.webp")
    panel = Image.new("RGB", (2800, 1660), "#1c2020")
    draw = ImageDraw.Draw(panel)
    for i, (label, view) in enumerate(
        [
            ("17   Sumpfland · Vorlage", landscape),
            ("Dach · 12,13 m über dem Wasser", Image.open(folder / "Sumpf-Dach.webp")),
            ("Augenhöhe · 1,63 m über dem Ufer", Image.open(folder / "Sumpf.webp")),
            (
                "Ufer · Rosette, Kriechwurzel, Funkenmoos und Schiefer",
                Image.open(folder / "Ufer.webp"),
            ),
        ]
    ):
        x, y = i % 2 * 1400, i // 2 * 830
        draw.text((x + 14, y + 6), label, font=font, fill="#fdf1d9")
        panel.paste(view.resize((1396, 785), Image.Resampling.LANCZOS), (x + 2, y + 43))
    panel.save(folder / "Sumpf-Vergleich.webp", quality=94, method=6)


# Compare identical viewpoints with the previous forest.
def previous_view(name):
    version = "5eee28e:_bmad-output/pflanzen/bilder/" + name + ".webp"
    data = subprocess.run(
        ["git", "cat-file", "--filters", version], capture_output=True
    )
    if data.returncode or not data.stdout.startswith(b"RIFF"):
        return None
    return Image.open(BytesIO(data.stdout))


pairs = [("Sumpf-Dach", "Dach"), ("Sumpf", "Augenhöhe"), ("Ufer", "Ufer")]
old = [previous_view(name) for name, _ in pairs]
if all(old):
    panel = Image.new("RGB", (2600, 2331), "#191d1b")
    draw = ImageDraw.Draw(panel)
    for i, (name, label) in enumerate(pairs):
        for j, view in enumerate((old[i], Image.open(folder / (name + ".webp")))):
            x, y = j * 1300, i * 777
            draw.text(
                (x + 14, y + 8),
                label + (" · Dunkle Baumschicht" if j == 0 else " · Mit Goldschirmen"),
                font=font,
                fill="#fdf1d9",
            )
            panel.paste(
                view.resize((1296, 729), Image.Resampling.LANCZOS), (x + 2, y + 44)
            )
    panel.save(folder / "Sumpf-Vorher-Nachher.webp", quality=93, method=6)

if (folder / "25-Detail.webp").exists():
    panel = Image.new("RGB", (1928, 1284), "#191d1b")
    draw = ImageDraw.Draw(panel)
    for i, (num, title) in enumerate(
        [
            (19, "Rosette"),
            (21, "Kriechwurzel"),
            (23, "Funkenmoos"),
            (25, "Schieferbruch"),
        ]
    ):
        x, y = i % 2 * 964, i // 2 * 642
        draw.text((x + 14, y + 8), f"{num}   {title}", font=font, fill="#fdf1d9")
        panel.paste(Image.open(folder / f"{num}-Detail.webp"), (x + 2, y + 43))
    panel.save(folder / "Bodenschicht.webp", quality=95, method=6)
