#!/bin/sh
L="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/BUILD.lock"
S="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
while [ -f "$L" ]; do sleep 30; done
echo "claude nether1165 paso2 build" > "$L"
cd "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-152-ps2"
C="/c/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
"$C" --build --preset ps2-release > "$S/ps2.log" 2>&1; echo "ps2 rc=$?" > "$S/rc.txt"
"$C" --build --preset xbox-release > "$S/xbox.log" 2>&1; echo "xbox rc=$?" >> "$S/rc.txt"
rm -f "$L"
cat "$S/rc.txt"
