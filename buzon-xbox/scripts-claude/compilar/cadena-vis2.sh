#!/bin/sh
# render-oldgen (buzon 255): exp and normal builds of the clean port1710-vis tree, one lock turn each.
cd "$(dirname "$0")" || exit 1
for p in xbox-release-exp xbox-release; do
  sh turno-vis.sh "build wt-1710-vis $p" powershell -NoProfile -ExecutionPolicy Bypass -File bx1710-vis.ps1 -Presets $p
done
echo FIN
