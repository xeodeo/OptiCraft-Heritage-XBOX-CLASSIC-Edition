#!/bin/sh
# Makes the five paks from the recipes and compares them with the reference ones. Four at a time at most.
#   sh probar.sh <cache> <folder of the reference paks> <pcm_sfx.exe> <temporary folder>
here=$(cd "$(dirname "$0")" && pwd)
one() {
    ref="$REF/$1/assets.pak"; [ "$1" = newfeatures ] && ref="$REF/1.7.10/newfeatures.pak"
    python -I "$here/armar.py" "$here/recetas/$1.receta" "$CACHE" "$here/recetas/nuestros" "$EXE" "$TMP_OUT/$1.pak" &&
    python -I "$here/comparar.py" "$TMP_OUT/$1.pak" "$ref" "$here/recetas/sin-origen.txt" "$1"
}
CACHE=$1; REF=$2; EXE=$3; TMP_OUT=$4; mkdir -p "$TMP_OUT"
one newfeatures
for v in 1.2.5 1.5.2 1.6.4 1.7.10; do one $v & done
wait
