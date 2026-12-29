#!/bin/sh
# mem-1710 (buzon 250): autotest build batches under BUILD.lock until done, then keep the ISO.
#   tandaat.sh <isoname> <atmem.ps1 args...>
L="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
OUT="C:/Users/xeodeo/AppData/Local/Temp/claude/s/788894935159/scratchpad/iso250"
name=$1; shift
tree=$(echo "$@" | sed -n 's/.*-Tree \([^ ]*\).*/\1/p')
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do
  until ( set -o noclobber; echo "mem-1710: autotest $name 250 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
  echo "lock taken $(date +%H:%M:%S)"
  out=$(powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/atmem.ps1" "$@" 2>&1)
  echo "$out" | grep -v "^\[" | tail -8
  grep -q "^mem-1710" "$L" && rm -f "$L"
  echo "lock released $(date +%H:%M:%S)"
  if echo "$out" | grep -q "build exit"; then
    f="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/$tree/bin/xbox-autotest/OptiCraft.iso"
    echo "$out" | grep -q "build exit 0" && [ -f "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/$tree/bin/xbox-autotest/OptiCraft.exe" ] && cp "$f" "$OUT/$name.iso" && echo "iso $name kept"
    break
  fi
  sleep 30
done
