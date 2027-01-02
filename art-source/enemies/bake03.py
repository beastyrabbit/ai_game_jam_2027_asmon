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


def bake(p, i, layered=False):
    rng = np.random.default_rng(6321 + i)
    dims = p.high.shape[:2]
    n = p.normal
    lo = normals(p.low, p.sign, p.wrap)
    base = unit(res(lo, dims, False))
    direction = np.gradient(p.low, axis=int(p.rot))
    if not p.rot:
        # Follow constant V through the tapered, independently spaced cross-sections.
        du, dv = np.gradient(p.grid_v)
        direction -= (du / dv)[..., None] * np.gradient(p.low, axis=1)
    tangent = unit(res(direction, dims, False))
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
    if m == "Chitin" and layered:
        # Keep pigment independent of baked visibility, cracks and surface normals.
        # Pale calcified dorsal carina, slate flanks, worn amber cuticle near rims.
        medial = sat(1.0 - 2 * abs(v - 0.49 + 0.031 * cloud))
        crown = sat(0.13 + 0.63 * medial + 0.11 * cloud + 0.047 * grain + 0.023 * micro)
        if name in ("brow", "vane_ridge", "tibia_cuff", "jaw_plate"):
            crown *= 0.48
        if name in ("nose", "tibia_plate", "vane"):
            crown = sat(crown * 1.12 + 0.05)
        slate = mix(
            [25, 36, 37], [61, 79, 79], sat(0.54 + 0.14 * cloud + 0.084 * grain)
        )
        bone = mix(
            [120, 102, 72], [192, 173, 128], sat(0.48 + 0.19 * cloud + 0.069 * grain)
        )
        col = mix(slate, bone, crown**1.48)
        # Abrasion is restricted to the outer margin, independent of fine faults.
        margin = sat((2.85 - edge + 0.28 * cloud + 0.26 * grain) * 1.12)
        wear = margin * sat(0.45 + 0.38 * grain + 0.3 * cloud + 0.12 * micro)
        col = mix(col, [200, 169, 112], wear * 0.71)
        col *= (1 + 0.025 * micro)[..., None]
        # Mineral bloom and exposed keratin grains, independent of the crack field.
        bloom = sat((0.87 * grain + 0.72 * micro + 0.24 * cloud - 1.11) * 1.62)
        col = mix(col, [200, 183, 138], bloom * 0.43)
        dust = sat(0.05 + 0.72 * base[..., 2] + 0.16 * cloud + 0.1 * grain)
        water = sat((0.74 - ao) * 1.6 + sat(0.39 - curve) * 1.6 + 0.11 * micro)
        rough = (
            0.46
            + 0.21 * dust
            - 0.28 * wear
            - 0.38 * water
            + 0.063 * grain
            + 0.049 * micro
            - 0.17 * bloom
        )
        if name.endswith("_in"):
            col = mix(
                [35, 28, 21], [84, 65, 41], sat(0.5 + 0.18 * cloud + 0.07 * grain)
            )
            rough = 0.47 + 0.045 * grain - 0.19 * water
    elif m == "Chitin":
        # Dark chitin below a dry chalk layer. Only water held in pits glints.
        edge = np.full(dims, np.inf, "f")
        for ax in [0, 1]:
            run = np.linalg.norm(np.diff(p.high, axis=ax), axis=2).cumsum(ax)
            run = np.insert(run, 0, 0, axis=ax)
            edge = np.minimum(edge, np.minimum(run, np.take(run, [-1], axis=ax) - run))
        chip = sat((3.55 - edge + 0.84 * grain + 0.31 * micro) * 2) * sat(
            (grain + 0.55 * cloud + 0.19 * micro - 0.56) * 2.9
        )
        mottled = sat(0.46 + 0.22 * cloud + 0.10 * grain + 0.07 * micro)
        base_shell = mix([12, 23, 26], [72, 87, 79], mottled)
        lime = sat(
            0.13
            + 0.239 * cloud
            + 0.109 * grain
            + 0.054 * micro
            + 0.49 * n[..., 2]
            + 0.22 * ring
        )
        if name in ("brow", "vane_ridge", "tibia_cuff", "jaw_plate"):
            lime *= 0.58
        chalk = mix(
            [92, 87, 68], [191, 179, 134], sat(0.46 + 0.21 * cloud + 0.17 * grain)
        )
        col = mix(base_shell, chalk, lime)
        lip = sat((2.1 - edge + 0.26 * grain) * 2)
        col = mix(col, [41, 36, 26], lip * 0.69)
        col *= (1 + 0.054 * micro - 0.36 * ring)[..., None]
        pits = sat((micro - 1.42) * 2.65)
        wear = sat((curve - 0.54) * 3.1 + 0.091 * grain + 0.044 * micro) * sat(
            ao * 1.35
        )
        col = mix(
            col,
            [231, 218, 180],
            sat(0.68 * wear + 0.92 * chip + 0.16 * sat((grain - 0.98) * 1.5)),
        )
        water = sat((0.43 - curve) * 5.5 + 0.72 * pits + 0.56 * crack)
        col = mix(col, [14, 23, 21], sat(0.72 * water + 1.24 * crack + 0.46 * pits))
        rough = (
            0.68
            + 0.051 * grain
            + 0.043 * micro
            + 0.078 * lime
            + 0.066 * chip
            - 0.52 * water
        )
        if name.endswith("_in"):
            col = mix([22, 22, 18], [77, 66, 46], mottled)
            rough = 0.58 + 0.076 * grain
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
            "Organ": ([173, 112, 26], [255, 228, 134]),
            "Yolk": ([144, 78, 4], [255, 203, 54]),
            "Inclusion": ([46, 34, 9], [255, 224, 118]),
            "Cornea": ([213, 234, 225], [252, 255, 255]),
        }[m]
        col = mix(a, b, sat(0.49 + 0.38 * cloud + 0.19 * grain))
        rough = (0.018 if m == "Cornea" else 0.093) + 0.015 * grain
        if m == "Organ":
            # The resin clouds at its attachment and in a ragged perimeter.
            rim = sat(
                (abs(u - 0.5) - 0.27 + 0.033 * grain + 0.052 * cloud) * 8
                + sat((88 - z) / 6)
            )
            foam = sat((micro + 0.36 * grain - 1.22) * 2.6)
            film = sat(rim + 0.16 * grain + 0.12 * cloud + 0.11 * micro)
            col = mix(col, [100, 73, 30], film * 0.84)
            col = mix(col, [255, 237, 157], foam * 0.59)
            rough = 0.158 + 0.026 * grain + 0.34 * film + 0.15 * foam
        if m == "Yolk":
            col = mix(col, [255, 234, 143], sat((grain + 0.4 * micro - 0.53) * 1.5))
    if m not in ("Eye", "Organ", "Inclusion", "Yolk", "Cornea"):
        col = mix(col, [49, 32, 19], dirt * 0.74)
        if not layered:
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
    if m == "Chitin":
        # Invert the varying V coordinates at each atlas column.
        target = np.linspace(0, 1, width)
        source = np.linspace(0, dims[1] - 1, p.low.shape[1])
        for row, t in enumerate(axes[0] * (len(p.low) - 1) / (dims[0] - 1)):
            k = min(int(t), len(p.low) - 2)
            vline = p.grid_v[k] * (1 - (t - k)) + p.grid_v[k + 1] * (t - k)
            xx[row] = np.interp(target, vline, source)
    result = []
    layers = [col / 255, ts * 0.5 + 0.5, np.stack([ao, sat(rough), curve, th], 2)]
    if layered and p.sheet == "Plate":
        layers.append(0.5 + getattr(p, "relief_cm", np.zeros(dims, "f")) / 0.84)
    for j, data in enumerate(layers):
        a = cv2.remap(data, xx, yy, cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)
        if j == 0 and not layered:
            fine = rng.standard_normal(a.shape[:2], dtype="f")
            a *= 1 + 0.027 * fine[..., None]
            if m == "Chitin":
                pore = cv2.GaussianBlur(fine, (0, 0), 1.16)
                a *= (1 - 0.52 * sat((pore - 0.466) * 9))[..., None]
        # Six meaningful bits per scalar are sufficient for the packed masks.
        if j == 2:
            a = np.round(a * 63) / 63
        result.append(np.round(sat(a) * 255).astype("uint8"))
    return result


