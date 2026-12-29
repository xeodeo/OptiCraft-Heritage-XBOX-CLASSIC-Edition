cd "$(dirname "$0")/.."
until [ $(grep -c "^libre" 245-pruebas/c8.txt) -ge 5 ] && grep -q "^FIN-DET" 245-pruebas/deteccion.txt; do sleep 2; done; sleep 30
P="python 245-datos/paso8.py ON"
bash scripts-claude/compilar/xemu-net.sh "python 245-datos/paso7/paso7.py ON vuelve" "$P auto-1.7.10" "$P mudo" "$P auto-1.6.4" "$P auto-1.2.5" "$P auto-1.5.2" "$P auto-1.8.9" "$P auto-1.12.2" "$P auto-1.20.1" "$P auto-26.2" "$P guardado-1.6.4-1-0" "$P guardado-1.7.10-0-1" "$P guardado-1.7.10-2-0" "$P fijo-1.5.2-61" "$P fijo-1.2.5-29" "$P fijo-1.8.9-47" "$P fijo-1.12.2-340" "$P fijo-1.20.1-763" "$P fijo-26.2-776" "$P fijo-1.6.4-78"
echo FIN
