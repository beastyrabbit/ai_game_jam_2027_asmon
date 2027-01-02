#!/usr/bin/env bash
# Gemeinsames Blender-Startskript mit Zwei-Spur-Sperre, RAM-Waechter und 6-Thread-Deckel.
#
# Verwendung:
#   jam-blender-run.sh <fast|heavy|solo> [--] <Befehl ...>
#
# Spuren:
#   fast   Zweite Spur (/tmp/jam-blender-render-fast.lock) fuer Blockmodelle und einzelne Pruefbilder
#   heavy  Erste Spur  (/tmp/jam-blender-render.lock)      fuer laengere Bildserien und normales Backen
#   solo   Sperrt BEIDE Spuren (heavy -> fast)             fuer schwere Backlaeufe mit grossem Hochmodell
#
# Regeln:
#   - Nie mehr als zwei Blender-Laeufe gleichzeitig (solo immer allein).
#   - Hoechstens 6 Threads je Lauf, immer nice -n 19 und ionice -c 3.
#   - Start nur ab >= 14 GiB MemAvailable (14.680.064 KiB), sonst warten.
#   - Serien auf <= ~10 min je Aufruf aufteilen und Sperre zwischendurch freigeben.

set -euo pipefail

LOCK_HEAVY="/tmp/jam-blender-render.lock"
LOCK_FAST="/tmp/jam-blender-render-fast.lock"
MIN_MEM_KB=14680064   # 14 GiB MemAvailable
MAX_THREADS=6

usage() {
  echo "Verwendung: $0 <fast|heavy|solo> [--] <Befehl ...>" >&2
  exit 2
}

[[ $# -ge 2 ]] || usage
LANE="$1"
shift
if [[ "${1:-}" == "--" ]]; then
  shift
fi
[[ $# -ge 1 ]] || usage

case "$LANE" in
  fast|heavy|solo) ;;
  *) echo "Unbekannte Spur: $LANE (erlaubt: fast, heavy, solo)" >&2; usage ;;
esac

mem_available_kb() {
  awk '/^MemAvailable:/ {print $2; exit}' /proc/meminfo
}

# Bei direkten blender-Aufrufen --threads / -t auf hoechstens MAX_THREADS deckeln.
CMD=("$@")
if [[ "$(basename -- "${CMD[0]}")" == "blender" ]]; then
  NEW_CMD=("${CMD[0]}")
  SEEN_THREADS=0
  i=1
  while [[ $i -lt ${#CMD[@]} ]]; do
    arg="${CMD[$i]}"
    if [[ "$arg" == "-t" || "$arg" == "--threads" ]]; then
      SEEN_THREADS=1
      val="${CMD[$((i + 1))]:-$MAX_THREADS}"
      if [[ "$val" =~ ^[0-9]+$ ]] && (( val > 0 && val <= MAX_THREADS )); then
        NEW_CMD+=("$arg" "$val")
      else
        NEW_CMD+=("$arg" "$MAX_THREADS")
      fi
      i=$((i + 2))
    elif [[ "$arg" =~ ^--threads=([0-9]+)$ ]]; then
      SEEN_THREADS=1
      val="${BASH_REMATCH[1]}"
      if (( val > 0 && val <= MAX_THREADS )); then
        NEW_CMD+=("--threads=$val")
      else
        NEW_CMD+=("--threads=$MAX_THREADS")
      fi
      i=$((i + 1))
    else
      NEW_CMD+=("$arg")
      i=$((i + 1))
    fi
  done
  if [[ $SEEN_THREADS -eq 0 ]]; then
    CMD=("${NEW_CMD[0]}" "--threads" "$MAX_THREADS" "${NEW_CMD[@]:1}")
  else
    CMD=("${NEW_CMD[@]}")
  fi
fi

export OMP_NUM_THREADS="$MAX_THREADS"
export OPENBLAS_NUM_THREADS="$MAX_THREADS"
export MKL_NUM_THREADS="$MAX_THREADS"

WAIT_LOGGED=0
while true; do
  # Vorab pruefen, um keine Sperre unnoetig im Wartezustand zu halten.
  avail="$(mem_available_kb)"
  if (( avail < MIN_MEM_KB )); then
    if (( WAIT_LOGGED % 6 == 0 )); then
      printf '[jam-blender-run:%s] Warte auf RAM: MemAvailable=%d MiB (< 14336 MiB)\n' \
        "$LANE" "$((avail / 1024))" >&2
    fi
    WAIT_LOGGED=$((WAIT_LOGGED + 1))
    sleep 10
    continue
  fi

  # Sperren in fester Reihenfolge (heavy -> fast) belegen.
  case "$LANE" in
    heavy)
      exec 9>"$LOCK_HEAVY"
      flock 9
      ;;
    fast)
      exec 8>"$LOCK_FAST"
      flock 8
      ;;
    solo)
      exec 9>"$LOCK_HEAVY"
      flock 9
      exec 8>"$LOCK_FAST"
      flock 8
      ;;
  esac

  # Nach Erhalt der Sperre(n) RAM erneut pruefen (gegen gleichzeitige Starts).
  avail="$(mem_available_kb)"
  if (( avail < MIN_MEM_KB )); then
    case "$LANE" in
      heavy) exec 9>&- ;;
      fast)  exec 8>&- ;;
      solo)  exec 8>&-; exec 9>&- ;;
    esac
    if (( WAIT_LOGGED % 6 == 0 )); then
      printf '[jam-blender-run:%s] RAM nach Sperre zu knapp (%d MiB < 14336 MiB), gebe Sperre frei und warte\n' \
        "$LANE" "$((avail / 1024))" >&2
    fi
    WAIT_LOGGED=$((WAIT_LOGGED + 1))
    sleep 10
    continue
  fi

  printf '[jam-blender-run:%s] Starte (MemAvailable=%d MiB, max %d Threads, nice 19, ionice 3)\n' \
    "$LANE" "$((avail / 1024))" "$MAX_THREADS" >&2
  nice -n 19 ionice -c 3 "${CMD[@]}"
  rc=$?
  exit "$rc"
done
