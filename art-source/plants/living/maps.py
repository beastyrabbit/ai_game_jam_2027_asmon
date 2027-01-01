"""Pigment, height, and pores for the tree-dwelling organisms. No photo input."""

from pathlib import Path
import numpy as np
from PIL import Image

dest = Path(__file__).resolve().parents[2] / "export/plants/living"
rng = np.random.default_rng(451)
n = 384
v, u = np.mgrid[0:1:384j, 0:1:384j]
u = (u - 0.035) / 0.93
v = (v - 0.035) / 0.93


def noise(x, y):
    return np.array(
        Image.fromarray(rng.normal(size=(y, x)).astype("f")).resize(
            (n, n), Image.Resampling.BICUBIC
        )
    )


def line(x, w):
    return np.exp(-((x / w) ** 2))


def clip(a):
    return np.clip(a, 0, 1)


colours = [
    ((50, 29, 9), (178, 116, 22), (255, 205, 62)),  # oxidised outer skin
    ((80, 46, 8), (238, 166, 35), (255, 243, 145)),
    ((37, 15, 51), (102, 47, 105), (211, 130, 122)),
    ((6, 34, 49), (19, 130, 134), (134, 239, 205)),
    ((83, 34, 14), (255, 152, 34), (255, 253, 175)),
    ((4, 26, 34), (32, 103, 71), (147, 207, 86)),
    ((13, 29, 53), (41, 128, 112), (185, 245, 171)),
    ((38, 8, 32), (153, 33, 66), (246, 146, 101)),
    ((24, 16, 25), (86, 53, 43), (177, 115, 53)),
]
rows = []
for i, (low, mid, high) in enumerate(colours):
    x = abs(2 * u - 1)
    warp = noise(9, 8)
    fine = noise(180, 240)
    spots = noise(32, 32)
    phase = 2 * np.pi * (u + 0.017 * warp)
    pores = clip((noise(74, 82) - 1.25) * 1.8)
    p = 0.53 + 0.44 * v + 0.15 * warp + 0.09 * spots + 0.045 * fine
    h = 0.47 + 0.12 * warp + 0.09 * spots + 0.065 * fine
    if i in (5, 6, 7):
        rib = line(x, 0.034)
        veins = line(
            np.sin((v - 0.18 * x**1.25 + 0.012 * warp + 0.03 * u) * np.pi * (9 + i)),
            0.14,
        )
        veins *= 1 - x * 0.68
        p += 0.57 * rib + 0.36 * veins + 0.42 * line(1 - x, 0.062) + 0.42 * v**4
        h += 0.39 * rib + 0.24 * veins
    elif i == 4:
        p += 0.43 + 0.4 * line(v - 0.5, 0.2)
        h += 0.15 * pores
    else:
        web = line(np.sin(phase * 10 + 0.68 * np.sin(v * 11) + 0.39 * spots), 0.24)
        p += 0.57 * web + 0.38 * line(v - 0.92, 0.04) + 0.61 * v**5 - 0.56 * pores
        h += 0.26 * web - 0.37 * pores
    c = (
        np.array(low) * (1 - clip(p))[..., None]
        + np.array(mid) * (clip(p) - clip(p - 1))[..., None]
        + np.array(high) * clip(p - 1)[..., None]
    )
    if i in (0, 1, 2, 3, 8):
        mottled = noise(64, 21)
        beads = clip((noise(51, 48) + 0.45 * warp - 1.42) * 2)
        track = line(np.sin((u + warp * 0.016) * np.pi * 43 + 1.6 * v), 0.16)
        patina = clip((mottled + 0.4 * spots - 0.28) * 0.55)
        c = (
            c * (1 - 0.38 * patina[..., None])
            + np.array([0.76, 0.84, 0.59])
            * ((track * 0.31 + beads * 0.82) * 219)[..., None]
        )
        h += 0.17 * track + 0.4 * beads
        c = np.minimum(c, 255)
    rows.append(np.dstack((c, 255 * clip(h)))[::-1])
atlas = np.vstack([np.hstack(rows[k : k + 3]) for k in (6, 3, 0)])
Image.fromarray(atlas.astype("uint8")).save(dest / "T_Aufsitzer.png")
