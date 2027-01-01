"""Small grove formation after ground cover, preserving paths and the arch view."""


def regroup():
    rnd = Random(16319)
    anchors = [i for i, row in enumerate(layout) if row["mesh"] in forms]
    rnd.shuffle(anchors)

    def protected(u, v):
        return hypot(u + 32.5, v + 132.6) < 54 or (
            -102 < u < 32 and -239 < v < -85 and abs(u + 40) < 15
        )

    candidates = []
    proposals = []
    leaders = []
    for j in anchors:
        x0, y0, r0, t0 = old[j]
        if protected(x0, y0):
            continue
        family = layout[j]["mesh"]
        if rnd.random() < 0.39 or not leaders:
            leaders.append(j)
            target = rnd.uniform(1.24, 1.79)
            proposals.append(
                (j, [(x0, y0, k) for k in (target, (target + 1) / 2, 1.03)])
            )
        else:
            options = []
            for leader in sorted(
                leaders, key=lambda idx: hypot(old[idx][0] - x0, old[idx][1] - y0)
            )[:3]:
                a, b, rad, _ = old[leader]
                if hypot(x0 - a, y0 - b) > 70:
                    continue
                for _ in range(7):
                    k = rnd.uniform(0.48, 0.93)
                    angle = rnd.random() * 2 * pi
                    reach = (rad * 1.22 + r0 * k) * rnd.uniform(0.69, 0.92)
                    u, v = (
                        round(a + reach * cos(angle), 2),
                        round(b + reach * sin(angle), 2),
                    )
                    if abs(u) < 202 and -500 < v < 302 and not protected(u, v):
                        options.append((u, v, k))
            options.append((x0, y0, rnd.uniform(0.52, 0.92)))
            proposals.append((j, options))
    for j, options in proposals:
        u, v, r0, t0 = old[j]
        h = t0 - terrain.height(u, v)
        for a, b, k in options:
            candidates.append((a, b, r0 * k, terrain.height(a, b) + h * k))
    masks, _ = check(*np.asarray(candidates).T)
    ok = iter(~np.logical_or.reduce(list(masks.values())))
    tested = iter(candidates)
    changes = {}
    for j, options in proposals:
        placed = False
        for u, v, k in options:
            candidate = next(tested)
            if not next(ok) or placed:
                continue
            if any(
                hypot(u - x0, v - y0) < 0.62 * (candidate[2] + rad)
                for idx in anchors
                if idx != j
                for x0, y0, rad, _ in [old[idx]]
            ):
                continue
            if any(
                hypot((u - a - wave * sin(0.22 * (v - b))) / rx, (v - b) / ry) < 1.07
                for a, b, rx, ry, z, wave in pools
            ):
                continue
            placed = True
            old[j] = candidate
            changes[str(j)] = [round(100 * u), round(-100 * v), k]
    masks, _ = check(*np.asarray(old).T)
    assert not any(m.any() for m in masks.values())
    (dest / "Gruppen.json").write_text(
        json.dumps(changes, separators=(",", ":")) + "\n"
    )
    print("Grove adjustments", len(changes), flush=True)


regroup()
