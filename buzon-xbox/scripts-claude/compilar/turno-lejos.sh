#!/bin/sh
# lejos-1710 (buzon 262): one BUILD.lock turn: turno-lejos.sh <label> <command...>. Leaves 35 s free after it.
K="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"; l="$1"; shift
MIO=; trap '[ -n "$MIO" ] && rm -f "$K"' EXIT
until (set -C; echo "lejos-1710: $l $(date +%H:%M)" > "$K") 2>/dev/null; do sleep 1; done; MIO=1
echo "candado $(date +%H:%M:%S)"
"$@"; rc=$?
rm -f "$K"; MIO=; echo "suelto $(date +%H:%M:%S) rc=$rc"; sleep 35; exit $rc
