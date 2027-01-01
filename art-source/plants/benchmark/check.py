"""Read back all LOD groups, material slots and placement budgets."""

folder = src.parent / "export/plants/benchmark"
bench = json.loads((docs / "wald.json").read_text())
models = json.loads((docs / "nahmodelle.json").read_text())
for name, info in bench.items():
    check(folder / (name + ".fbx"), info)
plan = json.loads((folder / "wald.json").read_text())
trees = plan["instances"]
assert len(trees) == 200
assert len({(t["root"], t["crown"]) for t in trees}) == 9
assert len({tuple(t["cm"]) for t in trees}) == len(trees)
for t in trees:
    assert max(map(abs, t["cm"])) <= 5000 and t["cm"][2] == 0 and t["scale"] > 0
for t in trees:
    assert all(
        sum((u - v) ** 2 for u, v in zip(t["cm"], other["cm"])) >= 470**2
        for other in trees
        if other != t
    )
for file in [
    plan["trunk"],
    *plan["roots"],
    *plan["crowns"],
    plan["impostor"]["mesh"],
    plan["impostor"]["atlas"],
    plan["nanite"]["placements"],
]:
    assert (folder / file).is_file()
for root in plan["roots"]:
    for crown in plan["crowns"]:
        trio = [
            models[Path(plan["trunk"]).stem],
            models[Path(root).stem],
            bench[Path(crown).stem],
        ]
        totals = [sum(m["triangles"][i] for m in trio) for i in range(4)]
        print(root, crown, totals)
        assert all(t <= cap for t, cap in zip(totals, [120000, 40000, 12000, 3000]))
assert bench["SM_Wald_Bild"]["triangles"] == [2]
materials = json.loads((folder / "material.json").read_text())
for mat in materials.values():
    for key in ("base", "normalDX", "control"):
        if key in mat:
            assert (folder / mat[key]).is_file()
from math import atan2, cos, sin, tau

for pair in range(9):
    for h in range(16):
        for offset in (0, 0.5, 0.999):
            a = (h + offset) * tau / 16
            frame = (atan2(sin(a), cos(a)) / tau % 1) * 16
            for index in (int(frame) % 16, (int(frame) + 1) % 16):
                row, col = divmod(pair * 16 + index, 12)
                assert 0 <= row < 12 and 0 <= col < 12
            assert abs((frame - h - offset + 8) % 16 - 8) < 1e-5
print("Benchmark OK")
