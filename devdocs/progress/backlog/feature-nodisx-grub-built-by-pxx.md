---
title: "Nodisx: GRUB built by pxx"
status: backlog
owner: ""
prio: 20
area: nodisx
created: 2026-12-04
found-by: pixx (lib/stage-grub.sh builds GRUB with gcc)
---

pixx builds GRUB with the host's gcc (pixx lib/stage-grub.sh). Low
priority: Limine is the installer's loader (tools/nodisx/limine is built
by pxx). Kept so the pixx board (docs/COORDINATION.md) can link it.

First step when picked up: a census in the style of the GPU one. Log
GRUB's gcc compiles (cclog.sh), replay them through pxx, and group the
first errors.
