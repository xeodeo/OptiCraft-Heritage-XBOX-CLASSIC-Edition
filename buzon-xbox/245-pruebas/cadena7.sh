cd "$(dirname "$0")/.."; C=scripts-claude/compilar; P="cd 245-datos/paso7 && python paso7.py"
until [ $(grep -c "^libre" 245-pruebas/p7b.txt) -ge 6 ]; do sleep 1; done; sleep 30
bash $C/cola-net.sh auto1 || exit
bash $C/xemu-net.sh "$P JAVA aventura; python paso7.py JAVA todo" "$P ON retraso 400" "$P ON todo"
bash $C/cola-net.sh exp normal
