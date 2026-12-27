#!/bin/sh
# tandas.sh <tag> : every batch of 6 regions in its own boot (more run out of memory: the harness never ticks,
# so entities and scheduled ticks of dropped regions pile up). The lock is taken and released per batch.
tag=$1; D="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox"; W="$(cygpath -w "$D/242-datos")"
mkdir -p "$D/242-datos/$tag"; cd "$D/scripts-claude/compilar"
for t in ${2:-$(ls "$D/242-datos/tandas")}; do
  case $t in A*) w="20261008 1 0 0";; *) w="7 0 0 0";; esac
  sh cola-optgen.sh "xemu gentest $tag $t" xemu1710-optgen.ps1 -Tag $tag -World "$w" -Regions "$W\\tandas\\$t" -Out "$W\\$tag\\$t.log" -Seconds 240
  sleep 30 # lets the others in the queue take the lock
  echo "$t done=$(grep -ac 'gentest\] done' "$D/242-datos/$tag/$t.log") chunks=$(grep -ac 'gentest\] chunk' "$D/242-datos/$tag/$t.log") crash=$(grep -ac 'E\]\[crash' "$D/242-datos/$tag/$t.log")"
done
