# Waits for BUILD.lock, builds wt-1710 (exp + normal + autotest), runs the texture test, releases.
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
until ( set -o noclobber; echo "claude principal: texturas-1710 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 20; done
trap 'rm -f "$L"' EXIT
D="$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar")"
P="powershell.exe -NoProfile -ExecutionPolicy Bypass -File"
$P "$D\\bx1710.ps1"
$P "$D\\at1710-tex.ps1" -Cycles 3 -WorldSeconds 45
$P "$D\\prueba-tex.ps1"
