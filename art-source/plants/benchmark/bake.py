"""Bake masked sprays, crowns and local azimuth frames from the Blender meshes."""

from pathlib import Path
from functools import lru_cache
import sys, ctypes, json, math, random
import numpy as np
from PIL import Image

cache = Path(sys.argv[1]).resolve()
dest = Path(__file__).resolve().parents[2] / "export/plants/benchmark"
dest.mkdir(exist_ok=True)
detail = dest.parent / "detail"
docs = dest.parents[3] / "_bmad-output/pflanzen"
recipes = json.loads((detail / "Krone.json").read_text())
draw = ctypes.CDLL(str(cache / "raster.so")).draw
ptr = ctypes.c_void_p
draw.argtypes = [
    ctypes.c_int,
    ctypes.c_int,
    ptr,
    ptr,
    ctypes.c_int,
    ctypes.c_int,
    ptr,
    ptr,
    ptr,
]
draw.restype = None
textures = [
    np.array(Image.open(detail / name).convert("RGBA"))
    for name in ["T_Krone.png", "T_Rinde_Farbe.png"]
]
atlas = np.zeros((2048, 2048, 4), "uint8")
textures.append(atlas)
roots = ["Bogen", "Flut", "Geflecht"]


@lru_cache(None)
def mesh(name, level):
    with np.load(cache / f"SM_Nah_{name}_LOD{level}.npz") as m:
        return (
            m["xyz"],
            m["uv"],
            m["tri"],
            m["wind"],
            int(name.startswith(("Hohl", "Wurzel"))),
        )


def move(shape, part):
    xyz, uv, tri, wind, slot = shape
    a = math.radians(-part["yaw"])
    c, s = math.cos(a), math.sin(a)
    rotation = np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]], dtype="f")
    x, y, z = part["cm"]
    return (
        xyz @ rotation * part["scale"] + np.array((x, -y, z), "f"),
        uv,
        tri,
        wind,
        slot,
    )


def render(parts, axes, offset, scale, n):
    rgba = np.zeros((n, n, 4), "uint8")
    depth = np.full((n, n), -1e9, "f")
    for xyz, uv, tri, wind, slot in parts:
        pos = xyz @ axes.T
        pos[:, :2] = (pos[:, :2] - offset) * scale
        data = np.ascontiguousarray(np.column_stack((pos, uv)), dtype="f")
        tex = textures[slot]
        draw(
            n,
            len(tri),
            data.ctypes.data,
            tri.ctypes.data,
            tex.shape[1],
            tex.shape[0],
            tex.ctypes.data,
            rgba.ctypes.data,
            depth.ctypes.data,
        )
    return Image.fromarray(rgba)


def dilate(image):
    # Copy edge RGB into transparent neighbours while leaving alpha untouched.
    data = np.array(image)
    mask = data[:, :, 3] > 0
    for _ in range(4):
        for axis in (0, 1):
            for sign in (-1, 1):
                take = np.roll(mask, sign, axis) & ~mask
                data[take, :3] = np.roll(data[:, :, :3], sign, axis)[take]
                mask |= take
    return data


def card(parts, axes, x, y, n):
    coords = np.concatenate([m[0] for m in parts]) @ axes.T
    lo = coords.min(0)
    hi = coords.max(0)
    width = hi[:2] - lo[:2]
    pad = 7
    pic = render(parts, axes, lo[:2], (n - 2 * pad) * 3 / width, (n - 2 * pad) * 3)
    pic = pic.resize((n - 2 * pad,) * 2, Image.Resampling.LANCZOS)
    full = Image.new("RGBA", (n, n))
    full.paste(pic, (pad, pad))
    atlas[y : y + n, x : x + n] = dilate(full)
    corners = np.array([[0, 0], [1, 0], [1, 1], [0, 1]], "f")
    xyz = (
        np.column_stack(
            (lo[:2] + width * corners, np.full(4, (lo[2] + hi[2]) / 2, "f"))
        )
        @ axes
    )
    uv = (np.array([x + pad, y + pad], "f") + corners * (n - 2 * pad)) / 2048
    uv[:, 1] = 1 - uv[:, 1]
    wind = np.array(
        [[0.26, 1, 0, 0], [0.32, 1, 0, 0], [0.17, 1, 0, 0], [0.13, 1, 0, 0]], "f"
    )
    return xyz, uv, np.array([[0, 1, 2], [0, 2, 3]], "i"), wind, 2


