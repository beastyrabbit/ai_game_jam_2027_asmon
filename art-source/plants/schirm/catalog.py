"""Follow the centre lines and crown sockets of each reference tree in plants.json."""

from math import radians
from mathutils import Euler

catalogue = json.loads((out / "plants.json").read_text())
record = catalogue["SM_" + family]
stems = [
    p
    for p in record["parts"]
    if p["mesh"][5:] in ("Glatt", "Wulst", "Rohr", "Knolle", "Bogen")
]
sizes = {
    "Windtreppe": 0.74,
    "Schleierbaum": 1.36,
    "Stelzknolle": 0.69,
    "Segelbaum": 0.69,
    "Zwillingskrone": 1.26,
    "Stufenstamm": 0.84,
}


def crown_stems(family, grow):
    if family == "Netzbogen":
        for i, row in enumerate(stems):
            x, y, z = row["scale"]
            curve = []
            for t in grid(24):
                a = t * pi
                h = sin(a)
                curve.append(
                    (
                        0.52 * x * cos(a),
                        0.036 * y * sin(2 * a),
                        1.02 + (z - 1.17) * h,
                        0.66 - 0.31 * h + 0.12 * cos(a) ** 18,
                    )
                )
            grow(curve, 1.3 + i, 1, True)
        for side in (-1, 1):
            grow(
                [
                    (side * 4.86, 0, 1.13, 0.31),
                    (side * 4.91, 0, 1.72, 0.71),
                    (side * 4.89, 0, 2.4, 0.61),
                    (side * 4.87, 0, 3.55, 0.29),
                ],
                side,
                1,
                True,
            )
        return
    scale = sizes[family]
    grow(
        [
            (0, 0, 1.17 * scale, 0.23 * scale),
            (0, 0, 1.98 * scale, 0.72 * scale),
            (0, 0, 2.5 * scale, 0.59 * scale),
            (0, 0, 2.99 * scale, 0.32 * scale),
        ],
        1,
        1,
        True,
    )
    for i, row in enumerate(stems):
        x, y, z = row["cm"]
        p = V((x, -y, z)) * 0.01
        rot = Euler(
            tuple(map(radians, (row["roll"], -row["pitch"], -row["yaw"])))
        ).to_matrix()
        w, _, h = row["scale"]
        key = row["mesh"][5:]
        curve = []
        for t in grid(8):
            pos = p + rot @ V(
                (0.032 * w * sin(t * pi), 0.014 * w * sin(t * tau), h * t)
            )
            r = w * (0.187 - 0.047 * t)
            if key == "Knolle":
                pos.z -= h * 0.11
                r = w * (0.17 + 0.32 * sin(pi * t**0.71) ** 0.64)
            if key == "Rohr":
                pos.z += max(0, 1.58 - 3 * t)
                r = w * (0.116 + 0.036 * cos(t * 5))
            curve.append((*pos, r))
        if key in ("Glatt", "Wulst"):
            # Roll the exposed lips into the following limb and taper the crown socket.
            a, b = V(curve[0]), V(curve[-1])
            curve.insert(0, (*(a.xyz - rot @ Z * a.w * 0.49), a.w * 0.52))
            curve.extend(
                [
                    (*(b.xyz + rot @ Z * (b.w * 0.43)), b.w * 0.71),
                    (*(b.xyz + rot @ Z * (b.w * 0.81)), b.w * 0.16),
                ]
            )
        grow(curve, 0.7 + i, 1, True)


def feet(family, fan):
    if family == "Netzbogen":
        for sign in (-1, 1):
            fan(V((sign * 4.9, 0, 0)), 0.82, sign * 0.56, 5)
    else:
        fan(V(), sizes[family], 0.7 * record["number"], 5)
