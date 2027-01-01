"""Twelve airframes assembled from the same sockets as the index."""

from math import pi

from modules import B, C, P, S, bar, box, polar, sides


def fans(put, kind, coords, r, base):
    centres = []
    for i, (x, y, z) in enumerate(coords):
        assert all((u - x) ** 2 + (v - y) ** 2 > (2 * r) ** 2 for u, v in centres)
        centres.append((x, y))
        size = r / 11
        put(f"R{kind:02}", (x, y, z), size, phase=i * 0.62, spin=1 if i % 2 else -1)
        anchor = base(x, y)
        bar(S, anchor, (x, y, z - 2.1 * size), 0.32 * r, 0.18 * r)
        bar(
            B,
            anchor,
            tuple(a * 0.66 + b * 0.34 for a, b in zip(anchor, (x, y, z - 2.1 * size))),
            0.37 * r,
            0.25 * r,
        )


def pairs(rows):
    return [(x, y * s, z) for x, y, z in rows for s in sides]


def mote(put):
    put("K01")
    put("F01", (10.3, 0, -0.8), 0.9)
    put("A01", (-3, 0, 6.6), 0.95)
    put("B01", (0, 0, -6), 0.85)
    put("G01", (4, 0, -6), 0.82)
    fans(
        put,
        1,
        pairs([(-8, 14.4, 1), (8, 14.4, 1)]),
        7.65,
        lambda x, y: (x * 0.78, 0, 0),
    )


def telltale(put):
    put("K02")
    put("F02", (10, 0, -0.5), 0.84)
    put("G02", (7, 0, -3.3), 1.2)
    put("A02", (-2, 0, 5), 0.9)
    put("B02", (-2, 0, -2.8), 0.93)
    fans(
        put,
        2,
        [(5, 17, 1), (5, -17, 1), (-23, 0, 2)],
        10.6,
        lambda x, y: (min(3, x * 0.39), 0, -1),
    )


def gleaner(put):
    put("K03")
    put("F03", (10, 0, 1), 1.14)
    put("A03", (-5, 0, 4.4), 0.84)
    put("G03", (9, 0, -4), 1.17)
    put("L01", (-3, 0, -9), 1)
    put("B09", (-3, 0, -4), 1.11)
    fans(put, 3, pairs([(-8, 17, 2), (8, 17, 2)]), 7.75, lambda x, y: (x * 0.9, 0, 0))


def sextant(put):
    put("K04")
    put("F04", (9, 0, 0), 0.73)
    put("A04", (0, 0, 3.8), 1.31)
    put("B04", (0, 0, -2.4), 1)
    put("G04", (0, 0, -3.7), 0.68)
    fans(
        put,
        4,
        [tuple(polar(18.9, (i + 0.5) * pi / 3, 1)) for i in range(6)],
        8.3,
        lambda x, y: (x * 0.4, y * 0.4, -0.8),
    )


def longhand(put):
    put("K05")
    put("F05", (17, 0, 0.4), 1.08)
    put("A05", (-12, 0, 2), 1.17)
    put("G10", (11, 0, -1.7), 0.82)
    put("B08", (11, 0, -1), 0.85)
    put("B08", (-11, 0, -1), 0.85)
    fans(put, 5, pairs([(-16, 12, 1.4), (16, 12, 1.4)]), 7.96, lambda x, y: (x, 0, 0))


def watchbill(put):
    put("K06", size=1.36)
    put("F06", (17.6, 0, -1.5), 1.16)
    put("A06", (-8, 0, 6), 1.1)
    put("W01", (11, 0, -8), 1.58)
    box(S, (8, 0, -5.7), (12, 9, 5), 1)
    put("B06", (-6, 0, -5), 1.25)
    fans(
        put,
        6,
        pairs([(-18, 24, 3), (-6, 20, 2), (6, 16, 1), (18, 13, 0)]),
        6,
        lambda x, y: (x * 0.84, 0, -1),
    )


def broadside(put):
    put("K07", size=1.22)
    put("F07", (12.4, 0, 2), 1.4)
    put("A07", (-6, 0, 8.48), 1.15)
    put("W02", (9, 0, -8), 1.65)
    put("B07", (-1, 0, -4), 1.65)
    for s in sides:
        box(S, (0, s * 21, -1), (20, 21, 3.5))
        box(C, (0, s * 14, 2), (22, 4, 8))
        box(P, (4, s * 14, 2), (3, 4.2, 8.2))
    fans(
        put,
        9,
        pairs([(-8, 23, 4), (8, 23, 4), (-8, 39, 4), (8, 39, 4)]),
        7.9,
        lambda x, y: (x, y * 0.68, -0.3),
    )