def view(a, tilt=0):
    c, s = math.cos(a), math.sin(a)
    h, r = math.sin(tilt), math.cos(tilt)
    return np.array([[c, s, 0], [s * h, -c * h, -r], [s * r, -c * r, h]], "f")


def combine(parts):
    # Keep one contiguous range per material and weld identical corners for FBX.
    values = []
    faces = []
    slots = []
    start = 0
    for xyz, uv, tri, wind, slot in sorted(parts, key=lambda p: p[-1]):
        values.append(np.column_stack((xyz, uv, wind)))
        faces.append(tri + start)
        slots.extend([slot == 2] * len(tri))
        start += len(xyz)
    data, indices = np.unique(np.concatenate(values), axis=0, return_inverse=True)
    return (
        data,
        indices.reshape(-1)[np.concatenate(faces)].astype("i"),
        np.array(slots, "i"),
    )


def export(name, parts):
    data, tri, slots = combine(parts)
    np.savez(cache / (name + ".npz"), data=data, tri=tri, slots=slots)
    return len(tri)


def stem(kind):
    # Tapered stems connect the far cards to the existing shoulder.
    bend = (0.42, -0.45, 0.14)[kind]
    lift = (0.68, 1.42, 0.27)[kind]
    path = [
        (0, 0, 0, 19),
        (244, 84 * bend, 100 * lift, 5),
    ]
    points = []
    uv = []
    tri = []
    for j, (x, y, z, r) in enumerate(path):
        for i in range(4):
            a = math.tau * i / 3
            points.append((x, y + r * math.cos(a), z + r * math.sin(a)))
            uv.append((0.01 + 0.23 * i / 3, 0.01 + 0.98 * j))
            if i and j:
                k = len(points) - 1
                tri.extend([(k - 5, k - 4, k), (k - 5, k, k - 1)])
    return (
        np.array(points, "f"),
        np.array(uv, "f"),
        np.array(tri, "i"),
        np.zeros((8, 4), "f"),
        0,
    )


axes = [view(0), view(math.pi / 2), view(0, math.pi / 2)]
sprays = {}
for k in range(3):
    sprays[k] = [
        card([mesh("Laub" + str(k), 0)], axis, i * 320, k * 320, 320)
        for i, axis in enumerate(axes)
    ]
tiles = [
    (x, y)
    for y in range(0, 2048, 128)
    for x in range(0, 2048, 128)
    if x >= 1024 or y >= 1024
]
crowns = []
for variant, recipe in enumerate(recipes):
    levels = [[] for _ in range(4)]
    # Spread the detailed shoots over the lower, player-facing surface.
    visible = sorted(
        [i for i in range(len(recipe)) if i % 11], key=lambda i: recipe[i]["cm"][2]
    )
    for start in range(0, len(recipe), 11):
        group = []
        for i in range(start, start + 11):
            part = recipe[i]
            name = part["mesh"][7:]
            group.append(move(mesh(name, 0), part))
            for level in range(3):
                if i == start or i in visible[: (6, 18, 6)[level]]:
                    levels[level].append(move(mesh(name, level), part))
                else:
                    levels[level].extend(move(m, part) for m in sprays[int(name[-1])])
        levels[3].append(move(stem(int(recipe[start]["mesh"][-1])), recipe[start]))
        for axis in axes:
            levels[3].append(card(group, axis, *tiles.pop(), 128))
    crowns.append(levels)
    print(
        "crown",
        variant,
        [
            export(f"SM_Wald_Krone{variant}_LOD{i}", parts)
            for i, parts in enumerate(levels)
        ],
        flush=True,
    )
Image.fromarray(atlas).save(dest / "T_Bueschel.png")


def tree(root, crown, lod):
    return [
        mesh("Hohlstamm_1600", lod),
        mesh("Wurzel_" + roots[root], lod),
        *crowns[crown][lod],
    ]


def frame(parts, a, n):
    return render(parts, view(a), (-1000, -1800), n / 2000, n)


