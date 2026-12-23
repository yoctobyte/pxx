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

- 2026-12-22: pxx try 2 FAIL. genpreds/genconditions segfaulted:
  read-rtl.c's `XSTR (x, i) = (... ? NULL : "")` truncated the pointer in a
  PIE (a ternary of 0 against a pointer was typed int). Fixed in 95fd13bac6.
- 2026-12-22: pxx try 3 printed PASS (seven, 12m43s, master 95fd13bac6),
  but it was NOT a pxx-built gcc. 710 host compiles in make.log were plain
  gcc: the top make re-invokes itself without CC, so libiberty, libcpp, gmp,
  mpfr, mpc and most of gcc/ used the CC configure recorded (gcc). Only the
  build-machine generators went through pxx. frank-user found the same in
  gcc 15. build.sh now configures with the wrapper and fails if make.log
  shows a host compile by gcc. Told pixx-cc (and corrected it).
- 2026-12-22: pxx try 4 (host files really through pxx): 3 failures.
  gmp mpq/out_str.c and inp_str.c (gmp.h declares mpz_out_str only after a
  known <stdio.h> guard; crtl's stdio.h now defines glibc's _STDIO_H too),
  and libcpp lex.c's SSE2/SSE4.2 scanner (GCC vector types and
  __builtin_ia32_pcmpeqb; the recipe turns it off in pxx mode, so pxx takes
  the portable search_line_acc_char). Try 5 runs with PXXGCC_FALLBACK=1 to
  list every failure at once (build.sh never calls a fallback build a PASS).
- 2026-12-23: try 6 (gnu89, fallback on): every host file compiles, 1225 by
  pxx and 13 by the gcc fallback; the resulting cc1 then segfaults on
  libgcc's first probe. Of the 13, 10 were pxx front-end bugs, now fixed:
  parenthesized member declarators were dropped (reload.h, ira.h; a wrong
  struct layout across objects), a pointer typedef's file-scope sibling lost
  a level (ira-int.h), a function-pointer sibling declarator was dropped
  (i386.c), and `switch (a, b, c)` was refused (recog.c, reload.c). The other
  3 are gmp: quad_t (now in crtl's <sys/types.h>) and obstack_vprintf (the
  recipe tells gmp's configure it is absent, as it is in crtl).

Next:
- --enable-languages=c,c++ (g++ 4.7.4), then gcc 15 from it.
- The on-site form (pixx-cc, 2026-12-22): the target has no gcc. Configure
  probes pre-recorded at record time, links through `pxx --link` (or a
  pxx-built ld), .S through pxx's gas or pre-assembled and marked so, and
  onsite.sh with pxx, sh and toybox-level tools only.
- 2026-12-23, try 7 (37b306aa49, no fallback): PASS. 1238 host files by
  pxx, 0 by gcc (make.log: no plain-gcc compile line, 1394 through
  pxx-cc, no ICE); the pxx-built cc1 compiled libgcc and the installed gcc
  passes smoke.c (149 249 75025 1.2411 3). The cc1 of try 6 crashed in
  insert_save: `HARD_REG_SET (*to_save)` was read as a function pointer.
  HOSTED form only: links went through the host gcc/ld and configure ran
  live against glibc. Still to do for the on-site form: pre-recorded
  configure answers, pxx --link (or a pxx-built ld) for every link, .S
  through pxx's gas, and a run with pxx, sh and toybox only. Then g++.
- 2026-12-23, try 8 (b9cf9cabdd content, GCC47_LINK=pxx): PASS. Every
  program is linked by `pxx --link` (43: the build/gen* generators, gmp's
  gen-*, cpp, cc1, xgcc, collect2, lto-wrapper, gcov, gcc-ar/nm/ranlib,
  fixincl); cc1 and xgcc are static executables; the 454 gcc links are
  all configure probes (conftest*), and 0 host compiles went to gcc. gmp
  is configured for host "none" (generic C), so the host build has no
  assembly. smoke.c passes.
  Left for the on-site form: (1) configure probes by pxx, or answers
  pre-recorded for those that need running; (2) ar/ranlib from pxx or
  toybox, not binutils; (3) the NEW gcc's own as and ld, which it calls
  to build libgcc and for every compile: pxx's gas and pxx --link behind
  `as`/`ld` names, or binutils built by pxx; (4) the run with pxx, sh and
  toybox only. Then g++.
