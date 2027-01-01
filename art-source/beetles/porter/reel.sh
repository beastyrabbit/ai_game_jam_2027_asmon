#!/bin/sh
# Half-rate preview of the 30 fps idle loop, omitting the duplicate endpoint.
set -eu
d="$1"
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P "$(dirname "$0")/show.py" -- "$d" film
nice -n 15 ffmpeg -loglevel error -framerate 15 -i "$d/film/%03d.png" -frames:v 72 -c:v libx264 -threads 4 -pix_fmt yuv420p -crf 16 -movflags +faststart -an -y "$d/porter-02.mp4"
