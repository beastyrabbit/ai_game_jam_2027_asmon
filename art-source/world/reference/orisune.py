"""Orisune. Soften the eight original contours for both the globe and gallery."""

from itertools import pairwise
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SHORES = [
    [
        [31, 117],
        [96, 53],
        [159, 87],
        [229, 50],
        [279, 82],
        [327, 103],
        [354, 167],
        [280, 193],
        [268, 260],
        [235, 279],
        [210, 231],
        [167, 213],
        [147, 171],
        [78, 167],
    ],
    [
        [280, 278],
        [341, 239],
        [397, 286],
        [357, 334],
        [365, 397],
        [298, 465],
        [270, 416],
        [253, 342],
        [225, 317],
    ],
    [
        [434, 131],
        [478, 87],
        [568, 113],
        [642, 63],
        [748, 79],
        [786, 120],
        [895, 129],
        [910, 190],
        [814, 179],
        [778, 212],
        [713, 237],
        [685, 295],
        [626, 240],
        [602, 178],
        [561, 213],
        [495, 180],
        [490, 149],
    ],
    [
        [532, 326],
        [565, 301],
        [619, 333],
        [662, 395],
        [594, 458],
        [529, 415],
        [477, 420],
        [446, 375],
    ],
    [
        [758, 347],
        [820, 284],
        [881, 327],
        [931, 390],
        [903, 452],
        [844, 422],
        [802, 441],
        [799, 399],
    ],
    [[107, 311], [152, 286], [166, 305], [134, 335], [89, 341]],
    [[377, 87], [417, 59], [442, 77], [413, 104]],
    [[706, 368], [727, 358], [736, 401], [708, 396]],
]
DEST = Path(__file__).resolve().parents[2] / "export/world/passage"


def polygons():
    for coast in SHORES:
        # Keep the landmarks and round the corners at a continental scale.
        poly = coast
        for _ in range(3):
            poly = [
                ((1 - f) * x + f * u, (1 - f) * y + f * v)
                for (x, y), (u, v) in pairwise(poly + poly[:1])
                for f in (0.19, 0.81)
            ]
        yield poly


def locker_finish():
    # One 1K sheet. The lower half is a folded steel door. Use the other
    # half for the number plate and the inspection card, drawn as vectors.
    rng = np.random.default_rng(413)
    y, x = np.indices((512, 1024), dtype="f")

    def grain(n):
        return np.asarray(
            Image.fromarray(rng.normal(size=(n, n * 2)).astype("f")).resize((1024, 512))
        )

    medium = grain(42)
    tiny = grain(310)
    edge = np.minimum.reduce([x, 1023 - x, y * 2, 1022 - 2 * y])
    wear = np.clip((12 + 5 * medium + 4 * tiny + 6 * grain(9) - edge) / 6, 0, 1)
    contact = np.exp(-(((x - 841) / 111) ** 2 + ((y - 260) / 104) ** 2))
    base = (
        np.array([62, 86, 94])
        + (6 * grain(7) + 2.5 * medium + 2 * tiny - 14 * contact)[:, :, None]
    )
    rust = np.array([111, 68, 42]) + (19 * tiny + 20 * medium)[:, :, None]
    metal = np.where((edge < 5 + 3 * tiny)[:, :, None], [161, 161, 146], rust)
    coat = base * (1 - wear[:, :, None]) + metal * wear[:, :, None]
    sheet = Image.new("RGB", (1024, 1024))
    sheet.paste(Image.fromarray(np.uint8(np.clip(coat, 0, 255))), (0, 512))
    label = Image.new("RGB", (2048, 1024), "#17232b")
    d = ImageDraw.Draw(label)
    ivory = "#f7e4b7"
    d.rounded_rectangle((36, 32, 2012, 475), 28, outline=ivory, width=9)
    strokes = {
        "1": [[(0.17, 0.23), (0.53, 0), (0.53, 1)], [(0.12, 1), (0.98, 1)]],
        "4": [[(0.76, 1), (0.76, 0), (0.05, 0.69), (1, 0.69)]],
        "2": [
            [
                (0.05, 0.2),
                (0.18, 0.03),
                (0.8, 0.03),
                (0.96, 0.18),
                (0.96, 0.37),
                (0.06, 0.9),
                (0.06, 1),
                (0.99, 1),
            ]
        ],
        "P": [[(0, 1), (0, 0), (0.8, 0), (1, 0.15), (1, 0.39), (0.8, 0.55), (0, 0.55)]],
        "O": [
            [
                (0, 0.16),
                (0.17, 0),
                (0.83, 0),
                (1, 0.16),
                (1, 0.84),
                (0.83, 1),
                (0.17, 1),
                (0, 0.84),
                (0, 0.16),
            ]
        ],
        "S": [
            [
                (0.98, 0.02),
                (0.13, 0.02),
                (0, 0.14),
                (0, 0.39),
                (0.16, 0.5),
                (0.86, 0.5),
                (1, 0.64),
                (1, 0.86),
                (0.84, 1),
                (0, 1),
            ]
        ],
        "T": [[(0, 0), (1, 0)], [(0.5, 0), (0.5, 1)]],
        "7": [[(0, 0), (1, 0), (0.34, 1)]],
    }
    for txt, x0, y0, height in [
        ("POST", 137, 116, 132),
        ("07", 276, 301, 96),
        ("142", 870, 90, 313),
    ]:
        for i, k in enumerate(txt):
            for path in strokes["O" if k == "0" else k]:
                d.line(
                    [
                        (x0 + height * (i * 0.99 + 0.65 * u), y0 + height * v)
                        for u, v in path
                    ],
                    fill=ivory,
                    width=int(height * 0.117),
                    joint="curve",
                )
    d.rectangle((0, 512, 2048, 1024), fill="#c4b799")
    for i in range(9):
        d.line((54, 554 + 47 * i, 1994, 554 + 47 * i), fill="#463d35", width=4)
        for j in range(12):
            xx = 55 + j * 162
            d.line((xx, 554, xx, 930), fill="#564433", width=4)
            if i < 8 and rng.random() < 0.78:
                d.line(
                    (xx + 15, 574 + i * 47, xx + rng.integers(30, 151), 571 + i * 47),
                    fill="#373630",
                    width=10,
                )
    sheet.paste(label.resize((1024, 512), Image.Resampling.LANCZOS))
    sheet.save(DEST / "Locker_C.png", compress_level=9)


