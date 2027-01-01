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
normal = source("nor_gl") * 2 - 1
normal[..., 1] *= -1
normal /= np.maximum(np.linalg.norm(normal, axis=-1, keepdims=True), 0.001)
save("NormalDX", normal * 0.5 + 0.5)
save("Farbe", source("diff") * (0.59 + 0.69 * height[..., None]))
save(
    "Relief",
    np.stack(
        (
            height,
            np.clip(0.4 + 0.56 * rough - 0.19 * height, 0.52, 0.94),
            0.44 + 0.79 * height,
        ),
        axis=-1,
    ),
)
