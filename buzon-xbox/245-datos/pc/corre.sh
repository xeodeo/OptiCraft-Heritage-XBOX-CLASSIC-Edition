#!/bin/bash
# corre.sh segundos p_xxx args... : ejecuta una COPIA (un exe caido se queda a veces bloqueado) y, si cae, saca la pila
H="$(cd "$(dirname "$0")/../.." && pwd)"; export PATH=/c/msys64/mingw64/bin:$PATH; T=$1; P=$2; shift 2; mkdir -p "$H/245-pruebas/corre"; X="$H/245-pruebas/corre/$P-$$.exe"; cp "$H/${PCDIR:-245-pruebas/pc}/$P.exe" "$X"; cd "$H/245-pruebas/datos"
"$X" "$@" 2> "$X.err" & J=$!; ( sleep $T; kill -9 $J ) >/dev/null 2>&1 & K=$!; wait $J; R=$?; kill $K 2>/dev/null
if grep -q CAIDA "$X.err"; then python "$H/245-datos/pc/pila.py" "$X" "$X.err" | head -14 >&2; fi; rm -f "$X" "$X.err" 2>/dev/null; exit $R
