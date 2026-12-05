#!/usr/bin/env bash
# wpa_supplicant -B with only a global control socket (no interface, no
# hardware): daemonize, pidfile, wpa_cli over the unix socket, terminate.
# usage: test-daemon.sh BINDIR TAG   (compare a pxx and a gcc BINDIR)
B=$1; tag=$2
D=${TMPDIR:-/tmp}/wpa-daemon-$tag
mkdir -p $D
g=$D/global; p=$D/pid
$B/wpa_supplicant -B -g $g -P $p -dd > $D/log 2>&1; echo "start rc=$?"
for i in 1 2 3 4 5 6 7 8 9 10; do [ -S $g ] && break; sleep 0.3; done
[ -S $g ] && echo "socket up" || echo "NO SOCKET"
pid=$(cat $p 2>/dev/null); [ -n "$pid" ] && kill -0 $pid 2>/dev/null && echo "pidfile names a live process" || echo "PIDFILE BAD"
$B/wpa_cli -g $g ping
$B/wpa_cli -g $g interface
$B/wpa_cli -g $g status 2>&1 | head -3
$B/wpa_cli -g $g interface_add pxxnowlan0 "" nl80211 2>&1 | tail -1
$B/wpa_cli -g $g terminate
for i in 1 2 3 4 5 6 7 8 9 10; do kill -0 $pid 2>/dev/null || break; sleep 0.3; done
kill -0 $pid 2>/dev/null && echo "STILL RUNNING" || echo "exited"
[ -e $p ] && echo "pidfile left" || echo "pidfile removed"
[ -e $g ] && echo "socket left" || echo "socket removed"
