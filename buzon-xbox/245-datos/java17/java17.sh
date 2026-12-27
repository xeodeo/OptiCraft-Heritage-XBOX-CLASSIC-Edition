#!/bin/bash
# java17.sh S [N semilla] | C [N]: nuestro lector/escritor del protocolo 5 contra las clases de Minecraft 1.7.10
cd "$(dirname "$0")/../../.."; J="/c/Program Files/Eclipse Adoptium/jdk-25.0.5.8-hotspot/bin"; B=buzon-xbox/245-pruebas/java17; CP="mcp-diff/mc1710-named.jar;servidor-1.7.10-prueba/server.jar"; A="$(cygpath -m "$PWD/$B")"; mkdir -p $B
"$J/javac" -nowarn -cp "$CP" -d $B buzon-xbox/245-datos/java17/Comprueba.java 2>&1 | grep -v "^Note"
if [ "$1" = S ]; then python buzon-xbox/245-datos/java17/gen17.py ${2:-40000} ${3:-1} > $B/tramas.txt; bash buzon-xbox/245-datos/pc/corre.sh 300 p_java17 entra "$A/tramas.txt" "$A/S.txt"; else bash buzon-xbox/245-datos/pc/corre.sh 300 p_java17 sale ${2:-20000} "$A/C.txt"; fi
"$J/java" -cp "$B;$CP" Comprueba $1 $B/$1.txt 2>&1 | cut -c1-420
