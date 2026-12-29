#!/bin/sh
# mem-1710 (buzon 250): 1.6.4 normal chest test from the clean ccd121ed tree, after the chest queue.
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
R="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"
OUT="C:/Users/xeodeo/AppData/Local/Temp/claude/s/788894935159/scratchpad/iso250"
cd "$SP"
until grep -q "cola cofres2 done" cola250-cofres2.out; do sleep 20; done
echo "tree $(git -C "$R/wt-164-mem" rev-parse --short HEAD) dirty: $(git -C "$R/wt-164-mem" status --short | wc -l)"
rm -f "$OUT/cofre-164-normal.iso"
sleep 30
sh tandaat.sh cofre-164-normal -Tree wt-164-mem -Data "$R/wt-164/build/port164-data" -Label 1.6.4 -Preset xbox-release -Mode cycle -Cycles 1 -WorldSeconds 900 -Touch autochest.txt 2>&1 | grep -v "^lock taken" | grep -v "^\[" | tail -3
echo "port 9998: $(grep -c 'XBOX_NETLOG_PORT=9998' "$R/wt-164-mem/build/xbox-autotest-normal/build.ninja")"
sleep 30
[ -f "$OUT/cofre-164-normal.iso" ] && sh cofre250.sh "$OUT/cofre-164-normal.iso" cofre-164-normal 290 2>&1 | grep "done\|BAD\|STALE\|crash\|BUILD\|lock"
echo "cola 164n done $(date +%H:%M)"
