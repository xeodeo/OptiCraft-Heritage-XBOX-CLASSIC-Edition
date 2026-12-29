#!/bin/sh
# mem-1710 (buzon 250): build one tree in batches of <=260 s under BUILD.lock until it finishes.
SP="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/scripts-claude/compilar"
for i in 1 2 3 4 5 6 7 8 9 10; do
  out=$(sh "$SP/tanda250c.sh" "$@" 2>&1)
  echo "$out" | grep -v "^\[" | tail -8
  echo "$out" | grep -q "build exit" && break
  sleep 30
done
