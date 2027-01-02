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


def tri3d(key, s, l, x, sy, z, n, scale, ox=0.0, oy=0.0):
    """Seamless 3D triplanar scan sampler in true centimetres (zero stretching)."""
    wx = n[..., 0] ** 4
    wy = n[..., 1] ** 4
    wz = n[..., 2] ** 4
    inv = 1.0 / (wx + wy + wz + 1e-8)
    wx, wy, wz = wx * inv, wy * inv, wz * inv
    f = freq(key, s, l)
    tz = remap(f, ox + scale * x, oy + scale * sy)
    ty = remap(f, ox + 137.0 + scale * x, oy + 73.0 + scale * z)
    tx = remap(f, ox + 263.0 + scale * sy, oy + 191.0 + scale * z)
    return wz * tz + wy * ty + wx * tx


def punctation_3d(x, sy, z, cell_cm, rad_frac, seed=0.0):
    """True 3D jittered beetle/crab chitin pits in centimetres.
    Each pit stays inside its own cell so it is fast, round and seam-free."""
    # Mild 3D rotation breaks any alignment with world axes.
    c1, s1 = 0.88, 0.475
    rx = c1 * x - s1 * sy
    ry = s1 * x + c1 * sy
    rz = 0.92 * z + 0.39 * rx
    qx = rx / cell_cm + seed * 3.17
    qy = ry / cell_cm + seed * 5.41
    qz = rz / cell_cm + seed * 2.73
    ix, iy, iz = np.floor(qx), np.floor(qy), np.floor(qz)
    fx, fy, fz = qx - ix, qy - iy, qz - iz
    h1 = (sin(ix * 127.1 + iy * 311.7 + iz * 74.7 + seed * 19.1) * 43758.5453) % 1.0
    h2 = (sin(ix * 269.5 + iy * 183.3 + iz * 246.1 + seed * 37.3) * 43758.5453) % 1.0
    h3 = (sin(ix * 113.5 + iy * 271.9 + iz * 124.6 + seed * 53.7) * 43758.5453) % 1.0
    h4 = (sin(ix * 419.2 + iy * 371.9 + iz * 193.4 + seed * 71.9) * 43758.5453) % 1.0
    # Keep pit center inside [0.27, 0.73]^3 so rad <= 0.24 never clips cell walls.
    cx = 0.27 + 0.46 * h1
    cy = 0.27 + 0.46 * h2
    cz = 0.27 + 0.46 * h3
    rad = rad_frac * (0.62 + 0.68 * h4)
    # Present in ~72% of cells for organic clustering.
    alive = (h4 > 0.28).astype("f")
    d = np.sqrt((fx - cx) ** 2 + (fy - cy) ** 2 + (fz - cz) ** 2)
    return alive * smooth((1.0 - d / np.maximum(rad, 1e-4)) * 1.45) ** 1.25


def chitin_pores_3d(x, sy, z, n, k):
    """Two-scale true-3D beetle punctation + calcified granulation (zero stretch).
    Pit radii are sized in true cm so they resolve cleanly without aliasing."""
    cluster = smooth(
        0.35 + 0.75 * tri3d("rock_07", 4.5, 28, x, sy, z, n, 8.5, 85 + 19 * k, 115)
    )
    p_big = punctation_3d(x, sy, z, 1.65, 0.22, seed=1.3 + k * 0.7)
    p_med = punctation_3d(x + 0.63, sy - 0.37, z + 0.49, 1.02, 0.21, seed=4.9 + k * 1.1)
    p_scan = tri3d("coral_ground_02", 0.9, 5.2, x, sy, z, n, 15.0, 175 + 37 * k, 215)
    pits = np.maximum(
        p_big * (0.55 + 0.45 * cluster),
        0.75 * p_med * (0.45 + 0.55 * cluster),
    )
    pits = sat(pits + 0.24 * smooth((-p_scan - 0.88) * 2.2) * cluster)
    gran = tri3d("Leather037", 0.7, 5.2, x, sy, z, n, 17.0, 95 + 41 * k, 185)
    granule = smooth((gran - 0.42) * 2.2) * (0.35 + 0.65 * cluster)
    return pits, granule, cluster


def hide(x, y, k):
    soft = sample("brown_leather", 3, 46, 16 * x + 91 * k, 33 * y + 155)
    cell = sample("Leather037", 0.3, 11, 21 * x + 80 * k, 25 * y + 90 * k)
    small = sample("brown_leather", 0.4, 8, 33 * x + 83 * k, 29 * y + 142)
    return soft, cell, small


