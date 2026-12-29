#!/bin/sh
# lejos-1710 (buzon 262): xl.sh <name> <secs> <part>. Only the xemu run of the ISO already built.
cd "$(dirname "$0")" || exit 1
sh turno-lejos.sh "xemu wt-1710-lejos 262" python -u xemu1710lejos.py "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/263-datos/$1.txt" "$2"
