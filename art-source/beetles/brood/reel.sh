#!/bin/sh
# The two cameras share the same 60-frame loop, without the repeated end key.
set -eu
d="$1"
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P "$(dirname "$0")/show.py" -- "$d" movie
nice -n 15 ffmpeg -loglevel error -framerate 30 -i "$d/reel/frame%04d.png" -framerate 30 -i "$d/wide/frame%04d.png" -filter_complex '[0:v][1:v]concat=n=2:v=1:a=0' -c:v libx264 -threads 4 -pix_fmt yuv420p -crf 16 -movflags +faststart -an -y "$d/silk03.mp4"
