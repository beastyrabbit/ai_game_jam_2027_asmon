"""CC0 surface sampler for the orbital plate. All input lengths are centimetres."""

from pathlib import Path
import numpy as np
import cv2, json, sys, hashlib

cv2.setNumThreads(1)


def scan(folder, key):
    # Orthographic depth of the top of the original glTF. No scene import,
    # material or image from either model is needed for the relief transfer.
    doc = json.loads((folder / (key + ".gltf")).read_text())
    buf = (folder / (key + ".bin")).read_bytes()

    def read(i, n):
        a = doc["accessors"][i]
        v = doc["bufferViews"][a["bufferView"]]
        assert "byteStride" not in v and v["buffer"] == 0
        dtype = {5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]]
        return np.frombuffer(
            buf,
            dtype,
            count=a["count"] * n,
            offset=v.get("byteOffset", 0) + a.get("byteOffset", 0),
        ).reshape(-1, n)

    primitive = doc["meshes"][0]["primitives"][0]
    points = read(primitive["attributes"]["POSITION"], 3).astype(float)
    indices = read(primitive["indices"], 1).reshape(-1, 3)
    plane = points[:, [0, 2, 1]]
    plane -= plane.min(0)
    plane *= 768 / np.ptp(plane[:, :2], axis=0).max()
    res = np.full(tuple(np.ceil(plane[:, :2].max(0)).astype(int)[::-1] + 1), -1, "f")
    for p, q, r in plane[indices]:
        x0, y0 = np.floor(np.minimum(np.minimum(p, q), r)[:2]).astype(int)
        x1, y1 = np.ceil(np.maximum(np.maximum(p, q), r)[:2]).astype(int) + 1
        e, f = q - p, r - p
        det = e[0] * f[1] - e[1] * f[0]
        if abs(det) < 1e-8:
            continue
        X = np.arange(x0, x1)[None, :] - p[0]
        Y = np.arange(y0, y1)[:, None] - p[1]
        a = (X * f[1] - Y * f[0]) / det
        b = (Y * e[0] - X * e[1]) / det
        z = res[y0:y1, x0:x1]
        np.maximum(
            z,
            np.where(
                (a >= 0) & (b >= 0) & (a + b <= 1), p[2] + a * e[2] + b * f[2], -1
            ),
            out=z,
        )
    return res


def height(folder, key):
    if key in ["rock_07", "lambis_shell"]:
        path = folder / (key + ".npy")
        if not path.exists():
            np.save(path, scan(folder, key))
        return np.load(path)
    return cv2.imread(
        str(folder / (key + (".jpg" if key == "Leather037" else ".png"))),
        cv2.IMREAD_ANYDEPTH,
    ).astype("f")


if __name__ == "__main__":
    manifest = json.loads(Path(__file__).with_name("scans05.json").read_text())
    for name, info in manifest["files"].items():
        if (
            hashlib.sha256((Path(sys.argv[1]) / name).read_bytes()).hexdigest()
            != info["sha256"]
        ):
            raise ValueError(f"Check input {name}")
if __name__ == "__main__" and "project" in sys.argv:
    root = Path(sys.argv[1])
    for key in ["rock_07", "lambis_shell"]:
        z = scan(root, key)
        np.save(root / (key + ".npy"), z)
        print(key, z.shape)
        cv2.imwrite(
            str(root / (key + "-projection.png")),
            np.clip(z * 255 / z.max(), 0, 255).astype("uint8"),
        )


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-8)


def blurfield(x, s):
    return cv2.GaussianBlur(x, (0, 0), s)


def sat(x):
    return np.clip(x, 0, 1)


def smooth(x):
    a = sat(x)
    return a * a * (3 - 2 * a)


def tone(a, b, t):
    t = sat(t)[..., None]
    return np.asarray(a, "f") * (1 - t) + np.asarray(b, "f") * t


