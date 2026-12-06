#!/bin/sh
# Compiles and runs NetherDump.java against the real 1.16.5 jar.
# usage: sh run_java.sh <seed> <out.bin> [chunkMin] [chunkCount] [nocarve]
HERE=$(cd "$(dirname "$0")" && pwd -W 2>/dev/null || pwd)
MCP="$HERE/../../../mcp-diff"
CP="$MCP/mc1165-named.jar"
for j in "$MCP"/v1165/libs/*.jar; do CP="$CP;$j"; done
CLS="$HERE/out/java"
mkdir -p "$CLS"
javac -nowarn -d "$CLS" -cp "$CP" "$HERE/NetherDump.java" "$HERE/NetherDecorDump.java" "$HERE/NetherStructDump.java" 2>&1 | grep -v '^Note' 
java -cp "$CLS;$CP" ${MAIN:-NetherDump} "$@"