def armour(x, sy, z, n, u, v, k, side):
    # Deposition follows the crown and turns at the free edge.
    # All scan sampling uses true 3D centimetres via triplanar projection
    # so narrow tapering plates (Crown tip) never stretch into wood/fur strands.
    g = tri3d("coral_ground_02", 0.5, 6.5, x, sy, z, n, 22.0, 130 + 27 * k, 456 + 103 * k)
    rock = tri3d("rock_boulder_cracked", 1.5, 32, x, sy, z, n, 17.0, 135, 192 + k * 238)
    shell = tri3d("lambis_shell", 2.0, 18, x, sy, z, n, 7.5, 20, 20 + k * 41)
    surf = tri3d("rock_07", 1.2, 20, x, sy, z, n, 9.0, 26, 20 + k * 57)
    scuff = tri3d("coral_ground_02", 6, 46, x, sy, z, n, 12.0, 165, k * 196)
    layer = tri3d("rock_boulder_cracked", 0.9, 8, x, sy, z, n, 20.0, 121, 154 + k * 79)
    d = (
        x
        + 3.12 * (v - 0.15) ** 2
        + 0.34 * shell
        + 0.22 * surf
        + 0.14 * rock
        + 0.36 * sin(0.49 * x + 0.18 * sy)
        + side * 0.21 * sin(0.82 * x)
    )
    if k == 1:
        d = x + 0.14 * sy**2 / 9.0 + 0.24 * shell + 0.14 * rock + 0.25 * sin(0.42 * x + 0.22 * sy)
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
            (63, 1.7, 0.36),
            (68.5, 1.4, 0.26),
        ]
    ):
        z_off = d - c - (k - 2) * 0.79 + side * 0.36 * cos(c) + 0.24 * sin(c + 0.28 * sy)
        strength = smooth(
            0.6 + 0.75 * sin(0.24 * sy + i * 2.9) + 0.32 * scuff + 0.12 * rock
        )
        if i in (2, 7, 10):
            strength = 0.68 + 0.32 * strength
        lip = bump(z_off / np.where(z_off < 0, w, (0.34 if k == 1 else 0.16) * w))
        raised += h * lip * strength
        wear += strength * lip
        deposit += strength * (bump((z_off + 1) / 2.3) - 0.44 * bump((z_off - 0.8) / 0.77))
        for j, off in enumerate([0.42, 0.85]):
            line = z_off - off * (0.91 + 0.25 * v + 0.14 * sin(c + 0.32 * sy)) + 0.11 * rock
            seg = smooth(0.25 + 0.75 * sin(0.45 * sy + c + j * 2.7 + side) + 0.55 * rock)
            raised += strength * seg * (0.055 - 0.015 * j) * bump(line / (0.16 - 0.02 * j))
        if i in (1, 4, 7, 8, 10):
            width = [0.59, 0.53, 1.53 if side < 0 else 0.91, 0.52, 0.89][
                [1, 4, 7, 8, 10].index(i)
            ]
            tip = [0.76, 0.59, 0.22, 0.71, 0.45][[1, 4, 7, 8, 10].index(i)]
            front = z_off + 0.042 * g + 0.045 * layer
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
        remap(source("mud_cracked_dry_03"), 301 + 19 * x, 105 + 19 * sy + 155 * k)
        / 65535
    )
    fiss = (
        smooth((0.34 - crack) * 6.8)
        * smooth((v - 0.12) * 4)
        * sat(0.69 + 0.26 * scuff)
    )
    h = (
        (0.06 if k == 1 else 0.10) * shell
        + (0.05 if k == 1 else 0.10) * surf
        + (0.035 if k == 1 else 0.055) * rock
        + 0.014 * g
        - 0.020 * sat(g - 1.25)
        - 0.12 * fiss
        + (0.26 if k == 1 else 1.28) * raised
    )
    h = h * (1 - loss) - loss * (1.49 + 0.095 * layer + 0.075 * surf + 0.024 * g)
    h += loss * 0.08 * sin(21 * h + 0.52 * layer)
    # Dry chitin and calcified crust. No wood-grain tones or baked shadows.
    horn = tone(
        [44, 34, 26],
        [96, 74, 51],
        0.44 + 0.18 * deposit + 0.095 * scuff + 0.075 * rock + 0.055 * g,
    )
    chalk = sat(
        (0.42 if k == 1 else 0.18)
        + 0.29 * deposit
        + 0.14 * scuff
        + 0.072 * rock
        - 0.21 * v
        + 0.068 * g
    )
    color = tone(horn, [168, 154, 124], chalk)
    rub = sat(0.58 * wear + 0.85 * smooth((v - 0.86) * 10) + 0.08 * rock + 0.07 * g)
    color = tone(color, [178, 160, 126], 0.52 * rub)
    color = tone(
        color, tone([62, 44, 31], [148, 126, 92], 0.48 + 0.12 * g + 0.13 * layer), loss
    )
    rough = 0.785 + 0.05 * rock + 0.025 * g - 0.28 * rub - 0.12 * loss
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
            iris, [252, 190, 72], sat(0.26 + 0.28 * fleck) * bump((slit - 0.94) / 0.11)
        )
        iris = tone(iris, [8, 6, 4], np.maximum(pupil, smooth((t - 0.72) * 5.5)))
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
        rough = mix(rough, 0.105, film)
        # Smooth wet cornea (low roughness, clean convex dome without central dip)
        # so the pupil and upper iris catch a crisp, lifelike specular highlight.
        rough = mix(rough, (0.042 if sz == 1 else 0.036) + 0.004 * fleck, eye)
        depth = sz * (
            0.94
            + 2.86 * sat(1 - r * r) ** 0.78
            + 0.0005 * ray
            + 0.015 * ommatidia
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
        # Dense rings across the thick wrinkled skin sheath so it wraps the tusk
        # organically right from the cheek without any flat boxy collar step.
        turn = np.linspace(0, 2 * pi, len(base), dtype="f")[None]
        ring = np.interp(
            u * count,
            [0, 3, 6, 8, 9, 10, 11, 13, count],
            [0, 0.045, 0.105, 0.142, 0.156, 0.164, 0.176, 0.22, 1],
        ).astype("f")
        u = ring + (
            0.009 * sin(2 * turn + side) + 0.005 * sin(5 * turn + 1.3 * side)
        ) * smooth(ring * 10) * smooth((0.30 - ring) * 7)
        axis = vec(
            curve(u, [0, 2.3, 5.2, 10.3, 18, 25, 30, 34]),
            curve(u, [0, 4.6, 9.2, 13, 15.4, 14, 10.5, 5]),
            curve(u, [0, -0.8, -2, -5.7, -10.7, -16.3, -21, -24.4]),
        )
        radius = curve(u, [4.6, 5.51, 5.13, 4.61, 4.09, 3.21, 2.27, 1.29, 0.126])
        ref = vec(1, 0, 0)
    elif fan:
        # Broad, gently curved sensory fan matching concept a1/vorlage.webp
        # (large curvature radius keeps the wide blade 100% self-contact free).
        axis = vec(
            curve(u, [0, 0.2, -0.5, -1.7, -3.2, -4.8]),
            curve(u, [0, 4.4, 11.4, 18.8, 27.4, 36.4]),
            curve(u, [0, 4.2, 8.8, 12.8, 15.6, 17.8]),
        )
        radius = curve(u, [1.75, 1.52, 2.85, 8.6, 12.2, 13.0, 11.6, 8.4, 2.8])
        ref = vec(0.28, -0.22, 1)
    else:
        length = (
            [5.6, 6.88, 4.35, 6.3, 4.8] if not lower else [3.6, 4.89, 4.06, 3.78]
        )[j]
        # Subtle natural asymmetry on front teeth without affecting bite clearance.
        asym = 1.0 - (0.08 if (j == 4 and side < 0 and not lower) else 0.0) - (
            0.06 if (j == 3 and side > 0 and lower) else 0.0
        )
        u0 = u
        # Rows: gum, swelling, rim, crevice, then bare enamel up to the tip.
        u = curve(u, [0, 0.065, 0.13, 0.18, 0.275, 0.41, 0.56, 0.71, 0.86, 1])
        axis = vec(
            (-0.6 if lower else 1.24) * u**2
            + (0.35 * sin(j * 2.7 + side) + 0.18 * side * (j >= 3)) * u**3,
            0.26 * sin(u * pi) + (0.12 + 0.07 * sin(j * 4.1 + side)) * u,
            (1 if lower else -1)
            * length
            * asym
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
        # Thick, heavily folded fleshy-leathery sheath wrapping tightly from the
        # cheek opening all the way to a rolled, irregular overhanging lip.
        soft, cell, fine = hide(32 * u, 2.8 * theta, side)
        sheath = smooth((0.164 - ring) / 0.0085)
        lip = bump((ring - 0.154) / 0.013)
        collar_bulk = (
            0.55 * smooth(ring * 20) * smooth((0.166 - ring) * 14)
            + 0.40 * bump((ring - 0.128) / 0.052)
            + 0.19 * lip
        )
        pleat = sin(10 * theta + 1.8 * sin(2 * theta + side) + 0.40 * soft)
        fold = (
            0.10 * sin(ring * 125 + 1.1 * sin(3 * theta + side) + 0.48 * soft)
            + 0.045 * sin(ring * 200 + 0.8 * cos(4 * theta + side) + 0.32 * cell)
        )
        hull = (
            collar_bulk
            + fold * smooth(ring * 16) * smooth((0.150 - ring) * 26)
            + (0.18 * bump((ring - 0.115) / 0.052) + 0.11 * lip) * pleat
            + 0.10 * soft
            + 0.065 * cell
            + 0.020 * fine
        ) * smooth(ring * 24)
        # Broad flutes, plus impact scratches, small chips and dark grit near tip.
        worn = smooth((u - 0.42) * 2.3) * smooth(0.5 + 0.9 * cos(theta + 0.48 * side))
        facet = smooth((cos(theta + 0.48 * side) - 0.62) * 9) * smooth((u - 0.52) * 7)
        heel = smooth((cos(2 * theta - 0.7) - 0.80) * 9) * smooth((u - 0.66) * 7)
        polish = sat(0.68 * worn + 0.85 * facet + 0.75 * heel + smooth((u - 0.88) * 7))
        groove = 0 * u
        for i in range(15):
            at = i * 0.4189 + 0.13 * sin(i * 5.1 + side) + 0.10 * sin(4 * u + i)
            broad = 0.042 + 0.026 * (0.5 + 0.5 * sin(i * 3.7 + side))
            reach = 0.66 + 0.30 * sin(i * 2.3 + 0.8 * side)
            groove += (
                (0.60 + 0.40 * sin(i * 4.3))
                * (bump(sin(0.5 * (theta - at)) / broad) ** 0.82)
                * smooth((reach - u) * 5)
            )
        groove *= 1 - 0.56 * polish
        # Oblique battle scratches and small spall chips along the working tip.
        tip_zone = smooth((u - 0.42) * 4.5) * smooth((0.97 - u) * 14)
        tip_scratch = 0 * u
        for idx_sc, (u0_sc, th0_sc, slope_sc, w_sc) in enumerate(
            [
                (0.58, 0.4, 0.28, 0.013),
                (0.67, -0.9, -0.24, 0.011),
                (0.74, 1.3, 0.22, 0.012),
                (0.81, -0.2, -0.20, 0.010),
                (0.86, 0.9, 0.18, 0.010),
                (0.63, 2.3, -0.26, 0.013),
                (0.78, -2.1, 0.24, 0.011),
            ]
        ):
            ang_d = sin(0.5 * (theta - (th0_sc * side + slope_sc * (u - u0_sc) * 6.0)))
            tip_scratch += (
                bump((u - u0_sc - 0.06 * sin(theta * 2 + idx_sc)) / w_sc)
                * smooth((0.45 - abs(ang_d)) * 4.8)
                * (0.68 + 0.32 * sin(idx_sc * 3.1 + side))
            )
        tip_scratch = sat(tip_scratch) * tip_zone
        bands = sample("lambis_shell", 1.5, 11, 16 + 330 * u, 20 + 60 * v)
        chip_base = smooth((k - 1.05) * 1.7) * smooth((u - 0.18) * 10) * (1 - 0.55 * polish)
        tip_chip = (
            smooth((-k - 0.85) * 2.2)
            * smooth((u - 0.52) * 5.0)
            * smooth((0.96 - u) * 14)
        )
        ivory = (
            -0.24 * bump((ring - 0.166) / 0.032)
            - 0.23 * groove
            - 0.12 * split * (1 - 0.60 * polish)
            - 0.12 * tip_scratch
            - 0.12 * tip_chip
            + (0.048 * bands + 0.026 * k + 0.010 * g) * (1 - 0.65 * polish)
            - 0.050 * chip_base
            - 0.030 * facet
        )
        radius *= 1 - 0.085 * facet - 0.055 * heel
        radius += mix(ivory, hull, sheath)
        push = 0.13 * bump((ring - 0.156) / 0.0085)
        scratch = 0 * u
        crevice_grime = sat(
            0.55 * groove + 0.72 * tip_scratch + 0.68 * tip_chip + 0.52 * split * (1 - 0.55 * polish)
        )
        stain = sat(
            1.02
            - 2.6 * (u - 0.15)
            + 0.34 * groove
            + 0.14 * bands
            + 0.12 * k
            + 0.14 * cos(theta * 2 + side)
            - 0.45 * polish
        )
        col = tone(
            [162, 134, 92],
            [220, 204, 166],
            0.52 + 0.13 * k + 0.12 * bands + 0.05 * g - 0.24 * groove,
        )
        col = tone(col, [230, 217, 184], 0.65 * polish * (1 - 0.8 * crevice_grime))
        col = tone(
            col,
            tone([52, 34, 21], [138, 102, 60], 0.45 + 0.15 * k + 0.1 * g + 0.1 * bands),
            stain * 0.86,
        )
        col = tone(col, [44, 30, 19], 0.58 * crevice_grime)
        flesh = tone(
            [39, 22, 16],
            [122, 77, 52],
            0.44 + 0.13 * soft + 0.095 * cell + 0.05 * fine + 0.14 * pleat * lip + 0.12 * fold,
        )
        flesh = tone(
            flesh, [128, 74, 53], sat(0.55 * bump((ring - 0.158) / 0.010) + 0.06 * cell)
        )
        col = tone(col, flesh, sheath)
        rough = 0.56 + 0.04 * k + 0.03 * g - 0.25 * polish + 0.08 * stain + 0.20 * crevice_grime
        rough = mix(
            rough, 0.62 + 0.05 * cell - 0.28 * bump((ring - 0.160) / 0.012), sheath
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
        # Broad, shell-ribbed chitin sensory fan (concept a1/vorlage.webp):
        # 9 radial chitin ribs fanning from the stalk into a thick, slightly
        # frayed and notched rim, with recessed darker chitin-amber webbing.
        s_lat = cos(theta)
        blade = smooth((u - 0.22) * 8.5)
        fan_ang = np.arctan2(s_lat * (0.45 + 0.55 * blade), np.maximum(u - 0.14, 0.05))
        rays = 0 * u
        for ray_a in np.linspace(-1.05, 1.05, 9):
            wobble = 0.045 * sin(u * 6.5 + ray_a * 4.0 + side)
            rays = np.maximum(
                rays, bump((fan_ang - ray_a - wobble) / (0.046 + 0.016 * (1 - u)))
            )
        # Thick peripheral border frame around the fan margin.
        rim_side = smooth((abs(s_lat) - 0.80) * 6.5)
        rim_tip = smooth((u - 0.86) * 9.0)
        rim_bead = np.maximum(rim_side, rim_tip) * blade
        structure = sat(np.maximum(rays * blade * smooth((0.91 - u) * 10), rim_bead))
        # Gentle, fold-free worn notches & frayed edge along the fan silhouette
        # (smooth cos(theta) weighting prevents theta-reversal along thin edges).
        u_fray = smooth((u - 0.36) * 5.0) * smooth((0.92 - u) * 10.0)
        fray = (
            0.014 * sin(14 * u + 0.7 * side)
            + 0.009 * sin(22 * u - 1.4 * side)
            + 0.008 * sin(3 * theta + 4 * u)
        ) * u_fray
        notch = (
            0.034 * bump((u - 0.68) / 0.095) * (0.5 + 0.5 * s_lat * side)
            + 0.028 * bump((u - 0.54) / 0.090) * (0.5 - 0.5 * s_lat * side)
        ) * u_fray
        radius = radius * (1.0 + fray - notch)
        ra = radius
        # Thick stalk -> recessed thin membrane between bold raised chitin ribs
        # and a thickened rolled rim bead.
        stalk_rb = 1.45 * sat(1 - u * 3.1)
        inner_blade = blade * smooth((0.86 - abs(s_lat)) * 6.0)
        web_rb = 0.32 + 0.44 * rays * inner_blade + 0.30 * rim_bead + 0.018 * k * inner_blade
        rb = (stalk_rb + web_rb) * smooth((1.04 - u) * 7.5)
        rb = mix(rb, 0.34, smooth((u - 0.94) * 16))
        ra = mix(
            ra,
            curve(u, [1.75, 1.52, 2.85, 8.6, 12.2, 13.0, 11.6, 8.4, 2.8]),
            smooth((u - 0.94) * 16),
        )
        # Bone/chitin-coloured ribs and rim matching the carapace, darker warm
        # chitin-amber membrane recessed between them (not a bright orange leaf).
        web_col = tone(
            [44, 28, 18],
            [116, 72, 34],
            0.22 + 0.44 * u + 0.14 * k + 0.08 * g,
        )
        rib_col = tone(
            [118, 98, 72],
            [184, 162, 126],
            0.42 + 0.18 * u + 0.16 * k + 0.08 * g - 0.20 * rim_bead * sat(-k),
        )
        col = tone(web_col, rib_col, sat(0.88 * structure + 0.55 * (1 - blade)))
        col = tone(col, [48, 33, 22], sat(0.45 * bump((structure - 0.28) / 0.12) * blade))
        col = tone(col, [62, 46, 32], sat(0.55 * notch / 0.095))
        rough = 0.49 + 0.18 * structure + 0.05 * g + 0.04 * k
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
        # Transition briskly from the socket cutout into the thick folded sheath
        # (tusk) or broad ribbed stalk (fan) without a smooth boxy stub.
        t = smooth(u * (15 if tusk else 9))
        start = base[None] + (axis if tusk else vec(0, u * 19, u * 9))
        p = mix(start, p, t[..., None])
    if not tusk and not fan:
        # Ease tight ring corners. Wrap three turns so the seam stays smooth.
        ring_p = np.concatenate([p[:, :-1], p[:, :-1], p[:, :-1]], 1)
        turn_n = p.shape[1] - 1
        ring_p = cv2.GaussianBlur(ring_p, (0, 0), 0.55 * S)[:, turn_n : 2 * turn_n + 1]
        ease = smooth(u * 9) * (1 - smooth((u - 0.22) * 5))
        p = mix(p, ring_p, 0.85 * ease[..., None])
    if tusk:
        # Seam-safe local relax opens any isolated folded high-res cell without
        # touching the socket ring p[0], tip ring p[-1] or seam p[:, 0]==p[:, -1].
        pad_n = 4
        wrapped = np.concatenate([p[:, -1 - pad_n : -1], p, p[:, 1 : 1 + pad_n]], 1)
        p = relax(wrapped)[:, pad_n : -pad_n].copy()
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


def crust(x, sy, z, n, k, side, tip):
    """Pitted chitin plates with flaking calcified crust in true 3D centimetres.
    Strictly triplanar coordinates eliminate all stretching and wood/fur strands."""
    broad = tri3d("rock_07", 5.5, 36, x, sy, z, n, 10.0, 60 + 19 * k, 40)
    rock = tri3d("rock_boulder_cracked", 1.8, 26, x, sy, z, n, 18.0, 210, 160 + 29 * k)
    chip = tri3d("rock_boulder_cracked", 0.65, 5.5, x, sy, z, n, 24.0, 500, 90 + 17 * k)
    shell = tri3d("lambis_shell", 1.5, 13, x, sy, z, n, 9.0, 25, 20 + 23 * k)
    cloud = tri3d("coral_ground_02", 12, 54, x, sy, z, n, 11.0, 70, 120 + 31 * k)
    pits, granule, _ = chitin_pores_3d(x, sy, z, n, k + 2)
    # Blocky, staggered overlapping chitin plates (coconut-crab / beetle inspired).
    # Flow runs mainly along x with gentle curvature in true sy, never sheared by z.
    flow = (
        x
        + 0.12 * (sy * sy) / 14.0
        + 1.15 * sin(0.24 * sy + k * 1.7)
        + 0.75 * broad
        + 0.28 * rock
        + 0.07 * chip
    )
    phase = flow / 4.2
    order = np.floor(phase)
    f = phase - order
    dice = (sin(order * 127.1 + 31.7 * k) * 43758.55) % 1
    seg = smooth(
        0.30
        + 0.72 * sin(0.32 * sy + order * 3.1 + 0.65 * broad)
        + 0.35 * rock
        + 0.25 * cloud
    )
    # Clean terraced plate step: flat-topped plate breaking sharply at f->1.
    ramp = (0.35 + 0.65 * f) * smooth((1 - f) * 10.0) * smooth(f * 7.0)
    ledge = (0.18 + 0.32 * dice**1.3) * seg * ramp
    lip = seg * (0.35 + 0.65 * dice) * bump((f - 0.88) / 0.075)
    # Calcified crust forms thick, crisp, flaky islands in sheltered zones and
    # spalls off cleanly towards exposed ridges and the rostrum.
    stay = (
        0.28
        + 0.66 * cloud
        + 0.38 * broad
        + 0.24 * rock
        + 0.14 * chip
        + 0.16 * (0.5 - f) * seg
        - 1.80 * tip
    )
    cover = smooth(stay * 4.2)
    border = bump((stay - 0.02) / 0.075)
    # Triplanar mud cracks in true cm so fissures never stretch along the slope.
    wx, wy, wz = n[..., 0] ** 4, n[..., 1] ** 4, n[..., 2] ** 4
    inv = 1.0 / (wx + wy + wz + 1e-8)
    mc = source("mud_cracked_dry_03")
    crack = (
        (
            wz * remap(mc, 90 + 21 * x, 60 + 21 * sy)
            + wy * remap(mc, 190 + 21 * x, 110 + 21 * z)
            + wx * remap(mc, 290 + 21 * sy, 160 + 21 * z)
        )
        * inv
        / 65535.0
    )
    gap = smooth((0.325 - crack) * 9.5) * cover * smooth(0.32 + 0.85 * cloud + 0.45 * broad)
    spall = smooth((-chip - 0.78) * 2.2) * (1 - cover)
    h = (
        0.38 * cover
        + ledge
        + 0.075 * rock
        + 0.08 * broad
        + 0.045 * shell
        + 0.032 * chip
        + 0.055 * granule * (0.45 + 0.55 * cover)
        - 0.20 * gap
        - 0.34 * pits * (1 - 0.65 * cover)
        - 0.095 * spall
    )
    # Dark earthy beetle chitin; pits rely on true geometric depth + subtle dust,
    # never bright painted dots.
    chitin = tone(
        [44, 34, 27],
        [98, 76, 54],
        0.44 + 0.16 * rock + 0.10 * shell + 0.07 * granule + 0.18 * lip - 0.16 * spall,
    )
    chitin = tone(chitin, [34, 25, 19], sat(0.45 * pits))
    chitin = tone(chitin, [122, 110, 88], sat(0.22 * pits * (0.3 + 0.7 * granule)))
    chalk = tone(
        [124, 112, 90],
        [170, 158, 128],
        0.48 + 0.14 * rock + 0.16 * cloud + 0.09 * granule + 0.15 * lip,
    )
    c = tone(chitin, chalk, cover * sat(0.80 + 0.12 * cloud + 0.08 * rock))
    c = tone(c, [188, 176, 144], sat(0.42 * border * cover + 0.28 * lip * cover))
    c = tone(c, [42, 32, 24], 0.78 * gap)
    c = tone(c, [126, 102, 72], 0.34 * lip * (1 - cover))
    r = (
        0.55
        + 0.31 * cover
        + 0.12 * pits
        + 0.04 * granule
        + 0.03 * rock
        - 0.14 * lip * (1 - 0.65 * cover)
        - 0.08 * spall
    )
    return h, c, r


def tongue_lift(strip):
    # Rises behind the throat ring and ends short of the chin.
    return 1.45 * smooth((strip - 20) / 16) * smooth((71 - strip) / 9)


def rostrum(a, t, yf, zf, n, side, lower):
    """Broad, flat-topped chitin plates with punched 3D pores, flaking chalk crust
    and conchoidal impact chips across Crown tip, anterior Brow and Chin.
    Avoids narrow bark-like ridges in favour of blocky beetle/crab armour."""
    lateral = sin(pi * t)
    sy = side * yf
    rock = tri3d("rock_07", 2.0, 22, a, sy, zf, n, 9.5, 45, 35)
    cracked = tri3d("rock_boulder_cracked", 1.5, 18, a, sy, zf, n, 14.0, 140, 190)
    shell = tri3d("lambis_shell", 2.0, 16, a, sy, zf, n, 8.5, 30, 18)
    cloud = tri3d("coral_ground_02", 10, 48, a, sy, zf, n, 11.0, 75, 130)
    pits, granule, _ = chitin_pores_3d(a, sy, zf, n, 6 if not lower else 9)
    end = 60.5 if lower else 71.5
    dorsal = 1.0 if lower else smooth((0.54 - t) * 8.0)
    # Clean, low-wobble transverse plate flow so anterior Crown forms broad
    # blocky armour slabs instead of longitudinal bark grooves.
    flow = a + 0.08 * (sy * sy) / 12.0 + 0.35 * sin(0.24 * sy) + 0.28 * cracked + 0.20 * shell
    rim = (
        (end - (12.5 if lower else 18.0))
        + (0.0 if lower else 2.4 * (1 - dorsal))
        + lateral * (0.65 * sin(4.5 * t + 0.6 * side) + 0.35 * rock)
    )
    cap = smooth((flow - rim) / 0.65)
    rim_step = smooth((rim + 0.35 - flow) / 0.65) * smooth((flow - rim + 3.4) / 1.8)
    rim_edge = bump((flow - rim - 0.25) / 0.72)
    step = 0 * a
    step_lip = 0 * a
    # Four broad, flat-topped shingled armour slabs (instead of 7 narrow ridges).
    terraces = (
        [
            (2.2, 0.36, 2.8),
            (5.8, 0.44, 3.0),
            (9.4, 0.34, 2.5),
        ]
        if lower
        else [
            (2.4, 0.46, 3.4),
            (6.8, 0.56, 3.6),
            (11.4, 0.48, 3.2),
            (15.6, 0.36, 2.4),
        ]
    )
    for idx_s, (c_off, h_s, run) in enumerate(terraces):
        z_t = (
            flow
            - rim
            - c_off
            + lateral * (0.30 * sin(3.5 * t + c_off + 0.8 * side))
            + 0.14 * shell
            + 0.10 * cracked
        )
        present = sat(
            0.62
            + 0.45 * sin(c_off * 1.5 + 0.22 * sy + 1.1 * idx_s)
            + 0.28 * rock
        )
        terrace = smooth(z_t / 0.52) * np.exp(-sat(z_t / run) * 1.25)
        step += 1.25 * h_s * present * terrace
        step_lip += present * bump((z_t - 0.40) / 0.42)
    # Flaking calcified crust islands surviving in sheltered pockets on Crown
    # and anterior Brow (matching the brow carapace look), spalling off near tip.
    crust_stay = (
        0.18
        + 0.68 * cloud
        + 0.42 * rock
        + 0.26 * cracked
        - 1.35 * smooth((a - (end - 8.5)) / 6.5)
    )
    crust_cov = smooth(crust_stay * 4.4) * smooth((end - 3.2 - a) / 2.8) * dorsal
    crust_edge = bump((crust_stay - 0.02) / 0.08) * smooth((end - 3.2 - a) / 2.8) * dorsal
    # Conchoidal spalls and battered impact chips along keel, brow and tip.
    keel = smooth((0.46 - t) * 5.0) if not lower else smooth((t - 0.46) * 5.0)
    spall_field = tri3d("rock_boulder_cracked", 2.0, 14, a, sy, zf, n, 12.0, 95, 240)
    spall = (
        smooth((-spall_field - 0.45) * 2.5)
        * smooth((a - (end - 16.5)) / 3.0)
        * (0.48 + 0.52 * keel)
    )
    crest_zone = (
        bump((t - 0.58) / 0.14) if lower else bump((t - 0.36) / 0.16)
    )
    nick = (
        crest_zone
        * smooth((cracked - 0.35) * 2.0)
        * smooth((a - (end - 15.0)) / 3.0)
    )
    # Blunt battered impact facets, crisp fine micro-pores and oblique wear
    # scratches right across the front beak surface (Main feedback on 06f).
    worn = smooth((a - end + 3.8) / 3.4)
    fine_pits = punctation_3d(a + 0.23, sy - 0.19, zf + 0.31, 0.58, 0.21, seed=8.7)
    beak_scratch = 0 * a
    for sc_a, sc_y, sc_ang, sc_w, sc_len in [
        (end - 5.2, 0.8, 0.55, 0.14, 2.8),
        (end - 3.6, -0.6, -0.48, 0.12, 2.4),
        (end - 2.3, 0.4, 0.72, 0.11, 1.9),
        (end - 6.8, -1.6, 0.38, 0.15, 3.1),
        (end - 4.4, 2.1, -0.62, 0.13, 2.5),
    ]:
        da_s = a - sc_a
        dy_s = sy - sc_y
        u_sc = da_s * cos(sc_ang) + dy_s * sin(sc_ang)
        v_sc = -da_s * sin(sc_ang) + dy_s * cos(sc_ang)
        beak_scratch = np.maximum(
            beak_scratch,
            bump(v_sc / sc_w) * bump(u_sc / sc_len),
        )
    beak_scratch *= smooth((a - (end - 9.0)) / 2.2) * dorsal
    relief = (
        cap
        * (
            0.16
            + step
            + 0.32 * crust_cov
            + 0.055 * rock
            + 0.045 * shell
            + 0.04 * cracked
            + 0.03 * granule * (0.4 + 0.6 * crust_cov)
            - 0.46 * spall
            - 0.36 * nick
            - 0.42 * pits * (1 - 0.62 * crust_cov) * (1 - 0.12 * worn)
            - 0.16 * fine_pits * (1 - 0.75 * crust_cov) * (0.35 + 0.65 * worn)
            - 0.14 * beak_scratch * (1 - 0.65 * crust_cov)
            - 0.20 * rim_edge
        )
        + 0.26 * rim_step * dorsal
    )
    # Dark earthy beetle chitin with flaking dry chalk islands, matching Brow.
    chitin = tone(
        [44, 34, 26],
        [100, 79, 56],
        0.44 + 0.16 * rock + 0.12 * cracked + 0.08 * shell + 0.26 * step_lip,
    )
    chitin = tone(
        chitin,
        [30, 22, 16],
        sat(0.48 * pits + 0.36 * fine_pits * worn + 0.42 * beak_scratch),
    )
    chitin = tone(
        chitin,
        [140, 128, 104],
        sat(0.18 * pits * (0.3 + 0.7 * granule) + 0.34 * rim_edge + 0.14 * granule),
    )
    chitin = tone(
        chitin,
        [144, 122, 92],
        sat(0.44 * worn + 0.34 * step_lip + 0.18 * crest_zone * cap),
    )
    chitin = tone(chitin, [34, 25, 19], sat(0.62 * spall + 0.45 * nick))
    chalk = tone(
        [124, 112, 90],
        [170, 158, 128],
        0.48 + 0.14 * cracked + 0.16 * cloud + 0.09 * granule + 0.15 * step_lip,
    )
    chitin = tone(chitin, chalk, crust_cov * sat(0.80 + 0.12 * cloud + 0.08 * rock))
    chitin = tone(chitin, [188, 176, 144], sat(0.42 * crust_edge * crust_cov))
    rough = (
        0.58
        + 0.28 * crust_cov
        + 0.05 * rock
        + 0.14 * pits * (1 - 0.5 * crust_cov)
        + 0.08 * rim_edge
        - 0.15 * worn
        - 0.12 * step_lip * (1 - 0.6 * crust_cov)
        - 0.08 * spall
    )
    return relief, chitin, rough, cap


def relax(p):
    """Open the few folded cells at broken ledges. Rails remain untouched.
    Blur sigmas adapt to local step ratio so transverse ledges aren't smeared."""
    du = np.linalg.norm(np.diff(p, axis=0), axis=-1).mean() + 1e-6
    dv = np.linalg.norm(np.diff(p, axis=1), axis=-1).mean() + 1e-6
    sx = float(np.clip(1.6 * np.sqrt(du / dv), 0.9, 2.4))
    sy = float(np.clip(1.6 * np.sqrt(dv / du), 0.9, 2.4))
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
        p = mix(p, cv2.GaussianBlur(p, (0, 0), sigmaX=sx, sigmaY=sy), mask[..., None])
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
        base_surface = vec(x, y, z)
        base_n = unit(np.cross(*np.gradient(base_surface, axis=(0, 1))))
        order = (
            [0, 0.27, 0.39, 0.61, 1] if lower else [0, 0.23, 0.47, 0.69, 0.81, 0.94, 1]
        )
        t = mix(order[i], order[i + 1], v)
        if (base_n * vec(0 * y, sin(pi * t), cos(pi * t))).sum() < 0:
            base_n = -base_n
        margin = smooth(np.minimum(v, 1 - v) * 10) * smooth(np.minimum(u, 1 - u) * 18)
        a = x - 42
        q = sat(sin(pi * v))
        holes = []
        append = []
        mat = name
        if name in ["Crown", "Brow", "Cheek", "Chin", "Mandible"]:
            k = {"Crown": 1, "Brow": 2, "Cheek": 3, "Chin": 4, "Mandible": 5}[name]
            h, c, r, loss = armour(a, side * y, z, base_n, u, v, k, side)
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
                seam_fade = smooth((0.992 - v) * 28)
                z += (
                    w
                    * (
                        0.102 * sat(1 - v) * bump(v / 0.26)
                        + 0.08 * q
                        - 0.058 * bump((v - 0.93) / 0.06)
                    )
                    + h * seam_fade
                )
                # The largest overlapping growths change the crest in silhouette.
                for origin, width, lift in [
                    (17.7, 4.2, 2.4),
                    (26.1, 4.1, 3.6),
                    (37.9, 5.2, 2.5),
                    (54.6, 5.2, 0.75),
                ]:
                    gap = a - origin - (6.2 + 0.52 * side) * v**1.3 + 0.17 * soft
                    boss = bump(gap / np.where(gap < 0, 1.31, width)) * bump(
                        (v - 0.44) / 0.323
                    )
                    z += margin * (lift * boss - 0.52 * bump((gap + 1.68) / 0.69) * q)
                    c = tone(c, [196, 174, 132], 0.26 * boss)

                z += w * 0.058 * bump((v - 0.93) / 0.06) * v**18
            elif name == "Brow":
                lip = smooth((v - 0.78) * 5.5)
                seam_fade = smooth((v - 0.008) * 28)
                y += w * (0.219 * q**0.86 + 0.069 * bump((v - 0.73) / 0.177)) * smooth(
                    (1 - v) * 12
                ) + h * seam_fade * (0.61 + 0.69 * v)
                z += q * (0.127 * w) + h * seam_fade * 0.03 * (
                    1 - 0.85 * smooth((v - 0.7) * 7)
                )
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
                    (57.2, 3.2, 1.75),
                    (63.4, 2.6, 1.15),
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
                    z -= 1.31 * margin * smooth((0.992 - v) * 32) * joint * smooth((0.91 - u) / 0.06)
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
                r = 0.34 + 0.03 * cell + 0.02 * fine
                mat = "Gum"
                for j, k in enumerate(teeth):
                    distance = np.hypot((strip - k) / 3, (v * m - 4) / 3)
                    collar = bump((distance - 1.11) / 0.26) * margin
                    z += sign * 0.102 * collar * (j != 3)
                    c = tone(c, [191, 112, 85], 0.48 * collar)
                    r -= 0.13 * collar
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
        # Blend the rear plates into the thick, terraced chitin of the hooked muzzle.
        tip = smooth((u - 0.875) / 0.125)
        yf = w * sin(pi * t)
        zf = mix(rails[0][1] + (0 if lower else 0.102 * w), rails[-1][1], t)
        # Exact symmetric outward normal of the tapering snout (depends only on u, t).
        # Cap the X tilt gently so steep transverse terraces never fold over X rows.
        dx_du = np.gradient(x, axis=0)
        dx_safe = np.where(abs(dx_du) > 1e-6, dx_du, 1.0)
        dw_dx = np.gradient(w, axis=0) / dx_safe
        dzf_dx = np.gradient(zf, axis=0) / dx_safe
        sn, cn = sin(pi * t), cos(pi * t)
        nx_raw = -dzf_dx * cn - dw_dx * sn * sn
        tip_n = unit(vec(0.24 * np.clip(nx_raw, -0.4, 0.55), sn, cn))
        # This is evaluated after the common rail assignments below.
        p = vec(x, y, z)
        if name == "Cheek":
            # Round the socket into an oval and wrap it in thick wrinkled skin
            # folds so no smooth boxy carapace pedestal remains behind the sheath.
            s = (strip - 73.5) / 8.5
            t0 = (v * 15 - 7.5) / 5.5
            radius = np.maximum(abs(s), abs(t0))
            el_r = np.hypot(s, t0)
            rounded = (
                0.75
                * (1 - radius / np.maximum(el_r, 0.001))
                * smooth((1.33 - radius) * 3)
            )
            p[:, :, 0] -= s * rounded * 5.0
            p[:, :, 2] -= t0 * rounded * (z1 - z2) * 5.5 / 15
            ang_s = np.arctan2(t0, s)
            s_soft, s_cell, s_fine = hide(a * 0.9, 14 * v, side + 4)
            ring_skin = bump((el_r - 1.18) / 0.34) * smooth((el_r - 0.92) / 0.12)
            # Thick radial skin wrinkles fading smoothly to 0 right at the cutout rim.
            sock_wrinkle = (
                0.55
                + 0.26 * sin(11 * ang_s + 1.4 * sin(3 * ang_s + side) + 0.45 * s_soft)
                + 0.18 * sin(el_r * 19.0 + 0.6 * s_soft)
                + 0.10 * s_soft
                + 0.07 * s_cell
            )
            p[:, :, 1] += ring_skin * sock_wrinkle * margin
            skin_mask = smooth((1.48 - el_r) / 0.38)
            sock_col = tone(
                [39, 22, 16],
                [120, 76, 51],
                0.42 + 0.14 * s_soft + 0.10 * s_cell + 0.06 * s_fine,
            )
            c = tone(c, sock_col, sat(0.88 * skin_mask))
            r = mix(r, 0.61 + 0.05 * s_cell, sat(0.85 * skin_mask))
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
        relief, horn_c, horn_r, cap = rostrum(a, t, yf, zf, tip_n, side, lower)
        # Keep full dorsal/lateral rostrum relief on Crown/Brow and Chin/Mandible.
        # Shift the onset smoothly forward across t=0.40..0.52 so the main eye
        # on Temple (ends near strip 91) is untouched while shared rails stay smooth.
        under = (
            smooth((t - 0.42) / 0.14) if lower else smooth((0.66 - t) / 0.16)
        )
        start_strip = (
            54.0
            if lower
            else mix(80.0, 94.5, smooth((t - 0.40) / 0.11))
        )
        reach = smooth((strip - start_strip) / 6.0)
        end_taper = smooth((1 - u) * (54 if lower else 68))
        push = relief * reach * under * end_taper
        push = np.maximum(push, -0.24 * w)
        p = p + push[..., None] * tip_n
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
            beak = smooth((strip - (58 if lower else 80)) / (16 if lower else 22))
            p = relax(p)
            base_p = cv2.GaussianBlur(p, (0, 0), 0.42 * S)
            normal = unit(np.cross(*np.gradient(base_p, axis=(0, 1))))
            if (normal * vec(0 * y, sin(pi * t), cos(pi * t))).sum() < 0:
                normal *= -1
            h2, c2, r2 = crust(a, side * p[:, :, 1], p[:, :, 2], normal, k, side, beak)
            edge = smooth(
                (np.minimum(v, 1 - v) - (0.014 if name in ("Crown", "Brow") else 0.0))
                * (15 if name == "Brow" else 8)
            )
            edge *= smooth(np.minimum(u, 1 - u) * 24) * (1 - neck)
            if name == "Cheek":
                edge *= smooth((0.955 - u) / 0.045)
            for x0, x1, y0, y1b in holes:
                # Sockets own their rim, so the relief fades out towards it.
                du = np.maximum(x0 - strip, strip - x1)
                dv = np.maximum(y0 - v * m, v * m - y1b)
                edge *= smooth(np.maximum(du, dv) / 1.7)
            edge *= 1 - 0.8 * loss
            p = p + normal * ((h2 - 0.14) * edge * (1 - 0.88 * cover))[..., None]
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
