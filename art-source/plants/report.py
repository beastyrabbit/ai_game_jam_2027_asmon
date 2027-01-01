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
data = read(out / "plants.json")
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
sizes = {
    k: sum(f.stat().st_size for f in out.glob(p))
    for k, p in [
        ("Teile", "parts/*.fbx"),
        ("Fernformen", "far/*.fbx"),
        ("Fertigmodelle", "*.fbx"),
        ("Farbe und Relief", "*.png"),
        ("Bauanleitungen", "plants.json"),
    ]
}
rows += (
    ["", "## Gesamter Export", ""]
    + [f"- {k} {v} Byte" for k, v in sizes.items()]
    + [
        "",
        f"Zusammen {sum(sizes.values())} Byte vor dem Unreal-Import. Der Ausbau auf 240 Einträge bei unveränderter Bibliothek und gleichem mittlerem JSON-Verbrauch ergäbe rechnerisch {round((sum(sizes.values()) + sizes['Bauanleitungen'] * (240 / len(data) - 1)) / 1e6, 2)} MB. Neue Teile, zusätzliche Familien und weitere Fertigmodelle kommen hinzu. Diese Hochrechnung misst weder die Größe des Spiels noch die Bildrate.",
    ]
)
(docs / "messwerte.md").write_text("\n".join(rows) + "\n")
for p in (docs / "bilder").glob("*.png"):
    Image.open(p).convert("RGB").save(p.with_suffix(".webp"), quality=92, method=6)

# Numbered contact sheet with the same 1.80 m figure in every frame.
from PIL import ImageDraw, ImageFont
import subprocess

folder = docs / "bilder"
names = sorted(folder.glob("[0-9][0-9]-*.webp"))
if len(names) == 25:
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
