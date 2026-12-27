#!/bin/bash
# compara.sh carpeta [protos...]: pasa base.sh con el codigo actual y lo compara con la base guardada (245-datos/base/md5.txt)
H="$(cd "$(dirname "$0")/../.." && pwd)"; C=$1; shift; P=${*:-$(cat "$H/245-datos/pc/protos.txt")}
rm -rf "$H/245-pruebas/$C"; bash "$H/245-datos/pc/base.sh" "$C" $P > "$H/245-pruebas/$C.log" 2>&1
B=0; I=0; for p in $P; do if cmp -s "$H/245-pruebas/$C/$p.txt" "$H/245-pruebas/base-objetos/$p.txt"; then I=$((I+1)); else echo "DISTINTO $p"; B=1; fi; done; echo "iguales $I de $(echo $P | wc -w)"; exit $B
