"""Reference selection in tree-local centimetres. -1 hides an attachment."""

from math import dist


def choose(data, camera, wood_lod):
    distances = [dist(camera, row["cm"]) for row in data["sockets"]]
    levels = [-1] * len(distances)
    if wood_lod >= 3:
        return levels
    near, middle, far = data["distance_cm"]
    for rank, i in enumerate(sorted(range(len(distances)), key=distances.__getitem__)):
        d = distances[i]
        if d < near and rank < data["max_lod0"] and wood_lod == 0:
            levels[i] = 0
        elif d < middle:
            levels[i] = max(1, wood_lod)
        elif d < far:
            levels[i] = 2
    return levels


if __name__ == "__main__":
    from pathlib import Path
    import json

    folder = Path(__file__).resolve().parents[2] / "export/plants/waldholz"
    for path in folder.glob("*-Auflage.json"):
        data = json.loads(path.read_text())
        for i, row in enumerate(data["sockets"]):
            camera = row["cm"]
            levels = choose(data, camera, 0)
            assert levels[i] == 0 and levels.count(0) == 1
            for lod in (1, 2, 3):
                assert all(x == -1 or lod <= x <= 2 for x in choose(data, camera, lod))
        assert set(choose(data, (0, 0, 5000), 0)) == {-1}
        print(path.stem, len(data["sockets"]))
