#!/bin/bash
# xemu-net.sh "orden" ["orden"...]: cada orden de xemu en su propio turno del candado (30 s libres entre turnos)
cd "$(dirname "$0")/../.."
for o in "$@"; do until ( set -o noclobber; echo "net-1710: xemu ${o#* } $(date +%H:%M)" > BUILD.lock ) 2>/dev/null; do sleep 1; done; trap 'rm -f BUILD.lock' EXIT
 echo "##### $o $(date +%H:%M:%S)"; timeout 330 bash -c "$o" 2>&1; rm -f BUILD.lock; trap - EXIT; echo "libre $(date +%H:%M:%S)"; sleep 30; done
