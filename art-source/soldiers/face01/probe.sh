#!/bin/bash
# From the project root. Keep generated files separate from the checked release.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "${1:?output directory required}"
out="$(cd "$1" && pwd)"
for step in build check; do
    nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P "$here/$step.py" -- "$out"
done
for view in f m f_alt m_alt f_shape m_shape profile helmet; do
    nice -n 15 cwebp -quiet -q 95 -metadata none "$out/$view.png" -o "$out/face01-$view.webp"
done
