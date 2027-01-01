"""Walk the gray rooms with a player-sized capsule and check widths, heights and sight lines.

Run: blender -b --factory-startup --python-exit-code 1 -P art-source/world/check_graybox.py
Measures of the character: radius 0.36 m, height 1.84 m, step 0.45 m, slope 44 degrees, 5.2 m/s.
"""
import heapq
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import build_graybox
import common
import exterior
import graybox_layout as layout

CELL, STEP, HEIGHT, RADIUS, SPEED = 0.25, 0.45, 1.84, 0.36, 5.2
PLUGS = {"door"}


def tree(boxes):
    verts, faces = [], []
    for b in boxes:
        n = len(verts)
        verts += build_graybox.corners(b)
        faces += [[n + i for i in f] for f in build_graybox.FACES]
    return BVHTree.FromPolygons(verts, faces)


class Walker:
    def __init__(self, boxes):
        self.bvh = tree(boxes)
        self.floors = {}
        self.free = {}

    def levels(self, i, j):
        """Floor heights a person can stand on in this cell."""
        key = (i, j)
        if key not in self.floors:
            out, z = [], exterior.HEIGHT + 2
            x, y = i * CELL + 0.013, j * CELL + 0.017
            while z > -30:
                hit, normal, _, _ = self.bvh.ray_cast(Vector((x, y, z)), Vector((0, 0, -1)))
                if hit is None:
                    break
                if normal.z > math.cos(math.radians(44)) and self.fits(x, y, hit.z):
                    out.append(hit.z)
                z = hit.z - 0.02
            self.floors[key] = out
        return self.floors[key]

    def fits(self, x, y, z):
        """Capsule test with five spheres, lifted so ramps and steps pass."""
        for h in (STEP + RADIUS, 1.0, 1.25, HEIGHT - RADIUS):
            p = Vector((x, y, z + h))
            if self.bvh.find_nearest(p, RADIUS - 0.01)[0] is not None:
                return False
        for h in (0.5, HEIGHT - 0.05):      # inside a solid box: looking up hits a top face from below
            hit, n, _, _ = self.bvh.ray_cast(Vector((x, y, z + h)), Vector((0, 0, 1)))
            if hit is not None and n.z > 0.5:
                return False
        return True

    def snap(self, p):
        ci, cj = round(p[0] / CELL), round(p[1] / CELL)
        best = None
        for di in range(-4, 5):
            for dj in range(-4, 5):
                for z in self.levels(ci + di, cj + dj):
                    d = math.hypot(di, dj) * CELL + abs(z - p[2]) * 2
                    if abs(z - p[2]) < 1 and (best is None or d < best[0]):
                        best = (d, (ci + di, cj + dj, round(z, 3)))
        return best and best[1]

    def path(self, a, b):
        start, goal = self.snap(a), self.snap(b)
        if not start or not goal:
            return None
        dist, prev, heap = {start: 0}, {}, [(0, start)]
        while heap:
            _, node = heapq.heappop(heap)
            if node == goal:
                line = [node]
                while node in prev:
                    node = prev[node]
                    line.append(node)
                return dist[goal], [Vector((i * CELL, j * CELL, z)) for i, j, z in reversed(line)]
            i, j, z = node
            for di in (-1, 0, 1):
                for dj in (-1, 0, 1):
                    if not (di or dj):
                        continue
                    for nz in self.levels(i + di, j + dj):
                        if abs(nz - z) > STEP:
                            continue
                        new = (i + di, j + dj, round(nz, 3))
                        d = dist[node] + math.sqrt((di * di + dj * dj) * CELL ** 2 + (nz - z) ** 2)
                        if d < dist.get(new, 1e9):
                            dist[new], prev[new] = d, node
                            rest = math.dist((new[0] * CELL, new[1] * CELL, nz), (goal[0] * CELL, goal[1] * CELL, goal[2]))
                            heapq.heappush(heap, (d + rest, new))
        return None

    def clearance(self, p):
        """Free height above p and free width across the narrowest direction at chest height."""
        up = self.bvh.ray_cast(p + Vector((0, 0, 0.5)), Vector((0, 0, 1)))
        height = up[3] + 0.5 if up[0] else 99
        width = 99
        for k in range(18):
            d = Vector((math.cos(k * math.pi / 18), math.sin(k * math.pi / 18), 0))
            total = 0
            for s in (1, -1):
                hit = self.bvh.ray_cast(p + Vector((0, 0, 1.5)), d * s)
                total += hit[3] if hit[0] else 99
            width = min(width, total)
        return width, height

    def sees(self, a, b):
        a, b = Vector(a), Vector(b)
        hit = self.bvh.ray_cast(a, (b - a).normalized(), (b - a).length - 0.05)
        return hit[0] is None


