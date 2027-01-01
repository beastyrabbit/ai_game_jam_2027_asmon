"""One continuous wear layer over the reusable mineral tiles, in Blender metres."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


def floor(path):
    rng = np.random.default_rng(9071)
    w, h = 1024, 2048

    def grain(k):
        a = rng.standard_normal((2 * k, k), dtype="f")
        return np.asarray(Image.fromarray(a).resize((w, h), Image.Resampling.BICUBIC))

    def clip(a):
        return np.clip(a, 0, 1)

    x = (np.arange(w, dtype="f")[None, :] + 0.5) / 64 - 80
    y = 19 - (np.arange(h, dtype="f")[:, None] + 0.5) / 64
    grit = grain(1024)
    patch = grain(13) * 0.4 + grain(52) * 0.29 + grain(134) * 0.19 + grain(430) * 0.12
    # From the east threshold turn past the dining benches and between the bunks.
    path_x = -71.35 - np.tanh((y - 1.5) * 0.62) * 0.85
    across = np.hypot(np.minimum(0, x + 71), y - 0.33 * np.cos(x * 1.2))
    down = np.hypot(x - path_x, np.maximum(0, abs(y - 2) - 8))
    worn = clip(1.34 - np.minimum(across, down) * 0.71 + patch * 0.43)
    joint = np.minimum(abs((x + 1) % 2 - 1), abs(y % 2 - 1))
    edge = clip(1.1 - 5 * joint + 0.51 * patch)
    dust = np.zeros_like(patch)
    for cx, cy, rx, ry in [
        (-76.48, -3.05, 1.56, 3.2),
        (-68.11, 7.45, 1.54, 4.38),
        (-75.24, 8.39, 1.43, 1.23),
        (-75.82, 4.34, 1.7, 2.15),
        (-72, -4.76, 1.55, 1.51),
    ]:
        dust = np.maximum(dust, clip(1.88 - np.hypot((x - cx) / rx, (y - cy) / ry) + patch * 0.32))
    # Marks in the dust left by dragged bench feet and tread blocks on a pair of boots.
    marks = Image.new("L", (w, h))
    draw = ImageDraw.Draw(marks)

    def xy(a, b):
        return round((a + 80) * 64), round((19 - b) * 64)

    for cx, cy in [(-71.06, -3.68), (-71.06, -5.84), (-74.2, 8), (-69.4, 4.26), (-74.95, -1)]:
        for dy in (-0.19, 0.19):
            for _ in range(5):
                a, b = cx + rng.uniform(-0.2, 0.2), cy + dy + rng.normal(0, 0.032)
                draw.line([xy(a, b), xy(a + 0.42, b - 0.09), xy(a + rng.uniform(0.52, 1.05), b - 0.15)], 165)
    for i in range(20):
        cy = -6.7 + i * 0.62
        side = 1 if i % 2 else -1
        cx = -70.76 - 0.58 * np.tanh(cy + 1.3) + side * 0.115 + rng.normal(0, 0.047)
        angle = rng.normal(0.09 * side, 0.14) - 0.41 * np.exp(-((cy + 1.3) ** 2))
        for t in (-0.135, -0.10, -0.015, 0.02, 0.055, 0.09, 0.125):
            draw.line(
                [xy(cx + t * angle + s, cy + t - angle * s - abs(s) * 0.46) for s in (-0.056, 0, 0.056)],
                int(rng.uniform(130, 255)),
                2,
            )
    print_dirt = np.asarray(marks, dtype="f") / 255 * clip(0.68 + grit * 0.38 + patch * 0.32)
    dirt = clip(0.25 * dust + 0.42 * edge + print_dirt * 0.96 + 0.15 * patch + 0.035 * grit)
    flag = np.asarray(
        Image.fromarray(rng.uniform(-0.1, 0.1, (16, 8)).astype("f")).resize((w, h), Image.Resampling.NEAREST)
    )
    light = (0.81 + 0.86 * worn + flag + 0.24 * patch) * (1 - 0.78 * dirt)
    rough = np.clip(0.87 + dirt * 0.092 - worn * 0.104 + patch * 0.045, 0.72, 0.96)
    rgb = [light * (1 - k * dirt) * 0.5 for k in (0, 0.35, 0.6)]
    rgba = np.stack([*rgb, rough], axis=-1)
    Image.fromarray(np.rint(255 * clip(rgba)).astype("uint8")).save(path, compress_level=2)


if __name__ == "__main__":
    floor(Path(sys.argv[1]) / "Wear.png")
