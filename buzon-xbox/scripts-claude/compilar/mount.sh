#!/bin/sh
# from slot 9 (empty): BLACK -> slot 1 egg, look down, spawn, WHITE -> slot 9, mount; poll log
sh pad.sh tap BLACK 300; sleep 0.7
sh pad.sh hold ${1:-220} - 0 0 0 0.9; sleep 0.2
sh pad.sh tap LT 300; sleep 0.5
sh pad.sh tap WHITE 300; sleep 0.5
sh pad.sh tap LT 200
for i in 1 2 3 4 5 6 7 8 9 10; do sh xlog.sh 200 | grep -a -o "pos=.*" | tail -1; done
sh xlog.sh 6000 | grep -a "net.attach\|net.ride" | tail -6
sh pad.sh hold ${1:-220} - 0 0 0 -0.9
