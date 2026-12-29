#!/bin/sh
# mem-1710 (buzon 250): release 1.6.4, End check, chest tests (exp+normal) in 1.5.2/1.2.5/1.7.10, releases.
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
R="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"
OUT="C:/Users/xeodeo/AppData/Local/Temp/claude/s/788894935159/scratchpad/iso250"
D164="$R/wt-164/build/port164-data"; D152="$R/wt-152-codex/build/xbox-release/port152-data"; D125="$R/OptiCraftHeritageEdition/data"; D1710="$R/wt-1710/build/port1710-data"
cd "$SP"
for p in xbox-release-exp xbox-release; do sh cola250.sh -Tree wt-164-mem -Preset $p -Data "$D164" -Label 1.6.4 | tail -2; done
sh cola250-end.sh
for spec in "wt-152-mem|1.5.2|$D152|0xFFFF4F43" "wt-125-mem|1.2.5|$D125|0xFFFF4F43" "wt-1710-mem|1.7.10|$D1710|0xFFFF4F47"; do
  IFS='|' read tree label data tid <<E2
$spec
E2
  v=$(echo $label | tr -d .)
  for p in xbox-release-exp xbox-release; do
    n=exp; [ $p = xbox-release ] && n=normal
    sleep 6
    sh tandaat.sh cofre-$v-$n -Tree $tree -Data "$data" -Label $label -Preset $p -TitleId $tid -Mode cycle -Cycles 1 -WorldSeconds 900 -Touch autochest.txt 2>&1 | grep -v "^lock taken" | tail -2
    bd=xbox-autotest; [ $n = normal ] && bd=xbox-autotest-normal
    echo "port 9998 in $tree/$bd: $(grep -c 'XBOX_NETLOG_PORT=9998' "$R/$tree/build/$bd/build.ninja")"
    sleep 6
    [ -f "$OUT/cofre-$v-$n.iso" ] && sh cofre250.sh "$OUT/cofre-$v-$n.iso" cofre-$v-$n 290 2>&1 | grep "done\|BAD\|STALE\|crash\|BUILD"
  done
  for p in xbox-release-exp xbox-release; do sh cola250.sh -Tree $tree -Preset $p -Data "$data" -Label $label | tail -2; done
done
echo "cola cofres done $(date +%H:%M)"
