"""Lossless PNG Up filtering for the four-channel wetland image."""

import struct
import zlib
import numpy as np
from PIL import Image
from pathlib import Path


def pack(path):
    pixels = np.array(Image.open(path))
    h, w, c = pixels.shape
    assert c == 4

    def chunk(tag, data):
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data))
        )

    filtered = pixels.copy()
    filtered[1:] -= pixels[:-1]
    raw = np.hstack((np.full((h, 1), 2, np.uint8), filtered.reshape(h, -1)))
    data = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 9))
        + chunk(b"IEND", b"")
    )
    if len(data) < path.stat().st_size:
        from io import BytesIO

        assert np.array_equal(np.array(Image.open(BytesIO(data))), pixels)
        path.write_bytes(data)


if __name__ == "__main__":
    pack(Path(__file__).resolve().parents[1] / "export/plants/T_Wetland.png")
