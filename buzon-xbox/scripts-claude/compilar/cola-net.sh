#!/bin/bash
# cola-net.sh turnos... (auto exp normal): cada compilacion de wt-1710-net en su propio turno del candado; 30 s libres entre turnos.
cd "$(dirname "$0")/../.."; S=scripts-claude/compilar; F=0
# Los .cpp nuevos entran por GLOB: sin reconfigurar no se compilan.
[ -n "$RECONF" ] && touch ../wt-1710-net/CMakeLists.txt
for t in "$@"; do
 until ( set -o noclobber; echo "net-1710: $t $(date +%H:%M)" > BUILD.lock ) 2>/dev/null; do sleep 1; done; trap 'rm -f BUILD.lock' EXIT
 echo "== $t $(date +%H:%M)"; case $t in auto0) powershell -NoProfile -ExecutionPolicy Bypass -File $S/at1710-net.ps1 -Native OFF;; auto1) powershell -NoProfile -ExecutionPolicy Bypass -File $S/at1710-net.ps1 -Native ON;; auto) powershell -NoProfile -ExecutionPolicy Bypass -File $S/at1710-net.ps1;; exp0) powershell -NoProfile -ExecutionPolicy Bypass -File $S/bx1710-net.ps1 -Presets xbox-release-exp -Native OFF;; normal0) powershell -NoProfile -ExecutionPolicy Bypass -File $S/bx1710-net.ps1 -Presets xbox-release -Native OFF;; exp) powershell -NoProfile -ExecutionPolicy Bypass -File $S/bx1710-net.ps1 -Presets xbox-release-exp;; normal) powershell -NoProfile -ExecutionPolicy Bypass -File $S/bx1710-net.ps1 -Presets xbox-release;; esac > /tmp/cola-net.$$ 2>&1
 rm -f BUILD.lock; trap - EXIT; cat /tmp/cola-net.$$; echo "libre $(date +%H:%M)"; if grep -qE "error C|error LNK|FAILED:|fatal error|exit [1-9]" /tmp/cola-net.$$; then F=1; break; fi; sleep 30
done; exit $F
