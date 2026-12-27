#!/bin/bash
# base.sh carpeta protos... : p_base de cada protocolo (con su sesion grabada si la hay) a carpeta/<proto>.txt; md5 al final
H="$(cd "$(dirname "$0")/../.." && pwd)"; D="$H/245-pruebas/$1"; mkdir -p "$D"; shift; N=${N:-20000}
uno(){ S=$1; case $1 in 4) S=5;; 17|22|23|28) S=29;; 39|51|60) S=61;; 73|74) S=78;; esac; # sin servidor propio: la sesion de la version vecina
 if [ -f "$H/245-pruebas/sesiones/$S.s2c" ]; then S="$(cygpath -m "$H/245-pruebas/sesiones/$S")"; else S=-; fi; bash "$H/245-datos/pc/corre.sh" ${T:-500} p_base $1 "$S" $N > "$D/$1.txt" 2> "$D/$1.err"; R=$?; echo "$1 salida=$R $(grep -c . "$D/$1.txt") lineas, $(grep -a '^== ' "$D/$1.txt" | tr '\n' ' ') $(head -3 "$D/$1.err" | tr '\n' ' ')"; [ -s "$D/$1.err" ] || rm -f "$D/$1.err"; }
export -f uno; export H D N T PCDIR; printf '%s\n' "$@" | xargs -P 6 -I{} bash -c 'uno {}' < /dev/stdin
