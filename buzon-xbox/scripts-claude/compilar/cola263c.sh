# same world, old system (5) against ArchaicFix port + scheduler lanes (4)
B="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; K="$B/buzon-xbox/BUILD.lock"; C="$B/buzon-xbox/scripts-claude/compilar"; W="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico"
trap '[ -n "$MIO" ] && rm -f "$K"' EXIT
until (set -C; echo "claude principal: 263 turnos $(date +%H:%M)" > "$K") 2>/dev/null; do sleep 1; done; MIO=1
for r in 4 5; do date +%H:%M:%S; export VISRUN=$r
powershell -NoProfile -ExecutionPolicy Bypass -File "$C/at1710-visb.ps1" | grep -a 'exit\|error'
python -u -I "$C/xemu1710vis.py" "$W/buzon-xbox/263-datos/t$r.txt" 330; done
rm -f "$K"; MIO=; date +%H:%M:%S
