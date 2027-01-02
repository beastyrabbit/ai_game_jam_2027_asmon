"""Present the family comparison at original resolution plus magnified silhouettes."""

from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import sys

out = Path(sys.argv[1])
docs = Path(__file__).resolve().parents[2] / "_bmad-output/gegner-3d"
sheet = Image.new("RGB", (968, 440), "#171618")
draw = ImageDraw.Draw(sheet)
font = ImageFont.truetype("DejaVuSans.ttf", 16)
draw.text(
    (18, 10), "Kernwald   /   50 m   /   Originalpixel", fill="#ead4b5", font=font
)
draw.text((18, 241), "Umriss   /   2×", fill="#ead4b5", font=font)
for i, (folder, label) in enumerate(
    [
        ("rangeRunner", "Läufer"),
        ("Elder", "Alter Läufer"),
        ("rangeSpitter", "Spucker"),
        ("Caustic", "Ätzspucker"),
    ]
):
    x = 8 + i * 240
    frame = Image.open(out / folder / "field.webp")
    sheet.paste(frame.crop((1250, 595, 1486, 746)), (x, 40))
    draw.text((x + 118, 211), label, font=font, fill="#f3e8d8", anchor="mm")
    mask = Image.open(out / folder / "50.png").getchannel("A")
    left, top, right, bottom = mask.getbbox()
    mask = mask.crop((left, top, right, bottom))
    mask = mask.resize((2 * mask.width, 2 * mask.height))
    print(folder, right - left, bottom - top)
    sheet.paste(
        "#f3e8d8",
        (x + 118 - mask.width // 2, 420 - mask.height, x + 118 + mask.width // 2, 420),
        mask,
    )
sheet.save(docs / "staerkere-50m.webp", lossless=True)
