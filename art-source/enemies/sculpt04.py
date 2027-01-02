"""Chitin folds and edge injuries in the actual animated cage. Units are cm."""

from pathlib import Path
import pickle, sys
import numpy as np
from sculpt03 import anatomy, layout, master, relief, sat, unit, uv
from fit03 import fit
from meshkit import vnoise

# Number of ordinary rows, cross samples, relief, fracture positions (signed by edge).
forms = {
    "vane": (106, 41, 3.8, [0.246, -0.337, 0.435, 0.563, -0.663, 0.752, 0.862]),
    "vane_ridge": (62, 17, 2.4, [0.32, 0.48, -0.658, 0.809]),
    "vane_skirt": (49, 16, 2.3, [0.286, 0.473, 0.692, 0.852]),
    "nose": (49, 30, 2.85, [-0.212, 0.405, -0.608, 0.753]),
    "brow": (39, 21, 2.36, [0.24, -0.486, 0.655, 0.809]),
    "crown": (21, 17, 1.52, [-0.37, 0.717]),
    "cheek": (21, 15, 1.25, [0.32, -0.694]),
    "tibia_plate": (24, 28, 2.4, [-0.276, 0.497, -0.713]),
    "femur_plate": (21, 24, 1.87, [0.283, -0.517, 0.752]),
    "tibia_cuff": (12, 21, 1.24, [-0.51]),
}


def sample(a, u, v):
    x = u * (len(a) - 1)
    y = v * (a.shape[1] - 1)
    i = np.minimum(x.astype(int), len(a) - 2)
    j = np.minimum(y.astype(int), a.shape[1] - 2)
    r = (x - i)[..., None]
    t = (y - j)[..., None]
    return (1 - r) * ((1 - t) * a[i, j] + t * a[i, j + 1]) + r * (
        (1 - t) * a[i + 1, j] + t * a[i + 1, j + 1]
    )


