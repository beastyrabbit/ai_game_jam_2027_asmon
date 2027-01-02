"""Keep the nine bakes. Derive separate surface maps for the smaller materials."""

import json
import shutil
import sys
from pathlib import Path

import numpy as np
from PIL import Image

assets, out = map(Path, sys.argv[-2:])
n = 2048


def noise(res):
    return np.asarray(
        Image.fromarray(rng.standard_normal((res, res), dtype="f")).resize((n, n))
    )


def save(key, value):
    Image.fromarray(np.uint8(np.clip(value, 0, 255))).save(
        out / m["maps"][key], compress_level=3
    )


for i, (key, m) in enumerate(json.loads((out / "Materials.json").read_text()).items()):
    print(key, flush=True)
    if m["baked"]:
        for channel, name in m["maps"].items():
            source = assets / (m["source"] + "_" + channel + ".png")
            if name in {
                "T_Jute_NormalDX.png",
                "T_Borke_NormalDX.png",
                "T_Platten_ACTR.png",
            }:
                with Image.open(source) as im:
                    im.save(out / name, compress_level=1)
            else:
                shutil.copyfile(source, out / name)
        continue
    rng = np.random.default_rng(42 + i)
    scan = m["scan"]
    if scan:

        def read(channel, scan=scan):
            return np.asarray(
                Image.open(assets / (scan + "_" + channel + ".jpg")).resize((n, n)),
                dtype="f",
            )

        color = read("Diffuse")
        h = read("Displacement") / 255
        if h.ndim == 3:
            h = h[:, :, 0]
        normal = read("nor_gl")
        normal[:, :, 1] = 255 - normal[:, :, 1]
        normal = normal / 127.5 - 1
        normal = 127.5 + 127.5 * normal / np.linalg.norm(normal, axis=-1, keepdims=True)
    else:
        h = 0.55 * noise(13) + 0.29 * noise(81) + 0.16 * noise(470)
        h = np.round(h * 18) / 18
        color = (np.clip(0.60 + 0.135 * h, 0.05, 1) ** (1 / 2.2) * 255)[
            ..., None
        ] * np.array([1, 0.98, 0.93], "f")
        y, x = np.gradient(h)
        strength = (
            0.05
            if key == "Regen"
            else 0.45
            if key in ["Zink", "Bitumen", "Sichtbeton", "Kautschuk"]
            else 1.15
        )
        normal = np.stack([-x * strength, y * strength, np.ones_like(h)], axis=-1)
        normal = 127.5 + 127.5 * normal / np.linalg.norm(normal, axis=-1, keepdims=True)
    curve = sum(np.roll(h, j, axis=a) - h for j in [-4, 4] for a in range(2))
    thickness = 0.38 if m["subsurface"] else 0.92
    packed = np.stack(
        [
            1 - 0.23 * np.maximum(0, curve),
            0.5 - 0.22 * curve,
            thickness + 0.08 * h,
            m["roughness"] + 0.045 * h,
        ],
        axis=-1,
    )
    save("Color", color)
    save("NormalDX", normal)
    save("ACTR", np.round(packed * 63) * 255 / 63)
