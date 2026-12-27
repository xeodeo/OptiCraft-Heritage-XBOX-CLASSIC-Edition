# Waits for BUILD.lock and runs only the shader xemu test (the autotest ISO is already built).
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
until ( set -o noclobber; echo "claude principal: prueba shader-1710 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 7; done
trap 'rm -f "$L"' EXIT
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/prueba-shader.ps1")"
