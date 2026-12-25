---
slug: feature-nodisx-gcc-ladder-every-rung-within-8-gb
title: "Nodisx: every rung of the gcc ladder within 8 GB at one job"
track: nodisx
prio: 60
type: feature
status: done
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

## 2026-12-25 (pxx2): every rung within 8 GB at JOBS=1

The recipes compile the files below at -O0 -g0 (LOWMEM_O0, default on;
`LOWMEM_O0=` gives gcc's own flags back). LOWMEM_TIME=FILE logs every
compile's peak (maxrss of the compiler and its cc1/cc1plus) in each of
gcc48/build.sh, gcc14/build.sh and gcc15/from-gcc14.sh. Measured on seven,
2 cores, JOBS=1; "job peak" is the cgroup's, which counts the page cache:

| rung | -O0 files | largest compile left | job peak | wall |
|---|---|---|---|---|
| 4.8.5 by g++ 4.7.4 | insn-recog, insn-output, insn-opinit, insn-emit (13.9 GB) | dwarf2out.c 3.3 GB | 4.7 GB | 111 min |
| 14.3 by g++ 4.8.5 | insn-opinit, insn-recog, i386-expand (17.2 GB), gcc/expr (8.0 GB) | insn-emit-7.cc 6.8 GB | 10.3 GB* | 236 min |
| 15.2 by g++ 14.3 | none needed | 2.8 GB (a link) | 9.0 GB* | 331 min |

*page cache: no single process above the "largest compile" column. The
14.3 row's gcc/expr entry was measured alone (-O0 0.24 GB, -O1 7.5 GB,
-O2 7.6 GB), not with another full rung run. 4.7.4 by pxx (record/replay)
was a few GB already. Seven jobs 20261225-031738-dd89 (4.8.5),
20261225-071411-5a78 (14.3), 20261225-044709-39be (15.2).
