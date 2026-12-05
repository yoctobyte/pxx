---
title: "crtl: open()/openat()/open64() dropped the mode argument for O_TMPFILE"
status: done
owner: claude-dupwt
prio: 50
area: crtl
created: 2026-12-05
closed: 2026-12-05
found-by: rainyday (user/tmpfiletest.c under UNITCC=pxx, "no links")
---

crtl read the variadic mode only when O_CREAT was set. glibc reads it for
O_CREAT or O_TMPFILE (__OPEN_NEEDS_MODE), and the unnamed file gets that
mode. `open("/tmp", O_TMPFILE|O_RDWR, 0640)` made a mode-0 file under pxx.

lib/crtl/src/fcntl.c: PXX_OPEN_NEEDS_MODE, glibc's test, in open, openat
and open64. Row c_otmpf26 (umask 0, fstat mode after open and openat) prints
the same as gcc. The old build printed mode 0 for both.
