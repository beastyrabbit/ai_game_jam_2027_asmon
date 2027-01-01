"""Provisional outdoor measurements read from kern.svg (4 px/m, origin 472,1100)."""

from math import sqrt
from graybox_layout import (
    box,
    span,
    slope,
    radial,
    marker,
    wall_line,
    FLOOR,
    WALL,
    CEIL,
    RAIL,
    RAMP,
    COVER,
    DOOR,
    MACHINE,
)

DECK = (-38, 210, 8)
DECK_SIZE = (72, 40)
ROAD_WIDTH = 8
WEST, EAST, SOUTH, NORTH = -90, 66, -66, 88
CLOCK = (42, 12)
HEIGHT, WALK = 68, 56
ROOF = (0, -21, 24)
ROOF_EXIT = 315


def arrival():
    x, y, z = DECK
    w, d = DECK_SIZE[0] / 2, DECK_SIZE[1] / 2
    deck = "aussen_deck"
    span(deck, FLOOR, x - w, x + w, y - d, y + d, z - 1, z)
    for s in (-1, 1):
        for t in (-1, 1):
            cx, cy = x + s * (w - 6), y + t * 11
            box(deck, CEIL, (cx, cy, z + 5.25), (8, 12, 0.5))
            for dy in (-5.7, 5.7):
                for dx in (-3.7, 3.7):
                    box(deck, WALL, (cx + dx, cy + dy, z + 2.5), (0.6, 0.6, 5))
        box(deck, WALL, (x + s * (w + 8) / 2, y - d, z + 1.5), (w - 8, 1, 3))
        box(deck, RAIL, (x + s * (w - 0.2), y, z + 0.6), (0.4, 2 * d, 1.2))
        box(deck, COVER, (x + s * 18, y - 14, z + 8), (1, 1, 16))
        box(deck, MACHINE, (x + s * 18, y - 14, z + 16), (4, 1, 1))
        box(deck, COVER, (x + s * 10, y + 3, z + 1.25), (4, 3, 2.5))
    box(deck, RAIL, (x, y + d - 0.2, z + 0.6), (2 * w, 0.4, 1.2))
    box("aussen_kapsel", COVER, (x, y + 10, z + 5), (9, 9, 10))
    marker("player", "Soft Landing", x, y + 2, z, yaw=-90)
    marker("light", "Kapselluke", x, y + 5, z + 2)
    road = "aussen_zufahrt"
    start = y - d

    # Keep the entire eight-metre lane free. A1 and the spring are off the road.
    def at(px, py):
        return px, py, z * (py - NORTH) / (start - NORTH)

    strip = w - ROAD_WIDTH / 2
    offset = (w + ROAD_WIDTH / 2) / 2
    for dx, width, kind in ((0, ROAD_WIDTH, RAMP), (-offset, strip, FLOOR), (offset, strip, FLOOR)):
        slope(road, kind, at(x + dx, NORTH), at(x + dx, start), width)
    for s in (-1, 1):
        slope(road, RAIL, at(x + s * (w - 0.2), NORTH), at(x + s * (w - 0.2), start), 0.4, 1.2, 1.2)
    for s in (-1, 1):
        for py in (NORTH + 1, start - 1):
            marker("lane", "Zufahrt", *at(x + s * ROAD_WIDTH / 2, py))
    marker("quest", "A1 Räumer", *at(-55, 113), yaw=-180)
    marker("quest", "A1 Hindernis", *at(-64, 113), yaw=-90)
    marker("quest", "Uhrfeder", *at(x + 17, 113))
    for pos in (-1, 1):
        box("aussen_spitzen", WALL, (x + pos * 8, 64, 18), (2, 3, 36))


