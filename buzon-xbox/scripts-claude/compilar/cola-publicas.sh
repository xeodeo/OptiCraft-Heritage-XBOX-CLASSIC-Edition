# 28-12: public builds of the 4 versions into Desktop/release nueva/publicas-sin-log. One lock turn per
# version, so the agents can use the compiler and xemu in between. Publishes nothing.
W="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; WW="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"
C="$W/buzon-xbox/scripts-claude/compilar"; K="$W/buzon-xbox/BUILD.lock"; O="/c/Users/xeodeo/Desktop/release nueva/publicas-sin-log"
trap '[ -n "$MIO" ] && rm -f "$K"' EXIT
una() { # tree label title data
  until (set -C; echo "publicas $2 $(date +%H:%M)" > "$K") 2>/dev/null; do sleep 7; done; MIO=1
  h=$(git -C "$W/$1" rev-parse --short=8 HEAD)
  [ -z "$(git -C "$W/$1" status -s -uno)" ] || { echo "$2 ARBOL SUCIO"; rm -f "$K"; MIO=; return; }
  r=$(powershell -NoProfile -ExecutionPolicy Bypass -File "$C/bxpub.ps1" -Tree "$1" -Label "$2" -Title "$3" -Data "$4")
  echo "$r"; limpio=$(git -C "$W/$1" status -s -uno); rm -f "$K"; MIO=
  [ "$(echo "$r" | grep -c ' exit 0')" = 4 ] && [ -z "$limpio" ] || { echo "$2 NO VALE"; return; }
  mkdir -p "$O/$2"
  cp "$W/$1"/bin/xbox-public/iso/OptiCraft.xbe "$W/$1"/bin/xbox-public/iso/OptiCraft_720p.xbe "$W/$1"/bin/xbox-public-exp/iso/OptiCraft_exp.xbe "$W/$1"/bin/xbox-public-exp/iso/OptiCraft_exp_720p.xbe "$O/$2/" || { echo "$2 FALTAN XBE"; return; }
  for f in "$O/$2"/*.xbe; do echo "$2 $(basename "$f") $(stat -c %s "$f") ip=$(grep -ac '192\.168\.0\.' "$f") debuglog=$(grep -ac 'debug\.log' "$f") $h"; done
}
una wt-1710 1.7.10 0xFFFF4F47 "$WW/wt-1710/build/port1710-data"
una wt-164 1.6.4 0xFFFF4F43 "$WW/wt-164/build/port164-data"
una wt-xbox-igualada 1.5.2 0xFFFF4F43 "$WW/wt-152-codex/build/xbox-release/port152-data"
una wt-opti30 1.2.5 0xFFFF4F43 "$WW/OptiCraftHeritageEdition/data"
echo "FIN $(date +%H:%M)"
