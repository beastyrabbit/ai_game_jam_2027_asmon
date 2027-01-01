"""Rebuild common, reusable colour and control sheets in a clean scratch tree."""

import shutil
import subprocess
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
repo = here.parents[2]
work = Path(sys.argv[1]).resolve()
if work.is_relative_to(repo):
    raise ValueError("Choose a scratch directory outside the project")
photos = work / "ready/fotos"
shutil.copytree(repo / "art-source/export/world/fotos", photos, dirs_exist_ok=True)
subprocess.run([sys.executable, here.parent / "stock.py", photos], check=True)
shutil.copytree(photos, work / "after/fotos", dirs_exist_ok=True)
subprocess.run([sys.executable, here / "wear.py", work], check=True)
