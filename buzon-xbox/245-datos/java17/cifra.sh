#!/bin/bash
# cifra.sh [segundos] [libro]: NetworkManager de verdad contra el servidor 1.7.10 (copia en 245-pruebas/srv1710, puerto 25640),
# sin cifrar y cifrado (Cifra.java con las clases de Minecraft, 25650), con el traductor y con el nativo.
cd "$(dirname "$0")/../../.."; J="/c/Program Files/Eclipse Adoptium/jdk-25.0.5.8-hotspot/bin"; B=buzon-xbox/245-pruebas; CP="mcp-diff/mc1710-named.jar;servidor-1.7.10-prueba/server.jar"; T=${1:-20}
mkdir -p $B/java17; "$J/javac" -nowarn -cp "$CP" -d $B/java17 buzon-xbox/245-datos/java17/Cifra.java 2>&1 | grep -v ^Note
( cd $B/srv1710; exec "../../../servidor-1.2.5/jre8/bin/java.exe" -Xmx768M -jar server.jar nogui > consola.txt 2>&1 < <(sleep 900) ) & S=$!
until grep -q "For help" $B/srv1710/consola.txt 2>/dev/null; do sleep 1; done
for n in "" 1; do for p in 25640 25650; do echo "== ${n:+nativo}${n:-traductor} $p $2"; if [ $p = 25650 ]; then "$J/java" -cp "$B/java17;$CP" Cifra 25650 25640 > $B/cifra.txt 2>&1 & C=$!; until grep -q LISTO $B/cifra.txt; do sleep .2; done; fi
 if [ -n "$n" ]; then export NATIVO17=1; else unset NATIVO17; fi; bash buzon-xbox/245-datos/pc/corre.sh $((T+30)) p_red17 127.0.0.1 $p $T $2 2>&1 | sort | uniq -c | sort -rn | cut -c1-200 | head -40; [ $p = 25650 ] && { sleep 1; kill $C 2>/dev/null; cat $B/cifra.txt; }; sleep 2; done; done
kill $S; grep -E "lost|logged|Exception|WARN" $B/srv1710/consola.txt | tail -20
