"""Orthographic silhouettes from projected triangles of the assembled first reduction."""

from pathlib import Path
import numpy as np, cv2 as cv, sys, json
from PIL import Image, ImageDraw, ImageFont
import subprocess

cv.setNumThreads(3)
src = Path(__file__).resolve().parent
folder = src.parents[1] / "_bmad-output/pflanzen/bilder"
work = Path(sys.argv[1])
base = json.loads((src.parent / "export/plants/plants.json").read_text())
new = json.loads((work / "variants.json").read_text())
font = ImageFont.truetype(
    subprocess.check_output(["fc-match", "FreeSans:bold", "-f", "%{file}"], text=True),
    21,
)
sheet = Image.new("RGB", (2550, 14 * 220), "#f6efe0")
draw = ImageDraw.Draw(sheet)
index = 0
for n in range(1, 26):
    seen = []
    ids = [k for k, r in (base | new).items() if r["number"] == n]
    for j, key in enumerate(ids):
        x, y = index % 10 * 255, index // 10 * 220
        pts = np.load(work / (key + ".npy"))
        pts -= pts.min(axis=(0, 1))
        pts *= min(244 / pts[:, :, 0].max(), 177 / pts[:, :, 1].max())
        pts[:, :, 0] += (255 - pts[:, :, 0].max()) * 0.5
        pts[:, :, 1] = 183 - pts[:, :, 1]
        mask = np.zeros((185, 255), np.uint8)
        for tri in np.rint(pts).astype("int32"):
            cv.fillConvexPoly(mask, tri, 255)
        for prev, m in seen:
            iou = np.count_nonzero(m & mask) / np.count_nonzero(m | mask)
            if iou > 0.78:
                print(key, prev, round(iou, 2))
        seen.append((key, mask))
        sheet.paste((12, 13, 12), (x, y, x + 255, y + 185), Image.fromarray(mask))
        label = key[-3:] if key in new else "A" + str(j + 1)
        draw.text(
            (x + 122, y + 200),
            f"{n:02d} · {label}",
            font=font,
            anchor="mm",
            fill="#9a4c24" if key in new else "#34403b",
        )
        index += 1
assert index == 140
sheet.save(folder / "Umrisse.webp", lossless=True)
