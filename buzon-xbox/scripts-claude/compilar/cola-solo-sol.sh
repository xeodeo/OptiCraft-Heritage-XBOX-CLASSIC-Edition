# One lock turn: record the sun clip with the ISO already built.
B="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox"; L="$B/BUILD.lock"
until ( set -o noclobber; echo "claude principal: grabar el sol $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
trap 'rm -f "$L"' EXIT
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$B/scripts-claude/compilar/video-shader-sol.ps1")"
