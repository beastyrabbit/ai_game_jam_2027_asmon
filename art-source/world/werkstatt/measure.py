"""Measure ZIP payload, with BC mip chains and a compact geometry proxy."""

import io
import json
import sys
import zipfile
from pathlib import Path

import numpy as np
from PIL import Image


def blocks(source, fmt):
    with Image.open(source) as im:
        im = im.convert("RGBA" if fmt == "DXT5" else "RGB")
        result = bytearray()
        while True:
            stream = io.BytesIO()
            im.save(stream, format="DDS", pixel_format=fmt)
            stream.seek(0)
            image = Image.open(stream)
            image.load()
            n = ((im.width + 3) // 4) * ((im.height + 3) // 4) * (8 if fmt == "DXT1" else 16)
            data = stream.getvalue()
            assert len(data) in (128 + n, 148 + n)
            result.extend(data[-n:])
            if im.size == (1, 1):
                return result
            im = im.resize((max(1, im.width // 2), max(1, im.height // 2)), Image.Resampling.BOX)


if __name__ == "__main__":
    root = Path(sys.argv[1])
    out = root / "spiel"
    high = root / "hoch"
    total = {}
    models = {}

    def add(name, data, group):
        archive.writestr(name, data)
        pair = total.setdefault(group, [0, 0])
        pair[0] += len(data)
        pair[1] += archive.getinfo(name).compress_size

    with zipfile.ZipFile(root / "Test.zip", "w", zipfile.ZIP_DEFLATED) as archive:
        for source in sorted(out.glob("*.png")):
            key, ch = source.stem.split("_")
            add(
                source.stem,
                blocks(source, {"M": "DXT1", "C": "DXT1", "DX": "BC5", "ACTR": "DXT5"}[ch]),
                key,
            )
        for path in sorted(out.glob("*.json")):
            add(path.name, path.read_bytes(), "Recipes")
        for path in sorted(high.glob("*.npz")):
            group, lod = path.stem.split("_")
            d = np.load(path)
            v = d["xyz"].reshape(-1, 3)
            low = v.min(0)
            size = np.maximum(np.ptp(v, axis=0), 0.00001)
            pos = np.rint((v - low) * 65535 / size).astype("<u2")
            indices = np.diff(d["indices"], prepend=0).astype("<i4")
            data = [
                low,
                size,
                pos.T,
                indices,
                d["uv"].astype("<f2").reshape(-1, 2).T,
                d["slots"].astype("u1"),
            ]
            if "heat" in d:
                data.append(d["heat"])
            add(path.stem, b"".join(a.tobytes() for a in data), "LOD" + lod)
            models[group] = models.get(group, 0) + archive.getinfo(path.stem).compress_size
            count = total.get("triangles" + lod, 0)
            total["triangles" + lod] = count + len(indices) // 3
    total["modelBytes"] = models
    total["archive"] = (root / "Test.zip").stat().st_size
    total["raw"] = sum(p.stat().st_size for p in out.iterdir() if p.is_file())
    print(json.dumps(total, indent=2))
