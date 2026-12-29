cd "$(dirname "$0")/.."
until grep -q "^FIN" 245-pruebas/x8c.txt; do sleep 2; done
bash scripts-claude/compilar/xemu-net.sh "python 245-datos/paso8.py OFF auto-1.7.10"
echo FIN
