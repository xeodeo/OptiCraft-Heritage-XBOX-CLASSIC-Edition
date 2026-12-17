#!/bin/sh
# usage: lockbuild.sh preset...  — waits for BUILD.lock, holds it, builds wt-agy-164
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
while [ -e "$L" ]; do sleep 20; done
echo "subagente Claude 202 (wt-agy-164) $(date)" > "$L"
powershell -NoProfile -File "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/bxagy164.ps1" -Presets "$@"
rc=$?
rm -f "$L"
exit $rc
