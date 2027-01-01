"""One contact sheet per set. Use close-ups for the smallest models."""

from pathlib import Path
import json
import subprocess
from PIL import Image, ImageDraw, ImageFont

src = Path(__file__).resolve().parent
folder = src.parents[1] / "_bmad-output/pflanzen/bilder"
species = {
    s["number"]: s for s in json.loads((src / "species.json").read_text()) if s["sheet"]
}
font = ImageFont.truetype(
    subprocess.check_output(["fc-match", "FreeSans:bold", "-f", "%{file}"], text=True),
    27,
)
for group, ids in enumerate(
    ((3, 4, 6, 7), (10, 12, 13, 14), (15, 16, 17, 18), (20, 22, 24)), 1
):
    sheet = Image.new("RGB", (1712, 1200), "#1c2020")
    draw = ImageDraw.Draw(sheet)
    for i, num in enumerate(ids):
        spec = species[num]
        label = f"{num:02d}-{spec['family']}"
        if group == 4:
            label = f"{num:02d}-Detail"
        path = folder / (label + ".png")
        view = Image.open(path if path.exists() else path.with_suffix(".webp"))
        x, y = i % 2 * 856, i // 2 * 600
        if group == 4 and i == 2:
            x = 428
        name = (
            spec["family"]
            .replace("Roeh", "Röh")
            .replace("Hae", "Hä")
            .replace("Tuer", "Tür")
            .replace("Sae", "Sä")
            .replace("fae", "fä")
        )
        measure = "Ausdehnung" if num >= 21 else "Höhe"
        size = str(spec["height"]).replace(".", ",")
        draw.text((x + 15, y + 9), f"{num:02d}", font=font, fill="#f7be70")
        draw.text(
            (x + 70, y + 9), f"{name} · {measure} {size} m", font=font, fill="#fff2dc"
        )
        view.thumbnail((850, 550), Image.Resampling.LANCZOS)
        sheet.paste(
            view, (x + (856 - view.width) // 2, y + 45 + (550 - view.height) // 2)
        )
    sheet.save(folder / f"Gruppe-{group}.webp", quality=94, method=6)
