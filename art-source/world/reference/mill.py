"""One trim sheet for the field equipment. Colour and height/roughness/metal."""

from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

DEST = Path(__file__).resolve().parents[2] / "export/world/service"
N = 256
# Name, sRGB, roughness, metal
stock = {
    "Casting": ((64, 72, 76), 163, 176),
    "Parker": ((44, 49, 47), 174, 155),
    "Vermilion": ((147, 56, 31), 191, 0),
    "Bone": ((180, 169, 143), 187, 0),
    "Stripe": ((186, 126, 40), 183, 0),
    "Bright": ((143, 144, 135), 116, 232),
    "Boot": ((29, 27, 24), 218, 0),
    "Brass": ((170, 125, 69), 134, 222),
    "Burnt": ((42, 37, 35), 201, 117),
    "Grease": ((41, 35, 27), 112, 107),
    "Duck": ((117, 44, 28), 239, 0),
    "Lint": ((209, 197, 158), 246, 0),
    "Locker": ((74, 83, 74), 191, 12),
    "Tag": ((195, 177, 128), 228, 0),
    "Order": ((191, 176, 145), 227, 0),
    "Badge": ((37, 45, 46), 172, 84),
}
letters = {
    "A": "25755",
    "B": "65656",
    "C": "34443",
    "D": "65556",
    "E": "74647",
    "F": "74644",
    "G": "34553",
    "H": "55755",
    "I": "72227",
    "J": "11152",
    "K": "55655",
    "L": "44447",
    "M": "57755",
    "N": "57775",
    "O": "25552",
    "P": "65644",
    "Q": "25573",
    "R": "65655",
    "S": "34216",
    "T": "72222",
    "U": "55557",
    "V": "55552",
    "W": "55775",
    "X": "55255",
    "Y": "55222",
    "Z": "71247",
    "0": "75557",
    "1": "26227",
    "2": "71247",
    "3": "71217",
    "4": "55711",
    "5": "74617",
    "6": "64757",
    "7": "71122",
    "8": "75757",
    "9": "75713",
    "-": "00700",
    " ": "00000",
}


def ticket(kind):
    im = Image.new("RGB", (N, N), stock[kind][0])
    draw = ImageDraw.Draw(im)
    ink = (55, 48, 37)
    red = (144, 45, 23)

    def line(x, y, s, size, col=ink):
        for i, ch in enumerate(s):
            for j, row in enumerate(letters[ch]):
                for k in range(3):
                    if int(row) & (4 >> k):
                        a, b = x + (4 * i + k) * size, y + j * size
                        draw.rectangle((a, b, a + size - 1, b + size - 1), fill=col)

    if kind == "Badge":
        draw.rounded_rectangle((10, 10, 245, 245), 13, outline=(199, 165, 90), width=4)
        line(29, 35, "POST 07", 7, (205, 193, 153))
        line(31, 96, "142", 17, (229, 199, 124))
        line(35, 205, "FIRE WATCH", 4, (193, 186, 145))
    else:
        draw.rectangle((11, 11, 245, 245), outline=ink, width=3)
        line(23, 24, "RELIEF" if kind == "Tag" else "RETURN", 8, red)
        draw.line((12, 76, 244, 76), fill=ink, width=3)
        for j, s in enumerate(
            ["FIELD LOT  047", "CARTRIDGE   12", "DRESSING    03", "TENDER  -  209"]
            if kind == "Tag"
            else ["FOR THE WATCH", "CLEAN AND OIL", "COUNT   06 06", "SEAL  -  142"]
        ):
            line(20, 88 + j * 26, s, 3)
            draw.line((15, 108 + j * 26, 237, 108 + j * 26), fill=ink)
        line(18, 204, "A-113", 5)
        draw.ellipse((174, 178, 231, 236), outline=red, width=4)
        line(189, 197, "07", 4, red)
    return np.asarray(im, dtype=float)


