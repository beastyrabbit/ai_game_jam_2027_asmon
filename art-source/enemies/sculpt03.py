"""Lacustrine runner. Build the relief master, then sample the animation cage from it."""

from pathlib import Path
import sys, ctypes, pickle
import numpy as np
import cv2

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent / "lib"), str(here.parent / "beetles")]
import meshkit as mk, runner

cv2.setNumThreads(1)
rng = np.random.default_rng(95236)
V = runner.V
pi = np.pi


def sat(x):
    return np.clip(x, 0, 1)


def unit(x):
    return x / np.maximum(np.linalg.norm(x, axis=-1, keepdims=True), 1e-8)


def res(a, shape, cubic=True):
    # Interpolate endpoints exactly, including matching rims across independent charts.
    x, y = np.meshgrid(
        np.linspace(0, a.shape[1] - 1, shape[1], dtype="f"),
        np.linspace(0, len(a) - 1, shape[0], dtype="f"),
    )
    return cv2.remap(
        np.asarray(a, "f"),
        x,
        y,
        cv2.INTER_CUBIC if cubic else cv2.INTER_LINEAR,
        borderMode=cv2.BORDER_REPLICATE,
    )


def uv(shape):
    return np.meshgrid(*(np.linspace(0, 1, i, dtype="f") for i in shape), indexing="ij")


def normals(p, flip, wrap):
    x = np.gradient(p, axis=0)
    y = np.gradient(p, axis=1)
    if wrap:
        y[:, 0] = y[:, -1] = (p[:, 1] - p[:, -2]) * 0.5
    n = unit(np.cross(x, y)) * (-1 if flip else 1)
    for i, j in [(0, 1), (-1, -2)]:
        if np.ptp(p[i], axis=0).max() < 0.01:
            n[i] = unit(n[j].mean(0))
    return n


