# optgen-1710: waits for BUILD.lock (atomic create), runs one powershell script of this folder with
# its arguments, releases. usage: sh cola-optgen.sh <what> <script.ps1> [args...]
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
W="$1"; S="$2"; shift 2
until ( set -o noclobber; echo "claude principal: $W $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 10; done
trap 'rm -f "$L"' EXIT
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/$S")" "$@"
