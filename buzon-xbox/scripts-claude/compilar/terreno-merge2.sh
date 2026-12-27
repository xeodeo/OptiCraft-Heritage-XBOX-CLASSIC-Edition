# Remaining region batches of the terrain check in ONE lock turn (about 1 min each).
cd "$(dirname "$0")"; R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox"; D="$R/242-datos"; W="$(cygpath -w "$D")"; L="$R/BUILD.lock"
until ( set -o noclobber; echo "claude principal: terreno 1710 B00 A04 B05 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
trap 'rm -f "$L"' EXIT
for t in B00 A04 B05; do
  case $t in A*) w="20261008 1 0 0";; *) w="7 0 0 0";; esac
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$PWD/xemu1710-merge.ps1")" -Tag merge -World "$w" -Regions "$W\\tandas\\$t" -Out "$W\\merge\\$t.log" -Seconds 240 | tail -1
done
cd "$D"; python -I cmp.py n3 merge
