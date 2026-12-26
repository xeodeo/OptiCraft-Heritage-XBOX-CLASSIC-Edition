#!/bin/sh
# Buzon 235: wait for BUILD.lock, build the exp autotest, run it in xemu twice (worker off, then on), release.
# usage: run235.sh <outprefix> [seconds] [nobuild]
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
OUT="$1"; SECS="${2:-230}"; NB="$3"
while [ -e "$L" ]; do sleep 3; done
echo "opt-164 nether/autosave/hud 235 (Opus 5.5) build+xemu wt-164-opt $(date +%H:%M)" > "$L"
rc=0
if [ "$NB" != "nobuild" ]; then
  powershell -NoProfile -File "$SP/at235.ps1"; rc=$?
fi
B="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164-opt/bin/xbox-autotest"
if [ -f "$B/OptiCraft.iso" ] && [ "$SECS" != "0" ]; then
  [ -f "$B/OptiCraft_sync.iso" ] && powershell -NoProfile -File "$SP/xemu235.ps1" -Out "${OUT}-sync.txt" -Seconds "$SECS" -IsoName OptiCraft_sync.iso
  powershell -NoProfile -File "$SP/xemu235.ps1" -Out "${OUT}-async.txt" -Seconds "$SECS" -IsoName OptiCraft.iso
fi
rm -f "$L"
exit $rc
