"""Audit the composed walking surfaces, tile edges, water and Hain sight lines."""

import json
import sys
from itertools import pairwise
from math import atan, degrees, hypot, radians, tan
from pathlib import Path

import numpy as np
from ground_map import POOLS, ROUTES, distance
from landform import outline, reserved, tile, tiles, water
from terrain import EAST, MASKS, NORTH, PADS, ROOT, SOUTH, WEST, height, sample
from terrain_install import link, read


def border(x, y):
    return min(x - WEST, EAST - x, y - SOUTH, NORTH - y)


def geometry():
    pending = set()
    area = 0
    slope = 100
    rim = 0
    shared = 0
    for _, bounds in tiles():
        reference = None
        road_faces = set()
        for level in range(3):
            v, f = tile(bounds, level)
            edges = {(v[a], v[b]) for a, b in outline(f)}
            pts = np.asarray(v)[np.array(f)]
            vec = np.cross(pts[:, 1] - pts[:, 0], pts[:, 2] - pts[:, 0])
            assert np.all(vec[:, 2] > 0)
            if level:
                assert edges == reference
                assert road_faces <= {tuple(v[i] for i in t) for t in f}, bounds
                continue
            reference = edges
            # A change in the visible mesh must not swallow a plank or rut.
            x, y, _ = pts.mean(axis=1).T
            near = (
                np.minimum.reduce(
                    [
                        distance(x, y, path) - width / 2
                        for width, path in ROUTES.values()
                    ]
                )
                < 1.5
            )
            road_faces = {
                tuple(v[i] for i in t) for t, keep in zip(f, near, strict=True) if keep
            }
            shared += len(road_faces)
            area += vec[:, 2].sum() / 2
            # A continuous ring: every triangle touching this band must be unwalkable.
            lo = np.minimum.reduce(
                [
                    pts[:, :, 0] - WEST,
                    EAST - pts[:, :, 0],
                    pts[:, :, 1] - SOUTH,
                    NORTH - pts[:, :, 1],
                ]
            )
            mask = (lo.min(axis=1) <= 8) & (lo.max(axis=1) >= 10)
            if mask.any():
                slope = min(slope, (np.hypot(*vec[mask, :2].T) / vec[mask, 2]).min())
                rim += int(mask.sum())
            for a, b in edges:
                if (b, a) in pending:
                    pending.remove((b, a))
                else:
                    assert (a, b) not in pending
                    pending.add((a, b))
    assert slope > tan(radians(44)), slope
    assert area == (EAST - WEST) * (NORTH - SOUTH) - sum(
        (b - a) * (d - c) for a, b, c, d in PADS
    )
    # Only exterior and architectural edges may be unpaired, in complete circuits.
    assert len({a for a, b in pending}) == len(pending)
    assert {a for a, b in pending} == {b for a, b in pending}
    length = [0, 0]
    for a, b in pending:
        x, y, _ = [(p + q) / 2 for p, q in zip(a, b, strict=True)]
        inner = border(x, y) > 0
        if inner:
            assert any(
                ((x == i or x == j) and k <= y <= l)
                or ((y == k or y == l) and i <= x <= j)
                for i, j, k, l in PADS
            )
            for u, v, h in (a, b):
                z = min(8, (v - 88) * 8 / 102) if -74 <= u <= -2 and v >= 88 else -0.025
                assert abs(z - h) < 1e-5, (u, v, z, h)
        length[int(inner)] += hypot(a[0] - b[0], a[1] - b[1])
    assert length == [2560, 966], length
    return {
        "areaM2": int(area),
        "outerM": int(length[0]),
        "abutmentM": int(length[1]),
        "rimTriangles": rim,
        "identicalPathTriangles": shared,
        "minRimDegrees": round(degrees(atan(slope)), 2),
    }


