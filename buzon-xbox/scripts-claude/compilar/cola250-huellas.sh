#!/bin/sh
# mem-1710 (buzon 250): IntCache fingerprints for 1.5.2 and 1.2.5: autotest ISOs after (HEAD) and
# before (HEAD with the IntCache commit reverted, detached), one seed per ISO; then the runs.
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
R="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"
OUT="C:/Users/xeodeo/AppData/Local/Temp/claude/s/788894935159/scratchpad/iso250"
REG="0 S S 8|0 20 -30 8|0 -40 10 8|-1 30 30 6|1 -8 -3 5"
cd "$SP"
for spec in "wt-152-mem|igualada-mem|f8a77f60|1.5.2|$R/wt-152-codex/build/xbox-release/port152-data" "wt-125-mem|opti30-mem|2ce624fe|1.2.5|$R/OptiCraftHeritageEdition/data"; do
  IFS='|' read tree branch ic label data <<E2
$spec
E2
  v=$(echo $label | tr -d .)
  for phase in despues antes; do
    [ -f "$OUT/h$v-$phase-12345.iso" ] && [ -f "$OUT/h$v-$phase-20261008.iso" ] && continue
    SKIPREVERT=0
    if [ $phase = antes ] && [ $SKIPREVERT = 0 ]; then git -C "$R/$tree" checkout -q --detach && { git -C "$R/$tree" revert --no-commit $ic || { python resolver-antes.py "$R/$tree" && git -C "$R/$tree" add src/client/Minecraft.cpp; }; } || { echo "revert failed $tree"; exit 1; }; fi
    for s in 12345 20261008; do
      sleep 6
      sh tandaat.sh h$v-$phase-$s -Tree $tree -Data "$data" -Label $label -Mode gen -Seeds "1 $s" -Regions "$REG" 2>&1 | grep -v "^lock taken" | tail -3
    done
    if [ $phase = antes ]; then git -C "$R/$tree" reset -q --hard && git -C "$R/$tree" checkout -q $branch; fi
  done
done
for v in 152 125; do for phase in antes despues; do for s in 12345 20261008; do
  [ -f "$OUT/h$v-$phase-$s.iso" ] || { echo "missing h$v-$phase-$s"; continue; }
  [ -s netlog-250-h$v-$phase-$s.txt ] && continue
  sleep 6
  sh tanda250b.sh run "$OUT/h$v-$phase-$s.iso" netlog-250-h$v-$phase-$s.txt 240 2>&1 | tail -1
done; done; done
echo "cola huellas done $(date +%H:%M)"