def loom(put):
    put("K08", size=1.48)
    put("F08", (17, 0, 0), 1.08)
    put("A08", (-18, 0, 2), 0.92)
    put("G08", (0, 0, -3), 1.63)
    for x in (-11, 11):
        put("B08", (x, 0, -3), 1.23)
    fans(
        put,
        8,
        pairs([(x, 17, 1.6) for x in (-22.5, -13.5, -4.5, 4.5, 13.5, 22.5)]),
        4.4,
        lambda x, y: (x * 0.88, y * 0.52, 0),
    )


def towline(put):
    put("K09", size=1.26)
    put("F09", (15.6, 0, 0.4), 1.21)
    put("A09", (-6, 0, 5.4), 1)
    put("G07", (0, 0, -4), 0.84)
    put("B09", (0, 0, -3), 2.14)
    put("L09", (0, 0, -23), 1.55)
    for x in sides:
        for s in sides:
            bar(B, (x * 10, s * 7, -3), (x * 8, s * 7, -15.6), 0.74)
    fans(
        put,
        2,
        pairs([(-15.5, 19, 3), (0, 19, 3), (15.5, 19, 3)]),
        7.6,
        lambda x, y: (x * 0.86, 0, 1.4),
    )


def skim(put):
    put("K10", size=1.27)
    put("F10", (20, 0, -1), 0.76)
    put("A10", (-5, 0, 3), 0.87)
    put("T10", (1, 0, 0), 1.42)
    put("H01", (-18, 0, 0.14), 0.92)
    for s in sides:
        put("R10", (-8, 11 * s, 5.02), 0.33, tilt=-pi / 2)
        bar(S, (-8, 11 * s, 2.15), (-3, 11 * s, 1.15), 3.2, 1.45)
    put("B10", (2, 0, -3), 0.75)


def crossfeed(put):
    put("K05", size=1.2)
    put("F07", (20, 0, 0), 0.98)
    put("A03", (-4, 0, 2.4), 0.98)
    put("W05", (8, 0, -6), 1.04)
    for s in sides:
        box(C, (3, s * 4, -3), (14, 4, 6))
    put("B03", (-8, 0, -2), 0.98)
    fans(
        put,
        7,
        pairs([(-18, 15, 3), (0, 21, 3), (18, 15, 3)]),
        8.8,
        lambda x, y: (x * 0.9, 0, 0),
    )


def ferry(put):
    put("K04", size=0.88)
    put("F03", (8, 0, 0), 0.88)
    put("T08", (0, 0, 0), 1.78)
    put("H02", (-8, 0, 0), 1.1)
    put("A07", (0, 0, 3.5), 0.81)
    put("B05", (0, 0, -2.8), 1)
    for s in sides:
        put("R10", (-13, s * 17, 7.05), 0.49, tilt=-pi / 2)
    for y in (-10, 0, 10):
        put("G10", (-3, y, -0.4 if y else -3), 0.7)


fleet = {
    "Mote": (24, 0, 34, 27, mote),
    "Telltale": (76, 1, 37, 44, telltale),
    "Gleaner": (108, 3, 33, 21, gleaner),
    "Sextant": (134, 4, 16, 30, sextant),
    "Longhand": (240, 3, 65, 38, longhand),
    "Watchbill": (176, 2, 60, 21, watchbill),
    "Broadside": (430, 2, 30, 31, broadside),
    "Loom": (308, 4, 57, 38, loom),
    "Towline": (360, 1, 44, 22, towline),
    "Skim": (320, 0, 29, 39, skim),
    "Crossfeed": (290, 3, 53, 24, crossfeed),
    "Night Ferry": (540, 4, 18, 37, ferry),
}

# Compare actual swaps without a camera or paint change.
swaps = {
    "Mote-Slot": ("Mote", {"F01": "F03", "A01": "A06"}),
    "Mote-Cage": ("Mote", {"F01": "F09", "A01": "A03", "B01": "B04"}),
    "Watchbill-Line": (
        "Watchbill",
        {"F06": "F07", "A06": "A07", "R06": "R01", "W01": "W05"},
    ),
    "Watchbill-Pair": ("Watchbill", {"W01": "W05", "A06": "A07"}),
}
