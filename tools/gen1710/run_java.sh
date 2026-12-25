#!/bin/sh
# Compiles and runs Gen1710Dump.java against the real 1.7.10 jar (renamed with MCP names).
# usage: sh run_java.sh biomes|terrain|stats <seed> ...
HERE=$(cd "$(dirname "$0")" && pwd -W 2>/dev/null || pwd)
MCP="$HERE/../../../mcp-diff"
JDK="/c/Program Files/Eclipse Adoptium/jdk-25.0.5.8-hotspot/bin"
CP="$MCP/mc1710-named.jar"
for j in "$MCP"/v1710/libraries/*.jar; do CP="$CP;$j"; done
CLS="$HERE/out/java"
mkdir -p "$CLS"
"$JDK/javac" -nowarn -d "$CLS" -cp "$CP" "$HERE"/*.java 2>&1 | grep -v 'Unsafe\|^Note\|warning: \[removal\]\|sun.misc.Unsafe\|^ *\^\|^[0-9]* warning'
"$JDK/java" -Xmx1G --enable-native-access=ALL-UNNAMED --sun-misc-unsafe-memory-access=allow -cp "$CLS;$CP" ${MAIN:-Gen1710Dump} "$@"
