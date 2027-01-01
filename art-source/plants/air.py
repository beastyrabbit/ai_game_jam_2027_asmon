"""Centred airborne meshes. Distances in m here, in cm in the flight table."""

folder = out / "Luft"
folder.mkdir(exist_ok=True)
motion = {}


def particle(key, s, source, **values):
    name = "SM_Luft_" + key
    group, _ = export(name, [s], folder)
    group.location.x = (len(motion) - 1) * 35
    motion[name] = dict(source=source, pivot_cm=[0, 0, 0], **values)


s = Shape(0)
for i in range(3):

    def shell(t, u):
        a = (i - 1) * 1.32 + 0.69 * u + 0.42 * t
        r = 0.043 * (0.08 + sin(pi * t) ** 0.68) + 0.027 * t**4
        return V(
            (
                r * cos(a) - 0.024,
                r * sin(a),
                0.154 * (t - 0.5) - 0.021 * t**4 * (i % 2 + 0.35 * u * u),
            )
        )

    ts = grid(5)
    s.strip(
        [
            [
                s.point(shell(t, u), 1, (u + 1) * 0.5, t, abs(2 * t - 1))
                for u in (-1, 0, 1)
            ]
            for t in ts
        ]
    )
    s.tube(
        [shell(t, 0) for t in ts],
        [0.0014] * (len(ts)),
        3,
        1,
        wind=[abs(2 * t - 1) for t in ts],
    )
# Fixed middle ring for bending.
s.wind = [(max(0, (w - 0.201) / 0.799), g, b, a) for w, g, b, a in s.wind]
particle(
    "Haut",
    s,
    1,
    anchor="Harz",
    release_interval_s=[15, 43],
    lifetime_s=[6, 11],
    fall_cm_s=[26, 57],
    spin_deg_s=[-85, 85],
    fold_deg=27,
    fold_hz=0.8,
    wind_fraction=0.86,
    stop_on=["root", "water"],
    rest_s=2,
)
s = Shape(0)
s.tube([Z * z for z in (-0.014, 0, 0.014)], [0.002, 0.009, 0.002], 5)
for sign in (-1, 1):
    s.strip(
        [
            [
                s.point(
                    V(
                        (
                            -0.23 * t,
                            0.039 * sign * t
                            + 0.017 * sin(6 * t)
                            + u * 0.005 * (1 - 0.83 * t),
                            0.021 * sin(7 * t + sign) * t,
                        )
                    ),
                    6,
                    0.68 + 0.012 * u,
                    0.47 + 0.02 * t,
                    t,
                )
                for u in (-1, 1)
            ]
            for t in grid(8)
        ]
    )
particle(
    "Faden",
    s,
    5,
    anchor="Schleier",
    release_interval_s=[9, 26],
    lifetime_s=[4, 9],
    forward="+X",
    fall_cm_s=[3, 9],
    wind_fraction=0.93,
    tail_lag_s=[0.12, 0.28],
    shelter_pause_s=[0.4, 1.3],
    player_radius_cm=110,
    side_cm_s=82,
    lift_cm_s=56,
)
s = Shape(0)
for p in (Z, -Z, ray(0), ray(tau / 3), ray(2 * tau / 3)):
    s.point(p * 0.0038, 8, 0.35, 0.55)
for i in range(3):
    j = 2 + (i + 1) % 3
    s.faces.extend([(0, i + 2, j), (1, j, i + 2)])
particle(
    "Spore",
    s,
    23,
    anchor="Funkenmoos",
    trigger="brush",
    burst=[5, 11],
    burst_s=0.16,
    cooldown_s=6,
    lifetime_s=[0.6, 1.45],
    horizontal_cm_s=[45, 120],
    lift_cm_s=[9, 33],
    gravity_cm_s2=42,
    wind_fraction=0.28,
    max_travel_cm=210,
)
write(
    folder / "Bewegung.json",
    dict(
        max_active_sources=3,
        max_view_distance_cm=2300,
        exclude=["enemy", "objective", "attack_warning"],
        meshes=motion,
    ),
)
write(docs / "Luft.json", report)
material()
save_scene("Luft.blend", (0, 0, 0), 120)