def remap(a, x, y):
    return cv2.remap(
        a,
        np.asarray(x, "f"),
        np.asarray(y, "f"),
        cv2.INTER_LINEAR,
        borderMode=cv2.BORDER_REFLECT_101,
    )


def band(src, a, b):
    def blur(s):
        return cv2.GaussianBlur(src, (0, 0), s) if s else src

    r = blur(a) - blur(b)
    return np.clip((r - r.mean()) / max(r.std(), 1e-8), -3, 3)


def surface(points, u, v):
    # Cardinal cubic interpolation, with exact endpoints.
    def step(a, axis):
        n = (a.shape[axis] - 1) * 64 + 1
        t = np.linspace(0, a.shape[axis] - 1, n, dtype="f")
        i = t.astype(int)
        x = (t - i)[:, None, None]
        arr = a.swapaxes(axis, 0)
        p, q, r, s = [arr[np.clip(i + k, 0, len(arr) - 1)] for k in (-1, 0, 1, 2)]
        return (
            q
            + 0.5
            * x
            * (r - p + x * (2 * p - 5 * q + 4 * r - s + x * (3 * (q - r) + s - p)))
        ).swapaxes(axis, 0)

    a = step(step(points.astype("f"), 0), 1)
    return remap(a, v * (a.shape[1] - 1), u * (len(a) - 1))


def relax(a):
    # Relax folded quads locally. Keep all boundary vertices exactly fixed
    # so the four sidewalls remain coincident with both skins.
    for i in range(30):
        d = a[:-1, :-1]
        e = a[:-1, 1:] - d
        f = a[1:, :-1] - d
        g = a[1:, 1:] - d
        h = np.cross(e, g)
        j = np.cross(g, f)
        bad = (h * j).sum(2) <= 0
        if not bad.any():
            break
        # Broaden the kernel only where the local pass could not
        # unfold a steep corner. Keep the four seams fixed here too.
        if i >= 24:
            mask = cv2.GaussianBlur(
                np.pad(bad.astype("f"), ((0, 1), (0, 1))), (0, 0), 5
            )
            mask = np.minimum(mask * 180, 1)
            mask[[0, -1]] = 0
            mask[:, [0, -1]] = 0
            a += mask[..., None] * (cv2.GaussianBlur(a, (0, 0), 2) - a)
            continue
        mask = cv2.dilate(
            np.pad(bad.astype("uint8"), ((0, 1), (0, 1))), np.ones((4, 4), "uint8")
        )
        mask[[0, -1]] = 0
        mask[:, [0, -1]] = 0
        x, y = np.nonzero(mask)
        a[x, y] = 0.2 * (
            a[x, y] + a[x + 1, y] + a[x - 1, y] + a[x, y + 1] + a[x, y - 1]
        )
    return a


def emit(folder, key, xyz, col, rough):
    if key not in ("Lining", "Temple"):
        relax(xyz)
    assert np.isfinite(xyz).all() and np.isfinite(col).all()
    rgb = sat(col / 255)
    linear = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4)
    rgba = np.concatenate([linear, sat(rough)[..., None]], axis=-1)
    np.savez(folder / (key + ".npz"), xyz=xyz.astype("f"), rgba=rgba.astype("f"))
    print(key, xyz.shape, 2 * (len(xyz) - 1) * (xyz.shape[1] - 1), flush=True)