def tile(key, rng):
    colour, r, m = stock[key]

    def noise(size):
        return np.array(
            Image.fromarray(rng.standard_normal((size, size)).astype("f")).resize(
                (N, N), Image.Resampling.BICUBIC
            )
        )

    y, x = np.mgrid[:N, :N]
    edge = np.minimum.reduce([x, y, N - 1 - x, N - 1 - y])
    grain, chip, dust, cloud = noise(256), noise(92), noise(27), noise(6)
    base = np.full((N, N, 3), colour, float)
    rough = np.full((N, N), r, float)
    metal = np.full_like(rough, m)
    ao = 244 - 23 * np.exp(-edge / 11)
    height = 0.5 * grain
    if key in ("Tag", "Order", "Badge"):
        base = ticket(key)
        height += 0.2 * chip
    elif key in ("Lint", "Duck"):
        weave = (np.sin(2.07 * x) + np.cos(2.07 * y)) * 4 + 2 * np.sin(
            0.8 * x + 0.7 * y
        )
        base += (weave + cloud * 4)[:, :, None]
        height += weave
    elif key == "Boot":
        base += (1.2 * chip + 4 * np.sin(y * 0.62))[:, :, None]
        height += 2 * np.sin(y * 0.62)
    else:
        painted = key in ("Vermilion", "Bone", "Stripe", "Locker")
        machined = key in ("Bright", "Brass", "Grease", "Burnt")
        abrasion = Image.new("L", (N, N))
        pen = ImageDraw.Draw(abrasion)
        for _ in range(52):
            i, j = rng.integers(0, N, 2)
            pen.line(
                (i, j, i + rng.integers(-22, 19), j + rng.integers(-7, 8)),
                fill=int(rng.integers(35, 211)),
            )
        scratch = np.array(abrasion) / 255
        rim = edge + 1.6 * grain + 2.55 * chip + 3.4 * dust + 2 * cloud
        worn = np.maximum(np.clip((6 - rim) / 3, 0, 1), scratch)
        brushed = rng.normal(size=(N, 1)) * 3 if machined else 0
        base += (chip * 1.6 + grain * 1.8 + brushed + cloud * 2)[:, :, None]
        if painted:
            rust = np.maximum(
                np.clip((10 - rim) / 4, 0, 1),
                np.clip((dust + chip * 0.5 - 2.27) * 3, 0, 1),
            )
            base += (np.array([104, 56, 32]) - base) * rust[:, :, None]
            height -= rust * 10
            metal += worn * 180
        else:
            worn *= 0.48
            height += chip * 0.9
        base += (np.array((143, 140, 126)) - base) * worn[:, :, None]
        rough -= worn * 52
        height -= scratch * 8
        if key == "Burnt":
            soot = np.clip((x - 140 + 8 * cloud + chip * 4) / 97, 0, 1)
            base *= 1 - soot[:, :, None] * 0.78
            rough += soot * 31
        if key == "Grease":
            base += (6 * np.sin(x * 0.18 + cloud) + 4 * chip)[:, :, None]
        if key == "Casting":
            height += 1.2 * grain
    dirt = np.clip((14 - edge + cloud * 3 + chip * 2) / 15, 0, 1)
    base += ((cloud * 3 + grain * 1.8 + chip) * 0.85)[:, :, None]
    base += (np.array([105, 83, 57]) - base) * dirt[:, :, None] * 0.22
    rough += chip * 3 + cloud * 3 + dirt * 14
    base *= (ao / 244)[:, :, None]

    def pack(arr, q):
        return np.clip(np.round(arr / q) * q, 0, 255).astype("uint8")

    return (
        pack(base, 3),
        pack(np.stack([128 + height * 4, rough, metal], axis=-1), 5),
    )


def bake():
    rng = np.random.default_rng(907)
    tiles = [tile(k, rng) for k in stock]
    for i, channel in enumerate(("Mill_C", "H_Mill")):
        arr = np.vstack(
            [np.hstack([tile[i] for tile in tiles[j : j + 4]]) for j in range(0, 16, 4)]
        )
        im = Image.fromarray(arr).quantize(256, dither=Image.Dither.NONE)
        im.save(DEST / (channel + ".png"), compress_level=9)


if __name__ == "__main__":
    bake()
