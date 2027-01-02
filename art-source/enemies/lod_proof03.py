"""Measure silhouette changes between pairs of imported skeletal meshes."""

from pathlib import Path
import json, sys
from PIL import Image, ImageDraw, ImageFont
import numpy as np, cv2

cv2.setNumThreads(1)
src = Path(sys.argv[1])
repo = Path(__file__).resolve().parents[2]
layered = "04" in sys.argv
name = "Runner04" if layered else "RunnerUE03"
prefix = "laeufer-04" if layered else "laeufer-ue"
root = repo / "art-source/export/enemies" / name
doc = repo / "_bmad-output/gegner-3d"
meta = json.loads((root / (name + ".json")).read_text())
poses = [np.load(src / f"LOD{i}.npz") for i in range(4)]
font = ImageFont.truetype("DejaVuSans.ttf", 24)
small = ImageFont.truetype("DejaVuSans.ttf", 19)
sheet = Image.new("RGB", (1584, 1368), "#151c1b")
draw = ImageDraw.Draw(sheet)
for i, (lod, total) in enumerate(meta["lods"].items()):
    x, y = 16 + (i % 2) * 784, 12 + (i // 2) * 678
    draw.text(
        (x + 15, y + 9),
        f"{lod}    /    {total:,} Dreiecke    ·    6 m".replace(",", "."),
        fill="#f3ead4",
        font=font,
    )
    shot = Image.open(src / (lod + ".png")).convert("RGBA")
    assert shot.size == (768, 608)
    box = shot.getchannel("A").getbbox()
    assert box[0] > 0 and box[1] > 0 and box[2] < 768 and box[3] < 608, box
    ground = Image.new("RGB", shot.size, "#283432")
    ground.paste(shot, mask=shot.getchannel("A"))
    sheet.paste(ground, (x, y + 51))
sheet.save(doc / f"{prefix}-stufen.webp", quality=95, method=5)


def unit(x):
    return x / np.linalg.norm(x)


def mask(pose, clip, axis, distance):
    # Project onto a central crop at twice the target pixel density.
    d = unit(np.array(axis, dtype=float))
    right = unit(np.cross([0, 0, 1], d))
    up = np.cross(d, right)
    x, y, z = ((pose[clip] - [0, 0, 72]) @ np.stack([right, -up, d], 1)).T
    focal = 1920 / np.tan(np.radians(40))
    pts = np.round(
        np.stack([x, y], 1) * focal / (distance * 100 - z[:, None]) + [960, 760]
    ).astype("i")
    assert pts.min() > 0 and pts[:, 0].max() < 1920 and pts[:, 1].max() < 1520
    img = np.zeros((1520, 1920), "uint8")
    for tri in pts[pose["faces"]]:
        cv2.fillConvexPoly(img, tri, 1)
    return img


def error(a, b):
    # Distance of the old edge from the new one and vice versa, including holes.
    kernel = np.ones((3, 3), "uint8")
    ea = a - cv2.erode(a, kernel)
    eb = b - cv2.erode(b, kernel)

    def directed(old, new):
        return cv2.distanceTransform(1 - new, cv2.DIST_L2, 5)[old != 0] / 2

    delta = np.r_[directed(ea, eb), directed(eb, ea)]
    lost = cv2.distanceTransform(1 - b, cv2.DIST_L2, 5)[a != 0].max() / 2
    gained = cv2.distanceTransform(1 - a, cv2.DIST_L2, 5)[b != 0].max() / 2
    return dict(
        max_uncovered_px=round(float(max(lost, gained)), 2),
        changed_percent=round(100 * float((a ^ b).sum()) / int((a | b).sum()), 2),
        edge_px_p95=round(float(np.quantile(delta, 0.95)), 2),
        edge_px_max=round(float(delta.max()), 2),
    )


views = {"front": [1, 0, 0.25], "side": [0, 1, 0.25], "diagonal": [388, 371, 153]}
report = dict(
    horizontal_fov_deg=80,
    width_px=1920,
    frames={"Idle": 0, "ChargeRun": 5, "Death": 15},
    views=views,
    vertices=[len(p["Idle"]) for p in poses],
    transitions=[],
)
board = Image.new("RGB", (1540, 728), "#141b19")
draw = ImageDraw.Draw(board)
draw.text(
    (26, 20),
    "Umriss beim Wechsel    /    1920 × 1080    ·    80° horizontal",
    font=font,
    fill="#f3ead4",
)
for i, dist in enumerate([6, 14, 30]):
    result = dict(before=i, after=i + 1, distance_m=dist, samples={})
    for clip in report["frames"]:
        for label, axis in views.items():
            a, b = [mask(p, clip, axis, dist) for p in poses[i : i + 2]]
            result["samples"][clip + "_" + label] = error(a, b)
            if clip == "Idle" and label == "diagonal":
                image = np.array(
                    [[40, 52, 50], [238, 153, 67], [102, 216, 231], [163, 171, 153]],
                    "uint8",
                )[a + 2 * b]
                y, x = np.nonzero(a | b)
                tile = Image.fromarray(
                    image[y.min() - 12 : y.max() + 13, x.min() - 12 : x.max() + 13]
                )
                tile = tile.resize(
                    (round(tile.width / 2), round(tile.height / 2)),
                    Image.Resampling.LANCZOS,
                )
                cx = [365, 960, 1351][i]
                board.paste(tile, (cx - tile.width // 2, 374 - tile.height // 2))
                draw.text(
                    (cx, 86),
                    f"LOD{i} → LOD{i + 1}     ·     {dist} m",
                    fill="#eee6ce",
                    font=font,
                    anchor="mm",
                )
    report["transitions"].append(result)
    print(
        i,
        dist,
        max(r["changed_percent"] for r in result["samples"].values()),
        max(r["edge_px_p95"] for r in result["samples"].values()),
        max(r["edge_px_max"] for r in result["samples"].values()),
    )
for x, text, color in [
    (34, "Gemeinsam", "#a3ab99"),
    (282, "Nur nähere Stufe", "#ee9943"),
    (594, "Nur fernere Stufe", "#66d8e7"),
]:
    draw.rectangle((x, 666, x + 24, 690), fill=color)
    draw.text((x + 38, 666), text, font=small, fill="#e1dfce")
board.save(doc / f"{prefix}-wechsel.webp", quality=96, method=5)
(root / "transitions.json").write_text(json.dumps(report, indent=2) + "\n")
