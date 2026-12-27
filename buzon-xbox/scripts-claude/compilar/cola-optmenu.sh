# optmenu-1710: takes BUILD.lock (atomic create), runs one step, releases it.
# usage: cola-optmenu.sh build <tag> | run <tag> | release
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
until ( set -o noclobber; echo "optmenu-1710: $1 $2 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 2; done
trap 'rm -f "$L"' EXIT
echo "lock $(date +%H:%M:%S)"
D="$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar")"
P="powershell.exe -NoProfile -ExecutionPolicy Bypass -File"
case "$1" in
  build) $P "$D\\at1710-optmenu.ps1" -Tag "$2" ;;
  run) $P "$D\\xemu1710-optmenu.ps1" -Tag "$2" ;;
  buildrun) $P "$D\\at1710-optmenu.ps1" -Tag "$2" && $P "$D\\xemu1710-optmenu.ps1" -Tag "$2" ;;
  normal) $P "$D\\at1710-optmenu-normal.ps1" -Tag "$2" && $P "$D\\xemu1710-optmenu.ps1" -Tag "$2" ;;
  final) $P "$D\\at1710-optmenu.ps1" -Tag "$2" && $P "$D\\xemu1710-optmenu.ps1" -Tag "$2"; $P "$D\\bx1710-optmenu.ps1" ;;
  scan) $P "$D\\at1710-optmenu-scan.ps1" -Tag "$2" && $P "$D\\xemu1710-optmenu-scan.ps1" -Tag "$2" ;;
  release) $P "$D\\bx1710-optmenu.ps1" ;;
esac
echo "end $(date +%H:%M:%S)"
