"""Bake surface maps in the same UV domain as the dense displacement grids."""

import sys
from pathlib import Path

import numpy as np
from numpy import cos, exp, pi, sin
from PIL import Image
from tracks import wheel_offset

out = Path(sys.argv[1])
rng = np.random.default_rng(8143)


def noise(n, m=None):
    return np.asarray(
        Image.fromarray(rng.standard_normal((m or n, n)).astype("f")).resize(
            (N, N), Image.Resampling.BICUBIC
        )
    )


def scan(key, channel, reps=1):
    im = Image.open(out / (key + "_" + channel + ".jpg")).resize((N // reps,) * 2)
    a = np.asarray(im if channel == "Diffuse" else im.convert("L"), dtype="f")
    if reps != 1:
        a = np.tile(a, (reps, reps, 1) if a.ndim == 3 else (reps, reps))
    return a


def sat(a):
    return np.clip(a, 0, 1)


def mix(a, b, f):
    return a + (b - a) * f[..., None]


def save(key, a):
    Image.fromarray(np.uint8(np.clip(a, 0, 255))).save(
        out / (key + ".png"), compress_level=2
    )


def bake(key, h, color, rough, thickness, width, normal_gain=1):
    save(key + "_Color", color)
    np.save(out / (key + ".npy"), h.astype("f"))
    dy, dx = np.gradient(h * (N * normal_gain / width))
    length = np.sqrt(dx**2 + dy**2 + 1)
    save(
        key + "_NormalDX",
        127.5 + 127.5 * np.stack((-dx / length, -dy / length, 1 / length), axis=2),
    )
    curve = np.gradient(dx, axis=1) + np.gradient(dy, axis=0)
    # Horizon occlusion estimate at three radii in the tangent plane.
    ao = np.zeros_like(h)
    for r in (3, 12, 48):
        for axis in (0, 1):
            ao += (
                sat(
                    (np.roll(h, r, axis) + np.roll(h, -r, axis) - 2 * h)
                    * N
                    / (r * width)
                )
                * 0.145
            )
    save(
        key + "_ACTR",
        np.stack((1 - ao, 0.5 - 0.33 * curve, thickness, rough), axis=2) * 255,
    )
    print(key, flush=True)


N = 2048
v, u = (np.indices((N, N), dtype="f") + 0.5) / N
v = 1 - v
for i, k in enumerate(["Faltenblatt", "Lanzette", "Nessel", "Huelle"]):
    grain = noise(1024)
    broad = noise(8) + 0.53 * noise(22) + 0.23 * noise(64)
    warp = 0.008 * noise(12, 9) + 0.0018 * noise(62)
    x = abs(u - 0.5 + 0.004 * sin(v * 18))
    rib = exp(-((x / 0.014) ** 2))
    phase = (
        v - x * (0.34 + 0.1 * i) - 0.41 * x * x + warp * 0.45 + 0.009 * sin(18 * v)
    ) * (13 + i * 3)
    branch = exp(-((sin(phase * pi) / 0.19) ** 2))
    fine = exp(-((sin((phase * 5 + warp * 5) * pi) / 0.28) ** 2))
    edge = sat((x - 0.445 + 0.018 * broad) * 22) + sat((v - 0.95 + warp) * 28)
    sick = sat((noise(32) + broad * 0.35 - 1.6) * 2) + 0.55 * sat(
        (noise(160) - 1.9) * 4
    )
    if i == 3:
        phase = u * 11 + 0.32 * sin(7 * v) + warp * 3
        rib = exp(-((sin(pi * phase) / 0.24) ** 2))
        branch = exp(-((sin(pi * (phase * 3 + 0.4 * sin(v * 16))) / 0.2) ** 2))
        edge = sat((v - 0.81 + 0.066 * broad) * 7)
    rgb = np.array([(70, 97, 46), (47, 85, 56), (122, 115, 53), (166, 103, 43)][i], "f")
    color = (0.81 + v * 0.28 + 0.15 * broad + 0.044 * grain)[..., None] * rgb
    color += ((0.79 * rib + 0.36 * branch + 0.13 * fine) * (1 - 0.31 * x))[
        ..., None
    ] * np.array([81, 64, 28], "f")
    color = mix(
        color, np.array([108, 62, 28], "f") + broad[..., None] * 16, sat(edge + sick)
    )
    h = (
        0.0013 * rib
        + 0.00032 * branch
        + 0.000075 * fine
        + 0.000034 * grain
        + 0.00013 * broad
        - 0.00012 * sick
    )
    bake(
        k,
        h,
        color,
        (0.73 if i == 3 else 0.47) + 0.055 * broad + 0.12 * edge,
        (0.065 if i == 3 else 0.21) + 0.43 * rib + 0.17 * branch + 0.11 * sick,
        0.26,
        0.56,
    )

N = 4096
v, u = (np.indices((N, N), dtype="f") + 0.5) / N
x, y = u * 8 - 4, 4 - v * 8


def ground():
    n = noise(9) + 0.53 * noise(28) + 0.21 * noise(98)
    m = sat((x - 0.85 + 0.21 * n) * 1.25)
    wet = sat(0.71 - 0.32 * n - 0.47 * m)
    h = (
        0.013 * n
        + 0.004 * noise(73)
        + 0.002 * noise(231)
        + 0.09 * m
        + 0.055 * x * m
        - 0.039
    )
    h += 0.034 * (scan("forest_floor", "Displacement", 2) / 255 - 0.5)
    h += 0.032 * (scan("brown_mud_rocks_01", "Displacement", 2) / 255 - 0.5)
    # A lorry left the slab on a curve and dug two chevron ruts.
    # Place staggered blocks on both sides of each tread, smearing the exit under slip.
    track = x - 0.09 - 0.29 * y - 0.08 * sin(2 * y)
    lateral = wheel_offset(x, y) + 0.012 * n
    rut = abs(lateral)
    wheel = sat((0.218 - rut) * 28)
    slip = sat(0.49 + 0.38 * n + 0.16 * sin(4 * y))
    phase = (
        y + 0.041 * n + 0.012 * noise(36) + 0.047 * (lateral > 0) + 0.072 * (track > 0)
    )
    shoulder = exp(-(((rut - 0.253 + 0.021 * n) / 0.067) ** 2))
    lug = np.zeros_like(x)
    for j in (-1, 1):
        across = sat((0.079 - abs(lateral - j * 0.115)) * 80)
        along = (phase - 0.39 * rut) % 0.212
        lug += across * sat((0.065 + 0.021 * slip - abs(along - 0.103)) * 58)
    center = sat((0.043 - rut) * 85) * sat(
        (0.054 - abs((phase - 0.064) % 0.212 - 0.106)) * 53
    )
    imprint = (lug + center) * wheel * (1 - 0.83 * slip)
    h += (
        shoulder * (0.047 + 0.017 * n + 0.009 * noise(93))
        - 0.046 * wheel
        - 0.036 * imprint
    )
    wet = sat(wet + 0.24 * imprint - 0.18 * shoulder)
    h -= 0.13 * exp(-((x + 0.73) ** 2 + (y + 0.74) ** 2) / 0.39)
    h -= 0.08 * sat(-x * 3)
    rgb = mix(
        scan("brown_mud_rocks_01", "Diffuse", 2), scan("forest_floor", "Diffuse", 2), m
    )
    rgb = mix(
        rgb, scan("forest_leaves_03", "Diffuse", 2), sat(m * (0.31 + 0.4 * noise(11)))
    )
    rgb *= (0.97 + 0.12 * n - 0.13 * wheel - 0.17 * imprint - 0.19 * wet)[..., None]
    bake("Boden", h, rgb, sat(0.78 - 0.49 * wet - 0.12 * wheel), sat(h + 0.43), 8, 0.52)


ground()


def concrete():
    n = noise(13) + 0.52 * noise(57) + 0.26 * noise(212)
    h = (scan("concrete_floor_damaged_01", "Displacement", 2) / 255 - 0.5) * 0.045
    h += noise(800) * 0.00045 + 0.002 * n
    color = scan("concrete_floor_damaged_01", "Diffuse", 2)
    line = sat((0.084 - abs(x + 0.49 + 0.002 * n)) * 670)
    worn = sat(0.55 + 0.48 * noise(81) + 0.26 * n + 0.33 * noise(825))
    oil = sat(3 * (0.52 - ((x + 1.57) ** 2 + (y + 0.22) ** 2) * 1.8 + 0.21 * n))
    tire = sat((0.18 - abs(abs(x + 1.93 + 0.09 * sin(y)) - 0.71)) * 10)
    color = mix(color, np.array([222, 164, 50], "f"), worn * line)
    color *= (0.81 + 0.075 * n - 0.22 * tire - 0.58 * oil)[..., None]
    bake(
        "Platten",
        h + 0.001 * worn * line,
        color,
        sat(0.76 + 0.09 * n - 0.51 * oil - 0.12 * tire),
        sat(0.8 + h * 6),
        8,
        0.76,
    )


concrete()
h = scan("bark_willow", "Displacement") / 255
bake(
    "Borke",
    0.085 * h,
    scan("bark_willow", "Diffuse"),
    scan("bark_willow", "Rough") / 255,
    0.16 + 0.79 * h,
    2.4,
    0.51,
)

# Woven sandbags.
rng = np.random.default_rng(8143)
N = 2048
v, u = (np.indices((N, N), dtype="f") + 0.5) / N
grain = noise(1340)
dirt = noise(13) + 0.52 * noise(49) + 0.21 * noise(190)
weave = sin(2 * pi * 356 * u) * cos(2 * pi * 169 * v) + 0.45 * sin(
    4 * pi * 356 * u + 0.3 * dirt
)
stamp = ((abs(v - 0.32) < 0.009) | (abs(v - 0.35) < 0.004)) & (grain + dirt > -0.94)
fiber = (
    0.7
    + 0.11 * dirt
    + 0.098 * grain
    + 0.15 * weave
    + 0.18 * cos(v * pi)
    - 0.36 * sat(1.7 * noise(8) - 1.12)
    - 0.32 * stamp
)
bake(
    "Jute",
    0.00051 * weave + 0.00016 * grain + 0.00034 * dirt,
    np.array([141, 127, 83], "f") * fiber[..., None],
    0.81 + 0.05 * dirt,
    0.6 + 0.1 * weave,
    1.53,
    0.81,
)

# Formwork pores and paint share the unwrapped front face of the barricade.
N = 2048
v, u = (np.indices((N, N), dtype="f") + 0.5) / N
v = 1 - v
x = (u - 0.5) * 2.87
z = 0.85 * v
grain = noise(1520)
cloud = noise(14, 6) + 0.52 * noise(76, 24) + 0.24 * noise(285, 91)
pits = sat((noise(593, 171) - 2.34) * 2.7) + sat((noise(182, 55) - 2.52) * 2.2)
dust = sat(0.26 + cloud * 0.12 + 0.51 * (1 - v) ** 6)
color = (181 + cloud * 7 + grain * 5 - pits * 66 - dust * 47)[..., None] * np.array(
    [1, 0.98, 0.93], "f"
)
zone = sat((0.161 - abs(z - 0.585)) * 2800) * sat((1.33 - abs(x)) * 1150)
yellow = sat((0.095 - abs((x + 0.73 * z) % 0.38 - 0.19)) * 700)
chip = sat((noise(188, 53) + 0.67 * cloud + 0.35 * grain + 1.6 * pits - 2.27) * 3)
paint = zone * (1 - chip)
color = mix(
    color,
    mix(np.array([37, 37, 33], "f"), np.array([221, 146, 34], "f"), yellow)
    * (1 + 0.046 * cloud + 0.035 * grain)[..., None],
    paint,
)
bake(
    "Schalung",
    0.00019 * grain - 0.0022 * pits + 0.00047 * paint,
    color,
    0.81 - 0.31 * paint + 0.055 * cloud,
    0.82 - 0.23 * pits,
    1.34,
    0.66,
)