def routes(gray, trees):
    report = {}
    for key, (width, points) in ROUTES.items():
        margin = min(distance(x, y, points) - radius for x, y, radius, _ in trees)
        assert margin > width / 2
        samples = []
        for (x, y), (u, v) in pairwise(points):
            l = hypot(u - x, v - y)
            # Kapsel and rear deck rail are behind the actual exit.
            start = 18 if key == "arrival" else 0
            t, s = np.meshgrid(
                np.linspace(start / l, 1, int(l * 4) + 1),
                np.linspace(-width / 2, width / 2, int(width * 4) + 1),
            )
            samples.extend(
                zip(
                    (x + (u - x) * t + s * (y - v) / l).ravel(),
                    (y + (v - y) * t + s * (u - x) / l).ravel(),
                    strict=True,
                )
            )
        x, y = np.asarray(samples).T
        z = np.array([height(a, b) for a, b in samples])
        gradient = np.array(
            [
                hypot(height(a + 0.01, b) - h, height(a, b + 0.01) - h) / 0.01
                for (a, b), h in zip(samples, z, strict=True)
            ]
        )
        assert max(gradient) <= 0.20, key
        for r in gray["boxes"]:
            if r["kind"] in ("door", "floor", "ramp") or r["zone"] == "aussen_kapsel":
                continue
            u, v, h = r["center"]
            a, b, c = r["size"]
            if (
                h + c / 2 < 100 * z.min()
                or h - c / 2 > 100 * (z.max() + 2)
                or abs(u / 100 - x.mean()) > np.ptp(x) + max(a, b) / 100 + 2
            ):
                continue
            angle = radians(-r["yaw"])
            dx, dy = x - u / 100, y + v / 100
            i, j = (
                dx * np.cos(angle) + dy * np.sin(angle),
                dy * np.cos(angle) - dx * np.sin(angle),
            )
            mask = (
                (abs(i) < a / 200)
                & (abs(j) < b / 200)
                & (z + 0.1 < (h + c / 2) / 100)
                & (z + 1.84 > (h - c / 2) / 100)
            )
            assert not mask.any(), (key, r, x[mask][0], y[mask][0])
        report[key] = {
            "widthM": width,
            "samples": len(samples),
            "maxGradePercent": round(float(100 * gradient.max()), 2),
            "minTreeClearanceFromAxisM": round(float(margin), 3),
        }
    return report


def views(trees):
    rays = [
        (p, q)
        for p in [(-38, 212, 9.65), (-38, 218.59, 9.77)]
        for q in [(-46, 66, 29), (-30, 66, 29), (-38, 64, 16), (42, 12, 63)]
    ]
    rays.extend([((0, -21, 25.65), (85, -460, 96)), ((0, -21, 25.65), (92, -340, -16))])
    for start, end in rays:
        a, b, c = start
        i, j, k = end
        for x, y, z in np.linspace(start, end, 2001):
            assert height(x, y) < z
        for x, y, r, h in trees:
            t = max(
                0,
                min(
                    1,
                    ((x - a) * (i - a) + (y - b) * (j - b))
                    / ((i - a) ** 2 + (j - b) ** 2),
                ),
            )
            d = hypot(x - a - t * (i - a), y - b - t * (j - b))
            assert d > r + 1 or h + 1 < c + t * (k - c), (start, end, x, y, d, r, h)
    return len(rays)


def check(plants):
    gray = read(ROOT.parent / "graybox/graybox.json")
    landing = read(ROOT.parent / "landing/szene.json")
    bastion = read(ROOT.parent / "bastion/szene.json")
    count = link(gray, landing, bastion)
    for indices in bastion["clock"]["faces"]:
        assert [bastion["instances"][i]["mesh"] for i in indices] == [
            "SM_Cult_Zifferblatt",
            "SM_Cult_Minute",
            "SM_Cult_Stunde",
        ]
    items = read(plants / "kern-hain.json")["instances"]
    forms = read(plants / "hain/Formen.json")
    trees = []
    for r in items:
        x, y, _ = r["cm"]
        x, y = x / 100, -y / 100
        h, m = sample(x, y)
        assert (
            not reserved(x, y)
            and set(m) == set(MASKS)
            and abs(sum(m.values()) - 1) < 1e-6
        )
        if "original" in r:
            bounds = forms[r["mesh"]]["boundsCm"]
            s = r["scale"][2] / 100
            trees.append((x, y, s * bounds["radius"], h + s * bounds["top"]))
    assert len(trees) == 354
    area = 0
    for pool, spec in zip(POOLS, read(ROOT / "water.json"), strict=True):
        v, f, w = water(pool)
        assert spec == w
        pts = np.asarray(v)[np.array(f)]
        area += np.cross(pts[:, 1] - pts[:, 0], pts[:, 2] - pts[:, 0])[:, 2].sum() / 2
    size = sum(p.stat().st_size for p in ROOT.iterdir() if p.is_file())
    assert size < 12000000
    return {
        "bytes": size,
        "anchors": len(items),
        "trees": len(trees),
        "removedShoulderPieces": count,
        "geometry": geometry(),
        "paths": routes(gray, trees),
        "sights": views(trees),
        "waterM2": round(float(area), 1),
    }


if __name__ == "__main__":
    print(json.dumps(check(Path(sys.argv[1])), indent=1))
