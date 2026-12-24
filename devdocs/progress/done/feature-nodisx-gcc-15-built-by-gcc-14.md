---
slug: feature-nodisx-gcc-15-built-by-gcc-14
title: "Nodisx: gcc 15.2 built by the gcc 14.3 of the pxx ladder (the last rung)"
track: nodisx
prio: 60
type: feature
status: open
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
