#!/bin/sh
# juego-1710 (wt-1710-juego): espera BUILD.lock, compila con bx1710-juego.ps1 y suelta el candado. NO sube nada.
# Uso: sh cadena-1710-juego.sh [preset ...]   (por defecto xbox-release-exp xbox-release)
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
while [ -e "$L" ]; do sleep 20; done
echo "juego-1710 (Opus 5.5) compila wt-1710-juego $(date +%H:%M)" > "$L"
S="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/bx1710-juego.ps1"
if [ $# -gt 0 ]; then P="$(echo "$@" | tr ' ' ',')"; powershell -NoProfile -File "$S" -Presets $P
else powershell -NoProfile -File "$S"; fi 2>&1 | grep -a -v LNK4229
rm -f "$L"