def anatomy():
    # More support on exposed bevels. Simplify the cores under the armour
    # and the tiny inclusions behind the membrane to pay for these edges.
    def armour(name, ctrl, nu, nv, *args, **kw):
        du, dv = {
            "vane": (18, 3),
            "vane_ridge": (18, 2),
            "vane_skirt": (12, 1),
            "nose": (8, 4),
            "brow": (5, 2),
            "crown": (4, 2),
            "tibia_plate": (3, 5),
            "femur_plate": (3, 5),
            "tibia_cuff": (1, 3),
        }.get(name, (0, 0))
        return mk.plate(name, ctrl, nu + du, nv + dv, *args, **kw)

    runner.plate = armour
    try:
        b = runner.build(1.75)
    finally:
        runner.plate = mk.plate
    b.pieces = [p for p in b.pieces if p.chart.mat != mk.MOSS]
    for p in b.pieces:
        c = p.chart
        if c.mat == mk.CORE:
            idx = np.ix_(
                np.linspace(0, len(p.P) - 1, 6).round().astype(int),
                np.linspace(0, p.P.shape[1] - 1, 10).round().astype(int),
            )
            p.P = p.P[idx]
            p.weights = {k: v[idx] for k, v in p.weights.items()}
        x, y, z = p.P.transpose(2, 0, 1)
        # Relieve the femoral rim against the ground in Death and the
        # opposing shin during ChargeRun. Keep the two return surfaces aligned.
        if p.group.startswith("front_leg") and c.name.startswith("femur_plate"):
            q = np.exp(-((x - 51) ** 2 + (abs(y) - 36) ** 2 + (z - 51) ** 2) / 24)
            y += np.sign(y) * 1.62 * q
            x += 1.38 * np.exp(
                -((x - 36) ** 2 + (abs(y) - 75) ** 2 + (z - 54) ** 2) / 54
            )
        if p.group.startswith("mid_leg") and c.name.startswith("tibia_plate"):
            x -= 1.11 * np.exp(
                -((x - 2) ** 2 + (abs(y) - 75) ** 2 + (z - 52) ** 2) / 49
            )
        if c.name == "core_vane_root":
            y *= 0.72
            z += 8
        elif p.group.startswith("vane"):
            a = sat((143 - z) / 67)
            y *= 1 - 0.29 * a
            y += np.sign(y) * np.clip((z - 133) * 0.22, 0, 9)
            z += a * (28 + 18 * sat((-x + 38) / 70)) + 6 * a * np.exp(
                -(((x + 10) / 21) ** 2)
            )
            z -= (
                a * 12 * sat((35 - abs(y)) / 13)
                + sat((-x - 48) / 31) * sat((140 - z) / 29) * 8
            )
            x -= sat((x - 3) / 36) * 26
        elif c.name == "eye":
            y += np.sign(y) * 1.23
        elif c.name == "shutter":
            y += np.sign(y) * 1.1
        elif c.name.startswith("brow"):
            z += 1.2
        elif c.name == "organ":
            z += 1
        elif c.name == "tooth":
            t = np.linspace(0, 1, len(x))[:, None]
            x += rng.uniform(-1, 1) * t**2
            y += rng.uniform(-0.45, 0.45) * t

    def add(c, bone, group="head", both=True):
        b.add(c, bone, both=both, group=group)

    for i, (bone, line) in enumerate(
        [
            (
                "head",
                [
                    (93, 0, 34),
                    (92, 5, 34),
                    (87, 8, 35),
                    (82, 10, 35.6),
                    (77, 11, 36.5),
                    (70, 12, 39),
                ],
            ),
            (
                "jaw",
                [
                    (90, 0, 26),
                    (89, 4, 26),
                    (85, 6.6, 27.2),
                    (80, 8.5, 28.5),
                    (75, 10, 30),
                    (69, 10, 33),
                ],
            ),
        ]
    ):
        add(
            mk.tube(
                "gum" + str(i),
                line,
                [1.3, 1.8, 2.1, 2.05, 2.25, 2.5],
                18,
                9,
                mk.FLESH,
                noise=0.23,
                noise_scale=2,
            ),
            bone,
        )
    add(
        mk.tube(
            "palate",
            [(60, 0, 39), (69, 0, 36), (74, 0, 35), (79, 0, 34)],
            [(9, 6), (10, 5), (10, 4), (6, 2)],
            9,
            12,
            mk.DARK,
        ),
        "head",
        both=False,
    )
    add(
        mk.tube(
            "tongue",
            [(66, 0, 35), (74, 0, 32), (80, 0, 29.8), (87, 0, 27)],
            [(6, 3), (7, 2.3), (5, 1.7), (1.6, 1)],
            12,
            12,
            mk.FLESH,
        ),
        "jaw",
        both=False,
    )
    # Cornea, limbus and two small ocelli behind each compound eye.
    for i, (x, y, z, r) in enumerate([(72, 18.3, 46, 2.25), (68, 18.8, 48, 1.3)]):
        add(
            mk.ellipsoid(
                "ocellus" + str(i), (x, y, z), np.diag([r, r, r]), 8, 11, mk.EYE
            ),
            "head",
        )
    for p in list(b.pieces):
        c = p.chart
        bone = next(iter(p.weights))

        def attach(chart):
            b.pieces.append(
                mk.Piece(
                    chart, chart.P, {bone: np.ones(chart.P.shape[:2])}, False, p.group
                )
            )

        if c.name == "eye":
            ctr = p.P.mean((0, 1))
            attach(
                mk.Chart(
                    "cornea",
                    ctr + (p.P - ctr) * 1.049,
                    mk.EYE,
                    flip=c.flip ^ p.mirrored,
                )
            )
        if c.name in ("tibia", "femur", "shoulder", "jaw", "fan"):
            center = p.P.mean(axis=1)
            for k in [0.22, 0.29, 0.68] if c.name != "fan" else [0.5]:
                line = p.P[2:-2, int(k * (p.P.shape[1] - 1))]
                if c.name != "fan":
                    line = line + (line - center[2:-2]) * 0.008
                w = 1.04 if c.name in ("tibia", "shoulder", "femur") else 0.43
                attach(
                    mk.tube(
                        "sinew",
                        line,
                        w * np.array([0.56, 1, 0.65, 0.14]),
                        9,
                        5,
                        mk.FLESH,
                        close=(False, False),
                    )
                )
        if c.name == "fan":
            for j in (5, 8, 11, 14):
                for edge in (2, -3):
                    a = np.linspace(0, 1, 6)
                    idx = j + 2.7 * a + 0.6 * np.sin(pi * a)
                    h = p.P.shape[1] // 2
                    end = edge if edge > 0 else p.P.shape[1] + edge
                    path = mk.Surface(p.P).at(
                        (idx / (len(p.P) - 1))[:, None],
                        ((h + a * (end - h)) / (2 * h))[:, None],
                    )[:, 0]
                    attach(
                        mk.tube(
                            "nerve",
                            path,
                            [0.21, 0.17, 0.045],
                            6,
                            4,
                            mk.FLESH,
                            close=(False, False),
                        )
                    )
        if c.name == "organ":
            ctr = V(-9, 0, 89)
            attach(
                mk.Chart(
                    "yolk",
                    ctr + (p.P - ctr) * [0.79, 0.72, 0.76],
                    mk.AMBER,
                    flip=c.flip,
                )
            )

            def vessel(theta, phi):
                a = np.stack(
                    [
                        -np.cos(theta),
                        np.sin(theta) * np.cos(phi),
                        np.sin(theta) * np.sin(phi),
                    ],
                    1,
                )
                return ctr + 0.932 * a @ np.array(
                    [[-29.4, 0, 18.9], [0, 17, 0], [-10.8, 0, -16.8]]
                )

            for j in range(9):
                t = np.linspace(0.13, 2.88, 27)
                v = (
                    2 * pi * j / 9
                    + 0.12 * np.sin(t * 5 + j)
                    + 0.064 * np.cos(t * 9 + j * 2)
                )
                attach(
                    mk.tube(
                        "capillary",
                        vessel(t, v),
                        [0.11, 0.36, 0.25, 0.06],
                        24,
                        5,
                        mk.FLESH,
                        close=(False, False),
                    )
                )
                for k in (6, 16):
                    a = np.linspace(0, 1, 9)
                    path = vessel(
                        t[k] + a * 0.55, v[k] + 0.32 * a + 0.047 * np.sin(7 * a)
                    )
                    attach(
                        mk.tube(
                            "capillary",
                            path,
                            [0.16, 0.11, 0.025],
                            9,
                            4,
                            mk.FLESH,
                            close=(False, False),
                        )
                    )
            for j in range(67):
                center = ctr + (
                    p.P[rng.integers(3, 24), rng.integers(30)] - ctr
                ) * rng.uniform(0.83, 0.94)
                attach(
                    mk.ellipsoid(
                        "inclusion",
                        center,
                        np.diag(rng.uniform(0.24, 1.31) * V(1, 0.82, 1.28)),
                        5,
                        5,
                        mk.AMBER,
                    )
                )
    return b.pieces


