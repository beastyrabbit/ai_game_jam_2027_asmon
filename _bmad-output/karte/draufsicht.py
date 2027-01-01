"""Orthographic test maps from the game's graybox.json. No editor or GPU required."""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageColor
from scipy.ndimage import gaussian_filter

OUT = Path(__file__).parent
# Bounds in Unreal's east/south axes, metres. Keep in sync with spielerkarte.html.
SURFACE = (-100, -240, 90, 90, 10)
NEST = (-100, -20, 20, 60, 20)
COLORS = dict(ceiling="#90a5a4", floor="#809995", wall="#f0ddba", cover="#535860", machine="#405054",
              egg="#dfad72", rail="#cdc4ab", door="#bc794c", ramp="#b69b70")


def visible(box, layer):
    zone, kind = box["zone"], box["kind"]
    if zone.startswith(("nest", "schleusentor", "wandbild")):
        return layer == "nest" and kind != "ceiling"
    if layer == "nest":
        return False
    if zone in ("tor_nord", "tor_ost", "tor_sued", "sperre_vorplatz",
                "sperre_osttor", "sperre_suedtor", "sperre_dach"):
        return False
    if layer == "outside":
        # Exterior after the roof staircase has opened.
        return True
    # Ground floor of the building. Keep the start of the stairs visible.
    if zone.startswith("aussen_") or zone in ("raum4a_aufgang", "raum4b_durchgang"):
        return False
    if kind == "ceiling":
        return False
    if kind != "ramp" and box["center"][2] - box["size"][2] / 2 >= 400:
        return False
    return True


def project(box, bounds, height, rgb):
    west, north, _, _, ppm = bounds
    x, y, z = np.array(box["center"]) / 100
    a, b, c = np.array(box["size"]) / 200
    yaw, pitch = np.deg2rad([box["yaw"], box["pitch"]])
    u, v = np.cos(yaw), np.sin(yaw)
    co, si = np.cos(pitch), np.sin(pitch)
    # Pixel centres inside the rotated top face, including its pitch offset.
    x -= c * si * u
    y -= c * si * v
    dx, dy = abs(u)*a*co + abs(v)*b, abs(v)*a*co + abs(u)*b
    l, t = max(0, int((x-dx-west)*ppm)), max(0, int((y-dy-north)*ppm))
    r, d = int((x+dx-west)*ppm)+1, int((y+dy-north)*ppm)+1
    if r <= l or d <= t:
        return
    sub = height[t:d, l:r]
    iy, ix = np.ogrid[:sub.shape[0], :sub.shape[1]]
    bx, by = (l+ix+.5)/ppm + west-x, (t+iy+.5)/ppm + north-y
    along, across = bx*u + by*v, by*u - bx*v
    top = z + c*co + along*np.tan(pitch)
    mask = (abs(along) <= a*co) & (abs(across) <= b) & (top >= sub)
    sub[mask] = top[mask]
    color = COLORS[box["kind"]]
    if box["kind"] == "floor":
        if box["zone"] == "aussen_hof":
            color = "#536969"
        elif box["zone"] == "aussen_zufahrt":
            color = "#637879"
        elif box["zone"].startswith("nest"):
            color = "#8b8173"
        elif box["zone"] == "raum4_innenhof" and z > 1:
            color = "#a0b7ad"
    rgb[t:d, l:r][mask] = ImageColor.getrgb(color)


def render(boxes, bounds, name, layer):
    west, north, east, south, ppm = bounds
    size = ((south-north)*ppm, (east-west)*ppm)
    height = np.full(size, -100, dtype=np.float32)
    rgb = np.zeros((*size, 3), dtype=np.uint8)
    for box in boxes:
        if visible(box, layer):
            project(box, bounds, height, rgb)
    # Local shadows preserve narrow openings, even beside tall walls.
    alpha = height > -100
    light = np.ones(size, dtype=np.float32)
    for radius, strength in ((.12, .33), (.58, .24), (1.45, .16)):
        offset = round(radius * ppm)
        for shift in (-offset, offset):
            diff = np.roll(height, shift, axis=(0 if shift < 0 else 1)) - height
            light -= strength * np.clip(diff / (2*radius), -.45, 1)
    light = gaussian_filter(light, .075*ppm)
    result = np.dstack((np.clip(rgb * light[..., None], 0, 255).astype('uint8'), alpha*255)).astype('uint8')
    Image.fromarray(result).save(OUT / name, lossless=True)


def export_layers(boxes):
    """Export image registration and the initial floor assignment for the game."""
    layers = {}
    for key, name, bounds, diameter in (
        ("outside", "post-relief.webp", SURFACE, 176),
        ("hall", "halle.webp", SURFACE, 88),
        ("nest", "under-relief.webp", NEST, 44),
    ):
        render(boxes, bounds, name, key)
        west, north, east, south, _ = bounds
        layers[key] = dict(image=name, originXYcm=[west * 100, north * 100],
                           sizeXYcm=[(east-west) * 100, (south-north) * 100],
                           minimapDiameterCm=diameter * 100, zones=[])
    for zone in sorted({b["zone"] for b in boxes if b["kind"] in ("floor", "ramp")}):
        if zone.startswith("nest"):
            layer = "nest"
        elif zone.startswith("raum") or zone == "rueckweg":
            layer = "hall"
        elif zone.startswith("aussen_") or zone == "vorplatz":
            layer = "outside"
        else:
            raise ValueError(f"Unmapped walkable zone: {zone}")
        layers[layer]["zones"].append(zone)
    (OUT / "ebenen.json").write_text(json.dumps(layers, indent=2) + "\n")


if __name__ == "__main__":
    data = json.loads(Path(sys.argv[1]).read_text())
    assert data["units"] == "Unreal centimetres, Z up, FRotator degrees"
    export_layers(data["boxes"])
