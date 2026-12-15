# Waits for the Xbox FTP (dashboard), backs up its servers.dat, merges ours on top, uploads, verifies.
cd "$(dirname "$0")"
U="ftp://192.168.0.3/E/TDATA/FFFF4F43/.minecraft"
until curl -s -m 5 --user xbox:xbox "ftp://192.168.0.3/" >/dev/null; do sleep 15; done
f=respaldo-$(date +%Y%m%d-%H%M).dat
if curl -s -m 20 --user xbox:xbox "$U/servers.dat" -o "$f" && [ -s "$f" ]; then
  echo "respaldo $f"; python -I hacer_servers_dat.py servers.dat "$f"
else
  rm -f "$f"; echo "sin servers.dat previo"; python -I hacer_servers_dat.py servers.dat
fi
curl -s -m 30 --user xbox:xbox --ftp-create-dirs -T servers.dat "$U/servers.dat" && \
curl -s -m 20 --user xbox:xbox "$U/servers.dat" -o comprobado.dat && cmp -s servers.dat comprobado.dat && echo "SERVERS SUBIDO $(date +%H:%M)" || echo "FALLO subida servers.dat"
