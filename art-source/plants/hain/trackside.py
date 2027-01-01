"""Low foliage inside the old wide road reserve. Local offset follows the footpath."""


def undergrowth(lo, hi, width, pos, vertex, face, vs, rng):
    rand = rng.uniform
    for side in (-1, 1):
        for j in range(round((hi - lo) * 9)):
            s = rand(lo, hi)
            reach = rand(0, 1) ** 1.5
            x = side * (width(s) + 0.13 + reach * 2.7)
            origin = pos(s, x, -0.032)
            angle = rand(0, 2 * pi)
            size = rand(0.27, 0.65) + reach * rand(0.45, 1.8)
            color = rng.choice(
                (
                    (0.123, 0.188, 0.044),
                    (0.094, 0.167, 0.063),
                    (0.041, 0.108, 0.063),
                    (0.19, 0.23, 0.065),
                    (0.21, 0.091, 0.04),
                )
            )
            for q in range(rng.randint(6, 12)):
                angle += 2.4
                d = V((cos(angle), sin(angle), 0))
                # Keep the central 65 cm tread clear even on a bend.
                length = size * rand(0.51, 1.08)
                u = d * min(length * 0.57, max(0.04, abs(x) - 0.335))
                w = V((-d.y, d.x, 0)) * min(length * rand(0.041, 0.145), 0.17)
                up = V((0, 0, length))
                mid = origin + u * 0.48 + up * 0.78
                k = len(vs)
                for point, tone in [
                    (origin, 0.21),
                    (mid - w, 0.66),
                    (mid + up * 0.044, 0.98),
                    (mid + w, 0.78),
                    (origin + u + up * rand(0.49, 1.12), 1.27),
                ]:
                    vertex(point, tuple(c * tone for c in color))
                face((k, k + 1, k + 2))
                face((k, k + 2, k + 3))
                face((k + 1, k + 4, k + 2))
                face((k + 2, k + 4, k + 3))
