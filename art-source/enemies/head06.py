"""One continuous set of head sections. Every raised appendage replaces its socket.
All lengths in cm. High and low use identical chart boundaries."""

from pathlib import Path
import numpy as np
import sys, json, hashlib, cv2
from relief05 import sat, unit, smooth, tone, remap, band, height
from functools import lru_cache

pi = np.pi
sin, cos = np.sin, np.cos


def bump(x):
    return np.exp(-x * x)


def vec(*a):
    return np.stack(np.broadcast_arrays(*a), -1).astype("f")


def mix(a, b, t):
    return a + (b - a) * t


def curve(x, y):
    # Local Hermite slopes, clipped at extrema.
    y = np.array(y, "f")
    delta = np.diff(y)
    slope = np.r_[
        delta[0],
        np.where(delta[:-1] * delta[1:] <= 0, 0, (delta[1:] + delta[:-1]) * 0.5),
        delta[-1],
    ]
    k = np.clip(x, 0, 1) * (len(y) - 1)
    i = np.minimum(k.astype("i"), len(y) - 2)
    t = k - i
    return mix(y[i], y[i + 1], smooth(t)) + t * (1 - t) * (
        (1 - t) * slope[i] - t * slope[i + 1]
    )


@lru_cache(None)
def source(key):
    a = height(scans, key)
    if key == "rock_07":
        a = a[117:677, 126:377].T.copy()
    if key == "lambis_shell":
        a = a[103:272, 173:563]
    return a


@lru_cache(None)
def freq(key, s, l):
    return band(source(key), s, l)


def sample(key, s, l, x, y):
    return remap(freq(key, s, l), x, y)


def grain(x, y, k):
    return sample(
        "coral_ground_02", 0.35, 7, 130 + 24 * x + 27 * k, 456 + 33 * y + 103 * k
    )


def hide(x, y, k):
    soft = sample("brown_leather", 3, 46, 16 * x + 91 * k, 33 * y + 155)
    cell = sample("Leather037", 0.3, 11, 21 * x + 80 * k, 25 * y + 90 * k)
    small = sample("brown_leather", 0.4, 8, 33 * x + 83 * k, 29 * y + 142)
    return soft, cell, small


def armour(x, y, u, v, k, side):
    # Deposition follows the crown and turns at the free edge.
    g = grain(x, y, k)
    rock = sample("rock_boulder_cracked", 1.5, 35, 135 + x * 23, 192 + y * 34 + k * 238)
    shell = sample("lambis_shell", 2, 19, 10 + u * 370, 12 + v * 132)
    surf = sample("rock_07", 1, 21, 26 + u * 511, 20 + v * 188)
    scuff = sample("coral_ground_02", 6, 49, x * 18 + 165, k * 196 + 12 * y)
    layer = sample("bark_platanus", 1, 9, 121 + x * 23, 154 + 45 * y)
    d = (
        x
        + 3.12 * (v - 0.15) ** 2
        + 0.29 * shell
        + 0.17 * surf
        + 0.11 * rock
        + 0.36 * sin(0.49 * x + v * 2)
        + side * 0.21 * sin(0.82 * x)
    )
    if k == 1:
        d = x + 2.7 * (1 - v) ** 2 + 0.15 * shell + 0.09 * rock
    raised = 0 * u
    loss = 0 * u
    wear = 0 * u
    deposit = 0 * u
    for i, (c, w, h) in enumerate(
        [
            (6, 2, 0.22),
            (11, 1.4, 0.46),
            (16, 2.7, 0.87),
            (18, 0.6, 0.16),
            (23.6, 1.47, 0.54),
            (30, 2.6, 0.41),
            (34.5, 1.9, 0.51),
            (41.1, 2.2, 0.69),
            (47, 1.6, 0.39),
            (50, 1.1, 0.19),
            (56.4, 2.3, 0.54),
            (63, 1.7, 0.31),
            (69, 1.5, 0.18),
        ]
    ):
        z = d - c - (k - 2) * 0.79 + side * 0.36 * cos(c) + 0.21 * sin(c + v * 5)
        strength = smooth(
            0.6 + 0.82 * sin(v * 4 + i * 2.9) + 0.32 * scuff + 0.09 * rock
        )
        if i in (2, 7):
            strength = 0.68 + 0.32 * strength
        lip = bump(z / np.where(z < 0, w, 0.14 * w))
        raised += h * lip * strength
        wear += strength * lip
        deposit += strength * (bump((z + 1) / 2.3) - 0.44 * bump((z - 0.8) / 0.77))
        for j, off in enumerate([0.31, 0.53, 0.88]):
            line = z - off * (0.91 + 0.32 * v + 0.11 * sin(c + v * 6)) + 0.032 * g
            raised += strength * (0.092 - 0.022 * j) * bump(line / (0.096 - 0.014 * j))
        if i in (1, 4, 7, 8, 10):
            width = [0.59, 0.53, 1.53 if side < 0 else 0.91, 0.52, 0.89][
                [1, 4, 7, 8, 10].index(i)
            ]
            tip = [0.76, 0.59, 0.22, 0.71, 0.45][[1, 4, 7, 8, 10].index(i)]
            front = z + 0.042 * g + 0.035 * layer
            if k == 2:
                front -= 0.21 * shell + 0.12 * surf + 0.067 * rock
                front += 1.24 * (v - 0.64) * side + 0.21 * sin(v * 15 + c)
                width = max(width, 0.68)
                width *= 0.36 + 0.98 * smooth((v - tip) * 2.1)
            damage = smooth((v - tip) * 4.7) * smooth(
                (1.28 - abs(front) / width) * 1.25
            )
            loss = np.maximum(loss, damage)
    # Break through successive hard and soft lamellae. Keep the principal
    # break open up to the edge, with smaller scaled chips beside it.
    crack = (
        remap(source("mud_cracked_dry_03"), 301 + 19 * x, 105 + 29 * y + 155 * k)
        / 65535
    )
    fiss = (
        smooth((0.345 - crack) * 6.8)
        * smooth((v - 0.12) * 4)
        * sat(0.69 + 0.26 * scuff)
    )
    h = (
        0.144 * shell
        + 0.124 * surf
        + 0.054 * rock
        + 0.017 * g
        - 0.024 * sat(g - 1.25)
        - 0.12 * fiss
        + 1.34 * raised
    )
    h = h * (1 - loss) - loss * (1.49 + 0.098 * layer + 0.075 * surf + 0.024 * g)
    h += loss * 0.083 * sin(21 * h + 0.52 * layer) + 0.019 * grain(
        x * 1.16, y * 1.4, k + 3
    )
    # Dry keratin. Pigment collects in bands of growth, with a much paler
    # calcium-rich film on the exposed upper side. No baked shadow in colour.
    horn = tone(
        [51, 36, 26],
        [104, 72, 41],
        0.43 + 0.19 * deposit + 0.097 * scuff + 0.067 * rock + 0.054 * g,
    )
    chalk = sat(
        (0.46 if k == 1 else 0.18)
        + 0.31 * deposit
        + 0.14 * scuff
        + 0.068 * rock
        - 0.23 * v
        + 0.074 * g
    )
    color = tone(horn, [185, 159, 111], chalk)
    rub = sat(0.62 * wear + 0.9 * smooth((v - 0.86) * 10) + 0.081 * rock + 0.08 * g)
    color = tone(color, [196, 165, 116], 0.59 * rub)
    color = tone(
        color, tone([75, 48, 29], [168, 131, 84], 0.48 + 0.12 * g + 0.13 * layer), loss
    )
    rough = 0.743 + 0.047 * rock + 0.025 * g - 0.31 * rub - 0.14 * loss
    return h, color, rough, loss