def perimeter():
    # Keep the existing floor opening in the Porter hall. Enclose the lift approach.
    zone = "aussen_hof"
    for x0, x1, y0, y1 in (
        (66, 81, -10, -9.6),
        (66, 81, 9.6, 10),
        (80.6, 81, -10, 10),
        (-12, -11.6, -82, -66),
        (11.6, 12, -82, -66),
        (-12, 12, -82, -81.6),
    ):
        span(zone, RAIL, x0, x1, y0, y1, 0, 1.2)
    span(zone, FLOOR, WEST, -63, SOUTH, NORTH, -0.4, -0.025)
    span(zone, FLOOR, -29, EAST, SOUTH, NORTH, -0.4, -0.025)
    span(zone, FLOOR, -63, -29, 17, NORTH, -0.4, -0.025)
    span(zone, FLOOR, -63, -29, SOUTH, -39, -0.4, -0.025)
    for a, b in ((-63, -50), (-42, -29)):
        span(zone, FLOOR, a, b, -39, -17, -0.4, -0.025)
    for x in (-50, -42):
        span(zone, WALL, x - 0.25, x + 0.25, -39, -17, -0.2, 6)
    span(zone, WALL, -50, -42, -39, -38.5, 0, 6)
    span(zone, CEIL, -50, -42, -39, -17, 6, 6.4)
    for x0, x1 in ((-50, -48.5), (-43.5, -42)):
        span(zone, WALL, x0, x1, -17, -16.8, 0, 6)
    span(zone, WALL, -48.5, -43.5, -17, -16.8, 4.6, 6)
    wall = "aussen_mauer"
    for axis, at, direction, lo, hi, centre, width, name in (
        ("y", NORTH, 1, WEST, EAST, -38, 12, "nord"),
        ("x", EAST, 1, SOUTH, NORTH, 0, 9, "ost"),
        ("y", SOUTH, -1, WEST, EAST, 0, 10, "sued"),
    ):
        wall_line(wall, axis, at, direction, lo, hi, 0, 8, [(centre, width, 0, 5)])
        if axis == "x":
            span("tor_" + name, DOOR, at, at + 0.5, -width / 2, width / 2, 0, 5)
            span(zone, FLOOR, at, at + 15, -10, 10, -0.5, -0.025)
        else:
            box("tor_" + name, DOOR, (centre, at + direction * 0.3, 2.5), (width, 0.5, 5))
            if direction < 0:
                span(zone, FLOOR, -12, 12, at - 16, at, -0.5, -0.025)
    wall_line(wall, "x", WEST, -1, SOUTH, NORTH, 0, 8)
    # First visit must lead through the entrance hall. Release both flanks after H2.
    for x in (-58, -18):
        span("sperre_vorplatz", DOOR, x - 0.3, x + 0.3, 63, NORTH, 0, 5)
    for x0, x1 in ((-58, -44), (-32, -18)):
        span("sperre_vorplatz", DOOR, x0, x1, 62.5, 63.5, 0, 5)
    marker("quest", "A2 Schweißarbeiten", EAST - 1, 46, 0)
    box(zone, COVER, (61, 7, 0.6), (6, 6, 1.2))
    marker("quest", "Ostgeschütz", 61, 7, 1.2)
    for name, x, y in (("Nord", -46, NORTH - 1), ("Süd", -7, SOUTH + 1), ("Schrein", 14, -14)):
        marker("speaker", name, x, y, 2)
    marker("quest", "Calder", -13, -57, 0)
    box(zone, COVER, (-13, -60, 1), (12, 3, 2))


def tower():
    x, y = CLOCK
    zone = "aussen_uhrturm"
    box(zone, WALL, (x, y, HEIGHT / 2), (10, 10, HEIGHT))
    for a in range(0, 360, 90):
        radial(zone, MACHINE, CLOCK, a, 5, 5.35, -3.5, 3.5, WALK + 2, WALK + 9)
        radial(zone, FLOOR, CLOCK, a, 5, 9.5, -9.5, 9.5, WALK - 0.4, WALK)
        if a == 0:
            # Leave a low sill in the eastern lookout for the steep line down to the gate.
            for lo, hi in ((-9.5, -2), (2, 9.5)):
                radial(zone, RAIL, CLOCK, a, 9.3, 9.5, lo, hi, WALK, WALK + 1)
            radial(zone, RAIL, CLOCK, a, 9.4, 9.5, -2, 2, WALK, WALK + 0.4)
            radial(zone, RAIL, CLOCK, a, 9.4, 9.5, -2, 2, WALK + 1.23, WALK + 1.4)
            radial(zone, FLOOR, CLOCK, a, 7, 9.4, -2, 2, WALK, WALK + 0.4)
        elif a != 180:
            radial(zone, RAIL, CLOCK, a, 9.3, 9.5, -9.5, 9.5, WALK, WALK + 1)
    for a, b in ((-9.5, -1.2), (1.2, 9.5)):
        radial(zone, RAIL, CLOCK, 180, 9.3, 9.5, a, b, WALK, WALK + 1)
    box(zone, MACHINE, (x - 9.65, y, WALK / 2), (0.25, 1.5, WALK))
    marker("ladder", "Uhrturm unten", x - 10.4, y, 0)
    marker("ladder", "Uhrturm oben", x - 8.5, y, WALK)
    marker("quest", "Uhr reparieren", x - 6, y, WALK)


