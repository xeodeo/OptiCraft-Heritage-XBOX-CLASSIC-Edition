#!/bin/sh
# mem-1710 (buzon 250): chest test from clean trees: 1.6.4 exp, then 1.7.10, 1.5.2, 1.2.5 exp and normal.
# 30 s free between lock turns; checks the 9998 log port is compiled before each run.
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
R="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"
OUT="C:/Users/xeodeo/AppData/Local/Temp/claude/s/788894935159/scratchpad/iso250"
D164="$R/wt-164/build/port164-data"; D152="$R/wt-152-codex/build/xbox-release/port152-data"; D125="$R/OptiCraftHeritageEdition/data"; D1710="$R/wt-1710/build/port1710-data"
cd "$SP"
for spec in "wt-164-mem|1.6.4|$D164|0xFFFF4F43|exp" "wt-1710-mem|1.7.10|$D1710|0xFFFF4F47|exp normal" "wt-152-mem|1.5.2|$D152|0xFFFF4F43|exp normal" "wt-125-mem|1.2.5|$D125|0xFFFF4F43|exp normal"; do
  IFS='|' read tree label data tid kinds <<E2
$spec
E2
  v=$(echo $label | tr -d .)
  echo "== $tree $(git -C "$R/$tree" rev-parse --short HEAD) dirty: $(git -C "$R/$tree" status --short | wc -l)"
  for n in $kinds; do
    p=xbox-release-exp; bd=xbox-autotest; [ $n = normal ] && { p=xbox-release; bd=xbox-autotest-normal; }
    rm -f "$OUT/cofre-$v-$n.iso"
    sleep 30
    sh tandaat.sh cofre-$v-$n -Tree $tree -Data "$data" -Label $label -Preset $p -TitleId $tid -Mode cycle -Cycles 1 -WorldSeconds 900 -Touch autochest.txt 2>&1 | grep -v "^lock taken" | grep -v "^\[" | tail -3
    k=$(grep -c 'XBOX_NETLOG_PORT=9998' "$R/$tree/build/$bd/build.ninja")
    echo "port 9998 in $tree/$bd: $k"
    [ "$k" -gt 0 ] || { echo "no 9998, skip run"; continue; }
    sleep 30
    [ -f "$OUT/cofre-$v-$n.iso" ] && sh cofre250.sh "$OUT/cofre-$v-$n.iso" cofre-$v-$n 290 2>&1 | grep "done\|BAD\|STALE\|crash\|BUILD\|lock"
  done
done
echo "cola cofres2 done $(date +%H:%M)"