def temple(x, y, u, v, side):
    span = y
    y = v * y
    soft, cell, fine = hide(x, y, side)
    line = x + 0.17 * y + 0.76 * sin(0.42 * y + 0.21 * x) + 0.065 * soft
    fold = 0 * u
    for j, center in enumerate(
        [
            2,
            5.7,
            8.94,
            12.3,
            14,
            16.3,
            18.3,
            20,
            21.2,
            24.3,
            28,
            30.1,
            33.64,
            35.6,
            37.4,
            39,
        ]
    ):
        q = (line - center) / (1.25 - 0.036 * j)
        fold += (0.36 * bump(q) - 0.14 * bump((q - 1.14) * 2.9)) * sat(
            0.51 + 0.28 * soft + 0.41 * sin(y * 0.45 + j)
        )
    h = 0.063 * soft + 0.049 * cell + 0.019 * fine + fold
    col = tone(
        [39, 22, 17], [130, 83, 56], 0.46 + 0.096 * soft + 0.073 * cell + 0.052 * fine
    )
    rough = 0.59 + 0.05 * cell + 0.038 * fine
    # Three lenses set in one continuous field of skin. The raised upper
    # lid curves into a narrow wet margin. The pupil lies below the iris rim.
    for x0, a, b, offset, sz in [
        (47.7, 8.11, 5.18, 0.54, 1),
        (35.5, 2.19, 2.1, 0.51, 0.56),
        (30.36, 1.62, 1.64, 0.44, 0.46),
    ]:
        dx = (x - x0) / a
        dy = (v - offset) * span / b + 0.049 * dx + 0.036 * sin(dx * 3.1) + 0.012 * soft
        r = np.sqrt(dx**2 + (dy * (1 + 0.18 * dx**2)) ** 2)
        angle = np.arctan2(dy, dx)
        # Narrow rim of secondary facets around the central amber aperture.
        colrow = np.floor((dy + 0.98) * 9.77)
        hex_x = (dx * 11.4 + (colrow % 2) * 0.5) % 1 - 0.5
        hex_y = ((dy + 0.98) * 9.77) % 1 - 0.5
        ommatidia = (
            bump(np.hypot(hex_x, hex_y) * 3.35)
            * smooth((r - 0.61) * 5)
            * smooth((0.99 - r) * 11)
        )
        eye = smooth((1 - r) * 26)
        ring = bump((r - 1.125 + 0.006 * cell) / 0.147)
        lid = (
            (1.91 - 1.24 * np.sin(angle) + 0.045 * cell) * ring
            + 0.94 * bump((r - 1.36 + 0.023 * soft) / 0.107)
            + 0.21 * bump((r - 1.52 + 0.041 * soft) / 0.12)
        )
        # Raised scutes widen along the top lid and flatten into the temple.
        orbit = bump((r - 1.156) / 0.158)
        cover = sat(0.52 - 0.63 * sin(angle))
        scute = (
            (1 + cos(23 * angle + 0.9 * sin(7 * angle) + 1.4 * r + 0.13 * soft)) * 0.5
        ) ** 0.39
        lid += orbit * (0.32 + cover) * (scute - 0.23 + 0.09 * cell)
        film = bump((r - 1.012) / 0.063) * sat(
            0.94 + 0.28 * sin(angle * 7) + 0.19 * soft
        )
        fleck = sample("rock_boulder_cracked", 0.5, 8, 1040 + dx * 284, 901 + dy * 257)
        t = np.sqrt((dx * 1.14) ** 2 + (dy * 0.94) ** 2)
        slit = np.sqrt((dx * 6.46) ** 2 + (dy * 1.34) ** 2)
        pupil = smooth((0.856 - slit) * 14)
        ray = sample(
            "coral_ground_02",
            1,
            18,
            840 + cos(angle) * (240 + t * 16),
            480 + sin(angle) * (240 + t * 16),
        )
        iris = tone(
            [74, 35, 12],
            [217, 144, 45],
            0.43
            + 0.051 * ray
            + 0.36 * fleck
            + 0.18 * sample("coral_ground_02", 1.3, 7, 500 + dx * 102, 412 + dy * 109),
        )
        iris = tone(
            iris, [251, 185, 69], sat(0.21 + 0.24 * fleck) * bump((slit - 0.92) / 0.114)
        )
        iris = tone(iris, [15, 10, 6], np.maximum(pupil, smooth((t - 0.72) * 5.5)))
        flesh = tone(
            [59, 35, 20],
            [184, 142, 85],
            0.28 + 0.32 * ring + 0.15 * cell + 0.085 * fine,
        )
        flesh = tone(flesh, [216, 176, 112], sat(0.61 * scute * orbit + 0.11 * cell))
        col = tone(col, flesh, sat(ring + film))
        iris = tone(iris, [225, 145, 44], sat((0.47 + 0.17 * fleck) * ommatidia))
        if sz < 1:
            iris = tone(
                [12, 8, 7],
                [147, 79, 18],
                sat(0.37 + 0.182 * fleck + 0.18 * ray + 0.19 * ommatidia)
                * smooth((1 - t) * 3.9),
            )
            pupil = 0 * pupil
        col = tone(col, iris, eye)
        rough = mix(rough, 0.122, film)
        rough = mix(rough, (0.193 if sz == 1 else 0.146) + 0.008 * fleck, eye)
        depth = sz * (
            0.92
            + 2.63 * sat(1 - r * r) ** 0.82
            - 0.15 * bump(t / 0.53)
            + 0.0008 * ray
            + 0.016 * ommatidia
        )
        if sz < 1:
            lid *= 0.71
            depth += 0.76 * sat(1 - r * r)
        h = mix(h + sz * (lid + 0.85 * film), depth, eye)
    return h, col, rough


