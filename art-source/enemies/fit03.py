"""Skeletal clearances in the runner's bind pose, in centimetres."""

import numpy as np
import runner


def fit(p, pts):
    key = p.chart.name
    bone = next(iter(p.weights))
    x, y, z = pts.transpose(2, 0, 1)
    side = np.sign(y.mean())
    t = np.linspace(0, 1, len(x))[:, None]
    if key == "tusk":
        y += side * (8.9 - 7.3 * t)
        z -= 7.65 * (1 - t) ** 1.43
        x += 1.3 * (1 - t)
    elif key == "shutter":
        y -= side * 1.1
    elif key in ("eye", "cornea"):
        pivot = runner.skeleton()["lid_l"][0] * np.array([1, side, 1])
        y -= side * 1.23
        pts[:] = pivot + (pts - pivot) * 0.9
    elif key in ("brow", "brow_in"):
        z += 1.25
    elif key == "tooth":
        if bone == "jaw":
            y *= 0.69
            x -= 1.3
            z -= 0.68 + 3.45 * t
        else:
            y *= 0.89
            z += 1.71 * t
    elif key == "gum1":
        y *= 0.74
        x -= 1.22
        z -= 0.64
    elif key in ("cheek", "cheek_in"):
        cut = np.clip((x - 83) / 19, 0, 1)
        x -= 6.9 * cut
        y += side * 3.58 * cut
    elif bone == "organ":
        y *= 0.79
    elif key.startswith("vane"):
        y += (
            side
            * 6.4
            * np.clip((132 - z) / 37, 0, 1)
            * np.clip((35 - np.abs(y)) / 14, 0, 1)
        )
