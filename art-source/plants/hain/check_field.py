"""Recount the reported camera peaks directly from the shipped patch list."""

from pathlib import Path
import gzip, json

root = Path(__file__).resolve().parents[2] / "export/plants/hain"
sample = json.loads((root / "Kernprobe.json").read_text())
data = json.loads(gzip.decompress((root / "Kernflecken.json.gz").read_bytes()))
assert len(data["rows"]) == sample["patches"]
assert not any(sample["violations"].values()) and not any(
    sample["baseViolations"].values()
)
for q, tier in enumerate(sample["tiers"]):
    for key in ("cmPeak", "cmPeakWithBase"):
        both = key.endswith("Base")
        count = sample["base"] if both else 0
        px, py = [round(v * 100) for v in tier[key]["at"]]
        total = 0
        for x, y, i, yaw in data["rows"]:
            t = data["templates"][i]
            n = sum(m[-1] <= q for m in t["members"])
            total += n
            d2 = (x - px) ** 2 + (y + py) ** 2
            group = t["rangeIndex"]
            if d2 <= (100 * data["rangeM"][group][q]) ** 2:
                count += n
            elif both and d2 <= (100 * data["farM"][group][q]) ** 2:
                count += 1
        assert (
            count == tier[key]["count"]
            and count <= tier["withBaseUpper" if both else "upper"]
        )
        assert total == tier["total"]
        print(q, key, count)
