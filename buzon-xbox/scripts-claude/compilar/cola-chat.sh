# Chat fix in 1.6.4, 1.5.2 and 1.2.5: after the final 1.7.10 check, one lock turn per version (exp + normal).
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox"; L="$R/BUILD.lock"; C="$R/scripts-claude/compilar"; T="$1"
true
for s in bx164 bx bxopti30; do
  until ( set -o noclobber; echo "claude principal: $s chat $(date +%H:%M)" > "$L" ) 2>/dev/null; do sleep 1; done
  trap 'rm -f "$L"' EXIT
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$C/$s.ps1")" | grep -E "exit|error"
  rm -f "$L"; trap - EXIT; echo "$s fin $(date +%H:%M)"; sleep 5
done
