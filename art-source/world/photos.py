"""Repack the five CC0 photographs listed in ki-und-assets.md. Run with system Python."""

from pathlib import Path
import sys
import numpy as np
from PIL import Image

src = Path(sys.argv[1])
out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[1] / "export/world/fotos"
out.mkdir(exist_ok=True, parents=True)
rng = np.random.default_rng(59)
N = 1024


def read(key, kind):
    if key == "Metal063":
        kind = {"Diffuse": "Color", "Rough": "Roughness", "Displacement": "Displacement"}[kind]
        key += "_1K-JPG"
    im = Image.open(src / f"{key}_{kind}.jpg").convert("L").resize((N, N), Image.Resampling.LANCZOS)
    return np.array(im, dtype=np.float32) / 255


def normalize(im):
    return np.clip(0.5 + (im - np.mean(im)) / (5 * np.std(im) + 0.0001), 0, 1)


def noise(x, y):
    # Periodic interpolation. Adjacent modules share the same dirty paint recipe.
    grid = rng.random((y, x)).astype(np.float32)

    def coord(n):
        pos = np.arange(N) * n / N
        i = pos.astype(int)
        f = pos - i
        return i, (i + 1) % n, f * f * (3 - 2 * f)

    a, b, u = coord(x)
    c, d, v = coord(y)
    q = grid[:, a] * (1 - u) + grid[:, b] * u
    return q[c] * (1 - v[:, None]) + q[d] * v[:, None]


def mix(a, b, t):
    return np.asarray(a) * (1 - t[:, :, None]) + np.asarray(b) * t[:, :, None]


def rgb(a):
    return a[:, :, None]


def clamp(a):
    return np.clip(a, 0, 1)


def save(key, base, height, rough, metal):
    # One sRGB sheet and one linear control map shared by all variants.
    for prefix, values in (("C", base), ("H", np.stack((height, rough, metal), axis=-1))):
        pic = Image.fromarray(np.uint8(clamp(values) * 255 + 0.5))
        pic.save(out / f"{prefix}_{key}.png", compress_level=7)


steel, rust, cloth, stone, dirt = (
    "Metal063",
    "rust_coarse_01",
    "denim_fabric_04",
    "concrete_floor_worn_001",
    "dry_mud_field_001",
)
lum, cor, weave, cement, soil = [normalize(read(k, "Diffuse")) for k in (steel, rust, cloth, stone, dirt)]
rough = read(steel, "Rough")
relief = normalize(read(steel, "Displacement"))
rust_h = normalize(read(rust, "Displacement"))
stream = noise(129, 4) * 0.52 + noise(377, 8) * 0.25 + noise(54, 2) * 0.23
dust = 0.5 * soil + 0.3 * noise(17, 17) + 0.2 * noise(5, 5)
chips = clamp((0.36 * cor + 0.24 * lum + 0.22 * noise(48, 48) + 0.18 * noise(9, 9) - 0.63) * 39)
runs = clamp((stream - 0.634) * 6) * clamp((noise(13, 8) + cor - 0.69) * 1.58)
oil = clamp((noise(5, 5) * 0.57 + noise(42, 42) * 0.18 + soil * 0.25 - 0.624) * 5)
oxidized = mix([0.112, 0.066, 0.059], [0.46, 0.242, 0.159], cor)
for key, tone, exposure in (
    ("Stahl", [0.252, 0.279, 0.29], 0.52),
    ("Email", [0.762, 0.714, 0.611], 1),
    ("Lack", [0.457, 0.162, 0.13], 0.91),
):
    loss = clamp(chips * exposure + runs * 0.93 * exposure)
    paint = np.array(tone) * rgb(0.58 + 0.61 * lum + 0.22 * cement)
    col = mix(paint, oxidized, loss)
    col = mix(col, np.array([0.098, 0.089, 0.076]), oil * 0.28 + dust * 0.24)
    save(
        key,
        col,
        clamp(0.24 + 0.48 * relief + 0.26 * rust_h - 0.21 * chips),
        # Rust, dust and old runs leave a dry surface. Only exposed steel conducts.
        clamp((0.61 if key == "Stahl" else 0.64) + rough * 0.31 + 0.16 * loss + 0.09 * dust - 0.045 * oil),
        clamp((0.84 if key == "Stahl" else 0.0) * (1 - loss) * (1 - 0.55 * dust)),
    )
save(
    "Stoff",
    mix(
        rgb(0.52 + 0.92 * weave + 0.17 * noise(10, 10)) * [0.49, 0.422, 0.318],
        rgb(0.48 + soil) * [0.18, 0.16, 0.12],
        clamp(0.36 * dust + 0.5 * oil),
    ),
    normalize(read(cloth, "Displacement")),
    0.48 + 0.44 * read(cloth, "Rough"),
    np.zeros_like(soil),
)
for key, tone, texture, source in (
    ("Beton", [0.49, 0.485, 0.463], cement, stone),
    ("Erde", [0.307, 0.254, 0.19], soil, dirt),
):
    save(
        key,
        rgb(0.43 + texture * 0.97) * tone,
        normalize(read(source, "Displacement")),
        read(source, "Rough"),
        np.zeros_like(soil),
    )
