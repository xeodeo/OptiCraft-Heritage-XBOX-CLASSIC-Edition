# 28-12: uploads the 4 test versions with the new paks (End portal sounds) and the pack lists; md5-checked.
# Waits up to 10 min for the console menu. Usage: sh subir262.sh [versions...] (1.7.10 first)
LD="/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft"
U="ftp://192.168.0.3/F/Games/OptiCraft"; T="$(mktemp)"
i=0; until curl.exe -s --max-time 5 --user xbox:xbox "$U/" >/dev/null 2>&1; do i=$((i+1)); [ $i -gt 40 ] && { echo "NO RESPONDE, no se subio nada"; exit 1; }; sleep 10; done
cd "$LD" || exit 1
for v in ${@:-1.7.10 1.6.4 1.5.2 1.2.5}; do
  for f in $v/*.xbe $v/assets.pak $v/texturepacks/.modrinth-$v.*; do
    [ -f "$f" ] || continue; ok=
    for t in 1 2 3; do
      curl.exe -s --max-time 900 --ftp-create-dirs --user xbox:xbox -T "$f" "$U/$f"
      curl.exe -s --max-time 900 --user xbox:xbox -o "$(cygpath -w "$T")" "$U/$f"
      [ "$(md5sum <"$T")" = "$(md5sum <"$f")" ] && { ok=1; break; }
    done
    [ -n "$ok" ] && echo "$f OK" || echo "$f FALLO"
  done
done
rm -f "$T"; echo "FIN $(date +%H:%M)"