def shield(folder, p, q):
    u, v = np.meshgrid(
        np.linspace(0, 1, 1921, dtype="f"),
        np.linspace(0, 1, 641, dtype="f"),
        indexing="ij",
    )
    # 10 cm convexity from two real profiles. Only interior sections are used.
    shell = height(folder, "lambis_shell")[103:272, 173:563]
    stone = height(folder, "rock_07")[117:677, 126:377].T.copy()
    assert shell.min() > 0 and stone.min() > 0
    whorl = remap(band(shell, 2, 21), u * 387, v * 164)
    breakage = remap(band(stone, 1, 25), u * 551, v * 245)
    coral = height(folder, "coral_ground_02")
    rock = height(folder, "rock_boulder_cracked")
    clay = height(folder, "mud_cracked_dry_03")
    plane = height(folder, "bark_platanus")
    # Derive a local width from the arc of the plate, not its atlas rectangle.
    outline = p[1:-1, 1:-1]
    breadth = np.linalg.norm(np.diff(outline, axis=1), axis=2).sum(1)
    width = np.interp(u[:, 0], np.linspace(0, 1, len(breadth)), breadth).astype("f")[
        :, None
    ]
    x = u * 54
    y = (v - 0.5) * width
    # The growth fronts spread out from the rear socket towards the cutting edge.
    phase = (
        x
        + 4.05 * (v - 0.27) ** 2
        + 0.81 * v
        + 0.23 * whorl
        + 0.2 * breakage
        + 0.32 * np.sin(0.53 * x + v * 3.1)
    )
    fault = remap(band(rock, 2, 35), 230 + phase * 24, 904 + y * 25)
    stratum = remap(band(plane, 1.3, 14), x * 28 + 151, y * 39 + 923)
    grit = remap(band(coral, 0.5, 9), 54 + x * 35, 1307 + y * 35)
    grain = remap(band(rock, 0, 5), x * 34 + 62, y * 34 + 668)
    weather = remap(band(coral, 5, 58), 132 + x * 22, 1127 + y * 22)
    # Crumbling lips on the lower rim, strongest where a growth layer has broken off.
    arc = blurfield(phase + 0.078 * fault + 0.021 * stratum, 2.4)
    notch = 0 * u
    cut = 0 * u
    for c, w, t, deep in [
        (12.3, 0.55, 0.72, 1.21),
        (21.64, 0.24, 0.8, 0.69),
        (31.25, 0.78, 0.44, 2.52),
        (32.17, 0.23, 0.61, 1.23),
        (40.24, 0.4, 0.69, 1.4),
        (46.55, 0.18, 0.79, 0.64),
    ]:
        front = arc - c + blurfield(0.042 * grain + 0.038 * grit, 2.9)
        seam = smooth((v - t) * 5)
        cut = np.maximum(cut, smooth((1.12 - abs(front) / w) * 1.62) * seam)
        notch = np.maximum(
            notch, deep * sat(1 - abs(phase - c + 0.09 * fault) / (w * 2.35)) ** 0.81
        )
    # Carry the chip through the bevel to the return. Width is in physical units.
    retreat = blurfield(notch + 0.12 * stratum + 0.061 * grit + 0.18 * breakage, 1.8)[
        :, -1:
    ]
    V = v - smooth((v - 0.59) / 0.41) * sat((retreat + 0.08) / width)
    assert np.diff(V, axis=1).min() > 0
    outer = surface(outline, u, V)
    inner = surface(q, u, V)
    n = unit(outer - inner)
    # Natural split of a dry mud plate, confined to a narrow region of worn cuticle.
    fissure = remap(clay, 155 + x * 13.4, 753 + y * 14)
    microcrack = (
        smooth((0.345 - fissure / 65535) * 6.8)
        * smooth((v - 0.33) * 3.3)
        * smooth((0.95 - v) * 8)
    )
    ridge = 0 * u
    edge = 0 * u
    for c, w, h in [
        (4, 1, 0.41),
        (7.7, 1, 0.25),
        (12.3, 1.7, 0.58),
        (16.4, 0.85, 0.23),
        (21.64, 1.35, 0.49),
        (25.1, 1, 0.26),
        (31.25, 1.96, 0.68),
        (34.31, 1, 0.125),
        (40.24, 2.3, 0.49),
        (46.55, 1.66, 0.47),
        (50.56, 1, 0.23),
    ]:
        d = arc - c
        lip = np.exp(-((d / np.where(d < 0, 0.105 * w, w)) ** 2)).astype("f")
        # Worn crowns interrupt the growth lines. The edge has several thin,
        # closely spaced, incomplete returns under the primary lip.
        banding = smooth((v - 0.14) * 1.58 + 0.14 * weather + 0.12 * whorl)
        ridge += h * lip * (0.29 + 0.79 * banding)
        for offset, pitch, weight in [
            (0.29, 0.067, 0.145),
            (0.52, 0.051, 0.097),
            (0.91, 0.042, 0.058),
        ]:
            e = d + offset * (0.84 + 0.28 * v) + 0.043 * fault + 0.021 * grit
            ridge += (
                weight
                * np.exp(-((e / np.where(e < 0, pitch, 2 * pitch)) ** 2))
                * banding
            )
        edge = np.maximum(edge, lip)
    rim = width * (1 - v)
    radial = y + 0.021 * fault + 0.12 * whorl + 0.009 * grit
    r = radial - 0.83 * np.sin(u * 3.1)
    ribs = (
        1.38 * np.exp(-(((r + 0.32) / 2.4) ** 2))
        + 0.55 * np.exp(-(((r - 3.1) / 0.7) ** 2))
        + 0.4 * np.exp(-(((r + 4.4) / 0.94) ** 2))
    )
    fibers = (
        0.009 * np.cos(11 * radial + 0.16 * stratum)
        + 0.004 * np.cos(23 * radial + 0.4 * fault)
    ) * sat(0.6 - 0.5 * fault)
    bead = 0.77 * np.exp(-(((rim - 0.89 + 0.09 * fault) / 0.59) ** 2))
    roll = smooth(np.minimum(u, 1 - u) * 16) * smooth(np.minimum(v, 1 - v) * 17)
    patina = sat(0.4 + 0.152 * weather + 0.139 * fault + 0.058 * grit)
    layers = (
        0.023 * np.sin(arc * 6.41 + 0.24 * fault)
        + 0.009 * np.cos(arc * 12.98 + 0.12 * grain)
    ) * sat(0.61 + 0.53 * weather)
    pits = sat((grit - 0.91) * 0.85)
    # Transfer three relief scales into the vertices. Bare material is smooth at the edge.
    relief = (
        0.102 * whorl
        + 0.087 * breakage
        + 0.031 * fault
        + 0.005 * stratum
        + 0.008 * grain
        + 0.009 * grit
        - 0.039 * pits
    )
    h = (
        0.3
        + 0.81 * ridge
        + 0.66 * ribs
        + layers
        + 0.49 * bead
        + relief
        + 0.51 * fibers
        - 0.104 * microcrack
    ) * roll
    h = blurfield(h * (1 - cut) - cut * (1.04 + 0.12 * breakage + 0.036 * stratum), 1.2)
    h += roll * (0.005 * grain + 0.004 * grit - 0.021 * pits)
    h = np.maximum(h, -0.68 * np.linalg.norm(outer - inner, axis=2))
    outer += n * h[..., None]
    # Pigment follows deposition and exposure, not occlusion.
    worn = sat(
        0.57 * edge
        + 0.39 * smooth((1.6 - rim) * 1.8)
        + 0.089 * stratum
        + 0.071 * grain
        + 0.083 * grit
    )
    shell_color = tone([28, 39, 42], [91, 104, 96], patina)
    bloom = sat(0.58 - 0.78 * v + 0.19 * weather + 0.08 * grain + 0.06 * grit)
    col = tone(shell_color, [176, 165, 127], bloom)
    col = tone(col, [201, 167, 102], worn * 0.65)
    col = tone(col, [159, 126, 76], cut * 0.81)
    rough = (
        0.423
        + 0.051 * weather
        + 0.042 * grit
        + 0.032 * grain
        - 0.143 * worn
        - 0.071 * pits
    )
    # Spend extra samples on the walls of deep breaks. Advect the pigment
    # with its substrate, then apply grain in physical coordinates on the wall.
    distance = np.linalg.norm(np.diff(outer, axis=0), axis=-1)
    arc_length = np.vstack(
        [np.zeros((1, distance.shape[1])), np.cumsum(distance, axis=0)]
    )
    arc_length = blurfield(arc_length.astype("f"), 1.6)
    arc_length -= arc_length[0:1].copy()
    arc_length = 0.73 * arc_length / arc_length[-1] + 0.27 * u
    arc_length = cv2.GaussianBlur(arc_length, (0, 1), sigmaX=7)
    src_x = np.zeros_like(u)
    for i in range(u.shape[1]):
        src_x[:, i] = np.interp(u[:, 0], arc_length[:, i], np.arange(len(u)))

    def displace(a):
        return remap(a, v * (v.shape[1] - 1), src_x)

    outer = displace(outer)
    inner = displace(inner)
    stratum = displace(stratum)
    grain = displace(grain)
    col = displace(col)
    rough = displace(rough)
    X, Y, Z = outer.transpose(2, 0, 1)
    base_n = displace(n)
    actual = -unit(np.cross(*np.gradient(blurfield(outer, 2.5), axis=(0, 1))))
    walls = smooth((0.79 - (actual * base_n).sum(2)) * 2.4) * smooth(displace(cut) * 5)
    z = displace(h)
    chip = remap(band(coral, 0.5, 6), 790 + Y * 38, 710 + z * 46 + X * 3)
    gritstone = remap(band(rock, 1, 16), 120 + Y * 46, 950 + z * 68 + X)
    step = np.sin(z * 16 + 0.53 * gritstone + 0.21 * chip + 0.7 * np.sin(Y * 2.4))
    grainwall = 0.016 * chip + 0.024 * gritstone + 0.026 * step
    outer += actual * (walls * grainwall * smooth((1 - v) * 10))[..., None]
    col = tone(
        col,
        tone(
            [100, 71, 42],
            [191, 159, 106],
            0.49 + 0.18 * gritstone + 0.11 * chip + 0.12 * step,
        ),
        walls,
    )
    rough = rough * (1 - walls) + (0.67 + 0.044 * chip) * walls
    emit(folder, "Scute", outer, col, rough)

    # Continuous, layered broken cross-section between outside and underside.
    def wall(tag, a, b):
        t = np.linspace(0, 1, 76, dtype="f")[None, :, None]
        pts = a[:, None] * (1 - t) + b[:, None] * t
        angle = np.linspace(0, 1, len(a), dtype="f")[:, None]
        T = t[0, :, 0][None, :] + 0 * angle
        layer = remap(band(plane, 0.7, 12), 1920 * angle + 0 * T, 230 + T * 164)
        base = remap(band(coral, 0.7, 9), 1637 * angle + 0 * T, 340 + T * 127)
        seam = sat(
            0.5
            + 0.5
            * np.cos(
                (T + 0.015 * layer + 0.023 * base) * 39
                + 1.5 * np.sin(angle * 18)
                + 4 * T**2
            )
        )
        turn = unit(
            blurfield(np.cross(np.gradient(pts, axis=0), np.gradient(pts, axis=1)), 4)
        )
        pts += (
            turn
            * (
                (0.092 * seam + 0.018 * base + 0.016 * layer)
                * sat(np.sin(T * np.pi))
                * sat(np.sin(angle * np.pi)) ** 0.2
            )[..., None]
        )
        emit(
            folder,
            tag,
            pts,
            tone(
                [56, 40, 25],
                [200, 162, 100],
                0.57 + 0.18 * base + 0.091 * layer - 0.48 * T,
            ),
            0.42 + 0.13 * seam + 0.04 * layer,
        )

    wall("Rim", outer[:, -1], inner[:, -1])
    wall("Root", outer[::-1, 0], inner[::-1, 0])
    wall("Front", outer[0], inner[0])
    wall("Rear", outer[-1, ::-1], inner[-1, ::-1])
    emit(
        folder,
        "Lining",
        inner[::-1],
        tone([40, 28, 21], [114, 77, 40], 0.42 + 0.12 * stratum),
        0.47 + 0.042 * grain,
    )