def material(c):
    if c.name.startswith(("gum", "palate", "tongue", "capillary")):
        return "Mouth"
    if c.name in ("yolk", "inclusion", "cornea", "organ"):
        return c.name.title()
    if c.name in ("sinew", "nerve"):
        return "Tendon"
    return [
        "Chitin",
        "Skin",
        "Joint",
        "Organ",
        "Eye",
        "Membrane",
        "Horn",
        "Moss",
        "Joint",
        "Chitin",
    ][c.mat]


def layout(pieces):
    # Each placed piece has a separate rectangle, including every leg and both sides.
    for p in pieces:
        c = p.chart
        p.mat = material(c)
        p.sheet = "Plate" if p.mat in ("Chitin", "Horn") else "Body"
        p.sign = c.flip ^ p.mirrored
        p.wrap = np.allclose(p.P[:, 0], p.P[:, -1])
        if p.wrap:
            p.sign = not p.sign
        p.span = np.array(
            [np.linalg.norm(np.diff(p.P, axis=i), axis=2).sum(i).mean() for i in (0, 1)]
        )
        gain = 0.45 if c.name.endswith("_in") else 1
        if c.name in [
            "nose",
            "crown",
            "brow",
            "cheek",
            "tusk",
            "eye",
            "organ",
            "gum0",
            "gum1",
            "jaw_plate",
            "vane",
        ]:
            gain = 1.48
        if c.name == "eye":
            gain = 2.8
        if c.name in [
            "body",
            "cradle",
            "core_leg",
            "core_cap",
            "hip",
            "toe",
            "inclusion",
            "yolk",
        ]:
            gain = 0.54
        if p.sheet == "Plate":
            gain = {
                "vane": 1.95,
                "vane_skirt": 1.14,
                "vane_ridge": 1.72,
                "nose": 2.04,
                "brow": 2.04,
                "crown": 1.92,
                "cheek": 1.72,
                "tusk": 1.28,
                "toe_plate": 0.65,
                "claw": 0.71,
                "tibia_plate": 1.13,
                "femur_plate": 1.12,
            }.get(c.name, 0.89)
            if c.name.endswith("_in"):
                gain = 0.26
        if c.name == "organ":
            gain = 1.94
        p.desired = p.span * gain
        if c.name in ("vane", "vane_ridge", "vane_skirt"):
            p.desired[1] *= 1.23
    for sheet, size in [("Plate", 4096), ("Body", 2048)]:
        group = [p for p in pieces if p.sheet == sheet]
        for factor in np.arange(22, 1, -0.05):
            shelves = []
            bottom = 0
            for p in sorted(group, key=lambda p: min(p.desired), reverse=True):
                w, h = sorted(
                    np.maximum(10, np.ceil(p.desired * factor).astype(int)),
                    reverse=True,
                )
                if w + 16 > size:
                    break
                row = max(
                    (r for r in shelves if r[0] + w + 16 <= size),
                    key=lambda r: r[0],
                    default=None,
                )
                if row is None:
                    if bottom + h + 16 > size:
                        break
                    row = [0, bottom]
                    shelves.append(row)
                    bottom += h + 16
                p.rect = (row[0] + 8, row[1] + 8, w, h)
                p.rot = p.desired[0] < p.desired[1]
                row[0] += w + 16
            else:
                break
        else:
            raise ValueError(sheet)
        print(sheet, round(factor, 2), len(group), flush=True)