def check_lift(boxes):
    """Continuous separating-axis test of the whole closed cabin against each fixed box."""
    axes = [Vector(axis) for axis in ((1, 0, 0), (0, 1, 0), (0, 0, 1))]
    half = Vector((3, 3, 2.7))
    for b in boxes:
        if b["zone"] in layout.CAR:
            continue
        v = build_graybox.corners(b)
        edges = [(v[i] - v[0]).normalized() for i in (1, 3, 4)]
        tests = axes + edges + [a.cross(e) for a in axes for e in edges]
        for start, end in zip(layout.LIFT_PATH, layout.LIFT_PATH[1:]):
            lo, hi = 0, 1
            for n in tests:
                if n.length < 1e-5:
                    continue
                n.normalize()
                radius = sum(abs(a) * h for a, h in zip(n, half)) - 0.001
                proj = [n.dot(p) for p in v]
                pos = n.dot(Vector(start) + Vector((0, 0, 2.3)))
                speed = n.dot(Vector(end) - Vector(start))
                low, high = min(proj) - radius - pos, max(proj) + radius - pos
                if abs(speed) < 1e-6:
                    if low > 0 or high < 0:
                        break
                else:
                    t0, t1 = sorted((low / speed, high / speed))
                    lo, hi = max(lo, t0), min(hi, t1)
                    if lo > hi:
                        break
            else:
                raise ValueError(f"Aufzug kollidiert ab {start} mit {b}")


def dock(boxes, top):
    opened = ("porter_sperre", "nest_ausstieg") if top else ("nest_sperre", "nest_einstieg")
    shift = Vector(layout.LIFT_PATH[-1]) - Vector(layout.LIFT_PATH[0])
    return Walker([dict(b, center=Vector(b["center"]) + shift) if top and b["zone"] in layout.CAR else b
                   for b in boxes if b["zone"] not in (*opened, "nest_letzte_eier", "bodenplatte_porter")])


def check_bay(markers):
    # Conservative horizontal envelopes in metres from the A1 and vehicle models.
    # After the quarter turn, the tree assembly's local Y spans east-west.
    truck, tree = [next(m for m in markers if m["name"] == name) for name in ("A1 Räumer", "A1 Hindernis")]
    x, y, _ = truck["pos"]
    tx, ty, _ = tree["pos"]
    assert truck["yaw"] == -180 and tree["yaw"] == -90 and y == ty
    assert x - 5 > tx + 1.86  # clearance to trunk before the blade touches it
    assert 100 <= ty - 12.47 and ty + 12.75 <= 126
    assert 100 <= y - 3.5 and y + 3.5 <= 126
    # The crown is offset to the south, outside the blade lane.
    assert ty - 4.67 < y - 3.5
    west_rail = exterior.DECK[0] - exterior.DECK_SIZE[0] / 2 + 0.4
    for shift in (0, 3.5):
        west, east = tx - shift - 5.02, tx - shift + 5.60
        assert max(-75, west_rail) < west and east < -49
        assert east < exterior.DECK[0] - 6
    assert -75 < tx - 3.5 and x + 5 < -49 < exterior.DECK[0] - 6
    return {"raeumer_x": x, "stamm_x": tx, "schub_west_m": 3.5, "abstand_strassenmitte_m": exterior.DECK[0] - x - 5}


