"""Read the base and additional construction entries without changing either source."""

from pathlib import Path
import gzip, json, sys


def catalog(folder):
    base = json.loads((folder / "plants.json").read_text())
    more = json.loads(gzip.decompress((folder / "variants.json.gz").read_bytes()))
    assert not base.keys() & more.keys()
    entries = base | more
    assert (
        len(entries) == 140 and sum(r["number"] <= 10 for r in entries.values()) == 80
    )
    for name, r in entries.items():
        assert (folder / "far" / (r["far"] + ".fbx")).is_file()
        assert r["height_cm"] > 0
        for p in r["parts"]:
            assert (folder / "parts" / (p["mesh"] + ".fbx")).is_file()
            assert min(p["scale"]) > 0
            if p.get("kind") == "Harz":
                assert p["pivot_cm"] == p["cm"] and p["suspension_cm"] > 0
    return entries


if __name__ == "__main__":
    entries = catalog(Path(__file__).resolve().parents[1] / "export/plants")
    json.dump(entries, sys.stdout, ensure_ascii=False, separators=(",", ":"))
