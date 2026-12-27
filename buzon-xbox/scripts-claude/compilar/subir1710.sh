# Uploads the whole OptiCraft\1.7.10 folder (first time) or only the XBEs (arg "xbe"), md5-checked.
LD="/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft"
U="ftp://192.168.0.3/F/Games/OptiCraft"
up() { # relpath under LD
  for t in 1 2 3; do
    curl.exe -s --max-time 600 --ftp-create-dirs --user xbox:xbox -T "$LD/$1" "$U/$1"
    curl.exe -s --max-time 600 --user xbox:xbox -o /tmp/chk1710.bin "$U/$1"
    [ "$(md5sum </tmp/chk1710.bin)" = "$(md5sum <"$LD/$1")" ] && { echo "$1 OK"; return; }
  done
  echo "$1 FALLO"
}
for i in $(seq 1 2500); do
  if curl.exe -s --max-time 5 --user xbox:xbox "$U/" >/dev/null 2>&1; then
    cd "$LD"
    if [ "$1" = "xbe" ]; then files=$(ls 1.7.10/*.xbe); else files=$(find 1.7.10 -type f); fi
    for f in $files; do up "$f"; done
    rm -f /tmp/chk1710.bin; echo "SUBIDO 1.7.10 $(date +%H:%M)"; exit 0
  fi
  sleep 15
done
echo "NO RESPONDE, no se subio nada"
