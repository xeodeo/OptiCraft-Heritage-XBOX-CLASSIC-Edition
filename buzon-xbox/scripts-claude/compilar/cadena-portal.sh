#!/bin/sh
# render-oldgen (buzon 259): cadena-portal.sh <run 1|2> <name> [seconds]: test build, then the xemu run, one lock turn each.
cd "$(dirname "$0")" || exit 1
sh turno-portal.sh "build wt-1710-portal autotest" powershell -NoProfile -ExecutionPolicy Bypass -File at1710-portal.ps1 -Run "$1" | tee /tmp/portal-build.txt
grep -q "build exit 0" /tmp/portal-build.txt || { echo FIN-MAL; exit 1; }
sh turno-portal.sh "xemu wt-1710-portal 259" python -u xemu1710portal.py "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/259-datos/$2.txt" "${3:-900}"
echo FIN
