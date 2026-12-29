#!/bin/bash
# 28-12: 1.7.10 test build, then upload the 4 test builds only if the 4 are valid, then the 4 public ones.
cd "$(dirname "$0")"
bash cola-260b.sh | tee final260b.txt
until grep -q '^FIN' "C:/Users/xeodeo/AppData/Local/Temp/claude/ab7fa9eb85ea2df0/b769b79f-04d0-41b1-b8a6-a3b1721263c5/tasks/bzbugkb1z.output"; do sleep 5; done
n=$(cat final260b.txt "C:/Users/xeodeo/AppData/Local/Temp/claude/ab7fa9eb85ea2df0/b769b79f-04d0-41b1-b8a6-a3b1721263c5/tasks/bzbugkb1z.output" | grep -c 'EN EL LANZADOR')
echo "validas $n de 4"; [ "$n" = 4 ] || exit 1
sh subir-cola.sh subir1710.sh subir125.sh subir152.sh subir164.sh > subida260.txt 2>&1 &
bash cola-publicas.sh
wait; tail -25 subida260.txt; echo TODO
