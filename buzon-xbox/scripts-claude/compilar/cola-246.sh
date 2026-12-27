# 246: one lock turn per version, 1.6.4 first (the user reported it there), exp + normal.
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox"; L="$R/BUILD.lock"; C="$R/scripts-claude/compilar"
for s in bx164 bx1710 bx bxopti30; do
  until ( set -o noclobber; echo "claude principal: $s fortaleza/rayas $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 7; done
  trap 'rm -f "$L"' EXIT
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$C/$s.ps1")"
  rm -f "$L"; trap - EXIT; echo "$s fin $(date +%H:%M)"; sleep 30
done
