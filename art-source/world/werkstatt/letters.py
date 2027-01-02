"""Small single-stroke alphabet for the slips of the watch, built on a 5 by 7 grid."""

import cv2 as cv
import numpy as np

# Alternating horizontal and vertical coordinates. A space lifts the nib.
STROKES = {
    "A": "0611223146 1333",
    "B": "060030414223033344453606",
    "C": "41110105063645",
    "D": "06002041452506",
    "E": "40000646 0333",
    "F": "060040 0333",
    "G": "411101050636454323",
    "H": "0006 4046 0343",
    "I": "0040 2026 0646",
    "J": "4045160504",
    "K": "0006 400346",
    "L": "000646",
    "M": "0600234046",
    "N": "06004640",
    "O": "103041453616050110",
    "P": "06003041423303",
    "Q": "103041453616050110 2446",
    "R": "06003041423303 2346",
    "S": "40100102133344453606",
    "T": "0040 2026",
    "U": "000516364540",
    "V": "002640",
    "W": "0016233640",
    "X": "0046 4006",
    "Y": "002340 2326",
    "Z": "00400646",
}
REQUESTS = [
    ("RETURN", "TO US", "ALIVE"),
    ("HOLD", "FAST", "NORTH"),
    ("MEND", "MY KIT", "WATCH", "THREE"),
    ("FOR", "RELIEF", "SEND", "NINE"),
    ("LAST", "WATCH", "AT DAWN"),
    ("OIL", "PLEASE", "FOR BAY", "FOUR"),
    ("YEAR", "ELEVEN", "STILL", "HERE"),
    ("NORTH", "GATE", "LOCK", "FAILS"),
    ("KEEP", "THEM", "SAFE"),
    ("SOUTH", "POST", "NO COMMS"),
    ("ONE", "MORE", "NIGHT"),
    ("BRING", "WATER", "TO US"),
]


def ink(n):
    pen = np.random.default_rng(907)
    page = np.zeros((n, n), "uint8")
    for num, words in enumerate(REQUESTS):
        # Three hands: squared print, thin forward slant, rounded print.
        hand = (num + num // 4) % 3
        slant = (0.03, 0.32, -0.10)[hand]
        for j, word in enumerate(words):
            pitch = min((0.015, 0.012, 0.014)[hand], 0.076 / len(word))
            height = (0.013, 0.018, 0.014)[hand]
            if j >= 2:
                pitch *= 0.81
                height *= 0.78
            for i, glyph in enumerate(word):
                if glyph == " ":
                    continue
                shift = i + 0.5 - len(word) / 2
                center = (num % 4 + 0.5) / 4 + pitch * shift
                top = num // 4 / 3 + 0.067 + 0.024 * j + (0.008 if j >= 2 else 0)
                top += pen.normal(0, 0.0007) + shift * (0.00014, -0.00095, 0.00068)[hand]
                for line in STROKES[glyph].split():
                    xy = []
                    for x, y in zip(line[::2], line[1::2]):
                        u = center + (int(x) - 2 + slant * (3 - int(y))) * pitch * 0.155
                        v = top + int(y) * height / 6
                        xy.append(n * np.array([u, v]) + pen.normal(0, (0.25, 0.5, 0.6)[hand], 2))
                    points = np.array(xy)
                    if hand == 2:
                        left = 0.7 * points[:-1] + 0.3 * points[1:]
                        right = 0.3 * points[:-1] + 0.7 * points[1:]
                        points = np.vstack(
                            (points[0], np.stack((left, right), axis=1).reshape(-1, 2), points[-1])
                        )
                    cv.polylines(
                        page,
                        [np.rint(points).astype("int32")],
                        False,
                        (235, 206, 220)[hand],
                        (4, 2, 3)[hand] if j < 2 else 2,
                        cv.LINE_AA,
                    )
    return page.astype("float32") / 255