def noise(rng, shape, span, wavelength):
    sz = np.maximum(2, np.ceil(span / wavelength).astype(int) + 1)
    return cv2.resize(
        rng.standard_normal(sz, dtype="f"), shape[::-1], interpolation=cv2.INTER_CUBIC
    )


def faults(r, shape, span):
    # Edge impacts. Fracture down a changing stress line, fork once and abrade the lip.
    mask = np.zeros(shape, "f")
    for j in range(int(np.prod(span) / 440) + 1):
        a, b = r.uniform(0.16, 0.84, 2)
        d = r.integers(4)
        if d < 2:
            a = 0.13 + 0.74 * float(d)
        else:
            b = 0.14 + 0.72 * float(d - 2)
        start = np.array([a, b])
        v = unit(r.uniform(0.25, 0.75, 2) - start)
        for k in range(2):
            pts = [start]
            for i in range(r.integers(7, 22)):
                pts.append(
                    pts[-1] + (v + r.normal(0, 0.37, 2)) * r.uniform(0.4, 1.35) / span
                )
            path = np.round(
                np.array(pts)[:, ::-1] * (np.array(shape[::-1]) - 1)
            ).astype("i")
            cv2.polylines(
                mask, [path], False, float(r.uniform(0.72, 1) if k == 0 else 0.58), 1
            )
            start = pts[len(pts) // 3]
            v = unit(v + r.normal(0, 0.76, 2))
    return mask


def relief(p, index, layered=False):
    # Keep plate rims coincident with their returns. Displacement stops at tube poles.
    r = np.random.default_rng(1582 + index)
    shape = p.P.shape[:2]
    h, w = p.rect[2:] if not p.rot else p.rect[2:][::-1]
    sub = np.maximum(
        3, np.round(np.array([h, w]) * 0.46 / (np.array(shape) - 1)).astype(int)
    )
    big = tuple((np.array(shape) - 1) * sub + 1)
    pts = res(p.P, big, cubic=not (layered and hasattr(p, "original")))
    n = normals(pts, p.sign, p.wrap)
    u, v = uv(big)
    samples = lambda period: noise(r, big, p.span, period)
    cloud, grain, micro = samples(8), samples(1.4), samples(0.25)
    edge = np.minimum(u, 1 - u) * p.span[0]
    if not p.wrap:
        edge = np.minimum(edge, np.minimum(v, 1 - v) * p.span[1])
    d = 0 * u
    scar = d.copy()
    ring = d.copy()
    m = p.mat
    if m == "Chitin":
        if not p.chart.name.endswith("_in"):
            scar = faults(r, big, p.span)
            scar = np.maximum(scar, cv2.GaussianBlur(scar, (0, 0), 1.6) * 2.1)
            # Isotropic fields evaluated in centimetres, independent of UV stretching.
            cloud, grain, micro = [
                (mk.vnoise(pts / scale, 712 + index * 3 + k) * 2.08).astype("f")
                for k, scale in enumerate((7.7, 1.21, 0.31))
            ]
            du = np.linalg.norm(np.diff(pts, axis=0), axis=2).mean(1)
            dist = np.r_[0, np.cumsum(du)][:, None]
            across = np.linalg.norm(np.diff(pts, axis=1), axis=2)
            width = np.pad(across.cumsum(1), ((0, 0), (1, 0)))
            cross = width - width[:, -1:] * 0.5
            edge = np.minimum(
                np.minimum(dist, dist[-1] - dist),
                np.minimum(width, width[:, -1:] - width),
            )
            # Accretion fronts run across the shell. A thin lip, then a step down.
            arc = dist + cross**2 / (p.span[1] * 1.62) + 0.21 * cloud + 0.042 * grain
            phase = arc * 0.228 + 0.18 * np.sin(arc * 0.36 + index) + index * 0.43
            ring = np.exp(-((np.sin(pi * phase) / 0.29) ** 2))
            rim = np.exp(-(((edge - 2.31) / 0.64) ** 2))
            chip = sat((3.55 - edge + 0.84 * grain + 0.31 * micro) * 2) * sat(
                (grain + 0.55 * cloud + 0.19 * micro - 0.56) * 2.9
            )
            d = (
                0.088 * cloud
                + 0.036 * grain
                + 0.014 * micro
                + 0.094 * ring
                + 0.045 * np.sin(phase * 2 * pi)
                + 0.18 * rim
                - 0.41 * scar
                - 0.34 * chip
                - 0.092 * sat((micro - 1.42) * 2.6)
            )
        else:
            d = 0.045 * grain + 0.024 * micro
    elif m in ("Skin", "Tendon", "Mouth", "Joint", "Membrane"):
        arc = u * p.span[0] + 0.8 * cloud + 0.088 * grain
        ring = np.exp(-(((np.sin(arc * (1.9 if m == "Joint" else 1.15))) / 0.44) ** 2))
        tendons = np.sin((v + 0.04 * np.sin(u * 6)) * p.span[1] * 2 + 0.55 * cloud)
        d = 0.14 * cloud + 0.076 * grain + 0.03 * micro - 0.236 * ring + 0.11 * tendons
        d *= dict(Tendon=0.31, Mouth=0.42, Membrane=0.23).get(m, 1.0)
    elif m == "Horn":
        ring = (
            0.5 + 0.5 * np.cos((u * p.span[0] + 0.18 * cloud + 0.04 * grain) * 3.1)
        ) ** 4
        d = (0.054 * ring + 0.026 * grain + 0.014 * micro) * (1 - u)
    elif m == "Organ":
        d = 0.21 * cloud + 0.046 * grain + 0.019 * micro
    if p.wrap:
        d *= sat(np.minimum(v, 1 - v) * 28)
        d *= sat(np.minimum(u, 1 - u) * 12)
    d *= sat(edge / 1.1) * sat((pts[..., 2] - 2) / 8)
    if layered and m == "Chitin":
        d *= 0.82
        p.relief_cm = d.copy()
    pts += n * d[..., None]
    p.high = pts
    p.normal = normals(pts, p.sign, p.wrap)
    p.data = np.stack([cloud, grain, micro, scar, ring], axis=2)
    p.low = pts[:: sub[0], :: sub[1]].copy()
    if layered and m == "Chitin":
        p.low = p.P.astype("f")
    # Chord lengths reduce distortion across rolled edges and the tapered end caps.
    p.axis = []
    for i in [0, 1]:
        step = np.linalg.norm(np.diff(p.low, axis=i), axis=2).mean(axis=1 - i)
        arc = np.r_[0, np.cumsum(np.maximum(step, step.mean() * 0.18))]
        p.axis.append(arc / arc[-1])
    p.grid_v = np.broadcast_to(p.axis[1], shape).copy()
    if m == "Chitin":
        # Strictly increasing row lengths keep the inverse mapping single valued.
        step = np.linalg.norm(np.diff(p.low, axis=1), axis=2)
        step = cv2.GaussianBlur(step, (1, 5), 0.94)
        local = np.pad(np.maximum(step, step.mean() * 0.09).cumsum(1), ((0, 0), (1, 0)))
        breadth = np.minimum(
            1, 0.38 + 0.62 * local[:, -1:] / np.quantile(local[:, -1], 0.82)
        )
        p.grid_v = 0.16 * p.grid_v + 0.84 * (
            0.5 + breadth * (local / local[:, -1:] - 0.5)
        )
    assert p.low.shape == p.P.shape


def triangles(p, off):
    a, b = p.high.shape[:2]
    ix = np.arange(a * b, dtype="i").reshape(a, b)[:-1, :-1].ravel() + off
    return (ix[:, None] + np.array([0, b, b + 1, 0, b + 1, 1], dtype="i")).reshape(
        -1, 3
    )


def master(pieces, folder):
    xyz = np.concatenate([p.high.reshape(-1, 3) for p in pieces]).astype("f")
    n = np.concatenate([p.normal.reshape(-1, 3) for p in pieces]).astype("f")
    idx = []
    start = 0
    for p in pieces:
        idx.append(triangles(p, start))
        start += p.high.size // 3
    faces = np.concatenate(idx)
    print("Master", xyz.shape, faces.shape, flush=True)
    target = np.empty((len(xyz), 2), "f")
    ptr = lambda x: ctypes.c_void_p(x.ctypes.data)
    lib = ctypes.CDLL(str(folder / "probe.so"))
    assert not lib.probe(
        len(xyz), ptr(xyz), ptr(n), len(faces), ptr(faces), ptr(target)
    )
    start = 0
    for p in pieces:
        a, b = p.high.shape[:2]
        p.contact = target[start : start + a * b].reshape(a, b, 2)
        start += a * b
    print("Probe complete", flush=True)


if __name__ == "__main__":
    folder = Path(sys.argv[1]).resolve()
    pieces = anatomy()
    from fit03 import fit

    for p in pieces:
        fit(p, p.P)
    layout(pieces)
    for i, p in enumerate(pieces):
        relief(p, i)
    master(pieces, folder)
    with (folder / "master.pkl").open("wb") as f:
        pickle.dump(pieces, f, protocol=5)
