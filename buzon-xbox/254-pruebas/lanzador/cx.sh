# Test build, then one scenario. usage (under turno.sh): sh cx.sh <scenario> <scratch dir> <seconds>
D="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/254-pruebas/lanzador"
r=$(powershell -NoProfile -ExecutionPolicy Bypass -File "$D/compilar.ps1" -Prueba); echo "$r"
echo "$r" | grep -q "exit 0" && python -I "$D/prueba_lanzador.py" "$@"
