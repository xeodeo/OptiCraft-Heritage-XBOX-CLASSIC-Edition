# Merged 1.7.10 (online + freed network section): build the autotest, then join every test
# server in xemu. One lock turn per step so the agents get theirs.
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; B="$R/buzon-xbox"; L="$B/BUILD.lock"; C="$B/scripts-claude/compilar"; I="$R/wt-1710/bin/xbox-autotest/iso"
tomar() { until ( set -o noclobber; echo "claude principal: $1 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done; trap 'rm -f "$L"' EXIT; }
soltar() { rm -f "$L"; trap - EXIT; sleep 4; }
tomar "autotest 1.7.10 mezcla"
O=$(powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$C/at1710-mezcla.ps1")" -Tag mezclanet); echo "$O" | grep -E "exit|error" ; soltar
echo "$O" | grep -q "autotest build exit 0" || exit 1
for v in 1.7.10 26.2 1.12.2 1.6.4 1.2.5 1.20.1 1.8.9 1.5.2; do
  tomar "xemu servidor $v"
  rm -f "$I/shaderab.txt" "$I/autoworld.txt"; cp -u "$R/wt-1710-net/bin/xbox-autotest/iso/newfeatures.pak" "$I/"
  ( cd "$B/245-pruebas" && python prueba_mezcla.py "$(cygpath -w "$R")\\xbox-tools\\artifacts\\extract-xiso.exe" $v )
  soltar
done
grep -aE "network code|Not enough" "$B"/248-capturas/*-xbox.txt | sed 's#.*/##' | cut -c1-140
echo "crash: $(grep -ac 'crash\]' "$B"/248-capturas/*-xbox.txt | sed 's#.*/##' | tr '\n' ' ')"
