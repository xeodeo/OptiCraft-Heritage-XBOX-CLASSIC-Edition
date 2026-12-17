#!/bin/sh
# Builds dump_cpp as a bare PS2 ELF (no game, no IOP modules) to time the
# 1.16.5 Nether generator on the EE and check its hash against the host build:
#   sh build_ps2.sh <outdir>
#   pcsx2-qt.exe -fastboot -elf <outdir>/nether_bench.elf
# With no arguments dump_cpp runs "hash 12345 -2 4" and "decorhash 12345 -2 4"
# and appends the lines to host:nether_bench.txt (PCSX2 HostFs, next to the ELF).
# Same EE float flags as the game (cmake/ps2.cmake + -ffp-contract=off).
HERE='/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-152-ps2/tools/nether1165'
ROOT="$HERE/../.."
OUT="${1:-$HERE/out}"
PSDEV="${PSDEV:-$ROOT/../OptiCraftHeritageEdition/psdevwindows}"
mkdir -p "$OUT"
"$PSDEV/ee/bin/mips64r5900el-ps2-elf-g++" -std=gnu++17 -D_EE -DPS2 -D__PS2__ -DPS2_PLATFORM -DNETHER1165_FLOAT_CORE=0 \
  -O2 -G0 -fno-math-errno -fno-trapping-math -ffp-contract=off \
  -I"$PSDEV/ps2sdk/ee/include" -I"$PSDEV/ps2sdk/common/include" \
  -I"$ROOT/src" -I"$ROOT/src/net/minecraft/src" \
  "$HERE/dump_cpp.cpp" \
  "$ROOT/src/net/minecraft/src/Nether1165Noise.cpp" \
  "$ROOT/src/net/minecraft/src/Nether1165Generator.cpp" \
  "$ROOT/src/net/minecraft/src/Nether1165Features.cpp" \
  "$ROOT/src/java/Random.cpp" "$ROOT/src/java/StrictMathCompat.cpp" \
  -x c "$ROOT"/src/java/fdlibm/*.c -x none \
  -T"$PSDEV/ps2sdk/ee/startup/linkfile" -L"$PSDEV/ps2sdk/ee/lib" \
  -o "$OUT/nether_bench.elf"
