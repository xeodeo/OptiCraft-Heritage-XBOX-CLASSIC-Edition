# Final check of the merged 1.7.10: autotest build, boat test in single player, then the native server.
# Separate lock turns so the agents get theirs.
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; B="$R/buzon-xbox"; L="$B/BUILD.lock"; C="$B/scripts-claude/compilar"
tomar() { until ( set -o noclobber; echo "claude principal: $1 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done; trap 'rm -f "$L"' EXIT; }
soltar() { rm -f "$L"; trap - EXIT; sleep 4; }
tomar "autotest 1.7.10 final"
O=$(powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$C/at1710-mezcla.ps1")" -Tag final); echo "$O" | grep -E "exit|error"; soltar
echo "$O" | grep -q "autotest build exit 0" || exit 1
tomar "1.7.10 final: barco"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$C/video-final1710.ps1")"; soltar
tomar "1.7.10 final: servidor"
rm -f "$R/wt-1710/bin/xbox-autotest/iso/"{shaderab,autoworld,barco}.txt
( cd "$B/245-pruebas" && python prueba_mezcla.py "$(cygpath -w "$R")\\xbox-tools\\artifacts\\extract-xiso.exe" 1.7.10 ); soltar
for f in "$B/251-final1710/log.txt" "$B/248-capturas/1.7.10-xbox.txt"; do echo "$(basename $f) bytes=$(wc -c < "$f") crash=$(grep -ac 'crash\]' "$f") E=$(grep -acE '\]\[E\]' "$f")"; done
