"""Wheel centres shared by the height bake and the roadside scatter."""

import numpy as np


def wheel_offset(x, y):
    return abs(x - 0.09 - 0.29 * y - 0.08 * np.sin(2 * y)) - 0.72


def clearance(x, y):
    return np.clip((abs(wheel_offset(x, y)) - 0.20) / 0.105, 0, 1)
