#!/bin/sh
# mem-1710 (buzon 250): one batch under BUILD.lock (at most ~5 min).
#   isos <tag> "<seeds>" "<regions>"  : one autotest ISO per seed, kept as iso250/<tag>-<seed>.iso
#   run <iso> <log> <seconds>          : boot one ISO in xemu (64 MB), log UDP 9998, close it
L="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
OUT="C:/Users/xeodeo/AppData/Local/Temp/claude/s/788894935159/scratchpad/iso250"
mkdir -p "$OUT"
until ( set -o noclobber; echo "mem-1710: $1 250 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
echo "lock taken $(date +%H:%M:%S)"
if [ "$1" = isos ]; then
  for s in $3; do
    powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/at164-mem.ps1" -Mode gen -Seeds "1 $(echo $s | tr , " ")" -Regions "$4" | grep -v LNK4229
    cp "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164-mem/bin/xbox-autotest/OptiCraft.iso" "$OUT/$2-$s.iso"
  done
elif [ "$1" = run ]; then
  powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/xemu250.ps1" -Iso "$2" -Out "$SP/$3" -Seconds $4
fi
grep -q "^mem-1710" "$L" && rm -f "$L"
echo "lock released $(date +%H:%M:%S)"
