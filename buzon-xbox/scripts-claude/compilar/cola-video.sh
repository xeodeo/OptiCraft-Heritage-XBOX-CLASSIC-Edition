L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
until ( set -o noclobber; echo "claude principal: video shader $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
trap 'rm -f "$L"' EXIT
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/video-shader.ps1")"
