# One lock turn: wt-1710 exp + normal.
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
until ( set -o noclobber; echo "claude principal: port1710 exp+normal $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 7; done
trap 'rm -f "$L"' EXIT
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/bx1710.ps1")"
