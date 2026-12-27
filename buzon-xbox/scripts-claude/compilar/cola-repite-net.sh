# Repeats the 1.6.4 and 1.2.5 joins once the eight-server run is over: another test held port 9998,
# so 1.6.4's xemu closed and 1.2.5 left no log. Refuses to start while the port is taken.
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; B="$R/buzon-xbox"; L="$B/BUILD.lock"; T="$1"
until grep -q "^crash: " "$T"; do sleep 1; done
for v in 1.6.4 1.2.5; do
  until ( set -o noclobber; echo "claude principal: repetir servidor $v $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
  trap 'rm -f "$L"' EXIT
  if netstat -ano -p udp | grep -q ":9998 "; then echo "$v: puerto 9998 ocupado, no se prueba"; else
  ( cd "$B/245-pruebas" && python prueba_mezcla.py "$(cygpath -w "$R")\\xbox-tools\\artifacts\\extract-xiso.exe" $v ); fi
  rm -f "$L"; trap - EXIT; sleep 4
  f="$B/248-capturas/$v-xbox.txt"; echo "$v bytes=$(wc -c < "$f") crash=$(grep -ac 'crash\]' "$f") E=$(grep -acE '\]\[E\]' "$f")"
done
