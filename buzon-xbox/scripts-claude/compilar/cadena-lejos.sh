#!/bin/sh
# lejos-1710 (buzon 262): cadena-lejos.sh <name> [secs]. Test build, then the xemu run, one lock turn each.
cd "$(dirname "$0")" || exit 1
r=$(sh turno-lejos.sh "build wt-1710-lejos autotest" powershell -NoProfile -ExecutionPolicy Bypass -File at1710-lejos.ps1 -Part "${3:-1}"); echo "$r"
echo "$r" | grep -q "build exit 0" || { echo FIN-MAL; exit 1; }
sh turno-lejos.sh "xemu wt-1710-lejos 262" python -u xemu1710lejos.py "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/263-datos/$1.txt" "${2:-1300}"
echo FIN
