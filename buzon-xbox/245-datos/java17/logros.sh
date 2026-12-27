#!/bin/bash
# logros.sh: el servidor 1.7.10 (copia, 25640) da un logro, pone tormenta y contesta a un autocompletar; lo que recibe el nativo
cd "$(dirname "$0")/../../.."; B=buzon-xbox/245-pruebas; rm -f $B/srv1710/consola.txt
( cd $B/srv1710; ( sleep 32; for c in "achievement give achievement.openInventory Player" "weather thunder" "achievement give stat.jump Player"; do echo "$c"; sleep 2; done; sleep 8; echo "weather clear"; sleep 12; echo stop ) | "../../../servidor-1.2.5/jre8/bin/java.exe" -Xmx768M -jar server.jar nogui > consola.txt 2>&1 ) & S=$!
until grep -q "For help" $B/srv1710/consola.txt 2>/dev/null; do sleep 1; done; NATIVO17=1 bash buzon-xbox/245-datos/pc/corre.sh 80 p_red17 127.0.0.1 25640 48 2>&1 | grep -v "CHAT.*eco" | cut -c1-400; wait $S
