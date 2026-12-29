#!/bin/sh
# mem-1710 (buzon 250): runs an autochest ISO under BUILD.lock with screen captures.
#   cofre250.sh <iso> <tag> <seconds>
L="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
until ( set -o noclobber; echo "mem-1710: cofre $2 250 $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
echo "lock taken $(date +%H:%M:%S)"
rm -f "$SP/netlog-250-$2.txt"
python "$SP/capturas250.py" "$SP/netlog-250-$2.txt" "$SP/capturas-250/$2" $(( $3 - 5 )) &
cp=$!
powershell -NoProfile -ExecutionPolicy Bypass -File "$SP/xemu250.ps1" -Iso "$1" -Out "$SP/netlog-250-$2.txt" -Seconds $3
kill $cp 2>/dev/null; wait $cp 2>/dev/null
grep -q "^mem-1710" "$L" && rm -f "$L"
echo "lock released $(date +%H:%M:%S)"
grep -E "BUILD|autochest|crash\]" "$SP/netlog-250-$2.txt" | grep -v SNAP
ls "$SP/capturas-250/$2" 2>/dev/null
