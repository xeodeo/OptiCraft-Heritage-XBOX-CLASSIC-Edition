# 28-12: End enderman fix. Test builds (with log) of the 4 versions, 1.2.5 first, one lock turn each; copies to
# the launcher only a clean pair with the right stamp, and pushes. Does not upload to the console.
W="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; C="$W/buzon-xbox/scripts-claude/compilar"; K="$W/buzon-xbox/BUILD.lock"
L="/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft"
trap '[ -n "$MIO" ] && rm -f "$K"' EXIT
una() { # tree script version branch
  until (set -C; echo "claude principal: enderman $3 $(date +%H:%M)" > "$K") 2>/dev/null; do sleep 3; done; MIO=1
  h=$(git -C "$W/$1" rev-parse --short=8 HEAD)
  r=$(powershell -NoProfile -ExecutionPolicy Bypass -File "$C/$2"); rm -f "$K"; MIO=
  echo "$r" | grep -E 'exit|error|FAILED' | head
  ok=1; [ "$(echo "$r" | grep -c ' exit 0')" -ge 2 ] || ok=
  for f in xbox-exp/iso/OptiCraft_exp xbox/iso/OptiCraft; do grep -aq "$h" "$W/$1/bin/$f.xbe" && ! grep -aq "$h+" "$W/$1/bin/$f.xbe" || ok=; done
  [ -n "$ok" ] || { echo "$3 NO VALE"; return; }
  cp "$W/$1"/bin/xbox/iso/OptiCraft.xbe "$W/$1"/bin/xbox/iso/OptiCraft_720p.xbe "$W/$1"/bin/xbox-exp/iso/OptiCraft_exp.xbe "$W/$1"/bin/xbox-exp/iso/OptiCraft_exp_720p.xbe "$L/$3/" && echo "$3 EN EL LANZADOR $h"
  git -C "$W/$1" push -q xbox "$4" && echo "$3 PUSH"
  sleep 30
}
una wt-opti30 bxopti30.ps1 1.2.5 opti30-erluza
una wt-xbox-igualada bx.ps1 1.5.2 xbox-igualada-0612
una wt-164 bx164.ps1 1.6.4 port164
una wt-1710 bx1710.ps1 1.7.10 port1710
echo "FIN $(date +%H:%M)"
