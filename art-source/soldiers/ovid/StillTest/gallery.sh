#!/bin/bash
set -euo pipefail
out="${1:?render folder required}"
for shot in body hand shoulder; do
    # Fixed order in each strip, left to right: study, 4096, 2048.
    nice -n 15 ffmpeg -v error -y -filter_complex_threads 2 -i "$out/source-$shot.png" -i "$out/4096-$shot.png" -i "$out/2048-$shot.png" -filter_complex 'hstack=inputs=3' -frames:v 1 -threads 2 "$out/strip-$shot.png"
    for version in source 4096 2048 strip; do
        nice -n 15 cwebp -quiet -q 95 -metadata none "$out/$version-$shot.png" -o "$out/ovid-still-$version-$shot.webp"
    done
done
