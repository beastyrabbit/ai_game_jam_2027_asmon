"""One sheet per camera. No retouching or recolouring of the Cycles frames."""

from pathlib import Path
import subprocess, sys
from PIL import Image, ImageDraw, ImageFont

source = Path(sys.argv[1])
out = Path(__file__).resolve().parents[3] / "_bmad-output/pflanzen/bilder"
font = ImageFont.truetype(
    subprocess.check_output(
        ["fc-match", "-f", "%{file}", "FreeSans:style=Bold"]
    ).decode(),
    30,
)
for view, title in [("Ufer", "Augenhöhe"), ("Wurzel", "Nahaufnahme")]:
    sheet = Image.new("RGB", (2188, 1220), "#131919")
    draw = ImageDraw.Draw(sheet)
    for name, x, y, w, label in [
        ("new", 16, 52, 1440, title + "   /   Neu"),
        ("old", 1472, 52, 700, "Bisherige Modelle"),
        ("clay", 1472, 644, 700, "Formen ohne Farbe"),
    ]:
        im = Image.open(source / (view + name + ".png")).convert("RGB")
        assert im.width * 4 == im.height * 5
        if name == "clay":
            im = im.convert("L").convert("RGB")
        if name == "new":
            assert im.size == (1440, 1152)
            draw.text((x, 11), label, font=font, fill="#ecede7")
        else:
            im = im.resize((w, w * 4 // 5), Image.Resampling.LANCZOS)
            draw.text(
                (x, y - 31), label, font=font.font_variant(size=24), fill="#cdd3ca"
            )
        sheet.paste(im, (x, y))
    sheet.save(out / (view + "-Studie.webp"), quality=96, method=6)