def roof():
    zone = "aussen_dach"
    # Missing shell segments over the approach and the observatory.
    for a in range(0, 360, 15):
        if a in (60, 105, 240, 270, 285, 300, 315):
            continue

        def at(r, z):
            from math import radians, cos, sin

            return r * cos(radians(a)), r * sin(radians(a)), z

        slope("aussen_kuppel", CEIL, at(22, 16), at(12, 20), 5.95, 0.5, 0.5)
    radial("sperre_dach", DOOR, (0, 0), ROOF_EXIT, 22, 22.4, -2.5, 2.5, 6, 10.6)
    radial(zone, FLOOR, (0, 0), ROOF_EXIT, 21.8, 24, -2.5, 2.5, 5.5, 6)

    # Ramp one climbs southeast, ramp two turns west, clear of the shrine at 285 degrees.
    def diagonal(r, z, t=0):
        return ((r + t) / sqrt(2), (t - r) / sqrt(2), z)

    slope(zone, RAMP, diagonal(24, 6), diagonal(34, 13), 5)
    radial(zone, FLOOR, (0, 0), ROOF_EXIT, 34, 41, -2.5, 2.5, 12.5, 13)
    x, y, z = ROOF
    span(zone, FLOOR, 26.5, 39, -31, -24, 12.5, 13)
    ry = y + 6
    span(zone, FLOOR, 34, 39, -24, ry + 2.5, 12.5, 13)
    slope(zone, RAMP, (34, ry, 13), (x + 3, ry, z), 5)
    for x0, x1, y0, y1 in ((26.5, 39, -31, -30.8), (38.8, 39, -31, ry + 2.5), (34, 39, ry + 2.3, ry + 2.5)):
        span(zone, RAIL, x0, x1, y0, y1, 13, 14)
    for s in (-1, 1):
        slope(zone, RAIL, diagonal(24, 6, s * 2.4), diagonal(34, 13, s * 2.4), 0.2, 1, 1)
        slope(zone, RAIL, (34, ry + s * 2.4, 13), (x + 3, ry + s * 2.4, z), 0.2, 1, 1)
        box(zone, RAIL, (x + s * 4.5, y + 2.9, z + 0.5), (3, 0.2, 1))
        box(zone, RAIL, (x + s * 5.9, y, z + 0.5), (0.2, 6, 1))
    span(zone, FLOOR, x - 3, x + 3, y + 3, ry + 2.5, z - 0.5, z)
    box(zone, RAIL, (x - 2.9, ry, z + 0.5), (0.2, 5, 1))
    box(zone, RAIL, (x, ry + 2.4, z + 0.5), (6, 0.2, 1))
    box(zone, RAIL, (x, y - 2.9, z + 0.5), (12, 0.2, 1))
    span(zone, FLOOR, x - 6, x + 6, y - 3, y + 3, z - 0.5, z)
    marker("quest", "H9 Dach", x, y, z)


def build():
    arrival()
    perimeter()
    tower()
    roof()


def routes():
    x, y, z = DECK
    tx, ty = CLOCK
    return [
        ("Ankunft", [("Soft Landing", (x, y + 2, z)), ("Nordtor", (x, NORTH, 0)), ("Halle", (-38, 61, 0))]),
        ("A1", [("Straße", (x, 113, 2)), ("Räumer", (-55, 113, 2)), ("Feder", (x + 17, 113, 2))]),
        (
            "Außenweg",
            [("Nordtor", (-38, NORTH - 1, 0)), ("Ostflanke", (32, 35, 0)), ("Südmauer", (0, SOUTH + 2, 0))],
        ),
        (
            "Osthof",
            [
                ("Osttor innen", (19, 0, 0)),
                ("Leiter", (tx - 10.4, ty, 0)),
                ("Geschütz", (58, 2, 0)),
                ("Osttor", (EAST + 3, 0, 0)),
            ],
        ),
        ("Südhof", [("Südtor innen", (0, -20, 0)), ("Südmauer", (0, SOUTH - 4, 0))]),
        ("Uhr", [("Leiter", (tx - 8.5, ty, WALK)), ("Zifferblatt", (tx + 7, ty, WALK))]),
        ("Dach", [("Galerie", (13.8, -13.8, 6)), ("Kehre", (36, -26, 13)), ("Podest", ROOF)]),
    ]
