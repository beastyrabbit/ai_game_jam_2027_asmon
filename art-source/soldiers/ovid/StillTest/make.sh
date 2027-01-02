#!/bin/bash
# Keep intermediates out of the repository. Never reuse a previous UV or AO cache.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "${1:?empty output folder required}"
out="$(cd "$1" && pwd)"
if [ -n "$(ls -A "$out")" ]; then echo "Use an empty folder" >&2; exit 1; fi
for step in reduce layout export bake maps lights proof; do
    nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P "$here/$step.py" -- "$out"
done
nice -n 15 python3 "$here/budget.py" "$out"
bash "$here/gallery.sh" "$out"
