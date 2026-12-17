#!/bin/sh
# slot 9 selected+empty. Spawn horse (slot1), give apples into slot 9, feed x11, clear, mount.
sh pad.sh tap BLACK 300; sleep 0.7
sh pad.sh hold 400 - 0 0 0 0.9; sleep 0.2
sh pad.sh tap LT 300; sleep 0.5
sh pad.sh tap WHITE 300; sleep 0.5
python -I rcon.py 25584 "give Player 322 16" >/dev/null; sleep 0.8
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do sh pad.sh tap LT 250; sleep 0.45; done
python -I rcon.py 25584 "clear Player 322" >/dev/null; sleep 0.8
sh pad.sh tap LT 300
for i in 1 2 3 4 5 6 7 8 9 10; do sh xlog.sh 200 | grep -a -o "pos=.*" | tail -1; sleep 0.3; done
sh xlog.sh 8000 | grep -a "net.attach\|net.ride" | tail -4
