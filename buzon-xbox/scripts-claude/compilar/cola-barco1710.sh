# After the shader build (cola-shader4.sh): one lock turn for the boat clip.
C="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox"; L="$C/BUILD.lock"; T="$1"
until grep -q "exited with code\|^sol:" "$T" 2>/dev/null; do sleep 1; done
grep -q "autotest build exit 0" "$T" || { echo "la compilacion fallo"; exit 1; }
until ( set -o noclobber; echo "claude principal: barco 1.7.10 en xemu $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
trap 'rm -f "$L"' EXIT
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$C/scripts-claude/compilar/video-barco1710.ps1")"
