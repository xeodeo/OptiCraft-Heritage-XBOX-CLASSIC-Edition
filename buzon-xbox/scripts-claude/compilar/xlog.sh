#!/bin/sh
# usage: xlog.sh [tail]  -> dumps the game log ring of the running test build
python "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/OptiCraftHeritageEdition/xbox-spike/gdblog.py" "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164/bin/xbox-autotest/OptiCraft.exe.map" ${1:-6000}
