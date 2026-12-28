#!/bin/bash
# por-commit.sh commit...: base de 31 protocolos con el arbol de cada commit (arbol y compilacion aparte, sin tocar wt-1710-net)
cd "$(dirname "$0")/../.."; export PATH=/c/msys64/mingw64/bin:$PATH; A=245-pruebas/arbol7; W=../wt-1710-net
[ -d $A ] || git -C $W worktree add --detach "$(cygpath -am $A)" "$1" >/dev/null || exit 1
export PCDIR=245-pruebas/pc7
[ -f $PCDIR/build.ninja ] || { NJ=$(grep -oP 'CMAKE_MAKE_PROGRAM:FILEPATH=\K.*' 245-pruebas/pc/CMakeCache.txt); "/c/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe" -G Ninja -DCMAKE_MAKE_PROGRAM="$NJ" -DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/g++.exe -DCMAKE_C_COMPILER=C:/msys64/mingw64/bin/gcc.exe -DARBOL="$(cygpath -am $A)" -S 245-datos/pc -B $PCDIR > 245-pruebas/pc7-conf.log 2>&1 || { tail -5 245-pruebas/pc7-conf.log; exit 1; }; }
for c in "$@"; do git -C $A checkout -q --detach $c || exit 1
 echo "== $c $(date +%H:%M) $(git -C $A log -1 --format=%s)"; bash 245-datos/pc/c.sh p_base || { echo "NO COMPILA $c"; continue; }
 bash 245-datos/pc/compara.sh paso7-$c; done; echo FIN $(date +%H:%M)
