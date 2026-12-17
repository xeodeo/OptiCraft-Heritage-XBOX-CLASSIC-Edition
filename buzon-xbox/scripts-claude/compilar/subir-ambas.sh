LD="/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft"
U="ftp://192.168.0.3/F/Games/OptiCraft"
up() { # version file
  for t in 1 2 3; do
    curl.exe -s --max-time 180 --user xbox:xbox -T "$LD/$1/$2" "$U/$1/"
    curl.exe -s --max-time 180 --user xbox:xbox -o /tmp/chk.bin "$U/$1/$2"
    [ "$(md5sum </tmp/chk.bin)" = "$(md5sum <"$LD/$1/$2")" ] && { echo "$1/$2 OK"; return; }
  done
  echo "$1/$2 FALLO"
}
for i in $(seq 1 240); do
  if curl.exe -s --max-time 5 --user xbox:xbox "$U/" >/dev/null 2>&1; then
    for f in OptiCraft.xbe OptiCraft_720p.xbe OptiCraft_exp.xbe OptiCraft_exp_720p.xbe newfeatures.pak; do up 1.5.2 $f; done
    for f in OptiCraft.xbe OptiCraft_720p.xbe OptiCraft_exp.xbe OptiCraft_exp_720p.xbe; do up 1.2.5 $f; done
    rm -f /tmp/chk.bin; echo "SUBIDO $(date +%H:%M)"; exit 0
  fi
  sleep 15
done
echo "NO RESPONDE en 1h"
