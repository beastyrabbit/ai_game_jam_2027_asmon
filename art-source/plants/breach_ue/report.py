"""Audit the entire delivery and count each referenced texture only once."""

import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

root = Path(sys.argv[1])
docs = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen"


def load(key):
    return json.loads((root / (key + ".json")).read_text())


mats = load("Materials")
placements = load("Instances")
records = [load(k) for k in sorted(placements)]
seen = set()
maps = {}
for name, m in mats.items():
    maps[name] = 0
    for channel, file in m["maps"].items():
        assert file not in seen
        seen.add(file)
        with Image.open(root / file) as im:
            assert im.mode == ("RGBA" if channel == "ACTR" else "RGB")
            assert im.size == (m["size"],) * 2
            assert all(lo < hi for lo, hi in im.getextrema()), file
            if channel == "NormalDX":
                xyz = np.array(im)[::8, ::8].astype("f") / 127.5 - 1
                assert np.max(abs(np.linalg.norm(xyz, axis=-1) - 1)) < 0.015, file
        maps[name] += (root / file).stat().st_size
assert seen == {f.name for f in root.glob("*.png")}
assert set(mats) == {slot for d in records for slot in d["materials"]}


def count(d):
    return (
        d["A"]["bytes"],
        sum(l["bytes"] for l in d["B"]),
        sum(maps[k] for k in d["materials"]),
    )


lines = [
    "# Bruchstelle · Eingabedateien in Byte",
    "",
    "Die Kartenspalte enthält je Zeile alle referenzierten Texturen. Die Summe unten zählt jede Datei einmal. B umfasst alle gelieferten Detailstufen. Bei einem gemeinsamen Mesh verwenden A und B dieselbe Datei.",
    "",
    "| Modell | Plätze | A Dreiecke | B Dreiecke je Stufe | A FBX | B FBX | Karten |",
    "|---|---:|---:|---:|---:|---:|---:|",
]
for d in records:
    a, b, t = count(d)
    levels = " / ".join(str(l["triangles"]) for l in d["B"])
    lines.append(
        f"| {d['id']} | {d['instances']} | {d['A']['triangles']} | {levels} | {a} | {b} | {t} |"
    )
a, b, _ = np.sum([count(d) for d in records], axis=0)
data = sum(f.stat().st_size for f in root.glob("*.json"))
total = sum(f.stat().st_size for f in root.iterdir() if f.is_file())
t = sum(maps.values())
lines += [
    "",
    f"{sum(map(len, placements.values()))} Plätze. A hat {a} Byte Geometrie, B {b} Byte. Dazu kommen {t} Byte Karten und {data} Byte JSON. A allein mit allen JSON und Karten belegt {a + t + data} Byte, B {b + t + data} Byte. Das gemeinsame Paket enthält {total} Byte.",
    "",
]
for i in [-1, 0, 1, 2]:
    tris = sum(
        d["instances"]
        * (d["A"] if i < 0 else d["B"][min(i, len(d["B"]) - 1)])["triangles"]
        for d in records
    )
    lines.append(
        f"- {'A' if i < 0 else 'B' + str(i)} hat aufgestellt {tris} Dreiecke vor jeder Sichtprüfung."
    )
(docs / "bruchstelle-bytes.md").write_text("\n".join(lines) + "\n")
print(lines[-6:])
for group in [
    ["Stamm", "Wurzeln", "Pilze", "Flechten"],
    ["Nah_", "Adern", "Frucht", "Staude_"],
    ["Halm_", "Laub_", "Reisig", "Korn_"],
]:
    print(
        group,
        np.sum(
            [
                count(d)[:2]
                for d in records
                if any(d["id"].startswith(n) for n in group)
            ],
            axis=0,
        ),
    )
print("maps", maps)
if len(sys.argv) > 2:
    dest = Path(sys.argv[2])
    font = ImageFont.truetype("DejaVuSans.ttf", 35)
    for view in ["Auge", "ZweiMeter", "Bruch", "Blatt", "Kapsel", "Ganz"]:
        sheet = Image.new("RGB", (4320, 970), "#101618")
        draw = ImageDraw.Draw(sheet)
        for i, label in enumerate(
            ["Vorlage · Revision 02", "A · Nanite-Quelle", "B · LOD 0"]
        ):
            path = (
                docs / "bilder" / ("Bruchstelle-" + view + ".webp")
                if not i
                else dest / ("AB"[i - 1] + "-" + view + ".png")
            )
            with Image.open(path) as im:
                assert im.size == (1440, 900)
                sheet.paste(im, (1440 * i, 70))
            draw.text((1440 * i + 25, 12), label, font=font, fill="white")
        sheet.save(
            docs / "bilder" / ("UE-Probe-" + view + ".webp"), quality=95, method=5
        )
