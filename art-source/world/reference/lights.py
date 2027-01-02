"""Recheck the shipped light lists and find worst-case spherical overlaps, including between grid points."""

import json
import sys
from collections import Counter, defaultdict
from copy import deepcopy
from math import cos, radians, sin
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import fixtures
from check_states import ART, read

FILES = (
    "landing/szene",
    "bastion/szene",
    "raeumer/raeumer",
    "descent/szene",
    "brut/hoehle",
    "zustaende/ruine",
    "zustaende/vorposten",
    "zustaende/fertig",
)


def overlap(lights):
    """For closed balls a maximum contains a centre, a whole pair circle or a triple intersection."""
    if not lights:
        return 0, []
    xyz = np.array([lamp["cm"] for lamp in lights], dtype=float)
    radii = np.array([lamp["rangeCm"] for lamp in lights], dtype=float)
    best, at = 0, None
    eps = 1e-6
    for i, (origin, r) in enumerate(zip(xyz, radii, strict=True)):
        delta = xyz - origin
        dist = np.linalg.norm(delta, axis=1)
        nearby = np.where(dist <= radii + r + eps)[0]
        if len(nearby) <= best:
            continue
        count = np.count_nonzero(dist <= radii + eps)
        if count > best:
            best, at = count, origin
        for j in nearby:
            d = dist[j]
            if j <= i or d <= abs(r - radii[j]) + eps:
                continue
            axis = delta[j] / d
            h = (r * r - radii[j] ** 2 + d * d) / (2 * d)
            center = origin + h * axis
            radius = np.sqrt(max(0, r * r - h * h))
            u = np.cross(axis, np.eye(3)[np.argmin(abs(axis))])
            u /= np.linalg.norm(u)
            v = np.cross(axis, u)
            rel = xyz[nearby] - center
            x, y = rel @ u, rel @ v
            # The other spheres cut arcs out of this circle. Check each endpoint.
            limit = np.sum(rel**2, axis=1) + radius**2 - radii[nearby] ** 2
            norm = 2 * radius * np.hypot(x, y)
            cuts = (norm > eps) & (abs(limit) <= norm + eps)
            angle = np.arctan2(y[cuts], x[cuts])
            extent = np.arccos(np.clip(limit[cuts] / norm[cuts], -1, 1))
            test = np.r_[0, angle - extent, angle + extent][:, None]
            points = center + radius * (np.cos(test) * u + np.sin(test) * v)
            distances = np.linalg.norm(points[:, None] - xyz[nearby], axis=2)
            counts = np.sum(distances <= radii[nearby] + eps, axis=1)
            k = counts.argmax()
            if counts[k] > best:
                best, at = int(counts[k]), points[k]
    return int(best), np.round(at, 3).tolist()


def zone(name, lamp, rows):
    if name.startswith("zustaende") or name in ("brut/hoehle", "raeumer/raeumer"):
        return name.split("/")[-1]
    if "ownerIndex" in lamp:
        return rows[lamp["ownerIndex"]]["zone"]
    # Existing unparented fill lights, grouped by the room they illuminate.
    x, y, z = lamp["cm"]
    if name.startswith("landing"):
        return "aussen_kapsel" if y < -19000 else "raum1_eingangshalle"
    if name.startswith("bastion"):
        if z > 5000:
            return "aussen_uhrturm"
        if y < -8800:
            return "aussen_mauer"
        return "raum1_eingangshalle" if x < 0 else "aussen_hof"
    if z < -600 or (z < 0 and x < -6700):
        return "nest2_wurzelschacht"
    if z < 0:
        return "nest1_schleuse"
    if lamp["aimCm"][1] <= -1500:
        return "rueckweg"
    return "raum6_quartier" if x < -6400 else "raum5_porter"


def summary(lights):
    points = [l for l in lights if l.get("kind") == "point"]
    peak, pos = overlap(points)
    total, location = overlap(lights)
    return {
        "total": len(lights),
        "points": len(points),
        "hidden": sum(l.get("hidden", False) for l in lights),
        "peakPoints": peak,
        "peakPointCm": pos,
        "peakAll": total,
        "peakAllCm": location,
        "sources": dict(sorted(Counter(l["source"] for l in points).items())),
    }


def report():
    rooms = defaultdict(list)
    for name in (*FILES, "hochkultur/hof"):
        data = read(ART / (name + ".json"))
        assert fixtures.update(deepcopy(data)) == data, name
        rows = data["instances"]
        points = [l for l in data["lights"] if l.get("kind") == "point"]
        assert len({tuple(l["cm"]) for l in points}) == len(points), name
        for lamp in points:
            assert 0 <= lamp["ownerIndex"] < len(rows)
            owner = rows[lamp["ownerIndex"]]
            assert lamp.get("hidden") == owner.get("hidden") and lamp.get("switch") == owner.get("switch")
            assert 0 < lamp["diameterCm"] < lamp["rangeCm"] < lamp["maxDrawCm"]
            assert lamp["intensityCd"] > 0 and all(0 <= c <= 1 for c in lamp["colorLinear"])
        if name == "hochkultur/hof":
            continue
        for lamp in data["lights"]:
            assert lamp["rangeCm"] > 0
            rooms[zone(name, lamp, rows)].append(lamp)
    result = {key: summary(value) for key, value in sorted(rooms.items())}
    assert all(result[key]["sources"]["Treppenlicht"] == 14 for key in ("ruine", "vorposten", "fertig"))
    assert all(result[key]["sources"]["Kerze"] == 28 for key in ("fertig", "raum6_quartier"))
    assert result["fertig"]["sources"]["Feldlicht"] == 39
    assert result["aussen_uhrturm"]["hidden"] == 8
    assert result["hoehle"]["sources"] == {
        "Eilicht": 3,
        "Gelege": 8,
        "Gewölbelicht": 36,
        "Harz": 9,
        "Ringrest": 24,
    }
    # Compare coordinates in the combined scene too, with the vehicle at its start marker.
    marker = next(
        m for m in read(ART / "landing/szene.json")["assemblies"] if m["source"].endswith("raeumer.json")
    )
    a = radians(marker["yaw"])
    for lamp in rooms["raeumer"]:
        x, y, z = lamp["cm"]
        lamp["cm"] = np.add(marker["cm"], (x * cos(a) - y * sin(a), x * sin(a) + y * cos(a), z)).tolist()
    variants = ("ruine", "vorposten", "fertig")
    common = [l for room, values in rooms.items() if room not in variants for l in values]
    for key in variants:
        result["gesamt_" + key] = summary(common + rooms[key])
    return result


if __name__ == "__main__":
    print(json.dumps(report(), ensure_ascii=False, indent=2))
