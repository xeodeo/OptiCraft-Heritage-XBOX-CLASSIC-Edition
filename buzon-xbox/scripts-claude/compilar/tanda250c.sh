#!/bin/sh
# mem-1710 (buzon 250): one build batch under BUILD.lock: bxmem.ps1 args passed through.
L="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
until ( set -o noclobber; echo "mem-1710: build $2 250 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
echo "lock taken $(date +%H:%M:%S)"
powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/bxmem.ps1" "$@"
grep -q "^mem-1710" "$L" && rm -f "$L"
echo "lock released $(date +%H:%M:%S)"
