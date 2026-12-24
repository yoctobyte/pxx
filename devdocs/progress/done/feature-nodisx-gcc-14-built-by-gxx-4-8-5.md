---
slug: feature-nodisx-gcc-14-built-by-gxx-4-8-5
title: "Nodisx: gcc 14.3 built by the g++ 4.8.5 of the pxx ladder (the step gcc 15 needs)"
track: nodisx
prio: 60
type: feature
status: done
created: 2026-12-23
found-by: pxx2 (feature-nodisx-gcc-4-8-5-built-by-pxx-gxx-4-7-4, done)
owner: pxx2
blocked-by: []
summary: "gcc 15 needs C++14 (gcc 5.4+); gcc 14 is the last that builds with C++11, which g++ 4.8.5 has. Ladder: pxx -> 4.7.4 -> 4.8.5 -> 14.3 -> 15."
---

gcc-14.3.0.tar.xz, sha256
e0dc77297625631ac8e50fa92fffefe899a4eb702592da5c32ef04e2293aca3a, is in
seven's $SEVEN_CACHE/pxx2/g14dl beside frank's gmp 6.2.1, mpfr 4.1.0 and
mpc 1.2.1 (gcc15/SHA256's versions; gcc 14 accepts them).

Plan: tools/nodisx/gcc14/build.sh in gcc48's shape (G48-WORK WORK),
configure flags from gcc15/build.sh (one stage, no lto/plugin/shared,
mpfr without float128/decimal), as and ld still pxx's through
gcc47's as.sh/ld.sh. Then gcc15/build.sh with CC/CXX = that gcc 14.

## 2026-12-24 (pxx2): BUILT, PASS

tools/nodisx/gcc14/build.sh G47 G48 WORK on seven: gcc 14.3.0, C and C++,
libgcc and libstdc++, the as and ld still pxx's. gcc47's smoke.c,
smoke.cc and smoke-eh.cc give their .expected ("gcc14: PASS", job
20261224-072431-266c). The fixes it took:

- 4.8.5's cc1plus OOMs on insn-recog/insn-opinit with its own GC
  defaults: the recipe pins ggc-min-expand/heapsize (bug-c-gcc-4-8-5-gc-
  defaults-use-five-times-the-memory), and insn-opinit.cc, one start-up
  initialiser that takes over 25 GB at -O1/-O2, is compiled at -O0.
- pxx: movabs moffs forms; movlps/movhps/movlpd/movhpd; shrd/shld %cl;
  `movd %r64, %xmm` (REX.W, was the 32-bit move: ostringstream threw
  bad_alloc); LoadFile on a 1.2 GB archive (Int64); .init_array.N
  priorities in pxx --link.
- crtl: <syscall.h>; printf %zu/%td/%jd.
- recipe: crtl headers newer than G47's crtl-include are copied in.

tools/nodisx/gcc14/asdiff.sh: all 182 libstdc++ objects assemble to the
same instructions under pxx and GNU as; the only differences are which
alias (D1/D2, C1/C2) objdump names an address. Next: gcc15/build.sh with
this gcc 14 as CC/CXX.
