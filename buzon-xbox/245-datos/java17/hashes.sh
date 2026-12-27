#!/bin/bash
# hashes.sh N: N entradas cifradas cortas; el hash nuestro y el de Java tienen que ser iguales, tambien los negativos
cd "$(dirname "$0")/../../.."; J="/c/Program Files/Eclipse Adoptium/jdk-25.0.5.8-hotspot/bin"; B=buzon-xbox/245-pruebas; CP="mcp-diff/mc1710-named.jar;servidor-1.7.10-prueba/server.jar"; ok=0; neg=0; export NATIVO17=1
for i in $(seq ${1:-12}); do "$J/java" -cp "$B/java17;$CP" Cifra 25650 1 > $B/cifra.txt 2>&1 & until grep -q LISTO $B/cifra.txt; do sleep .1; done
 a=$(bash buzon-xbox/245-datos/pc/corre.sh 20 p_red17 127.0.0.1 25650 1 2>&1 | grep -a HASH); wait $! 2>/dev/null; b=$(grep -a HASH $B/cifra.txt); [ -n "$a" ] && [ "$a" = "$b" ] && ok=$((ok+1)) || echo "MAL $a / $b"; case "$b" in *-*) neg=$((neg+1));; esac; done; echo "iguales $ok de $1, negativos $neg"
