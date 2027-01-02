"""Build the 8 m sample in one clean Blender process. Order fixes the random stream."""

import sys
from importlib import import_module
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
for module in ("road", "trees", "plants", "depot", "verge", "views"):
    print(module, flush=True)
    import_module("breach." + module)
