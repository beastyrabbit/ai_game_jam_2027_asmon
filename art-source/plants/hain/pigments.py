"""Generate padded organ studies in growth coordinates and DirectX tangent normals."""

from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

dest = Path(__file__).resolve().parents[2] / "export/plants/hain"
rng = np.random.default_rng(81529)


def field(n, m=None):
    return np.asarray(
        Image.fromarray(rng.standard_normal((m or n, n)).astype("f")).resize(
            (size, size), Image.Resampling.BICUBIC
        )
    )


def maps(key, colors, height, rough):
    dy, dx = np.gradient(height)
    normal = np.dstack((-dx, -dy, np.ones_like(dx)))
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    for suffix, data in [
        ("", np.dstack((colors, rough))),
        ("_NormalDX", 127.5 + 127.5 * normal),
    ]:
        Image.fromarray(np.uint8(np.clip(data, 0, 255))).save(
            dest / (key + suffix + ".png")
        )


def organ(i):
    y, x = (np.indices((size, size)) + 0.5) / size
    y = 1 - y
    grain = field(215)
    cloud = field(6) + 0.46 * field(23) + 0.23 * field(72)
    warp = field(9, 5) * 0.006
    w = abs(x - 0.5 + warp)

    def line(z, width):
        return np.exp(-((z / width) ** 2))

    def rib(z, width):
        return line(np.sin(np.pi * z), width)

    fleck = np.clip((field(105) + 0.42 * cloud - 1.42) * 2, 0, 1)
    stalk = line(w, 0.014)
    veins = rib((y - 0.43 * w - 0.37 * w * w + warp) * 13, 0.24)
    fibers = rib(61 * (x + warp - 0.06 * y**2), 0.43)
    light = 0.63 + 0.42 * y + 0.07 * cloud + 0.035 * grain
    accent = veins * 0.54 + stalk + fleck * 0.44
    relief = veins * 0.64 + stalk * 2 + fibers * 0.21
    hue = (34, 27, -16)
    gloss = 151
    if i in (0, 1, 2, 3):
        accent += line(w, 0.044) * 0.25 + fibers * 0.15
        light += 0.17 * np.sin(78 * (y - 0.52 * w + warp)) + 0.13 * w
        if i == 1:
            accent += rib(17 * (x + warp), 0.3) * 0.65
        if i == 2:
            accent += line(y - 0.88 - 0.045 * cloud, 0.035)
            hue = (53, 20, -7)
        if i == 3:
            hue = (16, 34, 26)
    elif i in (4, 5, 6, 7, 8, 9):
        phase = x + warp + 0.026 * np.sin(6 * y)
        flutes = rib(phase * (9 + i % 4), 0.27)
        border = line(y - 0.94 - 0.012 * cloud, 0.019)
        stars = line(np.sin(phase * 30 * np.pi), 0.41) * line(
            y - 0.64 - 0.07 * np.sin(phase * 56), 0.028
        )
        relief = 1.1 * flutes + border + stars + 0.25 * fibers
        light += 0.14 * np.cos(phase * 20 * np.pi) + 0.12 * field(22, 4)
        accent = flutes * 0.6 + border * 1.35 + stars * 2 + fleck * 0.57
        gloss = 85 if i in (5, 8, 9) else 124
        hue = (52, 74, 28) if i == 4 else (49, 46, 57)
        if i == 5:
            light += 0.23 * line(y - 0.64, 0.19)
            accent += 0.48 * rib(phase * 17 + 0.48 * np.sin(y * 12), 0.23)
            hue = (24, 67, 61)
        if i == 6:
            accent += 0.75 * line(y - 0.07, 0.07)
            hue = (75, 47, 19)
    elif i == 10:
        splits = rib((x + warp * 2) * 22, 0.36)
        relief = field(46, 8) * 0.72 - splits * 1.7
        light += 0.17 * relief
        accent = fleck * 0.5 + fibers * 0.2
        hue = (33, 29, 13)
    elif i in (11, 12):
        relief = 0.69 * field(56) + 0.24 * cloud
        light += 0.22 * relief
        accent = fleck + line(cloud, 0.1) * 0.4
        hue = (23, 34, 9) if i == 11 else (18, 14, 16)
        gloss = 198
    elif i == 13:
        rings = rib(y * 8 + 0.28 * cloud, 0.51)
        relief = rings + 0.26 * fibers
        accent = rings + fleck
        hue = (56, 28, 5)
    elif i == 14:
        accent = stalk + veins * 0.73 + fleck
        light += 0.16 * cloud
        hue = (32, 19, 0)
    else:
        gloss = 126
        relief = field(78) * 0.42 + field(7) * 0.4
        light += 0.12 * relief
        accent = fleck * 0.48
        hue = (18, 13, 9)
    rgb = 185 * light[:, :, None] + accent[:, :, None] * hue
    return np.dstack(
        (rgb, relief + 0.11 * grain + 0.13 * cloud, gloss + 12 * cloud - 25 * accent)
    )


size = 240
tiles = [np.pad(organ(i), ((8, 8), (8, 8), (0, 0)), mode="edge") for i in range(16)]
sheet = np.vstack([np.hstack(tiles[i : i + 4]) for i in range(0, 16, 4)])
maps("T_Organe", sheet[:, :, :3], sheet[:, :, 3], sheet[:, :, 4])


