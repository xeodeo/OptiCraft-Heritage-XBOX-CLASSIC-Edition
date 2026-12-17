#!/bin/sh
# new netlog lines since nl212.start, optional grep pattern
sp="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
f="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/OptiCraftHeritageEdition/xbox-spike/netlog.txt"
n=$(cat $sp/nl212.start)
if [ -n "$1" ]; then tail -n +$((n+1)) "$f" | grep -a -E "$1" | tail -${2:-40}; else tail -n +$((n+1)) "$f" | tail -${2:-40}; fi
