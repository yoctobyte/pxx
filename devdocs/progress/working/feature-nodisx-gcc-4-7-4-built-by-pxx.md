---
title: "Nodisx: gcc 4.7.4 built by pxx (the bridge to gcc 15)"
status: in-progress
owner: pxx2
prio: 70
area: nodisx
created: 2026-12-22
found-by: A Nodisx session (owner's plan: the release ISO ships pxx, Rainyday and busybox; pxx builds gcc on site)
---

The owner's chain is pxx -> gcc 4.7.4 -> gcc 15. gcc 4.7.4 is the last gcc
written in C. Note that gcc 15 needs a C++11 compiler to build (gcc's docs
name 4.8.3 or newer), so the bridge needs g++ 4.7.4 and possibly a 4.8
step. g++ 4.7 is also written in C, so pxx can build it the same way.

Recipe: tools/nodisx/gcc47/
- build.sh gcc|pxx WORK [JOBS]: fetches gcc 4.7.4 + gmp 4.3.2, mpfr 2.4.2
  and mpc 0.8.1 (checked against SHA256), builds in-tree, one stage, C only.
  It then compiles and runs smoke.c with the new gcc and compares the result
  with smoke.expected.
- pxxcc.py: CC and CC_FOR_BUILD at make time. pxx compiles every .c; links,
  .s/.asm and conftest probes go to gcc. libgcc is built by the new xgcc,
  as in any gcc build.
- One source patch: libgcc's linux-unwind.h `struct ucontext` -> ucontext_t
  (glibc 2.26).

## Log

- 2026-12-22: gcc reference on seven: PASS (8m27s on 12 threads, 3.3 GB).
- 2026-12-22: pxx try 1 FAIL. The sub-directories configure at make time
  through CC, so their probes ran through pxx; a failed ssize_t probe made
  libiberty's config.h `#define ssize_t int`. The wrapper now sends
  conftest.c to gcc, as configure answers are gcc's in the other recipes too.

Next: the pxx build to the end, then the smoke test; then
--enable-languages=c,c++, then gcc 15 from it.
