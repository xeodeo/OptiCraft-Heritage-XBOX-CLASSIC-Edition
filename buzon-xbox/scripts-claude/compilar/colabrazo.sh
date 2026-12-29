#!/bin/sh
# render-1710 (buzon 256): autotest build of wt-125-brazo in BUILD.lock turns (300 s, then 30 s free for
# the others), then runs it in xemu under the lock.   colabrazo.sh <tag> [xemuSeconds] [build|run|both]
L="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
OUT="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/256-capturas"
tag=$1; secs=${2:-420}; what=${3:-both}
take() { until ( set -o noclobber; echo "render-1710: brazo 256 $1 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 2; done; echo "lock taken $(date +%H:%M:%S)"; }
give() { grep -q "^render-1710" "$L" 2>/dev/null && rm -f "$L"; echo "lock released $(date +%H:%M:%S)"; }
if [ "$what" != run ]; then
  for i in $(seq 1 20); do
    take build
    out=$(powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/atbrazo.ps1" 2>&1)
    echo "$out" | tail -8
    if echo "$out" | grep -q "build exit"; then
      if echo "$out" | grep -q "build exit 0"; then break; fi
      give; exit 1
    fi
    give; sleep 30
  done
else
  take run
fi
mkdir -p "$OUT"
powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/xemubrazo.ps1" -Out "$OUT/netlog-$tag.txt" -Shots "$OUT/$tag" -Seconds $secs
give
grep -a -E "BUILD|autoskin|poolchk|crash\]" "$OUT/netlog-$tag.txt" | grep -v "SNAP" | head -80
