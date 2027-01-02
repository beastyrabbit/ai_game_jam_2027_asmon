"""Bake matching high and low surface parameters to the two non-overlapping atlases."""

import pickle, sys
from pathlib import Path
import cv2, numpy as np
from sculpt03 import uv, normals, unit, sat, res


def mix(x, y, t):
    t = t[..., None]
    return np.asarray(x, dtype="f") * (1 - t) + np.asarray(y, dtype="f") * t


def dot(a, b):
    return np.sum(a * b, axis=-1)


def bake(p, i):
    rng = np.random.default_rng(6321 + i)
    dims = p.high.shape[:2]
    n = p.normal
    lo = normals(p.low, p.sign, p.wrap)
    base = unit(res(lo, dims, False))
    tangent = unit(res(np.gradient(p.low, axis=int(p.rot)), dims, False))
    bit = unit(np.cross(base, tangent)) * (-1 if p.sign ^ p.rot else 1)
    tangent = unit(tangent - dot(tangent, base)[..., None] * base)
    ts = unit(
        np.stack([dot(tangent, n), dot(bit, n), np.maximum(0.38, dot(base, n))], axis=2)
    )
    curve = dot(n, cv2.GaussianBlur(p.high, (0, 0), 1.6) - p.high)
    curve = sat(0.5 - curve * 2.7)
    ao, th = cv2.GaussianBlur(p.contact, (0, 0), 1.16).transpose(2, 0, 1)
    cloud, grain, micro, crack, ring = p.data.transpose(2, 0, 1)
    name = p.chart.name
    m = p.mat
    u, v = uv(dims)
    edge = np.minimum(
        np.minimum(u, 1 - u) * p.span[0], np.minimum(v, 1 - v) * p.span[1]
    )
    z = p.high[..., 2]
    dirt = sat((18 - z + cloud * 4 + grain * 2) / 14)
    rough = 0.36 + grain * 0.059 + cloud * 0.063 + micro * 0.036
    if m == "Chitin":
        # Tortoiseshell pigmentation, thin pale margins, oxidised recesses and impact lips.
        mottled = sat(0.46 + cloud * 0.25 + 0.16 * grain + micro * 0.058)
        dark = [22, 28, 29]
        warm = [112, 64, 33]
        pale = [216, 182, 132]
        if name in [
            "vane_ridge",
            "vane_skirt",
            "tibia_cuff",
            "crown",
            "brow",
            "jaw_plate",
        ]:
            dark, warm, pale = [14, 23, 24], [65, 75, 67], [201, 158, 91]
        hide = mix(dark, warm, mottled)
        exposed = sat(
            0.25
            + 0.125 * cloud
            + 0.125 * grain
            + 0.044 * micro
            + (0.49 if name in ("vane", "nose") else 0.24) * n[..., 2]
        )
        col = mix(hide, pale, exposed**1.34)
        if name == "vane":
            sweep = (
                v + 0.17 * np.sin(4 * u) + 0.033 * cloud + 0.016 * grain + 0.004 * micro
            )
            stain = sat((sweep - 0.41) * 14) * sat((0.82 - sweep) * 9)
            col = mix(col, [26, 43, 38], 0.73 * stain)
            band = sat((0.032 - abs(sweep - 0.407)) * 32)
            col = mix(col, [216, 133, 36], band * 0.88)
        if name in ["nose", "femur_plate", "tibia_plate", "tail0"]:
            strip = sat(
                (0.084 - abs(abs(v - 0.5) - 0.238) + 0.014 * cloud + 0.008 * grain) * 30
            )
            col = mix(col, [31, 39, 35], 0.64 * strip)
            strip = sat(
                (0.024 - abs(abs(v - 0.5) - 0.17) + 0.008 * cloud + 0.005 * grain) * 50
            )
            col = mix(col, [199, 119, 42], 0.8 * strip)
        lip = sat((2.3 - edge + 0.65 * grain + 0.28 * micro) * 1.6)
        col = mix(col, [50, 35, 23], 0.78 * lip)
        wear = sat((curve - 0.62) * 2.65 + 0.097 * grain + 0.071 * micro) * sat(
            ao * 1.25
        )
        col = mix(col, [239, 209, 161], wear * 0.96)
        col = mix(col, [38, 24, 17], sat(crack * 1.44 + 0.084 * ring))
        col = mix(
            col,
            [187, 194, 140],
            sat((grain + 0.6 * cloud + 0.6 * micro - 1.83) * 1.6) * 0.77,
        )
        col *= (1 + 0.055 * micro - 0.21 * ring)[..., None]
        col = mix(col, [12, 15, 12], sat((micro + 0.75 * grain - 1.64) * 2) * 0.85)
        rough += 0.047 * ring + 0.15 * crack + 0.145 * (1 - ao) - wear * 0.12
        if name.endswith("_in"):
            col = mix([38, 24, 16], [100, 63, 38], mottled)
            rough += 0.125
    elif m == "Horn":
        col = mix(
            [58, 31, 16],
            [226, 201, 146],
            sat((u - 0.14) * 1.5 + 0.11 * grain + 0.13 * cloud),
        )
        col = mix(col, [43, 29, 25], sat((u - 0.68) * 3.25 + 0.06 * grain))
        if name == "tooth":
            col = mix([139, 88, 58], [251, 226, 168], sat(u * 2 + 0.15 * cloud))
        if name == "shutter":
            col = mix([16, 16, 11], [86, 49, 21], sat(cloud + 0.4))
        col *= (1 - 0.24 * ring + 0.046 * micro)[..., None]
        rough -= 0.081
    elif m in ("Skin", "Tendon", "Mouth", "Joint", "Membrane"):
        a, b = {
            "Skin": ([27, 15, 20], [134, 77, 52]),
            "Joint": ([11, 13, 16], [80, 48, 32]),
            "Mouth": ([41, 12, 25], [172, 86, 67]),
            "Tendon": ([60, 29, 18], [220, 155, 81]),
            "Membrane": ([45, 25, 12], [196, 135, 49]),
        }[m]
        col = mix(
            a, b, sat(0.47 + 0.14 * cloud + 0.13 * grain + 0.06 * micro - 0.31 * ring)
        )
        if m == "Membrane":
            vein = abs(np.sin(v * 22 + u * 5 + 0.4 * grain))
            col = mix(col, [55, 28, 11], sat((0.31 - vein) * 4))
        rough += dict(
            Skin=-0.035, Joint=-0.095, Mouth=-0.155, Tendon=-0.07, Membrane=0.079
        )[m]
    elif m == "Eye":
        # Hexagonal ommatidia over a dark, optically recessed centre.
        x = (u - 0.56) * 24
        y = (v - 0.245) * 39
        ix = np.round(x)
        dy = y - 0.5 * (ix % 2)
        d = np.hypot(x - ix, dy - np.round(dy))
        limbus = sat((np.hypot(x, y) - 2.4) * 0.68) * sat((7.2 - np.hypot(x, y)) * 0.73)
        col = mix(
            [7, 10, 9], [222, 126, 37], limbus * sat(0.89 + 0.2 * grain - 0.93 * d)
        )
        rough = 0.08 + 0.054 * d
        col *= (1 + 0.28 * sat((0.17 - d) * 9))[..., None]
    else:
        a, b = {
            "Organ": ([128, 44, 2], [255, 139, 14]),
            "Yolk": ([180, 39, 0], [255, 150, 16]),
            "Inclusion": ([94, 34, 2], [226, 109, 12]),
            "Cornea": ([213, 234, 225], [252, 255, 255]),
        }[m]
        col = mix(a, b, sat(0.49 + 0.38 * cloud + 0.19 * grain))
        rough = (0.018 if m == "Cornea" else 0.093) + 0.015 * grain
    if m not in ("Eye", "Organ", "Inclusion", "Yolk", "Cornea"):
        col = mix(col, [49, 32, 19], dirt * 0.74)
        col *= (0.76 + 0.24 * ao)[..., None]
        rough += 0.1 * dirt
    height, width = p.rect[2:] if not p.rot else p.rect[2:][::-1]
    axes = [
        np.interp(
            np.linspace(0, 1, num), t, np.linspace(0, dims[j] - 1, len(t))
        ).astype("f")
        for j, (num, t) in enumerate(zip((height, width), p.axis))
    ]
    xx, yy = np.meshgrid(axes[1], axes[0])
    result = []
    for j, data in enumerate(
        [col / 255, ts * 0.5 + 0.5, np.stack([ao, sat(rough), curve, th], 2)]
    ):
        a = cv2.remap(data, xx, yy, cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)
        if j == 0:
            fine = rng.standard_normal(a.shape[:2], dtype="f")
            a *= 1 + 0.044 * fine[..., None]
        result.append(np.round(sat(a) * 255).astype("uint8"))
    return result


