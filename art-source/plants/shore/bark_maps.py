"""Build the near-tree texture set from the verified willow maps made by prepare.py."""

from pathlib import Path
import numpy as np
from PIL import Image

dest = Path(__file__).resolve().parents[2] / "export/plants/detail"


def source(name):
    im = Image.open("maps/bark_willow_" + name + ".jpg").resize(
        (1024, 1024), Image.Resampling.LANCZOS
    )
    return np.asarray(im, dtype="f") / 255


def save(name, array):
    Image.fromarray(np.round(np.clip(array, 0, 1) * 255).astype("uint8")).save(
        dest / ("T_Rinde_" + name + ".png"), optimize=True
    )


height = source("disp")
rough = source("rough")
if height.ndim == 3:
    height = height[..., 0]
if rough.ndim == 3:
    rough = rough[..., 0]
# Periodic, stretched fracture fields. The scan supplies the small grain only.
rng = np.random.default_rng(744)


def field(n, m):
    src = np.pad(rng.standard_normal((m, n)).astype("f"), 2, mode="wrap")
    k, l = 2048 // n, 2048 // m
    return np.array(
        Image.fromarray(src).resize(
            (1024 + 2 * k, 1024 + 2 * l), Image.Resampling.BICUBIC
        )
    )[l : l + 1024, k : k + 1024]


def clip(a):
    return np.clip(a, 0, 1)


y, x = np.mgrid[:1024, :1024]
warp = field(8, 8) * 5 + field(32, 32) * 1.5 + field(128, 128) * 0.55


def vein(n, m):
    a = field(n, m)
    u = x + warp
    lo = np.floor(u).astype(int)
    return a[y, lo % 1024] * (1 - u + lo) + a[y, (lo + 1) % 1024] * (u - lo)


plates = vein(32, 8)
fine = vein(128, 16)
crack = clip(1 - abs(plates + 0.117 * fine + 0.061 * field(128, 64)) * 4.3) ** 1.4
crack *= clip(0.78 + 0.46 * field(16, 16))
splits = clip(1 - abs(fine + 0.12 * field(256, 64)) * 3.9) * clip(
    0.5 + 0.47 * vein(64, 32)
)
ridges = clip(abs(plates) * 0.77)
h = clip(
    0.43
    + 0.17 * ridges
    + 0.052 * fine
    - 0.32 * crack
    - 0.15 * splits
    + 0.18 * (height - 0.5)
    + 0.028 * field(512, 256)
)
dx = np.roll(h, 1, 1) - np.roll(h, -1, 1)
dy = np.roll(h, 1, 0) - np.roll(h, -1, 0)
normal = np.stack([dx, dy, np.ones_like(h) * 0.34], axis=-1)
normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
save("NormalDX", normal * 0.5 + 0.5)
scan = source("diff")
base = 0.46 * scan + 0.54 * np.array([0.41, 0.335, 0.268])
save(
    "Farbe",
    base
    * clip(0.32 + 1.24 * h - 0.27 * crack - 0.12 * splits)[..., None]
    * (0.96 + 0.12 * field(8, 4)[..., None]),
)
save(
    "Relief",
    np.stack(
        [
            h,
            clip(0.74 + 0.12 * rough + 0.11 * crack - 0.17 * ridges),
            clip(0.38 + 1.06 * h),
        ],
        axis=-1,
    ),
)
