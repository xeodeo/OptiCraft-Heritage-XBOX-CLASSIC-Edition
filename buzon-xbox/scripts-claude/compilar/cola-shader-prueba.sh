# Waits for BUILD.lock (atomic create, so two waiting agents cannot both take it), builds, releases.
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
until ( set -o noclobber; echo "claude principal: shader-1710 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 20; done
trap 'rm -f "$L"' EXIT
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/at1710-shader.ps1")"; powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/prueba-shader.ps1")"
