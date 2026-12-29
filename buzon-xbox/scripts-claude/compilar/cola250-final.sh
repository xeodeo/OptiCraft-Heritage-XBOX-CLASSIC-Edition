#!/bin/sh
# mem-1710 (buzon 250): after the chest queue: exp+normal releases of the 4 mem trees, push, then the End check.
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
R="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"
cd "$SP"
until grep -q "cola cofres2 done" cola250-cofres2.out; do sleep 20; done
D164="$R/wt-164/build/port164-data"; D152="$R/wt-152-codex/build/xbox-release/port152-data"; D125="$R/OptiCraftHeritageEdition/data"; D1710="$R/wt-1710/build/port1710-data"
for spec in "wt-164-mem|1.6.4|$D164" "wt-1710-mem|1.7.10|$D1710" "wt-152-mem|1.5.2|$D152" "wt-125-mem|1.2.5|$D125"; do
  IFS='|' read tree label data <<E2
$spec
E2
  ok=1
  for p in xbox-release-exp xbox-release; do
    sh cola250.sh -Tree $tree -Preset $p -Data "$data" -Label $label | tail -1
    n=$(grep -c "error C\|error LNK" $tree-$p.log); echo "$tree $p errors: $n"; [ "$n" = 0 ] || ok=0
  done
  [ $ok = 1 ] && git -C "$R/$tree" push -q xbox HEAD 2>&1 | grep -v "^remote: *$" | tail -1 && echo "$tree pushed $(git -C "$R/$tree" rev-parse --short HEAD)"
done
sh cola250-end.sh
echo "cola final done $(date +%H:%M)"
