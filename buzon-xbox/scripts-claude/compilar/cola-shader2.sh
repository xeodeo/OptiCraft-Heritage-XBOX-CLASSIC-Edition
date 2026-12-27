# Two separate lock turns so the optimisation agents can build in between:
# 1) shader autotest build + the six pictures; 2) wt-1710 exp + normal.
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
D="$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar")"
P="powershell.exe -NoProfile -ExecutionPolicy Bypass -File"
trap '[ -n "$HELD" ] && rm -f "$L"' EXIT
take() { until ( set -o noclobber; echo "claude principal: $1 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 7; done; HELD=1; }
drop() { rm -f "$L"; HELD=; }
take "shader-1710 fotos"; $P "$D\\at1710-shader.ps1"; $P "$D\\prueba-shader.ps1" -FlySeconds 5; drop
sleep 30
take "port1710 exp+normal"; $P "$D\\bx1710.ps1"; drop