def shell(p, q, i):
    key = p.chart.name
    n, m, gain, centres = forms[key]
    r = np.random.default_rng(9987 + i)
    centers = abs(np.array(centres)) + r.uniform(-0.026, 0.026, len(centres))
    limits = np.r_[0, (centers[:-1] + centers[1:]) * 0.5, 1]
    across = np.linspace(0, 1, m)
    rows = []
    for j, c in enumerate(centers):
        a, b = limits[j : j + 2]
        side = 1 - across if centres[j] > 0 else across
        depth = r.uniform(0.31, 0.77)
        if key == "vane" and j == 3:
            depth = 0.88
        if key == "nose":
            depth *= 0.78
        # The end of each split turns as the shell grows. Offset both walls
        # together so neighbouring rows remain ordered even near the narrow tip.
        jitter = np.interp(across, np.linspace(0, 1, 11), r.uniform(-0.102, 0.102, 11))
        fracture = c + (b - a) * (
            (side - 0.41) * r.uniform(-0.35, 0.37)
            + jitter
            + r.uniform(-0.025, 0.025, m)
        )
        width = (
            (b - a)
            * r.uniform(0.048, 0.095)
            * (0.55 + 0.55 * sat(1 - side / depth) + r.uniform(-0.11, 0.11, m))
        )
        fracture = np.clip(fracture, a + 2.35 * width, b - 1.77 * width)
        strength = sat((depth - side) * 7) * r.uniform(0.84, 1, m)
        end = np.ones_like(side) * r.uniform(0.086, 0.203)
        # Shelf, broken lip, wall, recessed floor and the opposing wall.
        section = [
            (-2.05, 0.14, 0.08),
            (-1.22, 0.35, 0.32),
            (-0.78, 0.17, 0.6),
            (-0.37, -0.81, 0.87),
            (0.14, -0.94, 1),
            (0.48, -0.8, 0.88),
            (0.85, -0.03, 0.59),
            (1.43, 0.04, 0.16),
        ]

        def add(x, h, notch):
            rows.append(
                np.stack(
                    [
                        x + 0 * side,
                        side,
                        strength,
                        h + 0 * side,
                        notch * end,
                        side if centres[j] < 0 else 1 - side,
                    ],
                    -1,
                )
            )

        count = max(2, int((b - a) * n * 0.5))
        for x in np.linspace(a, fracture - width * 2.05, count, endpoint=False):
            add(x, 0, 0)
        for t, h, k in section:
            add(fracture + t * width, h, k)
        for x in np.linspace(fracture + width * 1.43, b, count + 1)[1:-1]:
            add(x, 0, 0)
        if j == len(centers) - 1:
            add(1, 0, 0)
    u, side, strength, profile, notch, v = np.array(rows).transpose(2, 0, 1)
    assert np.min(np.diff(u, axis=0)) > 0
    v = v + np.sign(0.5 - v) * notch * sat(1 - side * 2.35)
    assert np.min(np.diff(v, axis=1)) > 0
    top = sample(p.P[1:-1, 1:-1], u, v)
    base = sample(q.P, u, v)
    d = top - base
    normal = unit(d)
    thick = np.linalg.norm(d, axis=2)
    # A sweeping keel and one secondary fold. Their widths follow anatomy.
    mid = 0.48 + 0.083 * np.sin(5.2 * u + i * 0.17)
    if key == "nose":
        mid = 0.5 + 0.022 * np.sin(u * 11)
    if key == "vane":
        mid = 0.565 + 0.08 * np.sin(u * 6)
    delta = abs(v - mid)
    ridge = np.maximum(0, 1 - delta / 0.265) ** 1.45
    rolled = np.exp(-(((delta - 0.322) / 0.062) ** 2))
    swell = np.sin(np.pi * u) ** 0.68
    fluting = 0.18 * np.cos(15 * u + v * 5 + i) + 0.09 * np.sin(31 * u - 5 * v + i)
    lip = 0.32 + 0.9 * ridge + 0.24 * rolled + fluting
    if key.startswith("vane"):
        # Raise and flare individual growth fronts towards the back.
        for center, slant, height in [
            (0.328, 0.084, 0.75),
            (0.515, 0.12, 1.12),
            (0.705, 0.091, 0.87),
            (0.844, 0.066, 0.57),
        ]:
            k = u - center - slant * (v - 0.5) + 0.013 * np.sin(9 * v + i * 0.3)
            lip += (
                height
                * np.exp(-((k / np.where(k > 0, 0.012, 0.057)) ** 2))
                * sat((v - 0.09) * 3)
            )
    else:
        k = u - (0.45 + 0.123 * np.cos(v * 5.7 + i * 0.22))
        lip += 0.56 * np.exp(-((k / np.where(k > 0, 0.024, 0.15)) ** 2))
    gain *= swell
    if key in ["tibia_plate", "femur_plate", "tibia_cuff"]:
        gain *= sat((top[..., 2] - 35) / 24) * sat((np.minimum(v, 1 - v)) * 6)
    if key == "cheek":
        gain *= 0.56
    if key == "vane_ridge":
        # The ridge stands above the main shell, exposing the return.
        offset = normal * (gain * 1.34)[..., None]
        top += offset
        base += offset
    rise = gain * np.maximum(0.04, lip)
    height = (
        rise
        + np.maximum(0, profile) * gain * strength
        + np.minimum(0, profile) * strength * (rise + thick * 0.77)
    )
    # Wind-broken growth lines and pits in the raised cuticle. Constrain the
    # deepest chips so that the floor always stays above the inner lamina.
    pebble = vnoise(top / 2.2, i + 612)
    bite = vnoise(top / 0.94, i + 657)
    phase = top[..., 0] * 0.78 + top[..., 2] * 0.63 + 0.9 * pebble + 0.21 * bite
    flake = np.maximum(0, np.cos(phase)) ** 6
    damage = (
        0.39 * pebble + 0.17 * bite + 0.32 * flake - 0.62 * sat((bite - 0.37) * 3.1)
    )
    height += np.minimum(gain / 1.45, 1) * damage * sat((height + 0.34 * thick) * 1.3)
    top += normal * height[..., None]
    if p.group.startswith("mid_leg") and key == "femur_plate":
        # The right vane folds over the bent middle leg in Stagger.
        x, y, z = top.transpose(2, 0, 1)
        z -= (
            1.85
            * np.exp(-((x + 10) ** 2 + (abs(y) - 55) ** 2) / 136)
            * sat((z - 65) / 5)
        )
    # Extend the lower edge around the same notches. Matching positions weld.
    outer = np.pad(top, ((1, 1), (1, 1), (0, 0)), mode="edge")
    bottom = np.pad(base, ((1, 1), (1, 1), (0, 0)), mode="edge")
    outer[[0, -1]] = bottom[[0, -1]]
    outer[:, [0, -1]] = bottom[:, [0, -1]]
    for part, grid in ((p, outer), (q, base)):
        part.original = part.P.shape[:2]
        part.P = grid
        (bone,) = part.weights
        part.weights = {bone: np.ones(grid.shape[:2])}


def build(folder, quick):
    pieces = anatomy()
    for p in pieces:
        fit(p, p.P)
    layout(pieces)
    for i, p in enumerate(pieces):
        key = p.chart.name
        if key in forms:
            q = next(
                x
                for x in pieces[i + 1 : i + 4]
                if x.chart.name == key + "_in"
                and x.group == p.group
                and x.mirrored == p.mirrored
            )
            shell(p, q, i)
        if key in ["shoulder", "femur", "tibia", "hip", "knee", "wrist"]:
            u, v = uv(p.P.shape[:2])
            center = p.P[:, :-1].mean(1, keepdims=True)
            cord = np.cos(2 * np.pi * (6 * v + 0.17 * np.sin(u * 5 + i)))
            fold = np.sin(2 * np.pi * (4 * u + 0.14 * np.sin(6 * v * np.pi)))
            p.P += (p.P - center) * (
                (0.053 * cord + 0.076 * fold - 0.028) * np.sin(np.pi * u) ** 2
            )[..., None]
        relief(p, i, layered=True)
    print("cage", sum((len(p.low) - 1) * (p.low.shape[1] - 1) * 2 for p in pieces))
    if not quick:
        master(pieces, folder)
    with (folder / "master.pkl").open("wb") as f:
        pickle.dump(pieces, f, protocol=5)


if __name__ == "__main__":
    build(Path(sys.argv[1]), "quick" in sys.argv)
