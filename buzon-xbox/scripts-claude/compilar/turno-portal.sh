#!/bin/sh
# render-oldgen (buzon 259): one BUILD.lock turn: turno-vis.sh <label> <command...>. Leaves 35 s free after it.
K="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"; l="$1"; shift
MIO=; trap '[ -n "$MIO" ] && rm -f "$K"' EXIT
# The chest builds go first (release): only take the lock after it has been free for 12 s in a row.
libre=0; while [ $libre -lt 12 ]; do if [ -e "$K" ]; then libre=0; else libre=$((libre+1)); fi; sleep 1; done
until (set -C; echo "render-oldgen: $l $(date +%H:%M)" > "$K") 2>/dev/null; do sleep 1; done; MIO=1
echo "candado $(date +%H:%M:%S)"
"$@"; rc=$?
rm -f "$K"; MIO=; echo "suelto $(date +%H:%M:%S) rc=$rc"; sleep 35; exit $rc