pitch = 160
size = pitch * 12
frames = np.zeros((size, size, 4), "uint8")
for index in range(144):
    root, rem = divmod(index, 48)
    crown, heading = divmod(rem, 16)
    a = heading * math.tau / 16
    raw = frame(tree(root, crown, 3), a, pitch * 3)
    y, x = (index // 12) * pitch, (index % 12) * pitch
    frames[y : y + pitch, x : x + pitch] = dilate(
        raw.resize((pitch, pitch), Image.Resampling.LANCZOS)
    )
Image.fromarray(frames).save(dest / "T_Wald.png")
textures.append(frames)


def billboard(index):
    xy = np.array([[0, 0], [1, 0], [1, 1], [0, 1]], "f")
    xyz = np.column_stack(
        ((xy[:, 0] - 0.5) * 2000, np.zeros(4, "f"), xy[:, 1] * 2000 - 200)
    )
    uv = xy.copy()
    uv[:, 1] = 1 - uv[:, 1]
    uv = (uv + np.array((index % 12, index // 12), "f")) / 12
    uv[:, 1] = 1 - uv[:, 1]
    return xyz, uv, np.array([[0, 1, 2], [0, 2, 3]], "i"), np.zeros((4, 4), "f"), 3


export(
    "SM_Wald_Bild_LOD0",
    [
        (
            billboard(0)[0],
            np.array([[0, 0], [1, 0], [1, 1], [0, 1]], "f"),
            *billboard(0)[2:],
        )
    ],
)
rng = random.Random(8012)
positions = []
pair = list(range(9)) * 23
rng.shuffle(pair)
for i in range(200):
    for attempt in range(3000):
        x, y = (rng.randint(-4850, 4850) for _ in range(2))
        if all(
            (t["cm"][0] - x) ** 2 + (t["cm"][1] - y) ** 2 >= 470**2 for t in positions
        ):
            break
    else:
        raise ValueError("Forest too dense")
    positions.append(
        dict(
            cm=[x, y, 0],
            yaw=round(rng.uniform(-180, 180), 3),
            scale=[0.82, 0.9, 1, 1.06][rng.randrange(4)],
            root=pair[i] // 3,
            crown=pair[i] % 3,
        )
    )
manifest = dict(
    sizeCm=[10000, 10000],
    lodDistanceCm=[1500, 3300, 6500, 9500],
    fadeCm=[220, 400, 700, 1100],
    trunk="../detail/SM_Nah_Hohlstamm_1600.fbx",
    roots=["../detail/SM_Nah_Wurzel_" + k + ".fbx" for k in roots],
    crowns=[f"SM_Wald_Krone{i}.fbx" for i in range(3)],
    nanite=dict(
        placements="../detail/Krone.json", meshDirectory="../detail/", sourceLOD=0
    ),
    impostor=dict(
        mesh="SM_Wald_Bild.fbx", atlas="T_Wald.png", columns=12, rows=12, views=16
    ),
    instances=positions,
)
(dest / "wald.json").write_text(json.dumps(manifest, indent=2) + "\n")


# Compare fixed-size projections at all nine combinations. Alpha-weighted RGB is
# measured separately from silhouette so darker leaves cannot hide coverage loss.
def measures(pic):
    rgba = np.asarray(pic).astype("f")
    alpha = rgba[:, :, 3] / 255
    col = (rgba[:, :, :3] * alpha[:, :, None]).sum((0, 1)) / alpha.sum()
    return alpha, col


results = []
panel = Image.new("RGB", (5 * 280, 3 * 280), (177, 194, 209))
for r in range(3):
    for c in range(3):
        for h in range(16):
            a = h * math.tau / 16
            previous = None
            for lod in range(5):
                if lod < 4:
                    pic = frame(tree(r, c, lod), a, 480)
                else:
                    pic = frame([billboard(48 * r + 16 * c + h)], 0, 480)
                if c == r and h == [0, 3, 6][c]:
                    thumb = pic.resize((280, 280), Image.Resampling.LANCZOS)
                    panel.paste(thumb, (280 * lod, 280 * c), thumb)
                current = measures(pic.resize((128, 128), Image.Resampling.BOX))
                if previous is not None:
                    old, rgb = previous
                    new, col = current
                    diff = col - rgb
                    results.append(
                        (
                            lod,
                            1 - np.minimum(old, new).sum() / np.maximum(old, new).sum(),
                            new.sum() / old.sum() - 1,
                            abs(diff @ [0.2126, 0.7152, 0.0722]),
                            max(abs(diff)),
                        )
                    )
                previous = current
panel.save(docs / "bilder/Wald-Stufen.webp", quality=96)
for lod in range(1, 5):
    rows = np.abs(np.array([row[1:] for row in results if row[0] == lod]))
    print("Transition", lod, rows.mean(0), rows.max(0), flush=True)
    # Guard the measured fixed-view error envelope on regeneration.
    assert np.all(rows.max(0) < [0.10, 0.03, 3, 4]), (lod, rows.max(0))
