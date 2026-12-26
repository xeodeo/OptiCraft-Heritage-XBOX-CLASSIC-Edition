#!/bin/sh
# Buzon 234: waits for BUILD.lock, builds the bench test (bench234.ps1), releases the lock. Never uploads.
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
while [ -e "$L" ]; do sleep 20; done
echo "pushbuf-xadpcm-234 (Opus 5.5) build wt-164-pbxa $(date +%H:%M)" > "$L"
powershell -NoProfile -File "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/bench234.ps1"
rc=$?
rm -f "$L"
exit $rc
