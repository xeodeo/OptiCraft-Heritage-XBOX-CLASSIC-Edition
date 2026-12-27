# Waits for the server-test autotest build of wt-1710 (its sources must not move meanwhile), then
# merges port1710-shader (sun, wind, boat) and builds exp + normal.
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; T="$1"
until grep -q "autotest build exit" "$T" 2>/dev/null; do sleep 1; done
grep -q "autotest build exit 0" "$T" || { echo "fallo el autotest"; exit 1; }
sleep 3
cd "$R/wt-1710" && git merge --no-edit -q port1710-shader || { echo "CONFLICTO"; git status --short | grep -v '^??'; exit 1; }
git log --oneline -1
sh "$R/buzon-xbox/scripts-claude/compilar/cola-1710red.sh" | grep -E "exit|fin|error"