def run(folder):
    with (folder / "master.pkl").open("rb") as f:
        pieces = pickle.load(f)
    for sheet, size in [("Plate", 4096), ("Body", 2048)]:
        maps = [np.zeros((size, size, 3), "uint8") for j in range(2)] + [
            np.zeros((size, size, 4), "uint8")
        ]
        maps[1][:] = [128, 128, 255]
        for i, p in enumerate(pieces):
            if p.sheet != sheet:
                continue
            x, y, w, h = p.rect
            for dest, part in zip(maps, bake(p, i)):
                if not p.rot:
                    part = part.transpose(1, 0, 2)
                dest[y - 8 : y + h + 8, x - 8 : x + w + 8] = np.pad(
                    part, ((8, 8), (8, 8), (0, 0)), mode="edge"
                )
        for label, im in zip(("Color", "Normal", "ARCT"), maps):
            path = folder / ("Runner_" + sheet + "_" + label + ".png")
            assert cv2.imwrite(
                str(path),
                cv2.cvtColor(
                    im[::-1],
                    cv2.COLOR_RGB2BGR if im.shape[2] == 3 else cv2.COLOR_RGBA2BGRA,
                ),
                [cv2.IMWRITE_PNG_COMPRESSION, 4],
            )
            print(path.name, path.stat().st_size)
    # Small-scale, derivative-friendly detail over the unique bakes.
    for j, key in enumerate(
        ("Chitin", "Skin", "Horn", "Joint", "Membrane", "Mouth", "Tendon")
    ):
        rng = np.random.default_rng(815 + j)

        def band(scale):
            a = rng.standard_normal((scale, scale), dtype="f")
            v = np.arange(512, dtype="f") * (scale / 512)
            x, y = np.meshgrid(v, v)
            return cv2.remap(a, x, y, cv2.INTER_CUBIC, borderMode=cv2.BORDER_WRAP)

        base = band(38)
        grains = band(109)
        fine = band(244)
        relief = base * 0.072 + grains * 0.072 + fine * 0.045
        if key == "Chitin":
            relief += 0.29 * sat((0.48 * base - grains - 0.98) * 1.9) - 0.31 * sat(
                (fine + base * 0.24 - 1.6) * 2.1
            )
        elif key in ("Skin", "Joint", "Mouth"):
            relief -= 0.39 * sat((grains + 0.24 * fine - 1.11) * 2)
        elif key == "Horn":
            relief += 0.08 * band(14)
        h = sat(0.5 + relief)
        assert cv2.imwrite(
            str(folder / ("Runner_" + key + "_Relief.png")),
            np.round(h * 255).astype("uint8"),
        )
    # Individual cushion fronds, one 20 x 20 cell per blade, 3 pixels of edge padding.
    rng = np.random.default_rng(945)
    y, x = np.indices((1024, 1024))
    t = sat((y % 20 - 3) / 13)
    v = (x % 20 - 9.5) / 6.5
    midrib = np.exp(-(v**2) * 55)
    variation = rng.uniform(0.64, 1.42, (52, 52))[y // 20, x // 20]
    pigment = (
        mix([39, 33, 12], [146, 166, 45], t) * variation[..., None]
        + midrib[..., None] * 12
    )
    norm = (
        unit(np.stack([v * 0.45, np.sin(t * 5) * 0.24, np.ones_like(t)], 2)) * 0.5 + 0.5
    )
    arct = np.stack(
        [
            0.32 + 0.67 * t,
            0.65 + 0.16 * midrib,
            0.38 + 0.39 * midrib,
            0.02 + 0.11 * midrib,
        ],
        2,
    )
    for label, arr in [("Color", pigment / 255), ("Normal", norm), ("ARCT", arct)]:
        path = folder / ("Runner_Moss_" + label + ".png")
        a = np.round(255 * sat(arr)).astype("uint8")[::-1]
        assert cv2.imwrite(
            str(path),
            cv2.cvtColor(
                a, cv2.COLOR_RGB2BGR if a.shape[2] == 3 else cv2.COLOR_RGBA2BGRA
            ),
        )


if __name__ == "__main__":
    run(Path(sys.argv[1]))
