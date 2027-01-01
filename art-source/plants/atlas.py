"""Generate a shared colour and height atlas with padded UV islands."""

from pathlib import Path
import numpy as np
from PIL import Image

dest = Path(__file__).resolve().parents[1] / "export/plants"
rng = np.random.default_rng(42)
n = 1024
y, x = np.mgrid[0:n, 0:n] / (n - 1)
t = (1 - y - 0.025) / 0.95
s = (x - 0.025) / 0.95


def noise(w, h):
    return np.array(
        Image.fromarray(rng.standard_normal((h, w)).astype("f")).resize(
            (n, n), Image.Resampling.BICUBIC
        )
    )


def line(a, width):
    return np.exp(-((a / width) ** 2))


def repeat(a, width):
    return line((a + 0.5) % 1 - 0.5, width)


def paint(low, mid, high, v, z):
    a = np.clip(v, 0, 1)[..., None]
    b = np.clip(v - 1, 0, 1)[..., None]
    return np.dstack((low * (1 - a) + mid * (a - b) + high * b, 255 * np.clip(z, 0, 1)))


grain = noise(n, n)
warp = noise(10, 8)
cloud = noise(30, 26) * 0.08 + noise(90, 85) * 0.05 + grain * 0.035
p = s + 0.011 * warp + 0.003 * noise(22, 16)
cracks = repeat(p * 14, 0.068) + 0.4 * repeat(p * 42, 0.11)
ridges = noise(50, 5) * 0.21 + noise(160, 11) * 0.082 + 0.13 * warp
bark = paint(
    [21, 15, 23],
    [99, 68, 51],
    [193, 139, 79],
    0.67 + ridges + cloud - 0.49 * cracks,
    0.56 + ridges * 0.52 - 0.31 * cracks + cloud,
)


def leaf(gold):
    u = 2 * s - 1
    if gold:
        main = repeat(8 * s, 0.064)
        vein = repeat(8 * s, 0.018)
        # Branch veins end in the membrane instead of meeting in a repeating chevron.
        side = np.zeros_like(t)
        for rib in range(9):
            for sign in (-1, 1):
                q = (8 * s - rib) * sign
                for origin in rng.uniform(0.14, 0.93, 6):
                    end = rng.uniform(0.28, 0.65)
                    arc = origin + rng.uniform(0.08, 0.24) * q + 0.067 * q * q
                    side += (
                        line(t - arc - 0.006 * warp, 0.004)
                        * np.clip(1 - q / end, 0, 1)
                        * (q > 0)
                    )
        fold = 0.16 * np.sin(16 * np.pi * s) + 0.06 * noise(80, 4)
        colours = ([62, 25, 12], [233, 125, 6], [255, 238, 110])
    else:
        main = line(u, 0.065)
        vein = line(u, 0.019)
        side = repeat(10 * (t - 0.23 * abs(u) ** 1.35) + 0.05 * warp, 0.061)
        fold = 0.10 * np.sin(39 * (t - 0.28 * abs(u))) + 0.11 * u
        colours = ([53, 7, 30], [209, 31, 42], [255, 137, 68])
    border = line(1 - abs(u), 0.043) + line(1 - t, 0.024)
    filaments = (
        noise(132, 24) * 0.37
        if gold
        else repeat(38 * t - 6 * abs(u) + 0.42 * warp, 0.07)
    )
    v = (
        1.04
        + fold
        + 0.12 * warp
        + cloud * 1.6
        - 0.41 * (1 - t) ** 3
        - 0.98 * main
        + 0.64 * vein
        - 0.38 * side
        - 0.12 * filaments
        - 0.84 * border
    )
    return paint(
        *colours,
        v,
        0.37 + 0.31 * main + 0.22 * vein + 0.17 * side + 0.15 * border + cloud * 0.55,
    )


pod = paint(
    [64, 17, 5],
    [243, 112, 4],
    [255, 252, 131],
    1.65 - 4 * (t - 0.45) ** 2 - 0.48 * repeat(7 * s, 0.08) + cloud,
    0.6 + 0.18 * repeat(7 * s, 0.08) + cloud,
)
# Small islands share the lower-left quadrant with the luminous fruit.
moss = paint(
    [9, 15, 16],
    [47, 66, 35],
    [150, 155, 74],
    0.91
    + 0.29 * warp
    + cloud * 1.6
    + 0.15 * np.sin(25 * s)
    - 0.55 * line(s - 0.5, 0.04)
    + 0.33 * line(s - 0.5, 0.01)
    - 0.29 * repeat(22 * t - 5 * abs(s - 0.5) + 0.086 * warp, 0.085)
    + 0.41 * line(abs(s - 0.5) - 0.46, 0.045),
    0.51
    + cloud
    + 0.24 * line(s - 0.5, 0.036)
    + 0.09 * repeat(22 * t - 5 * abs(s - 0.5) + 0.086 * warp, 0.085),
)
teal = paint(
    [9, 29, 39],
    [34, 96, 91],
    [156, 239, 181],
    0.48
    + 0.72 * t
    + 0.31 * repeat(t * 9 - abs(s - 0.5) * 3, 0.085)
    + 0.32 * warp
    + cloud
    + 0.31 * line(s - 0.5, 0.04)
    + 0.52 * line(abs(s - 0.5) - 0.47, 0.032),
    0.44 + cloud,
)
purple = paint(
    [53, 18, 49],
    [169, 65, 136],
    [251, 178, 229],
    1.68 - 3 * (t - 0.55) ** 2 + 0.13 * warp + cloud,
    0.52 + cloud,
)
stone = paint(
    [25, 21, 28],
    [88, 73, 71],
    [205, 152, 92],
    0.74 + cloud + 0.17 * warp + 0.61 * repeat(t * 5 + 0.09 * warp, 0.065),
    0.56 + cloud,
)
rust = paint(
    [52, 18, 18],
    [172, 68, 31],
    [251, 181, 73],
    0.85 + 0.22 * warp + cloud + 0.39 * np.sin(t * 23),
    0.53 + cloud,
)


def photo(name):
    image = Image.open(Path(__file__).parent / "photos" / (name + "_1k.png")).convert(
        "L"
    )
    value = np.asarray(image, dtype=float)
    return (value - value.mean()) / value.std()


wood = photo("bark_willow_diff")
relief = photo("bark_willow_disp")
bark = paint(
    [14, 11, 19],
    [99, 62, 43],
    [232, 164, 92],
    0.78 + 0.31 * wood + 0.19 * relief + 0.64 * ridges - 0.56 * cracks,
    0.51 + 0.21 * relief + 0.075 * wood - 0.29 * cracks,
)
rock = photo("rock_face_03_diff")
stone = paint(
    [17, 14, 24],
    [85, 70, 72],
    [196, 135, 80],
    0.81 + 0.42 * rock + 0.25 * repeat(t * 5 + 0.09 * warp, 0.065),
    0.5 + 0.12 * rock,
)


def small(a):
    return a[::2, ::2]


islands = np.vstack(
    [
        np.hstack([small(pod), small(moss)]),
        np.hstack(
            [
                small(teal),
                np.hstack(
                    [
                        small(purple)[:, : n // 4],
                        np.vstack([stone[::4, ::4], rust[::4, ::4]]),
                    ]
                ),
            ]
        ),
    ]
)
atlas = np.vstack([np.hstack([bark, leaf(True)]), np.hstack([islands, leaf(False)])])
Image.fromarray((atlas.astype("uint8") // 4) * 4).save(dest / "T_Wetland.png")

from pack import pack

pack(dest / "T_Wetland.png")
