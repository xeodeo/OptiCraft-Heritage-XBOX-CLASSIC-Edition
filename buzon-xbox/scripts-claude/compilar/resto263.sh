#!/bin/sh
# lejos-1710 (buzon 263): build once, then one xemu turn per part: resto263.sh <suffix> <part:secs>...
cd "$(dirname "$0")" || exit 1
suf=$1; shift
first=${1%%:*}
r=$(sh turno-lejos.sh "build wt-1710-lejos autotest" powershell -NoProfile -ExecutionPolicy Bypass -File at1710-lejos.ps1 -Part "$first"); echo "$r"
echo "$r" | grep -q "build exit 0" || { echo FIN-MAL; exit 1; }
for p in "$@"; do
  n=${p%%:*}
  # The part number is a file in the ISO, so each part needs it packed again.
  if [ "$n" != "$first" ]; then
    r=$(sh turno-lejos.sh "iso wt-1710-lejos" powershell -NoProfile -ExecutionPolicy Bypass -File at1710-lejos.ps1 -Part "$n")
    echo "$r" | grep -q "build exit 0" || { echo "$r"; echo FIN-MAL; exit 1; }
  fi
  sh xl.sh "$suf-p$n" "${p##*:}"
done
echo FIN
