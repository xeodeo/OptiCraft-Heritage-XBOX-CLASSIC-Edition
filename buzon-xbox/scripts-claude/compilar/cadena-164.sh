L="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
while [ -f "$L" ]; do sleep 10; done
echo "claude build 1.6.4 titleid" > "$L"
powershell -NoProfile -File C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/bx164.ps1 2>&1 | grep -v LNK4229 | grep "exit\|error"
rm -f "$L"
W="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164"; LD=C:/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.6.4
cp "$W/bin/xbox/iso/OptiCraft.xbe" "$W/bin/xbox/iso/OptiCraft_720p.xbe" "$W/bin/xbox-exp/iso/OptiCraft_exp.xbe" "$W/bin/xbox-exp/iso/OptiCraft_exp_720p.xbe" $LD/ && echo copiado
sh C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar/subir164.sh xbe 2>&1 | tail -5
