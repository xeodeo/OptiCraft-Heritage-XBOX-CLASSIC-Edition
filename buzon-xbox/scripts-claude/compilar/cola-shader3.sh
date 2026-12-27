# One lock turn: shader autotest build + pictures (60 s of flight for the fps lines).
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
D="$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar")"
until ( set -o noclobber; echo "claude principal: shader-1710 build+fotos $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 5; done
trap 'rm -f "$L"' EXIT
O=$(powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$D\\at1710-shader.ps1"); echo "$O"
echo "$O" | grep -q "autotest build exit 0" && powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$D\\prueba-shader.ps1" -FlySeconds 60
