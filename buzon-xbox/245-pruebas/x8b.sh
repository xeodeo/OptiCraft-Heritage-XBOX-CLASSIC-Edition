cd "$(dirname "$0")/.."
until grep -q "^FIN" 245-pruebas/x8.txt; do sleep 2; done
P="python 245-datos/paso8.py"
bash scripts-claude/compilar/xemu-net.sh "$P OFF auto-1.2.5"
bash scripts-claude/compilar/cola-net.sh auto0
bash scripts-claude/compilar/xemu-net.sh "$P OFF auto-1.7.10" "$P ON auto-1.7.10" "$P OFF fijo-1.2.5-29"
echo FIN
