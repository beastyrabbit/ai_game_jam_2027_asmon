#!/bin/sh
set -eu
cd "$(dirname "$0")"
target=$1
shift
n=$(($(nproc) / 2))
[ "$n" -gt 0 ] || n=1
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
lockdir=/tmp
case "$target" in
    inputs|seep|surfaces|compare|wear|prepare) exec nice -n 19 taskset -c "0-$((n-1))" python3 "$target.py" "$@" ;;
    *) exec flock "$lockdir/jam-blender-render.lock" nice -n 19 taskset -c "0-$((n-1))" blender -b --factory-startup --disable-autoexec -t "$n" --python-exit-code 1 -P "$target.py" -- "$@" ;;
esac
