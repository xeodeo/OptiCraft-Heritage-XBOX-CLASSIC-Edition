export PATH=/c/msys64/mingw64/bin:$PATH; W=../../wt-1710-net/src/net/minecraft/src
g++ -std=c++17 -O1 -DPROTOCOL_STANDALONE_TEST -Istub -I$W -I../../wt-1710-net/src bot17.cpp tuberia.cpp $W/protocol/PreFlatteningAdapter.cpp $W/protocol/PreFlatteningMappings.cpp $W/protocol/ProtocolRegistry.cpp -o bot17.exe -lz -lws2_32 -static 2>&1 | grep -E "error|undefined"
