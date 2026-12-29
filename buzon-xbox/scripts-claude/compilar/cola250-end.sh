#!/bin/sh
# mem-1710 (buzon 250): End check for 1.5.2 and 1.2.5: End-only gentest ISOs (seeds 12345 and
# 20261008) after (clean HEAD) and before (IntCache commit reverted, detached), each run twice.
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
R="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"
OUT="C:/Users/xeodeo/AppData/Local/Temp/claude/s/788894935159/scratchpad/iso250"
cd "$SP"
for spec in "wt-152-mem|igualada-mem|f8a77f60|1.5.2|$R/wt-152-codex/build/xbox-release/port152-data" "wt-125-mem|opti30-mem|2ce624fe|1.2.5|$R/OptiCraftHeritageEdition/data"; do
  IFS='|' read tree branch ic label data <<E2
$spec
E2
  v=$(echo $label | tr -d .)
  for phase in despues antes; do
    [ -f "$OUT/e$v-$phase.iso" ] && continue
    if [ $phase = antes ]; then git -C "$R/$tree" checkout -q --detach && { git -C "$R/$tree" revert --no-commit $ic || { python resolver-antes.py "$R/$tree" && git -C "$R/$tree" add src/client/Minecraft.cpp; }; } || { echo "revert failed $tree"; exit 1; }; fi
    echo "$tree $phase tree: $(git -C "$R/$tree" rev-parse --short HEAD) changes: $(git -C "$R/$tree" status --short | tr '\n' ' ')"
    sleep 30
    sh tandaat.sh e$v-$phase -Tree $tree -Data "$data" -Label $label -Mode gen -Seeds "1 12345 20261008" -Regions "1 -8 -3 5" 2>&1 | grep -v "^lock taken" | tail -2
    grep -c "XBOX_NETLOG_PORT=9998" "$R/$tree/build/xbox-autotest/build.ninja"
    if [ $phase = antes ]; then git -C "$R/$tree" reset -q --hard && git -C "$R/$tree" checkout -q $branch; fi
  done
done
for v in 152 125; do for phase in antes despues; do for r in 1 2; do
  [ -f "$OUT/e$v-$phase.iso" ] || { echo "missing e$v-$phase"; continue; }
  [ -s netlog-250-e$v-$phase-$r.txt ] && continue
  sleep 30
  sh tanda250b.sh run "$OUT/e$v-$phase.iso" netlog-250-e$v-$phase-$r.txt 200 2>&1 | tail -1
done; done; done
echo "cola end done $(date +%H:%M)"
