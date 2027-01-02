"""Common chart and cap topology for head06e (battered blunt beak & chin caps)."""

import numpy as np
import json


def _cap_wear(p, u, t, idx):
    """Chipped, battered chitin wear on Beak (idx=0) and ChinTip (idx=1).
    Breaks the geometric triangle/diamond cap silhouette while vanishing cleanly
    on all four boundaries (u=0,1 and t=0,1) so welded rails stay exact."""
    env = np.sin(t * np.pi) * np.sin(u * np.pi)
    if idx >= 2:
        return 0.0, 0.0
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    # Asymmetric fractured impact planes, stepped chip and beetle pits in true cm.
    dx = (
        -0.22 * np.tanh(1.9 * np.sin(0.95 * y + 0.65 * z + 1.2 * idx))
        + 0.14 * np.sin(2.1 * y - 1.6 * z + 0.5) * np.cos(1.4 * z + 0.8)
    )
    # Deep asymmetric chip on one side of the point to break the triangular/diamond look.
    chip1 = -0.34 * np.exp(
        -(((y - (0.42 if idx == 0 else -0.36)) / 0.58) ** 2 + ((u - 0.36) / 0.20) ** 2)
    )
    chip2 = -0.26 * np.exp(
        -(((y + (0.50 if idx == 0 else -0.48)) / 0.50) ** 2 + ((u - 0.62) / 0.18) ** 2)
    )
    # Stepped transverse fracture terrace across the cap.
    step = 0.16 * np.tanh((u - 0.48 + 0.08 * np.sin(1.8 * y + idx)) * 9.0)
    # Punched micro-pits (two scales) & oblique wear scratches across the front beak/chin cap.
    pit = -0.14 * np.maximum(
        0.0, np.sin(4.6 * y + 1.9 * z + idx) * np.sin(4.2 * z - 2.3 * y) - 0.26
    ) - 0.08 * np.maximum(
        0.0, np.sin(9.2 * y - 4.1 * z + 1.3 * idx) * np.sin(8.7 * z + 3.8 * y) - 0.38
    )
    scratch = -0.10 * np.exp(-(((y - 0.45 * (z - (26.0 if idx == 0 else 15.0)) - 0.15) / 0.11) ** 2))
    scratch += -0.09 * np.exp(-(((y + 0.62 * (z - (27.5 if idx == 0 else 16.0)) + 0.22) / 0.10) ** 2))
    dz = (
        0.18 * np.sin(1.5 * y + 0.9 * z + idx)
        + 0.22 * chip1
        - 0.16 * chip2
    )
    return env * (dx + chip1 + chip2 + step + pit + scratch), env * dz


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
        # Blunt, chiselled front cap for Beak/ChinTip; keep original 0.69 power
        # on Throat/JawBack so Throat clears Hinge cleanly at S=12.
        power = 0.45 if idx < 2 else 0.69
        dome = (
            [0.20, 0.22, -0.96, 1.3][idx]
            * np.maximum(0, np.sin(t[..., 0] * np.pi)) ** power
            * np.sin(u * np.pi)
        )
        wear_x, wear_z = _cap_wear(p, u, t[..., 0], idx)
        p[:, :, 0] += dome + wear_x
        p[:, :, 2] += wear_z
        p[0] = a[0]
        p[-1] = a[-1]
        p[:, 0] = a
        p[:, -1] = b
        if idx == 2:
            c[..., 0:3] = c[..., 0:3] * 0.71
        if idx < 2:
            # Abraded, chipped chitin tone matching the surrounding beak/chin.
            blend = 0.28 * np.sin(t * np.pi) ** 2
            abrade = np.clip(0.5 + 1.8 * wear_x, 0.0, 1.0)[..., None]
            tone_c = np.array([0.17, 0.13, 0.095, 0.62], "f") * (1 - abrade) + np.array(
                [0.46, 0.37, 0.27, 0.46], "f"
            ) * abrade
            c = c * (1 - blend) + tone_c * blend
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
    return c[:, :, 3].ravel()[f].mean(1) < 0.39
