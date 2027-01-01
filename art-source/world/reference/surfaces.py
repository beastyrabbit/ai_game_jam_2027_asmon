"""CC0 rolled sheet, registered damage layers and stencils. Images run top to bottom."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

folder = Path(sys.argv[1])
out = folder / "maps"
out.mkdir(exist_ok=True)
n = 2048
rng = np.random.default_rng(907)
clip = lambda f: np.clip(f, 0, 1)


def photo(name, mode="L"):
    return np.asarray(Image.open(folder / "input" / (name + ".jpg")).convert(mode), np.float32) / 255


def save(name, *a):
    f = np.stack(a, axis=-1) if len(a) > 1 else a[0]
    Image.fromarray(np.rint(clip(f) * 255).astype("uint8")).save(out / (name + ".png"), compress_level=2)


def noise(k, vertical=1):
    a = rng.standard_normal((max(2, k // vertical), k), dtype="f")
    # Periodic padding prevents a machine-cut seam at the UV wrap.
    im = Image.fromarray(np.pad(a, 2, mode="wrap"))
    return np.asarray(im.resize((n, n), Image.Resampling.BICUBIC, box=(2, 2, k + 2, a.shape[0] + 2)))


def normal(x, y):
    length = (1 + x * x + y * y) ** -0.5
    return np.stack((0.5 + 0.5 * x * length, 0.5 + 0.5 * y * length, 0.5 + 0.5 * length), axis=-1)


def gradient(f, i):
    return (np.roll(f, -1, i) - np.roll(f, 1, i)) * 0.5


def lerp(a, b, f):
    return a + (b - a) * f


steel = "Metal063_2K-JPG_"
fine = noise(2048)
grain = noise(64) * 0.21 + noise(172) * 0.27 + noise(512) * 0.32 + fine * 0.21
cloud = noise(7) * 0.4 + noise(14) * 0.29 + noise(35) * 0.26 + grain * 0.69
scrape = photo(steel + "Displacement")
value = photo(steel + "Color")
tone = clip(0.52 + (value - 0.43) * 0.84 + cloud * 0.074 + grain * 0.042)
profile = photo(steel + "NormalGL", "RGB") * 2 - 1
nx = profile[..., 0] * 2.1 - 0.095 * gradient(grain, 1)
ny = profile[..., 1] * 2.1 + 0.095 * gradient(grain, 0)
ao = clip(0.97 - 0.48 * clip(0.84 - scrape))
rough = clip(0.35 + photo(steel + "Roughness") * 0.58 - cloud * 0.083 + grain * 0.095)
film = clip(0.38 - cloud * 0.47 + noise(17) * 0.13)
aged = tone * (1 - 0.48 * film)
save("Steel_C", aged, aged * (1 - 0.125 * film), aged * (1 - 0.21 * film))
save("Steel_N", normal(nx, ny))
# Worn, passivated stock. Preserve the grain without reproducing polished raw sheet.
save("Steel_ORM", ao, 0.41 + 0.56 * (rough + 0.135 * film), photo(steel + "Metalness") * (1 - 0.36 * film))
u = np.arange(n, dtype="f") / n
x = (u[None, :] - 0.5) * 1.70
z = (1 - u[:, None]) * 2.42


def border(cx, cz, w, h, cut):
    a, b = abs(x - cx) - w / 2, abs(z - cz) - h / 2
    return np.maximum(np.maximum(a, b), (a + b + cut) * 0.7071)


outer = border(0, 1.21, 1.528, 2.185, 0.146)
d = np.minimum(abs(outer - 0.011), abs(outer + 0.031) + 0.005)
for cx, cz, w, h, c in [(0, j, 1.21, 0.061, 0.024) for j in (0.435, 0.581, 0.727)] + [
    (s * 0.386, 1.98, 0.49, 0.089, 0.033) for s in (-1, 1)
]:
    b = border(cx, cz, w, h, c)
    d = np.minimum(d, np.minimum(abs(b - 0.009), abs(b - 0.028) + 0.006))
d = np.minimum(d, abs(abs(x) - 0.813))
d = np.minimum(d, np.minimum(0.85 - abs(x), 1.21 - abs(z - 1.21)))
pits = photo("rust_AO")
crust = photo("rust_Diffuse", "RGB")
fuzz = cloud * 0.34 + grain * 0.43 + (1 - pits) * 1.9 + (1 - scrape) * 0.78
edge = clip(2.4 - 144 * d + fuzz * 2.7 - 1.28)
oxide = clip(1.3 - d * 44 + fuzz * 2 - 1.12)
run = np.zeros_like(grain)
drips = noise(256, 22) * 0.1 + noise(1024, 65) * 0.09
for side in (-1, 1):
    for j in (0.204, 0.861, 1.55, 2.216):
        dx = x - side * 0.754
        dz = j - z
        dist = np.hypot(dx, dz)
        oxide = np.maximum(oxide, clip((0.081 - dist) * 30 + fuzz * 1.6 - 0.45))
        for t in range(5):
            pos = dx + rng.uniform(-0.041, 0.041) + 0.005 * np.sin(16 * dz + j)
            length = rng.uniform(0.14, 0.81)
            stain = (
                clip(1.1 - abs(pos) / rng.uniform(0.003, 0.026) + drips)
                * clip(1 - dz / length)
                * clip(dz * 50)
            )
            run = np.maximum(run, stain)
water = clip(run * 1.3 + clip(0.24 + drips) * clip(1.4 - abs(outer) * 10))
mud = clip((0.165 - z) * 7 + cloud * 0.51 + grain * 0.47 + (1 - photo("mud_AO")) * 1.14) * clip(1.1 - z * 1.6)
rust = clip(oxide + 0.95 * run - edge * 0.79)
save("Damage", edge, rust, water, mud)
# Raised tread stamped into the floor, no geometric studs at distance.
s, t = np.meshgrid(u * 32, u * 32)
a, b = s % 1 - 0.5, t % 1 - 0.5
direction = (s.astype(int) + t.astype(int)) % 2 * 2 - 1
rib = clip((1 - abs(a + b * direction) * 5.8 - abs(a - b * direction) * 1.38) * 3)
save("Tread_N", normal(nx - 1.7 * gradient(rib, 1), ny + 1.7 * gradient(rib, 0)))

# Cut lettering. Each row is a five-bit punch pattern.
glyphs = {
    "P": [30, 17, 17, 30, 16, 16, 16],
    "O": [14, 17, 17, 17, 17, 17, 14],
    "S": [15, 16, 16, 14, 1, 1, 30],
    "T": [31, 4, 4, 4, 4, 4, 4],
    "R": [30, 17, 17, 30, 20, 18, 17],
    "E": [31, 16, 16, 30, 16, 16, 31],
    "L": [16] * 6 + [31],
    "I": [14] + [4] * 5 + [14],
    "F": [31, 16, 16, 30, 16, 16, 16],
    "A": [14, 17, 17, 31, 17, 17, 17],
    "D": [30] + [17] * 5 + [30],
    "C": [15] + [16] * 5 + [15],
    "K": [17, 18, 20, 24, 20, 18, 17],
}


def word(draw, msg, cx, y, k):
    for i, c in enumerate(msg):
        for j, row in enumerate(glyphs.get(c, ())):
            for bit in range(5):
                if row & (16 >> bit):
                    a = cx + k * (6 * i + bit - len(msg) * 3)
                    draw.rectangle((a, y + j * k, a + k, y + (j + 1) * k), 255)


stamp = Image.new("L", (n, n))
draw = ImageDraw.Draw(stamp)
word(draw, "POST RELIEF", 1024, 1206, 10)
for a in (360, 1420):
    draw.rectangle((a, 1231, a + 265, 1248), 255)
# Split arrowhead with two trailing feathers.
for side in (-1, 1):
    for loop in (
        ((16, 572), (181, 886), (107, 861), (16, 1000)),
        ((139, 924), (383, 771), (319, 907), (40, 1104)),
        ((149, 1069), (290, 966), (263, 1033), (68, 1135)),
    ):
        draw.polygon([(1024 + side * a, b) for a, b in loop], 255)
label = np.asarray(stamp, dtype="f") / 255
band = ((z > 1.68) & (z < 1.86)) | ((z > 1.625) & (z < 1.647))
mask = clip(label + band) * clip(1.45 - fuzz * 1.53)
paint = lerp(np.array([0.59, 0.189, 0.097], "f"), np.array([0.91, 0.833, 0.65], "f"), mask[..., None])
paint *= clip(0.90 + (tone - 0.52) * 0.88 + drips * 0.42)[..., None]
paint = lerp(paint, tone[..., None], edge[..., None])
paint = lerp(paint, crust * 1.18, rust[..., None])
paint = lerp(paint, photo("mud_Diffuse", "RGB") * 0.86, mud[..., None])
save("Panel_C", paint * (1 - 0.46 * water[..., None]))
relief = np.asarray(Image.open(folder / "press.png").convert("RGB"), "f") / 127.5 - 1
for f, key in ((rust, "rust"), (mud, "mud")):
    relief += (photo(key + "_nor_gl", "RGB") * 2 - 1) * f[..., None] * 0.63
    ao = lerp(ao, photo(key + "_AO"), f)
    rough = lerp(rough, photo(key + "_Rough") * 0.89, f)
save(
    "Panel_ORM",
    ao * (1 - 0.34 * clip(1 - d * 114)),
    0.47 + 0.52 * rough - 0.085 * edge - 0.065 * water,
    edge * (1 - rust) * (1 - mud),
)
save(
    "Panel_N",
    normal(
        relief[..., 0] + nx * 0.66 - gradient(oxide, 1) * 0.52,
        relief[..., 1] + ny * 0.66 + gradient(oxide, 0) * 0.52,
    ),
)
# Numbers on field-repaired replacement panels, space between strokes for stencil bridges.
for number in range(7, 10):
    im = Image.new("L", (1024, 1024))
    draw = ImageDraw.Draw(im)
    for cx, g in ((318, "abcdef"), (709, {7: "abc", 8: "abcdefg", 9: "abcdfg"}[number])):
        for key, y in zip("adg", (209, 766, 488)):
            if key in g:
                draw.polygon(
                    [
                        (cx - 153, y + 40),
                        (cx - 104, y),
                        (cx + 104, y),
                        (cx + 153, y + 40),
                        (cx + 104, y + 79),
                        (cx - 104, y + 79),
                    ],
                    255,
                )
        for key, dx, y in zip("bcef", (1, 1, -1, -1), (258, 536, 536, 258)):
            i = cx + dx * 116
            if key in g:
                draw.polygon(
                    [(i + 40 * dx, y), (i + 40 * dx, y + 262), (i - 40 * dx, y + 200), (i - 40 * dx, y + 62)],
                    255,
                )
    word(draw, "DECK", 512, 73, 11)
    draw.rectangle((165, 907, 861, 922), 255)
    save("Mark" + str(number), np.asarray(im, "f") / 255 * clip(1.3 - fuzz[:1024, :1024] * 1.51))

# Roof sheet, with six fasteners and water collecting along the lower fold.
x = (u[None, :] - 0.5) * 0.86
z = (1 - u[:, None]) * 0.66
seam = np.minimum(abs(border(0, 0.32, 0.75, 0.54, 0.045)), abs(border(0, 0.32, 0.55, 0.34, 0.047)))
for j in (0.226, 0.306, 0.386):
    seam = np.minimum(seam, abs(border(0, j, 0.42, 0.02, 0.009)))
rings = np.zeros_like(grain)
tracks = np.zeros_like(grain)
for j in (0.12, 0.32, 0.52):
    dx = abs(x) - 0.33
    dz = j - z
    rings = np.maximum(rings, 0.98 - 28 * np.hypot(dx, dz))
    tracks = np.maximum(
        tracks, clip(1.05 - abs(dx + drips * 0.015) * 51 + drips) * clip(dz * 80) * clip(1 - dz * 5)
    )
deposits = clip(0.43 + fuzz * 1.17 + cloud * 0.3 - 34 * seam)
deposits = clip(
    deposits + clip(rings + 0.31 * fuzz - 0.19) + tracks * 0.88 + clip(0.91 - z * 5 + grain * 0.32)
)
enamel = clip(0.715 + cloud * 0.096 + grain * 0.084 + drips * 0.18 - (1 - scrape) * 0.22)
save("Rail_C", lerp(enamel[..., None] * np.array([1, 0.938, 0.833], "f"), crust * 0.89, deposits[..., None]))
