# Terrain check of port1710 after merging optgen + optmenu: same region batches, against 242-datos/n3.
cd "$(dirname "$0")"; D="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/242-datos"; W="$(cygpath -w "$D")"; mkdir -p "$D/merge"
O=$(sh cola-merge.sh "build terreno 1710" at1710-merge.ps1 -Tag merge); echo "$O" | head -20
echo "$O" | grep -q "autotest build exit 0" || exit 1
for t in A00 B00 A04 B05; do
  case $t in A*) w="20261008 1 0 0";; *) w="7 0 0 0";; esac
  sh cola-merge.sh "terreno 1710 $t" xemu1710-merge.ps1 -Tag merge -World "$w" -Regions "$W\\tandas\\$t" -Out "$W\\merge\\$t.log" -Seconds 240
  sleep 12
done
cd "$D"; python -I cmp.py n3 merge
