# Waits for BUILD.lock, holds it while the command runs and frees it. usage: sh turno.sh <what> command...
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"; q=$1; shift
until (set -C; echo "receta-pak: $q $(date +%H:%M)" > "$L") 2>/dev/null; do sleep 1; done
trap 'rm -f "$L"; echo "lock free $(date +%T)"' EXIT
echo "lock taken $(date +%T)"; "$@"
