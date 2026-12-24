---
slug: feature-nodisx-gcc-15-built-by-gcc-14
title: "Nodisx: gcc 15.2 built by the gcc 14.3 of the pxx ladder (the last rung)"
track: nodisx
prio: 60
type: feature
status: done
created: 2026-12-24
found-by: pxx2 (feature-nodisx-gcc-14-built-by-gxx-4-8-5, done)
owner: pxx2
blocked-by: []
summary: "pxx -> 4.7.4 -> 4.8.5 -> 14.3 -> 15.2, with pxx's as, ld and crtl throughout. tools/nodisx/gcc15/from-gcc14.sh."
---

tools/nodisx/gcc15/from-gcc14.sh G47 G14 WORK [JOBS]: gcc14/build.sh's
shape and configure flags, the 14.3 compilers as CC/CXX, pxx's as/ld/ar,
crtl-include. PASS is gcc15's smoke.c and smoke.cc plus gcc47's
smoke-eh.cc giving their .expected.

## 2026-12-24 (pxx2): BUILT, PASS

Seven job 20261224-102505-8825: "gcc15: PASS". gcc 15.2.0 built by the
gcc 14.3 of the pxx ladder compiles and runs gcc15/smoke.c, smoke.cc
("circle 27 / square 4 / 9 5 3 1 caught 6.5") and gcc47/smoke-eh.cc. The
ladder pxx -> 4.7.4 -> 4.8.5 -> 14.3 -> 15.2 is whole, with pxx's as, ld
and crtl at every step. About 3 h at -j2 on seven, 7 GB peak.

One fix on the way: crtl's bsearch took a non-const base
(i386-expand.cc), f8ffff4b3a. This run was configured before the recipe
made its own copy of crtl's headers. It used G47's copy with that one
line patched. A fresh run of from-gcc14.sh uses the new copy, which nothing
has tested yet.

## 2026-12-24 (pxx2): fresh run PASS

A fresh run of from-gcc14.sh from configure on, with its own copy of
crtl's headers (seven job 20261224-111644-94f9, commit 2f76ac4d09):
"gcc15: PASS", 173 min at -j2, 10.4 GB peak. The recipe as committed is
tested end to end.
