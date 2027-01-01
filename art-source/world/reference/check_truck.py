"""Measure the six rolling tyres and the actual steering clearance after FBX import."""

import sys
from math import radians
from pathlib import Path

import numpy as np
from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).parent))
from check_drop import common, read, rigid, tree


def check():
    common.reset()
    src = Path(common.EXPORT) / "outlook"
    rig = read(src / "szene.json")["vehicle"]
    bodies = rigid(src, rig["body"])
    wheels = rigid(src, rig["wheel"])
    for lod, ((body, shell), (rim, faces)) in enumerate(
        zip(bodies, wheels, strict=True)
    ):
        radius = np.hypot(rim[:, 0], rim[:, 2])
        assert abs(radius.max() - 74.3) < 0.02
        assert abs(rim[:, 0].max() + rim[:, 0].min()) < 0.02
        # The hub intentionally encloses the end of the axle.
        axle = np.zeros(len(shell), dtype=bool)
        for wheel in rig["wheels"]:
            x, _, z = wheel["cm"]
            r = np.hypot(body[:, 0] - x, body[:, 2] - z)
            axle |= np.isclose(r, 15.6, atol=0.01)[shell].all(axis=1)
        assert axle.any()
        shell = shell[~axle]
        hull = tree(body, shell)
        tested = 0
        for wheel in rig["wheels"]:
            pos = np.array(wheel["cm"]) * [1, -1, 1]
            for turn in range(-35, 36, 5) if wheel["steerable"] else [0]:
                yaw = Matrix.Rotation(-radians(wheel["yaw"] + turn), 3, "Z")
                for pitch in range(0, 30, 5):
                    rotation = yaw @ Matrix.Rotation(radians(pitch), 3, "Y")
                    surface = tree(rim @ np.array(rotation).T + pos, faces)
                    contacts = hull.overlap(surface)
                    assert not contacts, (
                        lod,
                        pos,
                        turn,
                        pitch,
                        body[shell[contacts[0][0]]],
                    )
                    tested += 1
        print("Tyre clearance", lod, tested, flush=True)


if __name__ == "__main__":
    check()
