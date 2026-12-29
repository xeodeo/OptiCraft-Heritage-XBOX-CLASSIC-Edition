cd "$(dirname "$0")/.."
P="python 245-datos/paso8.py"
bash scripts-claude/compilar/xemu-net.sh "$P OFF auto-1.2.5" "$P ON guardado-1.6.4-1-0" "$P ON guardado-1.7.10-0-1" "$P ON guardado-1.7.10-2-0" "$P ON fijo-1.2.5-29" "$P ON auto-1.20.1" "$P ON auto-26.2"
bash scripts-claude/compilar/cola-net.sh auto0
bash scripts-claude/compilar/xemu-net.sh "$P OFF auto-1.7.10" "$P ON auto-1.7.10"
echo FIN