def main():
    boxes, markers = layout.build()
    bay = check_bay(markers)
    check_lift(boxes)
    bottom, top = dock(boxes, False), dock(boxes, True)
    play = [b for b in boxes if b["kind"] not in PLUGS or b["zone"] in ("bodenplatte_porter", "wandbild", "porter_sperre")]
    nest = [b for b in boxes if b["kind"] not in PLUGS or b["zone"] in ("wandbild", "nest_sperre", "porter_sperre")]
    upper, lower = Walker(play), Walker(nest)
    report, ok = {"wege": [], "sicht": [], "tore": []}, True
    for title, walker, route in (*[(name,upper,route) for name,route in exterior.routes()], ("unten", upper, layout.ROUTE_LOW), ("oben", upper, layout.ROUTE_HIGH),
                                 ("nest", lower, layout.ROUTE_NEST),
                                 ("Einstieg", bottom, [layout.ROUTE_NEST[-1], ("Kabine", layout.LIFT_PATH[0])]),
                                 ("Ausstieg", top, [("Kabine", layout.LIFT_PATH[-1]), ("Halle", (-46, -10, 0))])):
        for (na, a), (nb, b) in zip(route, route[1:]):
            found = walker.path(a, b)
            entry = dict(weg=title, von=na, nach=nb, begehbar=bool(found))
            if found:
                length, line = found
                low = min((walker.clearance(p)[1], tuple(round(c, 1) for c in p)) for p in line[::4])
                if title == "Dach":
                    ok &= low[0] >= 4
                entry.update(meter=round(length, 1), sekunden=round(length / SPEED, 1),
                             kleinste_hoehe=round(low[0], 2), stelle_hoehe=low[1])
            ok &= bool(found)
            report["wege"].append(entry)
            print(entry)
    # Passage centres: width and height must be at least 4 m.
    u = lambda a, r, z=0: Vector((r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), z))
    spots = {"Halle 1 links": (-41, 50, 0), "Halle 1 rechts": (-35, 49, 0), "1 nach 2": (-29.5, 38, 0), "2 nach 3": (-9.5, 38, 0),
             "Gang": (0, 38, 0), "Gang Ende": (22, 38, 0), "Durchgang unten": u(60, 30), "Aufgang": u(75, 29, 3.65),
             "Galerie Ost": u(7, 19.6, 6), "Galerie Nord": u(97, 19.6, 6), "Treppe": u(205, 14.5, 3.7), "Hof zum Porter": (-26, 0, 0),
             "Letzte Tür": (-63.5, 0, 0), "Rückweg": (-57, 25.25, 0), "Schleuse oben": (-54, 0, -6),
             "Schleuse unten": (-66, 0, -6), "Schacht": (-79, -9, -9.33), "Wandbild": (-56, -18, -26)}
    spots.update({"Einstieg": (5.25, -18, -26), "Ausstieg": (-46, -17.25, 0)})
    spots.update({"Nordtor": (-38,88,0), "Osttor": (66,0,0), "Südtor": (0,-66,0),
                  "Dachausgang":u(315,22,6), "Dachrampe": (18.5,-15,18.5)})
    for name, p in spots.items():
        walker = {"Einstieg": bottom, "Ausstieg": top}.get(name, lower if p[2] < -1 else upper)
        w, h = walker.clearance(Vector(p))
        good = w >= 4 and h >= 4
        ok &= good
        report["tore"].append(dict(ort=name, breite=round(w, 2), hoehe=round(h, 2), ok=good))
        print(name, round(w, 2), round(h, 2), "OK" if good else "ZU ENG")
    eye = 1.7
    sights = {"Halle 1, Nordtor sieht Tür zu Raum 2": (upper, (-38, 61, eye), (-33.5, 38, 3)),
              "Hof, Eingang unten sieht Ausgang": (upper, tuple(u(60, 21, eye)), (-21.9, 0, 3)),
              "Hof, Eingang unten sieht Treppenfuß": (upper, tuple(u(60, 21, eye)), tuple(u(235, 14.5, 0.3))),
              "Hof, Galerie sieht Ausgang": (upper, tuple(u(75, 18, 6 + eye)), (-21.9, 0, 3)),
              "Porter, Eingang sieht letztes Tor": (upper, (-31, 0, eye), (-61.9, 0, 2)),
              "Höhle, Schwelle sieht Deckenmitte": (lower, (-41, -18, -26 + eye), (-22, -18, -6.3))}
    for a in (45, 135, 225, 315):
        sights[f"Höhle, Mitte sieht Eier {a}"] = (lower, (-22, -18, -26 + eye), (-22 + 15.4 * math.cos(math.radians(a)), -18 + 15.4 * math.sin(math.radians(a)), -25))
    sights.update({
        "Ankunft sieht helle Spitze": (upper, (-38,212,9.7), (-30,65.5,34)),
        "Nordumgang sieht Nordtor": (upper, (36,20.8,57.7), (-38,87,1.8)),
        "Ostumgang sieht Osttor": (upper, (51,12,58.1), (66,0,7.8)),
        "Südumgang sieht Südtor": (upper, (42,3.2,57.7), (0,-65,1.8)),
        "Dach sieht Sumpf": (upper, (0,-23.3,25.7), (11,-89,2))})
    for name, (walker, a, b) in sights.items():
        good = any(walker.sees(a, p) for p in (b if isinstance(b, list) else [b]))
        ok &= good
        report["sicht"].append(dict(linie=name, frei=good))
        print(name, "frei" if good else "VERDECKT")
    # Leaks: from inside, no ray may reach the void sideways or downwards.
    golden, leaks = math.pi * (3 - math.sqrt(5)), []
    inside = [(-41, 40, 0), (-29.5, 38, 0), (-13, 34, 0), (0, 38, 0), (25, 38, 0), (-4, 42.5, 0), (4, 42.5, 0), (16, 42.5, 0),
              (-5, 33.5, 0), tuple(u(60, 30)), tuple(u(75, 29, 3.65)), (0, -14, 0), (14, 4, 0), (-15, 8, 0), (18, -8, 6), (-19, 3, 6),
              tuple(u(285, 24, 6)), (-26, 0, 0), (-38, 10, 0), (-54, -10, 0), (-63.5, 0, 0), (-72, 8, 0), (-57, 25.25, 0),
              (-50, 0, -5), (-60, 0, -6), (-69, 0, -6), (-79, -9, -9.33), (-70, -18, -12.67), (-61, -9, -16), (-70, 0, -19.33),
              (-79, -9, -22.67), (-69, -18, -26), (-50, -18, -26), (-22, -10, -26), (-38, -18, -26), (1, -18, -26)]
    closed = Walker(boxes)
    for p in inside:
        for k in range(3000):
            z = 1 - 1.72 * (k + 0.5) / 3000        # from straight up to 46 degrees down
            r = math.sqrt(1 - z * z)
            d = Vector((r * math.cos(k * golden), r * math.sin(k * golden), z))
            o = Vector(p) + Vector((0, 0, 1.4))
            if closed.bvh.ray_cast(o, d)[0] is None:
                # Allowed: the open sky above the courtyard, the hole in the hall roof, the north gate.
                at = lambda h: o + d * ((h - o.z) / d.z) if d.z > 1e-6 and h > o.z else Vector((999, 999, 0))
                sky, roof = at(16), at(18)
                gate = o + d * ((63 - o.y) / d.y) if d.y > 1e-6 else Vector((999, 0, 0))
                if not (math.hypot(sky.x, sky.y) < 23 or -43 < roof.x < -33 and 42 < roof.y < 50
                        or abs(gate.x + 38) < 3 and 0 < gate.z < 8):
                    leaks.append([round(c, 1) for c in p] + [round(c, 2) for c in d])
    report["loecher"] = leaks[:50]
    ok &= not leaks
    print("Löcher:", len(leaks), leaks[:12])
    report["a1"] = bay
    report["alles_ok"] = ok
    common.write_json(os.path.join(common.NOTES, "pruefung-graybox.json"), report)
    if not ok:
        raise ValueError("Raumprüfung fehlgeschlagen")
    print("ALLES OK")


if __name__ == "__main__":
    main()