def build():
    land = Image.new("L", (1920, 1080))
    draw = ImageDraw.Draw(land)
    for poly in polygons():
        draw.polygon([(2 * x, 2 * y) for x, y in poly], fill=255)
    land = land.resize((960, 540), Image.Resampling.LANCZOS)
    mask = np.array(land, dtype="f") / 255
    rng = np.random.default_rng(551)

    def noise(n):
        return np.asarray(
            Image.fromarray(rng.normal(size=(n, 2 * n)).astype("f")).resize(land.size)
        )

    h = sum(noise(k) * (0.49**i) for i, k in enumerate([8, 24, 52, 94, 180, 422]))
    shelf = np.asarray(land.filter(ImageFilter.GaussianBlur(10)), dtype="f") / 255
    water = (
        np.array([19, 49, 66])
        + shelf[:, :, None] * [47, 123, 118]
        + h[:, :, None] * [5, 9, 13]
    )
    soil = np.array([79, 112, 86]) + np.clip(h[:, :, None] + 0.75, 0, 2.4) * [
        42,
        24,
        10,
    ]
    rock = np.clip(h - 1.6, 0, 1)[:, :, None]
    soil = soil * (1 - rock) + rock * [225, 219, 177]
    color = water * (1 - mask[:, :, None]) + soil * mask[:, :, None]
    # The long central bay faces the approach. Its pale shelf and ochre
    # beaches are the common landmark on the two projections.
    y, x = np.indices(mask.shape)
    focus = np.exp(-(((x - 508) / 141) ** 2) - ((y - 202) / 88) ** 2)
    beach = np.clip((0.56 - abs(shelf - 0.5)) * 1.91, 0, 1) * (0.34 + 0.66 * focus)
    color = color * (1 - beach[:, :, None]) + beach[:, :, None] * [250, 192, 103]
    color += ((1 - mask) * focus * np.clip(shelf * 3, 0, 1))[:, :, None] * [0, 48, 57]
    seaice = np.clip((np.abs(np.arange(540)[:, None] - 270) - 222 + 6 * h) / 30, 0, 1)[
        :, :, None
    ]
    color = color * (1 - seaice) + seaice * [181, 209, 204]
    DEST.mkdir(exist_ok=True)
    Image.fromarray(np.uint8(np.clip(color, 0, 255))).save(
        DEST / "Orisune_C.png", compress_level=9
    )


if __name__ == "__main__":
    build()
    locker_finish()
