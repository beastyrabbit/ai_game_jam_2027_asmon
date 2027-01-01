"""Core terrain in east/north metres. No Blender, NumPy or Pillow required."""

import zlib
from functools import lru_cache
from pathlib import Path
from struct import unpack_from

ROOT = Path(__file__).resolve().parents[1] / "export/world/terrain"
WEST, EAST, SOUTH, NORTH, STEP = -220, 220, -520, 320, 2
WIDTH, ROWS = (EAST - WEST) // STEP + 1, (NORTH - SOUTH) // STEP + 1
MASKS = ("mud", "moss", "litter", "path", "bank")
# Existing walking surfaces, in priority order. Do not pave the lift shaft.
PADS = ((-74, -2, 88, 230), (-90, 66, -66, 88), (-12, 12, -82, -66), (66, 81, -10, 10))


def image_name(key):
    return f"H_Terrain_{key}.png"


@lru_cache(None)
def raster(name):
    """Read our non-interlaced, single-channel, filter-0 PNGs, north first."""
    data = (ROOT / image_name(name)).read_bytes()
    depth = 16 if name == "height" else 8
    if data[:8] != b"\x89PNG\r\n\x1a\n" or unpack_from(">IIBBBBB", data, 16) != (
        WIDTH,
        ROWS,
        depth,
        0,
        0,
        0,
        0,
    ):
        raise ValueError(
            f"{image_name(name)}: expected original terrain PNG (check Git LFS)"
        )
    pos = 8
    content = bytearray()
    while pos < len(data):
        size = unpack_from(">I", data, pos)[0]
        chunk = data[pos + 4 : pos + 8 + size]
        if zlib.crc32(chunk) != unpack_from(">I", data, pos + 8 + size)[0]:
            raise ValueError(name)
        if chunk[:4] == b"IDAT":
            content.extend(chunk[4:])
        pos += size + 12
    raw = zlib.decompress(content)
    stride = 1 + WIDTH * (depth // 8)
    if len(raw) != stride * ROWS or any(raw[::stride]):
        raise ValueError("Unexpected terrain PNG filter")
    fmt = f">{WIDTH}" + ("H" if depth == 16 else "B")
    return [unpack_from(fmt, raw, i + 1) for i in range(0, len(raw), stride)]


def _lookup(east, north, name):
    if not (WEST <= east <= EAST and SOUTH <= north <= NORTH):
        raise ValueError("Outside core terrain")
    u, v = (east - WEST) / STEP, (NORTH - north) / STEP
    i, j = min(int(u), WIDTH - 2), min(int(v), ROWS - 2)
    a, b = u - i, v - j
    top, bottom = raster(name)[j : j + 2]
    # The FBX diagonal runs NW to SE. Preserve the same two planes.
    return (
        (1 - max(a, b)) * top[i]
        + min(a, b) * bottom[i + 1]
        + max(0, a - b) * top[i + 1]
        + max(0, b - a) * bottom[i]
    )


def height(east, north):
    """Height of ground or reserved foundation datum, not water or props."""
    mm = _lookup(east, north, "height")
    if -74 <= east <= -2 and 88 <= north <= 230:
        return min(8, (north - 88) * 8 / 102)
    return (mm - 24000) / 1000


def sample(east, north):
    """Return (height in metres, dict of 0..1 surface weights)."""
    return height(east, north), {k: _lookup(east, north, k) / 255 for k in MASKS}