def slab(i):
    y, x = (np.indices((size, size)) + 0.5) / size
    grain = field(size)
    dirt = field(8) + field(27) * 0.62 + field(84) * 0.34
    chips = field(215)
    grit = (chips > 1.24) * 32 - (chips < -0.94) * 28
    gap = np.minimum.reduce((x, 1 - x, y, 1 - y)) + 0.0025 * chips + 0.003 * dirt
    lip = np.exp(-np.maximum(gap, 0) * 90)
    tracks = abs(abs(x - 0.5) - 0.291 + 0.004 * field(2, 7))
    wear = np.exp(-((tracks / 0.054) ** 2)) * np.clip(0.77 + 0.21 * dirt, 0, 1)
    grooves = np.cos(2 * np.pi * tracks * 98)
    tread = (np.cos(2 * np.pi * (y * 34 + tracks * 11)) > 0.24) * 0.29
    # Brittle fissures branch off a stressed edge. Only some plates have a repair.
    mask = Image.new("L", (size, size))
    draw = ImageDraw.Draw(mask)

    def split(a, b, width):
        if np.linalg.norm(b - a) < 7:
            draw.line([tuple(a), tuple(b)], 255, width)
            return
        c = (a + b) * 0.5 + rng.normal(size=2) * np.linalg.norm(b - a) * 0.105
        split(a, c, width)
        split(c, b, width)
        if width > 1 and rng.random() < 0.19:
            split(c, c + (b - a)[::-1] * [0.24, -0.58], 1)

    if i != 0:
        split(
            np.array([0.01, 0.65]) * size, np.array([0.44, 0.15 + 0.17 * i]) * size, 2
        )
    cracks = np.asarray(mask) / 255
    patch = (
        (abs(x - 0.64) < 0.11 + 0.004 * dirt) & (abs(y - 0.29) < 0.132 + 0.006 * dirt)
    ) * (i == 2)
    pigment = 175 + grain * 12 + grit + 13 * dirt - 74 * lip - 94 * cracks - 38 * patch
    pigment -= wear * (48 + grooves * 8 + tread * 46)
    rust = np.clip(0.53 - x + 0.2 * dirt, 0, 1) ** 2
    rgb = pigment[:, :, None] - rust[:, :, None] * (8, 32, 55)
    # The outer edge is always at U=0. Paint abrades first on exposed aggregate.
    paint = np.clip(
        0.93 + 0.2 * grain + 0.21 * dirt - 0.5 * lip - 0.32 * (chips > 1.12), 0, 1
    )
    white = abs(x - 0.075) < 0.014
    yellow = (abs(x - 0.974) < 0.011) & (abs((y * 2) % 1 - 0.5) < 0.29)
    if i == 1:
        yellow |= (x > 0.095) & (x < 0.148) & ((y * 14 + 9 * x) % 1 < 0.48)
    if i == 3:
        for shift in (0.22, 0.48):
            white |= (abs(y - shift - 0.8 * abs(x - 0.5)) < 0.041) & (
                abs(x - 0.5) < 0.25
            )
        yellow |= (
            (abs(y - 0.84) < 0.042)
            & (x > 0.13)
            & (x < 0.87)
            & ((x * 13 + y * 3) % 1 < 0.62)
        )
    for mark, col in [(white, (238, 231, 195)), (yellow, (255, 159, 36))]:
        rgb += (np.asarray(col) - rgb) * (paint * mark)[:, :, None]
    h = (
        0.12 * grain
        + 0.009 * grit
        - 0.95 * cracks
        - 1.8 * lip
        - 0.35 * patch
        + 0.24 * paint * (white | yellow)
    )
    return np.dstack((rgb, h, 202 - 78 * wear - 24 * patch + 12 * dirt))


size = 624
tiles = [np.pad(slab(i), ((8, 8), (8, 8), (0, 0)), mode="edge") for i in range(4)]
sheet = np.vstack((np.hstack(tiles[:2]), np.hstack(tiles[2:])))
maps("T_Fahrbahn", sheet[:, :, :3], sheet[:, :, 3], sheet[:, :, 4])

# Tiled clay, mineral inclusions and dark, wet fissures on the narrow game trails.
size = 512


def periodic(n):
    v = rng.normal(size=(n, n))
    a, b = np.indices((size, size)) * n / size
    i, j = a.astype(int), b.astype(int)
    a -= i
    b -= j
    return sum(
        v[(i + di) % n, (j + dj) % n] * (a if di else 1 - a) * (b if dj else 1 - b)
        for di in (0, 1)
        for dj in (0, 1)
    )


cloud = periodic(7) + 0.62 * periodic(15) + 0.37 * periodic(27)
grit = periodic(180) + 0.55 * periodic(512)
stones = np.clip((periodic(73) - 1.04) * 2, 0, 1)
wet = np.clip(0.39 - 0.39 * cloud, 0, 1)
cuts = np.exp(-abs(periodic(11) + 0.16 * periodic(38) + 0.042 * grit) * 17)
shade = 165 + 17 * cloud + 17 * grit + 46 * stones - 49 * cuts - 38 * wet
maps(
    "T_Wildspur",
    shade[:, :, None] * (1, 0.94, 0.86),
    0.22 * grit + stones * 1.3 - cuts * 0.73 + 0.32 * cloud,
    202 - 112 * wet + 12 * grit,
)
