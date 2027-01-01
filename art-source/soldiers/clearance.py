"""Rest-pose profile in cm. Profile corners and triangle crossings are both binding."""

import csv
import json
from itertools import product
from pathlib import Path

HERE = Path(__file__).parent
BOXES = json.loads((HERE / "envelopes.json").read_text())
SPEC = BOXES["head_clearance"]
ROWS = SPEC["linear_cm"]
BOTTOM = SPEC["hard_helmet_min_z"]
TOL = 0.003


def limits(z):
    for (a, h0, s0), (b, h1, s1) in zip(ROWS, ROWS[1:]):
        if a - TOL <= z <= b + TOL:
            t = (z - a) / (b - a)
            return h0 + t * (h1 - h0), s0 + t * (s1 - s0)
    raise ValueError(f"Outside head and shoulder profile at z={z}")


def check_point(name, helmet, y, z):
    cap, inner = limits(z)
    if helmet:
        if z < BOTTOM - TOL or abs(y) > cap + TOL:
            raise ValueError((name, "helmet", y, z, cap))
    elif abs(y) < inner - TOL:
        raise ValueError((name, "shoulder", y, z, inner))


def check_edge(name, helmet, a, b):
    # Edges can cross a kink in the clearance profile even if both endpoints pass.
    y0, z0 = a
    y1, z1 = b
    if not helmet and y0 * y1 < 0:
        raise ValueError((name, "shoulder crosses centreline"))
    for z, _, _ in ROWS:
        if min(z0, z1) < z < max(z0, z1):
            check_point(name, helmet, y0 + (y1 - y0) * (z - z0) / (z1 - z0), z)


def check_mesh(name, part):
    if part.slot not in ("Helmet", "Chest") or not name.startswith("A"):
        return
    helmet = part.slot == "Helmet"
    group = "head" if helmet else "clavicle"
    points = {}
    for i, (p, weights) in enumerate(zip(part.v, part.w)):
        if max(weights, key=lambda g: g[1])[0].split("_")[0] == group:
            check_point(name, helmet, p.y, p.z)
            points[i] = (p.y, p.z)
    assert points, name
    edges = set()
    for face in part.f:
        for i, j in zip(face, (*face[1:], face[0])):
            if i in points and j in points:
                edges.add((min(i, j), max(i, j)))
    for i, j in edges:
        check_edge(name, helmet, points[i], points[j])


def study():
    helm = BOXES["slots"]["Helmet"]["head"][1]
    shoulder = BOXES["slots"]["Chest"]["clavicle"][1]
    assert all(a[0] < b[0] for a, b in zip(ROWS, ROWS[1:]))
    assert ROWS[-1][0] == helm[2] and max(h for _, h, _ in ROWS) == helm[1]
    assert BOTTOM > BOXES["slots"]["Chest"]["core"][1][2]
    assert min(s - h for z, h, s in ROWS if BOTTOM <= z <= shoulder[2]) >= SPEC["minimum_gap"]
    # Rejection probes include spans with valid endpoints and an invalid middle.
    for fn, args in [
        (check_point, (True, 18.1, 170)),
        (check_point, (False, 30.9, 190)),
        (check_point, (True, 0, 163.9)),
        (check_edge, (True, (18, 170), (26, 190))),
        (check_edge, (False, (17, 162), (22, 170))),
        (check_edge, (False, (-32, 190), (32, 190))),
    ]:
        try:
            fn("probe", *args)
        except ValueError:
            continue
        raise AssertionError(args)
    with (HERE / "outlines.csv").open(encoding="utf-8") as file:
        rows = list(csv.DictReader(file))
    assert [(int(r["design"]), r["weight"]) for r in rows] == list(product(range(1, 13), "LMH"))
    caps = (helm[1], helm[2], shoulder[1], shoulder[2])
    for row in rows:

        def px(k):
            return int(row[k])

        # Normalize to the eye line of Spare. These are drawing estimates, not mesh measurements.
        scale = 176.4 / (px("sole") - px("eyes"))
        values = [
            round(scale * abs(px(k) - px("axis" if k.endswith("edge") else "sole")))
            for k in ("helmet_edge", "helmet_top", "shoulder_edge", "shoulder_top")
        ]
        raw = " | ".join(f"**{v}**" if v > limit else str(v) for v, limit in zip(values, caps))
        print(f"| {row['design']} {row['weight']} | {raw} | {row['fit']} |")


if __name__ == "__main__":
    study()
