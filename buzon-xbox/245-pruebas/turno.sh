L=../BUILD.lock; while [ -e "$L" ]; do sleep 2; done; echo "net-1710: xemu $* $(date +%H:%M)" > "$L"
trap 'rm -f "$L"; echo "candado libre $(date +%T)"' EXIT
python prueba_net.py "$(cd ../..; cygpath -w "$PWD")\\xbox-tools\\artifacts\\extract-xiso.exe" "$@"
