---
title: "Nodisx wpa_supplicant: a real WPA2-PSK join on ford"
status: blocked
owner: A Nodisx session
prio: 30
area: nodisx
created: 2026-12-22
blocked-by: [hardware: ford powered on, a WPA2-PSK network to join]
parent: feature-nodisx-wpa-supplicant-recipe
---

The pxx-built wpa_supplicant (tools/nodisx/wpa_supplicant) has never joined
a real network. On ford (iwlwifi/rtw88 in Nodisx's Linux):
`wpa_supplicant -D nl80211 -i wlan0 -c conf` with a WPA2-PSK network should
reach COMPLETED, and `dhcpcd wlan0` should then get a lease. Try the
foreground `-dd` run first. If that works but the installer's path fails,
check `-B` and the ctrl socket / wpa_cli next.

A failure in pxx code goes back to pxx as a ticket; WiFi driver trouble is
Linux's (Nodisx's kernel config).
