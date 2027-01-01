"""Sixteen local directions for each of the nine forms. Match WaldBild.hlsl."""

from pathlib import Path
from PIL import Image, ImageFilter
import sys, ctypes, json
from functools import lru_cache
import numpy as np

cache = Path(sys.argv[1])
root = Path(__file__).resolve().parents[2] / "export/plants"
out = root / "hain"
read = lambda p: json.loads(p.read_text())
forms = read(out / "Formen.json")
profiles = read(out / "Rinde.json")
draw = ctypes.CDLL(str(cache / "raster.so")).draw
P = ctypes.c_void_p
I = ctypes.c_int
draw.argtypes = [I, I, P, P, I, I, P, P, P]
draw.restype = None


@lru_cache(None)
def texture(k):
    path = {
        "Bueschel": "benchmark/T_Bueschel.png",
        "Wetland": "T_Wetland.png",
        "Honig": "detail/T_Krone.png",
        "Krone": "detail/T_Krone.png",
    }.get(k, "detail/T_Rinde_Farbe.png")
    img = np.array(Image.open(root / path).convert("RGBA"))
    if k in profiles:
        img[:, :, :3] = np.clip(
            img[:, :, :3] * np.array(profiles[k]["tint"]) ** (1 / 2.2), 0, 255
        )
    if k == "Honig":
        leaves = img[:, img.shape[1] // 4 :]
        tint = read(root / "living/Baeume.json")["leafTint"]["Honig"]
        leaves[:, :, :3] = np.clip(
            leaves[:, :, 1:2] * np.array(tint) ** (1 / 2.2), 0, 255
        )
    return img


def frame(groups, j, n, width, bottom):
    buf = np.zeros((n, n, 4), "uint8")
    depth = np.full((n, n), -1e9, "f")
    a = j * np.pi / 8
    c, s = np.cos(a), np.sin(a)
    for v, img in groups:
        q = v.copy()
        q[:, 0] = (c * v[:, 0] + s * v[:, 1] + width * 0.5) * n / width
        q[:, 1] = (bottom + width - v[:, 2]) * n / width
        q[:, 2] = s * v[:, 0] - c * v[:, 1]
        idx = np.arange(len(q), dtype="i")
        draw(
            n,
            len(idx) // 3,
            q.ctypes.data,
            idx.ctypes.data,
            img.shape[1],
            img.shape[0],
            img.ctypes.data,
            buf.ctypes.data,
            depth.ctypes.data,
        )
    return Image.fromarray(buf)


pitch = 160
sheet = Image.new("RGBA", (pitch * 12, pitch * 12))
examples = Image.new("RGB", (5 * pitch, 9 * pitch), (27, 39, 50))
atlas = {}
for pair, (tag, r) in enumerate(forms.items()):
    layers = []
    for l in range(4):
        with np.load(cache / (tag + str(l) + ".npz")) as f:
            layers.append(
                [(f[k], texture(r["family"] if k == "Rinde" else k)) for k in f.files]
            )
    points = np.concatenate([v[:, :3] for g in layers for v, img in g])
    width = float(
        max(np.linalg.norm(points[:, :2], axis=1).max() * 2, np.ptp(points[:, 2]))
        * 1.12
    )
    bottom = float((points[:, 2].max() + points[:, 2].min() - width) / 2)
    errors = []
    for j in range(16):
        frames = [
            frame(g, j, pitch * 2, width, bottom).resize(
                (pitch, pitch), Image.Resampling.LANCZOS
            )
            for g in layers
        ]
        pic = frames[-1]
        alpha = pic.getchannel("A")
        bbox = alpha.point(lambda x: 255 if x >= 128 else 0).getbbox()
        assert bbox and min(bbox[:2]) >= 4 and max(bbox[2:]) <= pitch - 4, (
            tag,
            j,
            bbox,
        )
        padded = pic.filter(ImageFilter.MaxFilter(5))
        padded.paste(pic, mask=alpha)
        padded.putalpha(alpha)
        row, col = divmod(pair * 16 + j, 12)
        sheet.paste(padded, (pitch * col, pitch * row))
        masks = [np.array(im)[:, :, 3] >= 128 for im in frames]
        errors.append(
            [1 - (a & b).sum() / (a | b).sum() for a, b in zip(masks, masks[1:])]
        )
        if j == 1:
            for i, im in enumerate(frames + [padded]):
                examples.paste(im, (i * pitch, pair * pitch), im.getchannel("A"))
    atlas[tag] = dict(
        pair=pair,
        widthCm=round(width, 3),
        bottomCm=round(bottom, 3),
        maxMaskDifference=np.max(errors, axis=0).round(4).tolist(),
    )
    print(tag, atlas[tag], flush=True)
sheet.save(out / "T_Hain.png")
examples.save(
    root.parents[2] / "_bmad-output/pflanzen/bilder/Hain-Stufen.webp", quality=96
)
(out / "Fern.json").write_text(json.dumps(atlas, indent=2) + "\n")
