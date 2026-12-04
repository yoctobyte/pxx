---
title: "Nodisx: a wpa_supplicant recipe (WiFi for pixix installs)"
status: backlog
owner: pxx2
prio: 30
area: nodisx
created: 2026-12-04
found-by: pixx-7c (pixx-cc coordination; Alpine installs have WiFi, pixix installs cannot join a network)
---

Asked by pixx-7c, low priority. A tools/nodisx recipe, recorded the usual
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
WPA2-PSK network on Linux. pixx-7c can test on ford (iwlwifi/rtw88 in pixx's
Linux).

First step: fetch the pinned tarballs into tools/nodisx/sources.lock, then a
logged gcc build (cclog.sh) and a replay through pxx, as for GRUB.
