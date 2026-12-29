# Builds, then both runs, one lock turn each so other agents get in between.
T="C:/Users/xeodeo/AppData/Local/Temp/claude/s/788894935159/scratchpad"
P="C:/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.7.10"
sh turno.sh "compila sinarte" powershell -NoProfile -ExecutionPolicy Bypass -File ../scripts-claude/compilar/at1710-sinarte.ps1 | grep -v LNK4229
sh turno.sh "xemu sinarte completo" python -I prueba1b.py completo "$P/assets.pak" "$P/newfeatures.pak" $T 560
sh turno.sh "xemu sinarte reducido" python -I prueba1b.py reducido $T/paks/1.7.10.pak $T/paks/newfeatures.pak $T 560
echo ALLDONE
