---
title: "Nodisx: a wpa_supplicant recipe (WiFi for the from-source userland installs)"
status: done
owner: pxx2
prio: 30
area: nodisx
created: 2026-12-04
found-by: A Nodisx session (coordination; Alpine installs have WiFi, the from-source userland installs cannot join a network)
---

Asked by a Nodisx session, low priority. A tools/nodisx recipe, recorded the usual
way (record.sh on the host, onsite.sh replays it with pxx on the target):

- wpa_supplicant 2.11 (BSD-3-Clause), the smallest dependency set:
  CONFIG_TLS=internal, CONFIG_INTERNAL_LIBTOMMATH (no OpenSSL),
  CONFIG_DRIVER_NL80211 on libnl-tiny (OpenWrt, LGPL-2.1; libnl-3 if tiny
  is awkward), CONFIG_CTRL_IFACE=y. No D-Bus, WPS or P2P.
- Optional: iw (ISC), on the same libnl, for scanning.

Note: CONFIG_INTERNAL_LIBTOMMATH on x86-64 may want __int128 (libtommath
picks a 64-bit digit). pxx has it on x86-64 and aarch64; elsewhere it builds
with -DMP_32BIT, as the cparser message says.

Check: `wpa_supplicant -v` runs; `-D nl80211 -i wlan0 -c conf` joins a
WPA2-PSK network on Linux. A Nodisx session can test on ford (iwlwifi/rtw88 in Nodisx's
Linux).

First step: fetch the pinned tarballs into tools/nodisx/sources.lock, then a
logged gcc build (cclog.sh) and a replay through pxx, as for GRUB.

## Status 2026-12-05

Recipe recorded: tools/nodisx/wpa_supplicant/ (record.sh, onsite.sh,
units-from-cclog.py), both tarballs pinned in sources.lock (the
wpa_supplicant tarball's signature checked against Jouni Malinen's key).
On plexus, with pxx at e086b8f1b0: all 89 units compile, the three programs
link, wpa_passphrase matches gcc's (and the 802.11i vector), and
`wpa_supplicant -dd -D nl80211 -i <missing>` starts the same as the gcc
build: it reads nl80211's attribute range from the kernel over generic
netlink, then fails on the missing interface.

Left: the real check, joining a WPA2-PSK network (a Nodisx session on ford); iw
(optional) not done; SAE/WPA3 not configured.

Daemon path (2026-12-05), no hardware: `wpa_supplicant -B -g SOCK -P PID`
with no interface, then wpa_cli -g over the unix socket. pxx's build and
gcc's behave the same: it daemonizes, the pidfile names the live process,
`ping` answers PONG, `interface_add` of a missing interface answers FAIL,
`terminate` exits and removes the pidfile and the socket. (CONFIG_DEBUG_FILE
is off, so -f is not available.)

## Closed 2026-12-22 (pxx2, poke's call under the owner's "fix all open tickets")

The recipe is done: it builds, `wpa_passphrase` matches gcc's, and the
daemon and wpa_cli path behave like gcc's without hardware. A real
WPA2-PSK join has NOT been tested. That check is its own ticket now,
blocked/feature-nodisx-wpa-supplicant-real-wpa2-join-on-ford, waiting on
ford being powered on; a Nodisx session does it.
