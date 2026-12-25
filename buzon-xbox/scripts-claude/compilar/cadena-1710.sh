#!/bin/sh
# 1.7.10 (wt-1710): espera BUILD.lock, compila con bx1710.ps1 y suelta el candado. NO sube nada.
# Uso: sh cadena-1710.sh [preset ...]   (por defecto xbox-release-exp xbox-release)
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
while [ -e "$L" ]; do sleep 20; done
echo "claude gen-1710 (wt-1710) $(date)" > "$L"
if [ $# -gt 0 ]; then P="$(echo "$@" | tr ' ' ',')"; powershell -NoProfile -File "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/bx1710.ps1" -Presets $P
else powershell -NoProfile -File "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/bx1710.ps1"; fi 2>&1 | grep -v LNK4229
rm -f "$L"
