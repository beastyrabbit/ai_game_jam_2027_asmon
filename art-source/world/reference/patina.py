"""Generate worn ceramic wall and floor sheets with linear height and roughness."""

from pathlib import Path

import numpy as np
from cambium import noise, smooth
from PIL import Image, ImageDraw

SIZE = 512
OUT = Path(__file__).resolve().parents[2] / "export/world/passage"


def fractures(rng, floor):
    # Draw subpixel fissures at four times the final resolution.
    lines = Image.new("L", (4 * SIZE, 4 * SIZE))
    draw = ImageDraw.Draw(lines)

    def cut(x, y, angle, length, width):
        for i in range(length):
            a = angle + rng.normal(0, 0.53)
            dx, dy = np.cos(a) * 11, np.sin(a) * 11
            draw.line(
                (x, y, x + dx, y + dy),
                int(226 - 102 * i / length),
                max(1, round(width * (1 - i / length))),
            )
            x, y = x + dx, y + dy
            if width > 3 and rng.random() < 0.056:
                cut(x, y, a + rng.choice([-1, 1]) * 0.92, int(rng.integers(6, 23)), width * 0.52)
            angle += rng.normal(0, 0.12)

    for _ in range(13 if floor else 8):
        x = rng.choice([0, SIZE * 4])
        cut(
            x,
            rng.uniform(0, SIZE * 4),
            (0 if x == 0 else np.pi) + rng.normal(0, 0.38),
            int(rng.integers(12, 86)),
            rng.uniform(2, 7),
        )
    return np.asarray(lines.resize((SIZE, SIZE), Image.Resampling.LANCZOS), dtype=float) / 255


def sheet(floor):
    rng = np.random.default_rng(3492 if floor else 6701)
    y, x = (np.indices((SIZE, SIZE)) + 0.5) / SIZE

    def layer(n, m=None):
        return noise(rng, x, y, n, m or n) - 0.5

    grain = layer(416)
    salt = layer(123) + grain * 0.52
    broad = 0.55 * layer(5) + 0.29 * layer(18) + 0.16 * layer(47)
    cloud = 0.15 * layer(9, 34) + 0.17 * salt + 0.68 * broad
    edge = np.minimum.reduce([x, 1 - x, y, 1 - y])
    rim = smooth(1 - edge / 0.07)
    dirt = smooth(0.38 + 0.26 * rim + 0.8 * cloud + 0.32 * grain)
    chips = smooth((0.011 + 0.009 * salt + 0.007 * broad - edge) * 106)
    crack = fractures(rng, floor)
    if floor:
        # Traffic polishes the crowns and leaves mineral dust in the bevel.
        streak = layer(16, 190)
        oxide = smooth((0.65 * rim + 0.84 * salt + 0.26 * broad - 0.65) * 2.3)
        tone = 0.59 + 0.22 * cloud + 0.12 * grain + 0.08 * streak - 0.23 * dirt - 0.15 * rim
        tint = [180, 194, 192]
    else:
        streak = layer(84, 4) * 0.46 + layer(213, 8) * 0.54
        drip = smooth(0.87 - 1.42 * y + 0.61 * cloud + 0.32 * salt)
        oxide = smooth((streak * 1.38 + 0.34 * layer(19, 3) + 0.27 * salt - 0.28) * 2.6) * drip
        tone = 0.89 + 0.29 * cloud + 0.073 * grain + 0.075 * streak - 0.26 * dirt - 0.12 * rim
        tint = [228, 219, 192]
    tone -= 0.35 * crack + 0.17 * chips
    color = np.stack(
        [tone * c - oxide * v for c, v in zip(tint, [57, 95, 115], strict=True)], axis=-1
    )
    if not floor:
        # Wet fan behind the knot. Reuse the same roughness and height sheet.
        stain = smooth(
            1.34 - 1.76 * y - 1.84 * abs(x - 0.65 + 0.26 * y) + 0.79 * cloud + 0.51 * streak
        )
        wet = color * (1 - stain[:, :, None] * [0.65, 0.68, 0.71])
        Image.fromarray(np.clip(wet, 0, 255).astype("uint8")).resize(
            (256, 256), Image.Resampling.LANCZOS
        ).save(OUT / "C_Sicker.png", optimize=True)
    pits = smooth((salt - 0.47) * 6)
    height = (
        0.54
        + 0.17 * cloud
        + 0.13 * grain
        + 0.1 * streak
        - 0.47 * crack
        - 0.25 * pits
        - 0.28 * chips
    )
    rough = 0.74 + 0.13 * dirt + 0.1 * salt + 0.085 * crack + 0.06 * oxide
    masks = np.stack([height, rough, np.zeros_like(x)], axis=-1) * 255
    key = "Schiefer" if floor else "Kalk"
    for channel, values in (("C", color), ("H", masks)):
        Image.fromarray(np.clip(values, 0, 255).astype("uint8")).save(
            OUT / f"{channel}_{key}.png", optimize=True
        )


if __name__ == "__main__":
    sheet(False)
    sheet(True)
