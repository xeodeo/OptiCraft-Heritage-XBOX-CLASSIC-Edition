#!/bin/sh
# End/sunset check of wt-1710: autotest build and one xemu run, under BUILD.lock.
B="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"; L="$B/buzon-xbox/BUILD.lock"; cd "$B/buzon-xbox/scripts-claude/compilar"
until ( set -o noclobber; echo "claude: end salir 1710 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 0.5; done
echo "lock $(date +%H:%M:%S)"
powershell -NoProfile -ExecutionPolicy Bypass -File at1710-end.ps1 | grep -v LNK4229
echo "build $(date +%H:%M:%S)"
python -u -I salir1710.py "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xbox-tools\artifacts\extract-xiso.exe"
grep -q "^claude: end" "$L" && rm -f "$L"; echo "fin $(date +%H:%M:%S)"
