"""Common chart and cap topology for the master, bake and export."""

import numpy as np
import json


def read(root, low=False):
    info = json.loads((root / "data/parts.json").read_text())
    step = info["samples"] if low else 1
    S = info["samples"] // step
    slices = {}
    for entry in info["charts"]:
        name = entry["name"]
        with np.load(root / "data" / (name + ".npz")) as file:
            p = file["xyz"][::step, ::step].copy()
            c = file["rgba"][::step, ::step].copy()
        if name.endswith("R"):
            p[..., 1] *= -1
        slices[name] = (p, c)
        yield name, entry["mat"], p, c, entry["holes"], S
        if entry["mat"] in ("Fan", "Tusk", "Tooth"):
            # One tiny planar disk at the worn tip. The last ring is the boundary.
            mid = np.broadcast_to(p[-1, :-1].mean(0), p[-1].shape)
            yield (
                "Tip" + name,
                entry["mat"],
                np.stack([p[-1], mid]),
                np.stack([c[-1], c[-1]]),
                [],
                S,
            )
    for idx, (nm, outline) in enumerate(
        [
            (
                "Beak",
                [
                    ("Crown", -1),
                    ("Brow", -1),
                    ("Temple", -1),
                    ("Cheek", -1),
                    ("UpperGum", -1),
                    ("Palate", -1),
                ],
            ),
            (
                "ChinTip",
                [("Tongue", -1), ("LowerGum", -1), ("Chin", -1), ("Mandible", -1)],
            ),
            (
                "Throat",
                [
                    ("Palate", 42),
                    ("UpperGum", 42),
                    ("Hinge", -1),
                    ("LowerGum", 24),
                    ("Tongue", 24),
                ],
            ),
            (
                "JawBack",
                [
                    ("Palate", 18),
                    ("UpperGum", 18),
                    ("Hinge", 0),
                    ("Chin", 0),
                    ("Mandible", 0),
                ],
            ),
        ]
    ):

        def contour(side, chan):
            pts = []
            for part, row in outline:
                line = slices[part + side][chan][row * S if row > 0 else row]
                if idx >= 2 and (
                    part in ("UpperGum", "Palate")
                    or idx == 2
                    and part in ("LowerGum", "Tongue")
                ):
                    line = line[::-1]
                if pts and not chan:
                    assert np.allclose(pts[-1][-1], line[0], atol=2e-5), part
                pts.append(line if not pts else line[1:])
            return np.concatenate(pts)

        a, b = [contour(side, 0) for side in "LR"]
        ca, cb = [contour(side, 1) for side in "LR"]
        t = np.linspace(0, 1, [5, 4, 6, 6][idx] * S + 1, dtype="f")[None, :, None]
        p = a[:, None] * (1 - t) + b[:, None] * t
        c = ca[:, None] * (1 - t) + cb[:, None] * t
        u = np.linspace(0, 1, len(a), dtype="f")[:, None]
        p[:, :, 0] += (
            [0.93, 1.24, -0.96, 1.3][idx]
            * np.maximum(0, np.sin(t[..., 0] * np.pi)) ** 0.69
            * np.sin(u * np.pi)
        )
        p[0] = a[0]
        p[-1] = a[-1]
        p[:, 0] = a
        p[:, -1] = b
        if idx == 2:
            c[..., 0:3] = c[..., 0:3] * 0.71
        if idx < 2:
            blend = 0.24 * np.sin(t * np.pi) ** 2
            c = c * (1 - blend) + np.array([0.375, 0.278, 0.180, 0.44], "f") * blend
        yield nm, "Gum" if idx in (2, 3) else "Carapace", p, c, [], S


def faces(name, shape, holes, S):
    n, m = shape[:2]
    mask = np.ones((n - 1, m - 1), bool)
    for a, b, c, d in holes:
        mask[a * S : b * S, c * S : d * S] = False
    ix = np.arange(n * m, dtype="i").reshape(n, m)[:-1, :-1][mask]
    q = ix[:, None] + np.array([0, m, m + 1, 1], "i")
    f = np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]])
    if name in ("Beak", "ChinTip", "Throat", "JawBack"):
        f[f < m] = 0
        f[f >= (n - 1) * m] = (n - 1) * m
        f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 2] != f[:, 0])]
        # The first parameter runs down and the second from left to right.
        if name != "JawBack":
            f = f[:, ::-1]
    if name.startswith("Tip"):
        f = f[len(f) // 2 :]
        f[f >= m] = m
        f[f == m - 1] = 0
    if name.endswith("R"):
        f = f[:, ::-1]
    return f


def optics(c, f):
    # Alpha stores roughness. The wet film and the lenses occupy the low band,
    # distinct from the rougher skin around the socket.
    return c[:, :, 3].ravel()[f].mean(1) < 0.39
