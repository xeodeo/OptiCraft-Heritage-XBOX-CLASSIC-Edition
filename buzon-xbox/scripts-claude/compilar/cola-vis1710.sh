#!/bin/sh
# 29-12: 1.7.10 test build with the ArchaicFix port (port1710-vis): lock turn, exp + normal, launcher copy, upload.
cd "$(dirname "$0")" || exit 1
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; K="$R/buzon-xbox/BUILD.lock"; W="$R/wt-1710-vis"
LD="/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.7.10"
MIO=; trap '[ -n "$MIO" ] && rm -f "$K"' EXIT
until (set -C; echo "claude: build wt-1710-vis $(date +%H:%M)" > "$K") 2>/dev/null; do sleep 3; done; MIO=1
echo "candado $(date +%H:%M:%S) $(git -C "$W" rev-parse --short HEAD) sucios=$(git -C "$W" status --short | wc -l)"
M=$(mktemp)
o=$(powershell -NoProfile -ExecutionPolicy Bypass -File bx1710-vis.ps1); echo "$o"
rm -f "$K"; MIO=; echo "suelto $(date +%H:%M:%S)"
[ "$(echo "$o" | grep -c '^xbox-release.* exit 0')" -ge 2 ] || { echo "FIN-MAL compilar"; exit 1; }
echo "$o" | grep -E "error C|error LNK|FAILED|fatal error" && { echo "FIN-MAL compilar"; exit 1; }
B="$R/respaldo-paks/2026-12-29-xbe1710"; mkdir -p "$B" && cp -pn "$LD"/*.xbe "$B/" || exit 1
for f in xbox-exp/iso/OptiCraft_exp xbox-exp/iso/OptiCraft_exp_720p xbox/iso/OptiCraft xbox/iso/OptiCraft_720p; do
  s="$W/bin/$f.xbe"; [ "$s" -nt "$M" ] || { echo "FIN-MAL viejo: $f"; exit 1; }
  cp "$s" "$LD/" || exit 1
done
rm -f "$M"; md5sum "$LD"/*.xbe
sh subir262.sh 1.7.10