def run(folder, layered=False):
    with (folder / "master.pkl").open("rb") as f:
        pieces = pickle.load(f)
    for sheet, size in [("Plate", 4096), ("Body", 2048)]:
        maps = [np.zeros((size, size, 3), "uint8") for j in range(2)] + [
            np.zeros((size, size, 4), "uint8")
        ]
        labels = ["Color", "Normal", "ARCT"]
        if layered and sheet == "Plate":
            maps.append(np.full((size, size), 128, "uint8"))
            labels.append("Height")
        maps[1][:] = [128, 128, 255]
        for i, p in enumerate(pieces):
            if p.sheet != sheet:
                continue
            x, y, w, h = p.rect
            for dest, part in zip(maps, bake(p, i, layered)):
                if not p.rot:
                    part = part.swapaxes(0, 1)
                dest[y - 8 : y + h + 8, x - 8 : x + w + 8] = np.pad(
                    part, [(8, 8), (8, 8)] + [(0, 0)] * (part.ndim - 2), mode="edge"
                )
        for label, im in zip(labels, maps):
            path = folder / ("Runner_" + sheet + "_" + label + ".png")
            assert cv2.imwrite(
                str(path),
                im[::-1]
                if im.ndim == 2
                else cv2.cvtColor(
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
            relief += 0.22 * sat((base * 0.41 - grains - 1.05) * 2) - 0.38 * sat(
                (fine + base * 0.24 - 1.36) * 2.1
            )
            dx, dy = [
                (np.roll(relief, 1, axis=i) - np.roll(relief, -1, axis=i)) * 0.84
                for i in [1, 0]
            ]
            detail = unit(np.stack([dx, dy, np.ones_like(dx)], 2))
            assert cv2.imwrite(
                str(folder / "Runner_Chitin_Detail.png"),
                np.round((detail[::-1, :, ::-1] * 0.5 + 0.5) * 255).astype("uint8"),
            )
            continue
        elif key in ("Skin", "Joint", "Mouth"):
            relief -= 0.39 * sat((grains + 0.24 * fine - 1.11) * 2)
        elif key == "Horn":
            relief += 0.08 * band(14)
        h = sat(0.5 + relief)
        assert cv2.imwrite(
            str(folder / ("Runner_" + key + "_Relief.png")),
            np.round(h * 255).astype("uint8"),
        )
    moss_leaves(folder)
    # Dense spore heads, each cushion sampled on its own square of the atlas.
    rng = np.random.default_rng(945)
    y, x = np.indices((512, 512))
    radial = np.hypot((x % 50 - 24.5) / 22, (y % 50 - 24.5) / 22)
    field = rng.standard_normal((512, 512), dtype="f")
    clump = cv2.GaussianBlur(field, (0, 0), 2.56) * 8
    leaf = cv2.GaussianBlur(field, (0, 0), 0.68) * 2.1
    relief = 0.32 * clump + 0.58 * leaf + 0.14 * field
    dy, dx = np.gradient(relief)
    light = sat(1.05 - 0.87 * radial**2 + 0.24 * clump + 0.21 * leaf)
    pigment = mix([23, 26, 8], [110, 133, 44], light)
    pigment = mix(
        pigment, [181, 185, 69], sat((leaf + 0.19 * field - 0.72) * 1.4) * light
    )
    norm = unit(np.stack([-dx, -dy, np.ones_like(dx)], 2)) * 0.5 + 0.5
    arct = np.stack(
        [
            0.21 + 0.75 * light,
            0.81 + 0.05 * leaf,
            0.48 + 0.21 * leaf,
            0.03 + 0.09 * light,
        ],
        2,
    )
    for label, arr in [("Color", pigment / 255), ("Normal", norm), ("ARCT", arct)]:
        path = folder / ("Runner_Moss_" + label + ".png")
        arr[radial > 1.1] = 0
        a = np.round(255 * sat(arr)).astype("uint8")[::-1]
        assert cv2.imwrite(
            str(path),
            cv2.cvtColor(
                a, cv2.COLOR_RGB2BGR if a.shape[2] == 3 else cv2.COLOR_RGBA2BGRA
            ),
        )


def moss_leaves(folder):
    # A seamless relief of short rosettes. Height also colours the pale tips.
    field = np.zeros((512, 512), "f")
    rng = np.random.default_rng(954)
    y, x = np.mgrid[-13:14, -13:14]
    for j in range(2400):
        i, k = rng.integers(512, size=2)
        idx = np.ix_((i + y[:, 0]) % 512, (k + x[0]) % 512)
        phi = np.arctan2(y, x) + rng.uniform(0, 2 * np.pi)
        radius = np.hypot(x, y) / rng.uniform(5.2, 12.4)
        lobe = np.cos(phi * rng.integers(5, 9) + radius * 1.5)
        height = sat((lobe + 0.24) * 1.1) * sat((1 - radius) * 4) * sat(radius * 3)
        field[idx] = np.maximum(field[idx], height * rng.uniform(0.52, 1))
    field = cv2.GaussianBlur(np.pad(field, 2, mode="wrap"), (5, 5), 0.59)[2:-2, 2:-2]
    assert cv2.imwrite(
        str(folder / "Runner_Moss_Relief.png"),
        np.round(255 * field[::-1]).astype("uint8"),
    )


def compact(folder):
    small = folder / "2048"
    small.mkdir(exist_ok=True)
    for path in folder.glob("Runner_Plate_*.png"):
        src = cv2.imread(str(path), cv2.IMREAD_UNCHANGED).astype("f") / 255
        if "Color" in path.name:
            src = np.where(src <= 0.04045, src / 12.92, ((src + 0.055) / 1.055) ** 2.4)
        buf = cv2.resize(src, (2048, 2048), interpolation=cv2.INTER_AREA)
        if "Color" in path.name:
            buf = np.where(
                buf <= 0.0031308, 12.92 * buf, 1.055 * buf ** (1 / 2.4) - 0.055
            )
        if "ARCT" in path.name:
            buf = np.round(buf * 63) / 63
        if "Normal" in path.name:
            buf = 0.5 + 0.5 * unit(buf * 2 - 1)
        assert cv2.imwrite(
            str(small / path.name),
            np.round(sat(buf) * 255).astype("uint8"),
            [cv2.IMWRITE_PNG_COMPRESSION, 4],
        )


if __name__ == "__main__":
    folder = Path(sys.argv[1])
    if "compact" not in sys.argv:
        run(folder, "04" in sys.argv)
    compact(folder)
