from math import sin, cos


def ground(x, y):
    channel = x - 44 * sin(y / 103) - 0.09 * y
    d = (
        abs(channel)
        - 95
        - 27 * cos(y / 93)
        - 17 * sin(x / 48 + y / 39)
        - 9 * sin(y / 18 + x / 36)
    )
    return (
        min(d * 0.35, 36)
        + min(1, max(d / 100, 0))
        * (9 * sin(x / 97) + 11 * sin(y / 78) + 4 * cos(y / 21 + x / 25))
        + 2.6 * sin(y / 13 + x / 19)
        + 1.4 * cos(y / 5 - x / 7)
    )
