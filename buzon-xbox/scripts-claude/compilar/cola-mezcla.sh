# One lock turn: shader autotest build, then the clips (day, sunset, night, looking at the sun).
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
D="$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar")"
until ( set -o noclobber; echo "claude principal: 1.7.10 completa en xemu $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
trap 'rm -f "$L"' EXIT
O=$(powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$D\\at1710-mezcla.ps1"); echo "$O" | tail -30
echo "$O" | grep -q "autotest build exit 0" && powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$D\\video-mezcla.ps1"
