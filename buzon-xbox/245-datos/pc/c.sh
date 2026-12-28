#!/bin/bash
# c.sh [objetivo...]: compila las pruebas de PC (8 hilos, prioridad baja para no frenar la compilacion de la Xbox)
export PATH=/c/msys64/mingw64/bin:$PATH; cd "$(dirname "$0")/../.."
N="/c/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe"
nice -n 15 "$N" -j 8 -C ${PCDIR:-245-pruebas/pc} -k 0 "$@" > ${PCDIR:-245-pruebas/pc}.log 2>&1; R=$?
grep -E "error|FAILED|undefined|multiple def" ${PCDIR:-245-pruebas/pc}.log | cut -c1-260 | head -${LIN:-25}; tail -1 ${PCDIR:-245-pruebas/pc}.log | cut -c1-120; exit $R
