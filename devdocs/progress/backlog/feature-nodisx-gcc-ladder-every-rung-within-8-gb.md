---
slug: feature-nodisx-gcc-ladder-every-rung-within-8-gb
title: "Nodisx: every rung of the gcc ladder within 8 GB at one job"
track: nodisx
prio: 60
type: feature
status: open
created: 2026-12-25
found-by: Pixx (Nodisx ticket 0012)
owner: pxx2
blocked-by: []
summary: "Users' PCs have 8-16 GB. Rung peaks now: 4.8.5 ~12 GB per job (insn-recog), 14.3 ~19 GB (insn-recog.cc at -O2 -g in 4.8.5's cc1plus), 15.2 10.4 GB at -j2. Target 8 GB at JOBS=1 (Pixx's number; the owner may change it)."
---

Measured so far (seven):
- 4.7.4 by pxx: a few GB, 24-26 min at -j12.
- 4.8.5 by g++ 4.7.4: 20.8 GB at -j4; insn-recog alone ~11 GB in cc1plus.
- 14.3 by g++ 4.8.5: ~19 GB for insn-recog.cc at -O2 -g; insn-opinit.cc
  already at -O0 -g0 (25 GB at -O1/-O2, 240 MB at -O0).
- 15.2 by g++ 14.3: 10.4 GB peak at -j2, 173 min.

Plan: compile insn-recog (and any other generated file over the limit) at
-O0 -g0 in the 4.8.5 and 14.3 rungs, through the same g++ wrapper that
gcc14/build.sh uses for insn-opinit. The cost is a slower recogniser in a
compiler that only builds the next rung. Then run each rung at JOBS=1
under a memory measurement and record the peak per rung here; any file
still over 8 GB gets the same treatment, or is reported.

Pixx's step after this one: the rungs on Rainyday's from-source userland
(toybox, mksh, busybox, GNU make), where configure is the risk.
