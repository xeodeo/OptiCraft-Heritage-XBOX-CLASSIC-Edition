#!/bin/sh
# mem-1710 (buzon 250): one batch under BUILD.lock. $1 = build|run|both, $2 = log name (run), rest = at164-mem.ps1 args.
L="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
what=$1; out=$2; secs=${3:-240}; seeds=${4:-"1 20261008 12345"}; regions=${5:-"0 S S 8|0 20 -30 8|0 -40 10 8|-1 30 30 6|1 -8 -3 5"}
until ( set -o noclobber; echo "mem-1710: $what 250 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
echo "lock taken $(date +%H:%M:%S)"
if [ "$what" = build ] || [ "$what" = both ]; then
  powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/at164-mem.ps1" -Mode gen -Seeds "$seeds" -Regions "$regions"
fi
if [ "$what" = run ] || [ "$what" = both ]; then
  powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/xemu164mem.ps1" -Out "$SP/$out" -Seconds $secs
fi
grep -q "^mem-1710" "$L" && rm -f "$L"
echo "lock released $(date +%H:%M:%S)"
