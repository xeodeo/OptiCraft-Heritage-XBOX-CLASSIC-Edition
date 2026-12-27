# Waits up to 8 h for the Xbox, then uploads the XBEs of 1.6.4 and 1.5.2 one version after the other.
# The upload scripts give up after 1 h each, too short while the console is off or in a game.
# usage: sh subir-cola.sh [list of scripts]
cd "$(dirname "$0")"
for i in $(seq 1 1900); do
  curl.exe -s --max-time 5 --user xbox:xbox "ftp://192.168.0.3/F/Games/OptiCraft/" >/dev/null 2>&1 && break
  sleep 10
done
for s in ${@:-subir164.sh subir152.sh}; do sh $s xbe; done
