L="/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.5.2"
U="ftp://192.168.0.3/F/Games/OptiCraft/1.5.2/"
for i in $(seq 1 240); do
  if curl.exe -s --max-time 5 --user xbox:xbox "$U" >/dev/null 2>&1; then
    for f in OptiCraft.xbe OptiCraft_720p.xbe OptiCraft_exp.xbe OptiCraft_exp_720p.xbe newfeatures.pak; do
      curl.exe -s --user xbox:xbox -T "$L/$f" "$U" || { echo "FALLO $f"; exit 1; }
    done
    echo "SUBIDO $(date +%H:%M)"; curl.exe -s --user xbox:xbox "$U" | grep -i xbe; exit 0
  fi
  sleep 15
done
echo "NO RESPONDE en 1h"
