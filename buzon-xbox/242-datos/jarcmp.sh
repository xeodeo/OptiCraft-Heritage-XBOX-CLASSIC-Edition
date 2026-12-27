# new twin vs the jar over every biome region: jarcmp.sh <seed>
MCP="../../../mcp-diff"; H="$(pwd -W)"; J="/c/Program Files/Eclipse Adoptium/jdk-25.0.5.8-hotspot/bin/java"
CP="$H/$MCP/mc1710-named.jar"; for j in "$H"/$MCP/v1710/libraries/*.jar; do CP="$CP;$j"; done
s=$1; while read b x z r; do
 "$J" -Xmx1G --enable-native-access=ALL-UNNAMED --sun-misc-unsafe-memory-access=allow -cp "$H/out/java;$CP" Gen1710Dump terrain $s out/j$s.bin $x 8 0 $z >/dev/null 2>&1
 ./out/new/dump_cpp_x86.exe terrain $s out/c$s.bin $x 8 0 $z >/dev/null
 ./out/new/dump_cpp.exe terrain $s out/d$s.bin $x 8 0 $z >/dev/null; ./out/fxo/dump_cpp_x86.exe terrain $s out/f$s.bin $x 8 0 $z >/dev/null
 echo "seed $s biome $b at $x,$z: $(python -I compare.py out/j$s.bin out/c$s.bin | head -3 | tr '\n' ' ')"
 echo "  x64 new: $(python -I compare.py out/j$s.bin out/d$s.bin | head -3 | tr "\n" " ")"; echo "  x86 new + sin/cos fix: $(python -I compare.py out/j$s.bin out/f$s.bin | head -3 | tr "\n" " ")"
done < ../../../buzon-xbox/242-datos/biomas-$s.txt
rm -f out/[jcdf]$s.bin
