# ProtocolRegistry (chat JSON) es siempre el nuevo: el viejo se colgaba en la ronda 56163 de la 338 (arreglado en 87d655ae).
# uso (desde buzon-xbox/245-datos): sh fuzz.sh <commit viejo> <arbol nuevo>. Semilla = numero de protocolo. 60000 rondas, tramas S->C y paquetes C->S.
export PATH=/c/msys64/mingw64/bin:$PATH; N="$2/src/net/minecraft/src"; mkdir -p t/base; git -C "$2" archive "$1" src/net/minecraft/src/protocol | tar x -C t/base
for q in base new; do [ $q = base ] && P=t/base/src/net/minecraft/src || P="$N"
g++ -std=c++17 -O1 -DPROTOCOL_STANDALONE_TEST -Istub -I"$P" -I"$N" -I"$2/src" difer.cpp tuberia.cpp "$P"/protocol/{PreFlatteningAdapter,PreFlatteningMappings}.cpp "$N"/protocol/ProtocolRegistry.cpp -o t/$q.exe -lz -static || exit 1; done
for p in ${FP:-107 108 109 110 210 315 316 335 338}; do ./t/base.exe $p > t/b$p; ./t/new.exe $p > t/n$p; echo "$p lineas $(wc -l < t/b$p) distintas $(diff t/b$p t/n$p | grep -c '^<')"; diff t/b$p t/n$p > fuzz-$p.diff; done
