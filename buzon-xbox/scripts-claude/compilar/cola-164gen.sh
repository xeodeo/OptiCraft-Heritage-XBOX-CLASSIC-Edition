# 27-12: builds port164 with the fast generation (exp + normal), copies it to the launcher only if both
# built clean from the merged commit, pushes, and then waits for the console to upload it.
W="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; C="$W/buzon-xbox/scripts-claude/compilar"
L="/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.6.4"
H=$(git -C "$W/wt-164" rev-parse --short=8 HEAD)
sh "$C/cola-164ram.sh" | tee /tmp/c164.txt
[ "$(grep -c 'exit 0' /tmp/c164.txt)" -ge 2 ] && ! grep -qE "error C|error LNK|FAILED|fatal error" /tmp/c164.txt || { echo "NO COMPILA"; exit 1; }
for f in xbox-exp/iso/OptiCraft_exp xbox/iso/OptiCraft; do
  grep -aq "$H" "$W/wt-164/bin/$f.xbe" || { echo "SELLO DISTINTO en $f"; exit 1; }
  grep -aq "$H+" "$W/wt-164/bin/$f.xbe" && { echo "ARBOL SUCIO en $f"; exit 1; }
done
cp "$W"/wt-164/bin/xbox/iso/OptiCraft.xbe "$W"/wt-164/bin/xbox/iso/OptiCraft_720p.xbe "$W"/wt-164/bin/xbox-exp/iso/OptiCraft_exp.xbe "$W"/wt-164/bin/xbox-exp/iso/OptiCraft_exp_720p.xbe "$L/" && echo "EN EL LANZADOR $H"
git -C "$W/wt-164" push -q xbox port164 && echo "PUSH $H"
sh "$C/subir-cola.sh" subir164.sh
