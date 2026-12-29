#!/bin/sh
# render-oldgen (buzon 255): test build, then the xemu run, one lock turn each.
cd "$(dirname "$0")" || exit 1
sh turno-vis.sh "build wt-1710-vis autotest" powershell -NoProfile -ExecutionPolicy Bypass -File at1710-vis.ps1 | tee /tmp/vis-build.txt
grep -q "build exit 0" /tmp/vis-build.txt || { echo FIN-MAL; exit 1; }
sh turno-vis.sh "xemu wt-1710-vis 255" python -u xemu1710vis.py "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/255-datos/$1.txt" 700
echo FIN