def patch(label, mat, p, c, r, holes=None):
    holes = holes or []
    n, m = p.shape[:2]
    assert (n - 1) % S == 0 and (m - 1) % S == 0
    assert np.isfinite(p).all() and np.isfinite(c).all() and np.isfinite(r).all()
    np.savez(
        out / (label + ".npz"),
        xyz=p.astype("f"),
        rgba=vec(*[sat(a / 255) for a in c.transpose(2, 0, 1)], np.clip(r, 0.11, 0.96)),
    )
    charts.append(
        dict(name=label, mat=mat, n=(n - 1) // S, m=(m - 1) // S, holes=holes)
    )


def square(n, m):
    return np.meshgrid(
        np.linspace(0, 1, n * S + 1, dtype="f"),
        np.linspace(0, 1, m * S + 1, dtype="f"),
        indexing="ij",
    )


def socket(p, x0, x1, y0, y1):
    # CCW boundary in the order of the parent surface, starting at its near corner.
    a, b, c, d = [k * S for k in (x0, x1, y0, y1)]
    return np.concatenate(
        [p[a:b, c], p[b, c:d], p[b:a:-1, d], p[a, d:c:-1], p[a : a + 1, c]]
    )


def horn(label, base, side, kind, j):
    # transport a frame along each tusk, tooth or sensory fin.
    tusk = kind == "Tusk"
    fan = kind == "Fan"
    lower = kind == "Lower"
    count = 34 if tusk else 22 if fan else 9
    u, v = square(count, (len(base) - 1) // S)
    center = base[:-1].mean(0)
    if tusk:
        # Rings follow the lip of the sheath, so its overhang survives in the
        # game mesh: crest, crevice and ivory each own a ring.
        turn = np.linspace(0, 2 * pi, len(base), dtype="f")[None]
        ring = np.interp(
            u * count,
            [0, 7, 8, 9, 10, 12, count],
            [0, 0.118, 0.130, 0.136, 0.146, 0.19, 1],
        ).astype("f")
        u = ring + (
            0.010 * sin(2 * turn + side) + 0.006 * sin(5 * turn + 1.3 * side)
        ) * smooth(ring * 9) * smooth((0.27 - ring) * 8)
        axis = vec(
            curve(u, [0, 2.3, 5.2, 10.3, 18, 25, 30, 34]),
            curve(u, [0, 4.6, 9.2, 13, 15.4, 14, 10.5, 5]),
            curve(u, [0, -0.8, -2, -5.7, -10.7, -16.3, -21, -24.4]),
        )
        radius = curve(u, [4.6, 5.51, 5.13, 4.61, 4.09, 3.21, 2.27, 1.29, 0.126])
        ref = vec(1, 0, 0)
    elif fan:
        axis = vec(
            curve(u, [0, 0, -1, -3, -6, -10]),
            curve(u, [0, 4, 11, 17, 25, 35]),
            curve(u, [0, 4, 8.5, 13, 15, 16]),
        )
        radius = curve(u, [1.72, 1.46, 2.02, 6.53, 8.62, 8.31, 6.2, 4.4, 0.26])
        ref = vec(0.28, -0.22, 1)
    else:
        length = (
            [5.6, 6.88, 4.35, 6.3, 4.8] if not lower else [3.6, 4.89, 4.06, 3.78]
        )[j]
        u0 = u
        # Rows: gum, swelling, rim, crevice, then bare enamel up to the tip.
        u = curve(u, [0, 0.065, 0.13, 0.18, 0.275, 0.41, 0.56, 0.71, 0.86, 1])
        axis = vec(
            (-0.6 if lower else 1.24) * u**2 + 0.3 * sin(j * 2.7 + side) * u**3,
            0.26 * sin(u * pi) + 0.12 * u,
            (1 if lower else -1)
            * length
            * u
            * (
                0.77
                if (j == 1 and side == 1 and lower)
                else 1 + 0.052 * cos(2 * j + side) * u**2
            ),
        )
        radius = curve(u, [1.0, 1.02, 0.94, 0.82, 0.66, 0.47, 0.27, 0.063]) * (
            0.97 + 0.1 * sin(3 * j + side)
        )
        u = u0
        ref = vec(1, 0, 0)
    d = unit(np.gradient(axis, axis=0))
    b = unit(np.cross(d, ref))
    a = unit(np.cross(b, d))
    delta = base - center
    # Increasing perimeter follows parent winding, hence angle before height.
    phi = np.unwrap(np.arctan2((delta * b[0]).sum(1), (delta * a[0]).sum(1)))
    assert phi[-1] - phi[0] > 6
    # Keep angular order along the full sweep even when the rectangular
    # opening has an undulating lip. Preserve the exact cutout at the root.
    alpha = np.linspace(0, 2 * pi, len(base), dtype="f")
    turn0 = np.mean(phi - alpha)
    # Start on the real bearings of the opening and even them out further up.
    drift = (phi - alpha - turn0)[:-1]
    drift = cv2.GaussianBlur(np.tile(drift, 3).astype("f")[None], (0, 0), 0.7 * S)[
        0, len(drift) : 2 * len(drift)
    ]
    drift = np.append(drift, drift[0])
    # The opening is oblique. Its slope leans the first rings and fades out.
    lead = (
        unit(d[: 2 * S].mean((0, 1))) if tusk or fan else vec(0, 0, 1 if lower else -1)
    )
    lean = (delta * lead).sum(1)
    lean = lean[None] * (1 - smooth(u * 2.3) if tusk else 1 - u)
    theta = alpha[None, :] + turn0 + 0 * u
    if not fan:
        theta = theta + drift[None] * (1 - smooth(u * (3 if tusk else 2)))
    g = grain(35 * u, 20 * v, side + j)
    k = sample("rock_boulder_cracked", 1, 13, 220 + 361 * u, 340 + 678 * v + 16 * j)
    flutes = sample(
        "brown_leather", 1, 16, 50 + 71 * u + 5 * sin(v * 17), 450 + 831 * v
    )
    t = theta + 0.023 * k + 0.045 * sin(7 * u + side)
    split = 0 * u
    for i in range(7):
        angle = 0.51 + i * 0.938 + 0.17 * sin(j * 4 + i * 3 + side)
        split += bump(sin(0.5 * (t - angle)) / (0.019 + 0.004 * cos(i))) * smooth(
            (0.44 + 0.27 * cos(i * 2.1 + side) - u) * 7
        )
    scratch = (
        0.026 * flutes
        + 0.015 * g
        + 0.013 * k
        + 0.019 * sin(39 * t + 2 * u)
        - 0.155 * split
    )
    dirt = sat(1.29 - 3.52 * u + 0.061 * g + 0.15 * k + 0.055 * flutes)
    if tusk:
        dirt = sat(
            dirt
            + 0.22 * bump((u - 0.29 - 0.012 * k) / 0.033)
            + 0.093 * bump((u - 0.52 - 0.014 * k) / 0.042)
        )
    enamel = tone(
        [112, 80, 48], [226, 201, 155], 0.56 + 0.109 * k + 0.059 * flutes + 0.066 * g
    )
    col = tone(enamel, [56, 35, 19], dirt)
    col = tone(col, [220, 199, 155], smooth((u - 0.66) * 3))
    rough = (
        0.503 + 0.048 * g + 0.039 * flutes - 0.21 * smooth((u - 0.74) * 4) + 0.14 * dirt
    )
    if tusk:
        # The tusk leaves a thick wrinkled sheath. Its lip overhangs a crevice.
        soft, cell, fine = hide(30 * u, 2.4 * theta, side)
        sheath = smooth((0.1365 - ring) / 0.0065)
        lip = bump((ring - 0.128) / 0.0075)
        pleat = sin(9 * theta + 1.7 * sin(2 * theta + side) + 0.35 * soft)
        fold = sin(ring * 330 + 0.9 * sin(3 * theta + side) + 0.5 * soft)
        hull = (
            0.16
            + 0.52 * bump((ring - 0.108) / 0.036)
            + 0.17 * lip
            + 0.075 * fold * smooth((0.118 - ring) * 40)
            + (0.13 * bump((ring - 0.108) / 0.03)) * pleat
            + 0.055 * soft
            + 0.045 * cell
            + 0.012 * fine
        ) * smooth(ring * 20)
        # Broad flutes of unequal length, worn away on the working faces.
        worn = smooth((u - 0.40) * 2.4) * smooth(0.5 + 0.9 * cos(theta + 0.48 * side))
        facet = smooth((cos(theta + 0.48 * side) - 0.62) * 9) * smooth((u - 0.52) * 7)
        heel = smooth((cos(2 * theta - 0.7) - 0.80) * 9) * smooth((u - 0.66) * 7)
        polish = sat(0.75 * worn + facet + heel + smooth((u - 0.86) * 8))
        groove = 0 * u
        for i in range(15):
            at = i * 0.4189 + 0.13 * sin(i * 5.1 + side) + 0.10 * sin(4 * u + i)
            broad = 0.055 + 0.035 * (0.5 + 0.5 * sin(i * 3.7 + side))
            reach = 0.50 + 0.34 * sin(i * 2.3 + 0.8 * side)
            groove += (
                (0.55 + 0.45 * sin(i * 4.3))
                * bump(sin(0.5 * (theta - at)) / broad)
                * smooth((reach - u) * 5)
            )
        groove *= 1 - 0.92 * polish
        bands = sample("lambis_shell", 1.5, 11, 16 + 330 * u, 20 + 60 * v)
        chip = smooth((k - 1.15) * 1.6) * smooth((u - 0.16) * 12) * (1 - polish)
        ivory = (
            -0.25 * bump((ring - 0.138) / 0.03)
            - 0.21 * groove
            - 0.11 * split * (1 - 0.9 * polish)
            + (0.055 * bands + 0.03 * k + 0.011 * g) * (1 - 0.85 * polish)
            - 0.055 * chip
            - 0.030 * facet
        )
        radius *= 1 - 0.085 * facet - 0.055 * heel
        radius += mix(ivory, hull, sheath)
        push = 0.17 * bump((ring - 0.1295) / 0.0052)
        scratch = 0 * u
        stain = sat(
            1.02
            - 2.9 * (u - 0.13)
            + 0.26 * groove
            + 0.13 * bands
            + 0.10 * k
            + 0.14 * cos(theta * 2 + side)
            - 0.55 * polish
        )
        col = tone(
            [166, 138, 96],
            [221, 205, 168],
            0.52 + 0.13 * k + 0.12 * bands + 0.05 * g - 0.22 * groove,
        )
        col = tone(col, [232, 219, 186], 0.72 * polish)
        col = tone(
            col,
            tone([58, 38, 23], [146, 109, 66], 0.47 + 0.15 * k + 0.1 * g + 0.1 * bands),
            stain * 0.86,
        )
        col = tone(col, [74, 50, 31], 0.38 * split * (1 - polish))
        flesh = tone(
            [43, 25, 18],
            [126, 81, 55],
            0.44 + 0.11 * soft + 0.085 * cell + 0.05 * fine + 0.12 * pleat * lip,
        )
        flesh = tone(
            flesh, [133, 78, 57], sat(0.5 * bump((ring - 0.132) / 0.008) + 0.05 * cell)
        )
        col = tone(col, flesh, sheath)
        rough = 0.56 + 0.04 * k + 0.03 * g - 0.27 * polish + 0.05 * stain
        rough = mix(
            rough, 0.61 + 0.04 * cell - 0.33 * bump((ring - 0.133) / 0.010), sheath
        )
    elif not fan:
        # Continue the mucosa across the aperture up to the enamel margin.
        root = u + 0.026 * sin(3 * theta + side + j) + 0.003 * k
        border = bump((root - 0.215) / 0.07)
        cuff = smooth((0.285 - root) * 20)
        radius += 0.11 * border - 0.05 * bump((root - 0.325) / 0.05)
        col = tone(
            col,
            tone(
                [84, 41, 32],
                [180, 113, 84],
                0.45 + 0.22 * border + 0.071 * k + 0.023 * g,
            ),
            cuff,
        )
        rough = mix(rough, 0.30 + 0.03 * k - 0.09 * border, cuff)
    if fan:
        # A raised midrib feeds oblique veins on both sides of each feeler.
        rib = cos(theta)
        ridge = bump(rib / 0.064)
        for junction in [0.36, 0.49, 0.63, 0.74]:
            ridge += (
                0.57
                * bump((u - junction - 0.14 * abs(rib) - 0.045 * rib**2) / 0.013)
                * smooth((0.94 - abs(rib)) * 8)
            )
        ridge = sat(ridge) * smooth((u - 0.24) * 11) * smooth((1 - u) * 7)
        radius *= 1 + 0.021 * cos(5 * theta) + 0.002 * g
        ra = radius
        rb = (0.59 + 1.11 * sat(1 - u * 2.7) + 0.24 * ridge) * smooth((1.06 - u) * 6)
        rb = mix(rb, 0.24, smooth((u - 0.92) * 14))
        ra = mix(
            ra,
            curve(u, [1.72, 1.46, 2.02, 6.53, 8.62, 8.31, 6.2, 4.4, 0.26]),
            smooth((u - 0.92) * 14),
        )
        col = tone(
            [45, 25, 15],
            [212, 123, 33],
            0.14 + 0.52 * u + 0.17 * ridge + 0.106 * k + 0.082 * g,
        )
        col = tone(col, [64, 36, 19], smooth((abs(cos(t)) - 0.88) * 11))
        col = tone(col, [223, 170, 93], 0.77 * ridge)
        rough = 0.52 + 0.045 * g - 0.12 * ridge
    else:
        radius *= (
            1
            + scratch * (0.31 if tusk else 0.18) * smooth((1 - u) * 5)
            + 0.045 * cos(3 * theta)
        )
        ra = radius
        rb = radius * (0.89 + 0.08 * sin(u * pi))
    pos = (
        center
        + axis
        + a * (cos(theta) * ra)[..., None]
        + b * (sin(theta) * rb)[..., None]
    )
    if tusk:
        # Turning direction of the axis, averaged over the root.
        bend = unit((d[14 * S] - d[0]).mean(0))
        radial = a * cos(theta)[..., None] + b * sin(theta)[..., None]
        outside = smooth(0.75 - 1.6 * (radial * bend).sum(-1))
        pos = pos + d * (push * outside)[..., None] + lead * lean[..., None]
    blend = smooth(
        (u - (0 if tusk or fan else 0.097)) * (8 if tusk else 6 if fan else 3.3)
    )
    p = mix(base[None] + axis, pos, blend[..., None])
    if not tusk and not fan:
        # Loft a wet raised gingival collar from the rounded opening. Keep
        # the individual tooth neck narrow. Lower and upper crowns interlock.
        flat = delta - lead * (delta * lead).sum(1)[:, None]
        shrink = 1 - 0.30 * smooth(u * 4.2)
        rootp = center + axis + flat[None] * shrink[..., None] + lead * lean[..., None]
        pos = pos + lead * lean[..., None]
        p = mix(rootp, pos, smooth(u * 3.25)[..., None])
    if tusk or fan:
        # Flush the flared socket into the first smooth, circular collar.
        t = smooth(u * 8)
        start = base[None] + (axis if tusk else vec(0, u * 19, u * 9))
        p = mix(start, p, t[..., None])
    if not tusk and not fan:
        # Ease tight ring corners. Wrap three turns so the seam stays smooth.
        ring_p = np.concatenate([p[:, :-1], p[:, :-1], p[:, :-1]], 1)
        turn_n = p.shape[1] - 1
        ring_p = cv2.GaussianBlur(ring_p, (0, 0), 0.55 * S)[:, turn_n : 2 * turn_n + 1]
        ease = smooth(u * 9) * (1 - smooth((u - 0.22) * 5))
        p = mix(p, ring_p, 0.85 * ease[..., None])
    # The collar shares its first ring with the cutout. Seal the last ring separately.
    p[:, -1] = p[:, 0]
    p[0] = base
    col[:, -1] = col[:, 0]
    rough[:, -1] = rough[:, 0]
    patch(
        label,
        kind if fan or tusk else "Tooth",
        p[:, ::-1],
        col[:, ::-1],
        rough[:, ::-1],
    )


def section(u, lower):
    # (lateral distance, height) pairs ordered from dorsal to ventral midline.
    # All neighbours share these rails exactly, including each end of the muzzle.
    def f(*a):
        return curve(u, a)

    if lower:
        x = 54 + 52 * u
        w = f(11, 14, 15.1, 14.4, 12.8, 10.6, 6.9, 1.42)
        top = f(37, 35, 31, 26.8, 23, 20, 19, 18.3)
        return (
            x,
            w,
            [
                (0, top),
                (w * 0.54, top - 0.86),
                (w * 0.94, top - 1.42),
                (w, top - 5.3),
                (0, top - f(11, 12, 11, 10, 9, 8, 7, 5.9)),
            ],
        )
    x = 42 + 72 * u
    w = f(16, 21.8, 25.9, 27.7, 27.8, 25.5, 23, 17.4, 11.9, 1.42)
    roof = f(74, 81, 83, 80, 74.8, 71, 65, 57.6, 47.5, 31.7)
    # The rostral horn overhangs the chin in one blunt hook.
    hook = 3.1 * smooth((u - 0.875) / 0.125) ** 1.4
    # Thin downward return of the brow, then lids and secondary lenses.
    a = f(64, 68, 66, 63, 59.6, 56.8, 54.1, 48, 41, 29.3)
    b = f(51, 50, 48, 45, 42.4, 39, 36.8, 35.9, 34.4, 27.7)
    c = f(44, 43, 41, 39, 36.6, 32.1, 30.4, 30.3, 30.8, 27.3)
    roof, a, b, c = roof - 0.55 * hook, a - 0.8 * hook, b - hook, c - hook
    return (
        x,
        w,
        [
            (0, roof),
            (0.54 * w, a + (roof - a) * 0.64),
            (0.88 * w, a),
            (0.865 * w, b),
            (0.73 * w, c),
            (0.45 * w, c - 0.54),
            (0, c + 1.12),
        ],
    )


def crust(x, y, k, side, tip):
    """Chalk crust flaking off dark horn. x and y are true centimetres, so the
    scan keeps its scale where the plates converge. Returns normal relief (cm),
    crust cover, groove and ledge masks."""
    y = y + 31 * k
    x = x + 7.3 * side * (k > 1)
    broad = sample("rock_07", 6, 40, 60 + 11 * x, 40 + 9 * y)
    rock = sample("rock_boulder_cracked", 2, 30, 210 + 21 * x, 160 + 21 * y)
    chip = sample("rock_boulder_cracked", 0.7, 6, 500 + 25 * x, 90 + 25 * y)
    shell = sample("lambis_shell", 1.5, 14, 25 + 8 * x, 20 + 8 * y)
    cloud = sample("coral_ground_02", 14, 60, 70 + 13 * x, 120 + 13 * y)
    pore = sample("coral_ground_02", 0.8, 5, 400 + 27 * x, 210 + 27 * y)
    # Shingled growth layers, uneven in spacing, height and sideways reach.
    flow = (
        x
        + 0.9 * sin(0.23 * y + k)
        + 0.55 * broad
        + 0.20 * rock
        + 0.055 * chip
        + 0.35 * sin(0.9 * x + 0.3 * y)
    )
    phase = flow / 1.55
    order = np.floor(phase)
    f = phase - order
    dice = (sin(order * 127.1 + 31.7 * k + side) * 43758.55) % 1
    spread = smooth(0.35 + 0.8 * sin(0.31 * y + order * 2.4 + side) + 0.25 * cloud)
    ramp = f * smooth((1 - f) * 11)
    ledge = (0.10 + 0.34 * dice**1.5) * spread * ramp
    lip = spread * (0.3 + 0.7 * dice) * bump((f - 0.87) / 0.07)
    # The crust breaks along those layers and survives in the sheltered parts.
    stay = (
        0.62
        + 0.52 * cloud
        + 0.28 * broad
        + 0.14 * rock
        + 0.10 * chip
        + 0.34 * (f - 0.5) * spread
        - 2.1 * tip
    )
    cover = smooth(stay * 2.6)
    border = bump((stay - 0.02) / 0.10)
    crack = remap(source("mud_cracked_dry_03"), 90 + 27 * x, 60 + 27 * y) / 65535
    gap = smooth((0.33 - crack) * 9) * cover * smooth(0.3 + 0.9 * cloud + 0.5 * broad)
    h = (
        0.25 * cover
        + ledge
        + 0.085 * rock
        + 0.09 * broad
        + 0.045 * shell
        + 0.034 * chip
        - 0.19 * gap
        - 0.035 * smooth((pore - 1.05) * 1.6) * (0.4 + 0.6 * cover)
        + 0.035 * sin(13 * y + 1.5 * rock) * (1 - cover)
    )
    horn = tone(
        [58, 41, 28],
        [132, 99, 64],
        0.42 + 0.14 * rock + 0.10 * shell + 0.06 * pore + 0.16 * lip,
    )
    chalk = tone(
        [112, 90, 62],
        [184, 161, 121],
        0.50 + 0.13 * rock + 0.16 * cloud + 0.07 * pore + 0.2 * lip,
    )
    c = tone(horn, chalk, cover * sat(0.74 + 0.16 * cloud + 0.1 * rock))
    c = tone(c, [203, 184, 143], sat(0.34 * border * cover + 0.42 * lip * cover))
    c = tone(c, [52, 37, 25], 0.72 * gap)
    c = tone(c, [150, 115, 72], 0.35 * lip * (1 - cover))
    r = 0.56 + 0.25 * cover + 0.03 * pore + 0.03 * rock - 0.15 * lip * (1 - 0.6 * cover)
    return h, c, r


def tongue_lift(strip):
    # Rises behind the throat ring and ends short of the chin.
    return 1.45 * smooth((strip - 20) / 16) * smooth((71 - strip) / 9)


def rostrum(a, t, side, lower):
    """Horn sheath over the muzzle. Radial relief, pigment and roughness depend
    only on length and angle, so neighbouring charts meet without a step."""
    lateral = sin(pi * t)
    flow = a + 0.9 * sin(5.2 * t) - 2.6 * (t - 0.45) ** 2
    key = a + 0.8 * side * lateral
    rock = sample("rock_07", 1, 18, 40 + key * 7, 30 + t * 120)
    shell = sample("lambis_shell", 1.5, 12, 30 + key * 5, 14 + t * 120)
    fleck = grain(key * 0.9, t * 9, 6)
    streak = sample("brown_leather", 1, 14, 80 + key * 4, 300 + t * 620)
    pits = sample("coral_ground_02", 1.5, 9, 300 + key * 20, 90 + t * 420)
    end = 60.5 if lower else 70
    dorsal = 1 if lower else smooth((0.49 - t) * 9)
    rim = (
        (end - 12.2)
        + 6.5 * (1 - dorsal)
        + lateral
        * (1.3 * sin(9 * t + 0.6 * side) + 0.55 * sin(23 * t + side) + 0.22 * shell)
    )
    cap = smooth((flow - rim) / 0.42)
    lip = bump((flow - rim - 0.55) / 0.55)
    relief = (cap * 0.10 - 0.16 * lip) * dorsal
    step = 0 * a
    # Uneven growth layers. Each rises slowly and breaks off towards the skull.
    for c, height, run in [
        (3.1, 0.13, 1.5),
        (4.9, 0.24, 2.1),
        (7.2, 0.10, 1.1),
        (8.6, 0.20, 2.0),
        (10.4, 0.12, 1.4),
    ]:
        z = flow - rim - c + lateral * 0.5 * sin(7 * t + c + side) + 0.10 * shell
        present = sat(0.55 + 0.7 * sin(c * 2.1 + 6 * t + side * lateral))
        step += 2.1 * height * present * smooth(z / 0.22) * np.exp(-sat(z / run) * 2.2)
    group = sat(0.35 + 0.65 * sin(13 * t + 0.3 * flow) + 0.25 * rock)
    flute = cap * (
        0.20 * streak * group + 0.10 * sin(74 * t + 0.9 * streak + 0.4 * rock) * group
    )
    # Nicks along the cutting edge and blunt wear at the point.
    edge = bump((t - (0.5 if lower else 0.72)) / 0.11)
    nick = edge * smooth(
        (sample("rock_boulder_cracked", 1, 12, 70 + key * 16, 300 + 0 * t) - 0.5) * 1.4
    )
    worn = smooth((a - end + 3.6) / 3.4)
    relief += cap * (step - 0.45 * nick - 0.05 * smooth((pits - 1.1) * 1.5))
    relief += flute * (1 - 0.45 * worn)
    relief += cap * (0.16 * rock + 0.08 * shell + 0.035 * fleck) * (1 - 0.6 * worn)
    horn = tone(
        [40, 27, 19],
        [122, 90, 56],
        0.40 + 0.17 * rock + 0.17 * streak * group + 0.09 * fleck + 0.5 * step,
    )
    horn = tone(horn, [168, 136, 92], sat(0.62 * worn + 0.3 * edge * cap + 0.1 * rock))
    horn = tone(horn, [47, 31, 21], sat(0.55 * bump((flow - rim + 0.5) / 0.5)))
    rough = 0.66 + 0.04 * rock + 0.03 * fleck - 0.22 * worn - 0.13 * lip - 0.1 * edge
    return relief, horn, rough, cap


def relax(p):
    """Open the few folded cells at broken ledges. Rails remain untouched."""
    for _ in range(14):
        A, B, C, D = p[:-1, :-1], p[1:, :-1], p[1:, 1:], p[:-1, 1:]
        n, m = np.cross(B - A, C - A), np.cross(C - A, D - A)
        size = np.linalg.norm(n, axis=-1) * np.linalg.norm(m, axis=-1) + 1e-20
        bad = ((n * m).sum(-1) / size < -0.1).astype("f")
        for axis in (0, 1):
            k = np.take(n, range(1, n.shape[axis]), axis)
            l = np.take(n, range(n.shape[axis] - 1), axis)
            size = np.linalg.norm(k, axis=-1) * np.linalg.norm(l, axis=-1) + 1e-20
            turn = ((k * l).sum(-1) / size < -0.45).astype("f")
            pad = [(0, 1), (0, 0)] if axis == 0 else [(0, 0), (0, 1)]
            bad = np.maximum(bad, np.pad(turn, pad))
        if not bad.any():
            break
        mask = np.zeros(p.shape[:2], "f")
        mask[:-1, :-1] = bad
        mask = sat(2.5 * cv2.GaussianBlur(cv2.dilate(mask, np.ones((5, 5))), (0, 0), 2))
        mask[[0, -1]] = 0
        mask[:, [0, -1]] = 0
        p = mix(p, cv2.GaussianBlur(p, (0, 0), 1.6), mask[..., None])
    return p


def body(side, lower):
    n = 78 if lower else 108
    bands = (
        [("Tongue", 9), ("LowerGum", 8), ("Chin", 6), ("Mandible", 10)]
        if lower
        else [
            ("Crown", 16),
            ("Brow", 32),
            ("Temple", 44),
            ("Cheek", 15),
            ("UpperGum", 8),
            ("Palate", 8),
        ]
    )
    suffix = "L" if side > 0 else "R"
    for i, (name, m) in enumerate(bands):
        u, v = square(n, m)
        # Concentrate full longitudinal strips around the smaller lenses,
        # without introducing shear or changing the hinge and fan rows.
        teeth = [63, 75, 85, 93, 100] if not lower else [34, 44, 55, 66]
        if name == "Temple":
            v -= 0.049 * sin(2 * pi * (v - 0.50))
        if name == "Brow":
            v = np.interp(
                v, [0, 12 / 32, 20 / 32, 0.875, 1], [0, 10 / 26, 16 / 26, 0.86, 1]
            ).astype("f")
        if name in ("UpperGum", "LowerGum"):
            # Turn square grid cutouts into oval sockets before sampling the jaw.
            for k in teeth:
                dx = (u * n - k) / 3
                dy = (v * m - 4) / 3
                rad = np.maximum(abs(dx), abs(dy))
                shrink = smooth((1.33 - rad) * 3.1)
                u -= (
                    dx
                    * shrink
                    * (1 - 0.86 * np.sqrt(1 - 0.5 * np.minimum(1, dy**2)))
                    * 3
                    / n
                )
                v -= (
                    dy
                    * shrink
                    * (1 - 0.85 * np.sqrt(1 - 0.5 * np.minimum(1, dx**2)))
                    * 3
                    / m
                )
        strip = u * n
        if not lower:
            u = (
                np.interp(
                    strip,
                    [0, 18, 36, 42, 55, 65, 76, 86, 95, 108],
                    [0, 12, 24, 28, 33.5, 37.5, 44.2, 51.25, 59, 72],
                ).astype("f")
                / 72
            )
        x, w, rails = section(u, lower)
        y1, z1 = rails[i]
        y2, z2 = rails[i + 1]
        y = mix(y1, y2, v)
        z = mix(z1, z2, v)
        margin = smooth(np.minimum(v, 1 - v) * 10) * smooth(np.minimum(u, 1 - u) * 18)
        a = x - 42
        q = sat(sin(pi * v))
        holes = []
        append = []
        mat = name
        if name in ["Crown", "Brow", "Cheek", "Chin", "Mandible"]:
            k = {"Crown": 1, "Brow": 2, "Cheek": 3, "Chin": 4, "Mandible": 5}[name]
            h, c, r, loss = armour(a, v * (14 if k < 3 else 9), u, v, k, side)
            # Flexible neck at the rear edge of the armour.
            neck = smooth((0.244 - u + 0.025 * cos(6 * v)) * 15)
            folds = 0.77 * sin(a * 1.73 + 0.4 * cos(6 * v) + 0.095 * h) + 0.21 * cos(
                a * 3.48 + v * 1.9
            )
            soft, cell, fine = hide(a, 18 * v, k)
            h = mix(h, folds + 0.082 * cell + 0.064 * soft, neck) * margin
            c = tone(
                c,
                tone([49, 32, 21], [114, 82, 57], 0.51 + 0.16 * soft + 0.115 * cell),
                neck,
            )
            r = mix(r, 0.59 + 0.04 * cell, neck)
            if name == "Crown":
                # Central keel, paired bosses and a sunken seam with the brow.
                z += (
                    w
                    * (
                        0.102 * sat(1 - v) * bump(v / 0.26)
                        + 0.08 * q
                        - 0.058 * bump((v - 0.93) / 0.06)
                    )
                    + h
                )
                # The largest overlapping growths change the crest in silhouette.
                for origin, width, lift in [
                    (17.7, 4.2, 2.4),
                    (26.1, 4.1, 3.8),
                    (37.9, 5.2, 2.7),
                    (54.6, 4.6, 1.3),
                ]:
                    gap = a - origin - (6.2 + 0.52 * side) * v**1.3 + 0.17 * soft
                    boss = bump(gap / np.where(gap < 0, 1.31, width)) * bump(
                        (v - 0.44) / 0.323
                    )
                    z += margin * (lift * boss - 0.63 * bump((gap + 1.68) / 0.69) * q)
                    c = tone(c, [205, 177, 132], 0.33 * boss)
                z += (
                    margin
                    * 0.91
                    * bump((v - 0.22 + 0.04 * sin(0.21 * a)) / 0.072)
                    * smooth((a - 21) / 12)
                )

                z += w * 0.058 * bump((v - 0.93) / 0.06) * v**18
            elif name == "Brow":
                lip = smooth((v - 0.78) * 5.5)
                y += w * (0.219 * q**0.86 + 0.069 * bump((v - 0.73) / 0.177)) * smooth(
                    (1 - v) * 12
                ) + h * (0.61 + 0.69 * v)
                z += q * (0.127 * w) + h * 0.03 * (1 - 0.85 * smooth((v - 0.7) * 7))
                # Return the free edge into the soft tissue. The missing chip pulls the
                # silhouette back towards the socket at the same growth line as the break.
                y -= loss * lip * margin * 1.03
                # Swept ledges and an outward-turned cutting edge. Sheltered
                # undersides meet the skin on the original common rail.
                crest = 0 * u
                for center, width, length in [
                    (16.2, 5.6, 3.7),
                    (29.7, 5.3, 4.2),
                    (40.8, 5.6, 2.86),
                    (50.3, 4.1, 2.52),
                    (57, 3.0, 1.4),
                ]:
                    gap = (
                        a
                        - center
                        + 4.4 * (v - 0.6)
                        + 0.38 * side * sin(center)
                        + 0.14 * soft
                    )
                    crest += (
                        length
                        * bump(gap / np.where(gap < 0, 1.35, width))
                        * bump((v - 0.73) / 0.194)
                    )
                edge = bump((v - 0.829 + 0.012 * soft) / 0.081)
                y += (
                    margin
                    * (1 - loss)
                    * (crest + edge * (1.15 + 0.41 * sin(a * 0.53) + 0.17 * cell))
                )
                c = tone(
                    c, [219, 185, 126], sat(0.23 * edge + 0.107 * crest) * (1 - loss)
                )
                r -= 0.104 * edge * (1 - loss)
                # The two main flanges protrude beyond the wall. Their
                # lower faces turn in at different depths inside the chip.
                shield = bump((a - 40.4) / 4.3) + 0.87 * bump((a - 55.6) / 3.2)
                ledge = 1.14 * bump((v - 0.755) / 0.045) + 0.82 * bump(
                    (v - 0.87) / 0.037
                )
                y += margin * shield * ledge * (1 - 0.63 * loss)
                c = tone(c, [194, 153, 95], sat(0.32 * shield * ledge))
                holes = [(36, 42, 12, 20)]
                append = [("Fan", 0)]
            elif name == "Cheek":
                y += 0.152 * w * q + h * 0.73 * (
                    1 - 0.83 * smooth((a - 34) * 0.6) * smooth((51 - a) * 0.64)
                )
                holes = [(65, 82, 2, 13)]
                append = [("Tusk", 0)]
            elif name == "Chin":
                y += 0.114 * w * q + h * 0.38
            else:
                z -= 0.25 * w * q * smooth(u * 9) + h * 0.55 * smooth(u * 9)
                y += 0.095 * w * q
            if name in ("Crown", "Brow"):
                edge = (1 - v) if name == "Crown" else v
                joint = smooth((0.109 + 0.015 * soft - edge) * 13)
                # A recessed suture between the median shield and the cheek guard.
                if name == "Crown":
                    z -= 1.31 * margin * joint
                c = tone(c, [43, 26, 15], joint * 0.81)
                r = mix(r, 0.569, joint)
            mat = "Carapace"
        elif name == "Temple":
            h, c, r = temple(a, z1 - z2, u, v, side)
            y += h * margin - 0.026 * w * q
        else:
            soft, cell, fine = hide(a, 12 * v, i)
            h = (0.072 * soft + 0.026 * fine + 0.045 * cell) * margin
            if name in ("UpperGum", "LowerGum"):
                up = name == "UpperGum"
                sign = -1 if up else 1
                swell = mix(0.42, 1, smooth((strip - 42) / 15)) if up else 1
                fibre = sin(strip * 2.3 + 0.8 * soft) * sin(pi * v)
                z += sign * (
                    swell * q**0.62 * (1.45 + 0.11 * cos(0.98 * x))
                    + 0.46 * h
                    + 0.035 * fibre * margin
                )
                c = tone(
                    [79, 38, 27],
                    [186, 113, 84],
                    0.42 + 0.2 * q + 0.071 * soft + 0.083 * cell + 0.03 * fine,
                )
                r = 0.228 + 0.025 * cell + 0.014 * fine
                mat = "Gum"
                for j, k in enumerate(teeth):
                    distance = np.hypot((strip - k) / 3, (v * m - 4) / 3)
                    collar = bump((distance - 1.11) / 0.26) * margin
                    z += sign * 0.102 * collar * (j != 3)
                    c = tone(c, [191, 112, 85], 0.48 * collar)
                    r -= 0.062 * collar
                    holes.append((k - 3, k + 3, 1, 7))
                    append.append(("Upper" if up else "Lower", j))
            elif name == "Tongue":
                # Broad flat pad with a shallow median furrow, free at its edge.
                pad = tongue_lift(strip) * (1 - sat(v / 0.86) ** 3.2) ** 0.8
                grains = 0.5 + 0.5 * np.tanh(1.3 * cell)
                taper = smooth(np.minimum(u, 1 - u) * 18) * smooth((1 - v) * 9)
                crease = bump((v - 0.34 - 0.03 * soft) / 0.035) * sat(
                    sin(a * 0.43) + 0.2
                )
                z += pad + taper * smooth(v * 14) * (
                    0.10 * grains + 0.075 * soft + 0.022 * fine - 0.13 * crease
                )
                z += taper * 0.10 * sin(a * 1.5 + 0.7 * soft) * q
                c = tone(
                    [84, 42, 33],
                    [188, 119, 91],
                    0.40
                    + 0.16 * grains
                    + 0.085 * soft
                    + 0.03 * fine
                    - 0.2 * bump(v / 0.07)
                    - 0.16 * crease
                    - 0.25 * smooth((v - 0.78) * 7),
                )
                r = 0.43 - 0.13 * grains + 0.05 * soft - 0.12 * smooth((v - 0.7) * 5)
            else:
                z -= q * (0.54 + 0.15 * cos(a * 1.23 + v * 3)) + h * 0.27
                c = tone([43, 18, 14], [127, 64, 43], 0.48 + 0.082 * cell + 0.14 * soft)
                r = 0.238 + 0.02 * fine
        # Blend the painted layers into the dense keratin of the hooked muzzle.
        tip = smooth((u - 0.849) / 0.151)
        order = (
            [0, 0.27, 0.39, 0.61, 1] if lower else [0, 0.23, 0.47, 0.69, 0.81, 0.94, 1]
        )
        t = mix(order[i], order[i + 1], v)
        yf = w * sin(pi * t)
        zf = mix(rails[0][1] + (0 if lower else 0.102 * w), rails[-1][1], t)
        # This is evaluated after the common rail assignments below.
        p = vec(x, y, z)
        if name == "Cheek":
            # Round the socket into an oval. Its perimeter and the tusk base use
            # the same vertex positions at either sampling rate.
            s = (strip - 73.5) / 8.5
            t0 = (v * 15 - 7.5) / 5.5
            radius = np.maximum(abs(s), abs(t0))
            rounded = (
                0.75
                * (1 - radius / np.maximum(np.hypot(s, t0), 0.001))
                * smooth((1.33 - radius) * 3)
            )
            p[:, :, 0] -= s * rounded * 5.0
            p[:, :, 2] -= t0 * rounded * (z1 - z2) * 5.5 / 15
            c = tone(c, [49, 27, 17], 0.71 * bump((radius - 1) / 0.157))
        # A single arithmetic path for the shared rails avoids tiny cracks.
        p[:, 0] = vec(x, y1, z1)[:, 0]
        if name == "Crown":
            p[:, 0, 2] += 0.102 * w[:, 0]
        if name == "Tongue":
            p[:, 0, 2] += tongue_lift(strip[:, 0]) - 0.26 * smooth(
                np.minimum(u[:, 0], 1 - u[:, 0]) * 18
            )
        p[:, -1] = vec(x, y2, z2)[:, -1]
        p[:, :, 1] = mix(p[:, :, 1], yf, tip)
        p[:, :, 2] = mix(p[:, :, 2], zf, tip)
        relief, horn_c, horn_r, cap = rostrum(a, t, side, lower)
        under = smooth(((1 - t) if not lower else t) * 9 - 0.3)
        reach = smooth((strip - (62 if lower else 91)) / 5)
        push = relief * reach * under * smooth((1 - u) * 34)
        p[:, :, 1] += push * sin(pi * t)
        p[:, :, 2] += push * cos(pi * t)
        p[:, :, 1] = np.maximum(0, p[:, :, 1])
        if i == 0:
            p[:, 0, 1] = 0
        if i == len(bands) - 1:
            p[:, -1, 1] = 0
        cover = reach * cap
        if name in ("UpperGum", "Palate", "LowerGum", "Tongue"):
            cover = tip * smooth((u - 0.93) * 24)
        c = tone(c, horn_c, cover)
        r = mix(r, horn_r, cover)
        if mat == "Carapace":
            span = np.hypot(y2 - y1, z2 - z1) * 1.16
            across = {"Crown": v, "Brow": v}.get(name, v - 0.5) * span
            beak = smooth((strip - (62 if lower else 84)) / (16 if lower else 24))
            h2, c2, r2 = crust(a, across, k, side, beak)
            p = relax(p)
            base_p = cv2.GaussianBlur(p, (0, 0), 0.42 * S)
            normal = unit(np.cross(*np.gradient(base_p, axis=(0, 1))))
            if (normal * vec(0 * y, sin(pi * t), cos(pi * t))).sum() < 0:
                normal *= -1
            edge = smooth(np.minimum(v, 1 - v) * (15 if name == "Brow" else 8))
            edge *= smooth(np.minimum(u, 1 - u) * 24) * (1 - neck)
            for x0, x1, y0, y1b in holes:
                # Sockets own their rim, so the relief fades out towards it.
                du = np.maximum(x0 - strip, strip - x1)
                dv = np.maximum(y0 - v * m, v * m - y1b)
                edge *= smooth(np.maximum(du, dv) / 1.7)
            edge *= 1 - 0.8 * loss
            p = p + normal * ((h2 - 0.14) * edge * (1 - 0.75 * cover))[..., None]
            keep = np.maximum(np.maximum(neck, loss * 0.85), cover)
            keep = np.maximum(keep, 0.75 * joint if name in ("Crown", "Brow") else 0)
            c = tone(c2, c, keep)
            r = mix(r2, r, keep)
            p = relax(p)
        if name == "LowerGum" or name == "Tongue":
            holes.append((0, 24, 0, m))
        if name in ("UpperGum", "Palate"):
            holes.append((18, 42, 0, m))
        if name != "Temple":
            p = relax(p)
        patch(name + suffix, mat, p, c, r, holes)
        for spec, (kind, j) in zip(holes, append):
            horn(kind + str(j) + suffix, socket(p, *spec), side, kind, j)


def hinge(sign):
    suffix = "L" if sign > 0 else "R"

    def edge(key, i):
        return np.load(out / (key + suffix + ".npz"))["xyz"][:, i]

    a = edge("Cheek", -1)[18 * S : 42 * S + 1]
    b = edge("Chin", 0)[: 24 * S + 1]
    u, v = square(24, 10)
    p = mix(a[:, None], b[:, None], v[..., None])
    soft, cell, f = hide(u * 16, v * 8, 2)
    p[:, :, 1] += sin(pi * v) * (0.64 + 0.36 * sin(21 * v + 0.35 * soft) + 0.041 * cell)
    p[:, 0] = a
    p[:, -1] = b
    patch(
        "Hinge" + suffix,
        "Temple",
        p,
        tone([35, 18, 14], [115, 68, 42], 0.42 + 0.18 * soft + 0.09 * cell),
        0.56 + 0.04 * f,
    )


if __name__ == "__main__":
    root = Path(sys.argv[1])
    scans = root.parent / "runner05"
    for key, info in json.loads(Path(__file__).with_name("scans05.json").read_text())[
        "files"
    ].items():
        assert hashlib.sha256((scans / key).read_bytes()).hexdigest() == info["sha256"]
    S = int(sys.argv[2]) if len(sys.argv) > 2 else 12
    out = root / "data"
    out.mkdir(exist_ok=True, parents=True)
    charts = []
    for sign in [1, -1]:
        body(sign, False)
        body(sign, True)
        hinge(sign)
    faces = sum(
        (p["n"] * p["m"] - sum((b - a) * (d - c) for a, b, c, d in p["holes"])) * 2
        for p in charts
    )
    print("surface triangles before end caps", faces, faces * S * S)
    (out / "parts.json").write_text(json.dumps(dict(samples=S, charts=charts)))
