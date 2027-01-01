"""Run in a scratch directory with the verified CC0 originals. No account required."""

import hashlib, json, subprocess, zipfile
from pathlib import Path
import numpy as np
from PIL import Image

scans = [
    "tree_stump_01",
    "single_root",
    "rock_moss_set_01",
    "fern_02",
    "moss_01",
    "bark_debris_01",
    "root_cluster_01",
]
out = Path("maps")
out.mkdir(exist_ok=True)


def get(url, path):
    subprocess.run(
        [
            "curl",
            "-fsSL",
            "--retry",
            "2",
            "--max-time",
            "90",
            "-A",
            "DownComesHeaven/1.0",
            url,
            "-o",
            str(path),
        ],
        check=True,
    )


def fetch(info, path):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        get(info["url"], path)
    assert hashlib.md5(path.read_bytes()).hexdigest() == info["md5"], path


def save(pic, name, width=1024, quality=88):
    if not isinstance(pic, Image.Image):
        pic = Image.open(pic)
    pic.thumbnail((width, width), Image.Resampling.LANCZOS)
    pic.save(out / (name + ".jpg"), quality=quality, subsampling=0, optimize=True)


for k in scans + ["bark_willow", "forest_floor"]:
    path = Path(k + ".json")
    if not path.exists():
        get("https://api.polyhaven.com/files/" + k, path)
    meta = json.loads(path.read_text())
    if k in scans:
        data = meta["gltf"]["1k"]["gltf"]
        fetch(data, k + "/" + k + ".gltf")
        for n, f in data["include"].items():
            p = Path(k) / n
            fetch(f, p)
            if p.suffix == ".jpg":
                suffix = p.name[len(k) + 1 : -7]
                im = Image.open(p)
                if suffix == "arm":
                    im = im.getchannel(1)
                    suffix = "rough"
                save(
                    im,
                    k + "_" + suffix,
                    512
                    if suffix == "rough" or k in ("moss_01", "bark_debris_01")
                    else 1024,
                )
        if "Alpha" in meta:
            fetch(meta["Alpha"]["1k"]["jpg"], k + "_alpha.jpg")
            save(k + "_alpha.jpg", k + "_alpha")
    else:
        size = 2048 if k == "bark_willow" else 1024
        for chan, suffix in zip(
            ["Diffuse", "nor_gl", "Rough", "Displacement"],
            ["diff", "nor_gl", "rough", "disp"],
        ):
            p = k + "_" + chan + ".jpg"
            fetch(meta[chan][str(size // 1024) + "k"]["jpg"], p)
            save(p, k + "_" + suffix, size if suffix in ("diff", "nor_gl") else 1024)
archive = Path("ground.zip")
if not archive.exists():
    get("https://ambientcg.com/get?file=Ground037_1K-JPG.zip", archive)
assert (
    hashlib.sha256(archive.read_bytes()).hexdigest()
    == "4e69db2b7251b1736fa70fe6fe4ab80d64bd220117dd5dd4c7caaead51c2574e"
)
with zipfile.ZipFile(archive) as z:
    for s, k in zip(
        ["Color", "NormalGL", "Roughness", "Displacement"],
        ["diff", "nor_gl", "rough", "disp"],
    ):
        save(Image.open(z.open("Ground037_1K-JPG_" + s + ".jpg")), "moss_" + k)
# Relief and transmission of a folded fan. Side ribs fork towards the edge.
rng = np.random.default_rng(116)
y, x = np.mgrid[0:1024, 0:1024] / 1023
t = 1 - y


def noise(n, m):
    return np.array(
        Image.fromarray(rng.normal(size=(m, n)).astype("f")).resize(
            (1024, 1024), Image.Resampling.BICUBIC
        )
    )


a = noise(12, 9)
b = noise(92, 43)
c = noise(630, 550)
u = (x * 8) % 1
v = t - 0.16 * u**1.5 + 0.008 * a


def line(v, k):
    return np.exp(-(((v - np.round(v)) * k) ** 2))


rib = line(x * 8, 24) + 0.65 * line(v * 12, 18) + 0.21 * line(v * 61 + 0.08 * b, 9)
pores = np.clip((0.6 * a + 0.5 * b + 0.3 * c + 1.5 * t - 2.27) * 3, 0, 1)
height = 0.42 + 0.31 * rib + 0.034 * b + 0.025 * c + 0.026 * a - 0.27 * pores
dy, dx = np.gradient(height)
norm = np.stack((-dx * 6, dy * 6, np.ones_like(dx)), axis=-1)
norm /= np.linalg.norm(norm, axis=-1, keepdims=True)
for name, data in [
    ("nor_gl", 0.5 + 0.5 * norm),
    ("disp", height),
    ("rough", 0.39 + 0.08 * a + 0.06 * c + 0.22 * pores),
    ("thin", 0.84 - 0.5 * rib - 0.48 * pores + 0.07 * b),
    (
        "diff",
        np.stack([0.75 + 0.11 * t, 0.41 + 0.18 * t, 0.061 + 0.052 * t], axis=-1)
        * (0.96 + 0.105 * a + 0.057 * b + 0.055 * c - 0.6 * pores - 0.26 * rib)[
            ..., None
        ],
    ),
]:
    save(
        Image.fromarray((255 * np.clip(data, 0, 1)).astype("uint8")),
        "fan_" + name,
        quality=93,
    )