def skin(folder, p):
    # Only the exposed patch of temple behind the eye, with the original skull as backing.
    u, v = np.meshgrid(
        np.linspace(0.166, 0.795, 1152, dtype="f"),
        np.linspace(0.076, 0.389, 721, dtype="f"),
        indexing="ij",
    )
    xyz = surface(p, u, v)
    n = -unit(np.cross(*np.gradient(xyz, axis=(0, 1))))
    x = (u - 0.166) * 74
    y = (v - 0.076) * 95
    hide = height(folder, "brown_leather")
    cells = height(folder, "Leather037")
    t = x + 0.24 * y + 0.48 * np.cos(0.69 * y + 0.22 * x)
    wrinkle = remap(band(hide, 3, 44), 115 + t * 31, 45 + 40 * y)
    fine = remap(band(cells, 0.6, 12), 15 + 19 * t, 128 + 29 * y)
    fleck = remap(band(hide, 1, 11), 105 + x * 39, 891 + 24 * y)
    soft = remap(band(hide, 15, 71), 78 + x * 39, 350 + y * 39)
    fold = 0 * u
    for c, w in [
        (4, 1.12),
        (7.6, 1.02),
        (10.9, 0.92),
        (13.75, 0.83),
        (16.28, 0.68),
        (18.4, 0.62),
        (20.19, 0.47),
        (21.58, 0.41),
        (22.91, 0.37),
        (23.92, 0.31),
        (24.8, 0.26),
        (25.48, 0.21),
    ]:
        f = (t - c + 0.074 * blurfield(wrinkle, 4) + 0.021 * blurfield(fleck, 3)) / w
        fold += (
            np.exp(-(f**2)) * 0.41 - 0.155 * np.exp(-(((f - 1.11) / 0.34) ** 2))
        ) * sat(0.77 + 0.21 * soft + 0.18 * np.sin(1.7 * c + y * 0.75))
    fade = smooth(np.minimum(u - 0.166, 0.795 - u) * 20) * smooth(
        np.minimum(v - 0.076, 0.389 - v) * 23
    )
    raised = sat(0.61 + fine * 0.33)
    h = (
        0.31
        + blurfield(fold + 0.041 * wrinkle, 1.85)
        + 0.017 * fleck
        + 0.074 * raised
        + 0.05 * soft
    ) * fade - 0.13 * (1 - fade)
    xyz += n * h[..., None]
    col = tone(
        [45, 21, 17], [133, 77, 52], 0.46 + 0.165 * soft + 0.1 * fleck + 0.115 * fine
    )
    emit(folder, "Temple", xyz, col, 0.32 + 0.043 * fine + 0.021 * fleck + 0.03 * soft)


if __name__ == "__main__" and "project" not in sys.argv:
    from sculpt03 import anatomy
    from fit03 import fit

    root = Path(sys.argv[1])
    pieces = anatomy()
    for i in [37, 44, 46]:
        fit(pieces[i], pieces[i].P)
    assert pieces[44].chart.name == "brow" and pieces[46].chart.name == "brow_in"
    shield(root, pieces[44].P, pieces[46].P)
    skin(root, pieces[37].P)
    for k, src in [("Scute", "coral_ground_02"), ("Temple", "Leather037")]:
        a = height(root, src)
        a = cv2.resize(a, (1024, 1024), interpolation=cv2.INTER_AREA)
        packed = sat(0.5 + 0.18 * band(a, 0.65, 6))
        cv2.imwrite(
            str(root / (k + "-detail.png")), np.round(65535 * packed).astype("uint16")
        )
