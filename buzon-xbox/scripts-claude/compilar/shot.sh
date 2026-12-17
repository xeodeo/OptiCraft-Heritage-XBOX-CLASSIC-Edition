#!/bin/sh
# usage: shot.sh name -> scratchpad/shots/name.png
mkdir -p "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/shots"
powershell -NoProfile -File "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/cap208.ps1" -Out "C:\\Users\\xeodeo\\AppData\\Local\\Temp\\claude\\s\\931063037882\\scratchpad\\shots\\$1.png" -XPid $(cat "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/xemu209.pid" | tr -d '\r\n ')
