---
title: "Nodisx: gcc 4.7.4 built by pxx (the bridge to gcc 15)"
status: done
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
- 2026-12-23, tries 9-12 (GCC47_PROBES=pxx: configure probes by pxx
  against crtl's headers only, links by pxx, ar/ranlib built by pxx from
  tools/nodisx/ar, `as` = pxx's gas front end via as.sh). libdecnumber,
  cc1, xgcc and libgcc's configure all pass; libgcov.a is built.
  Fixed on the way: sizeof ((T)) was accepted (autoconf's AC_CHECK_TYPE
  then wrote clashing typedefs), and the gas front end learned x87, the
  float SSE set, @PLT/@GOTPCREL, .value, .comm/.lcomm, LEB128 of a
  difference and .init/.fini as code. All 128 of libgcc's .s assemble.
  Try 12 was OOM-killed in libbid: the gas front end appended a byte by
  copying the whole section (bid64_div.s: 564 s, 8.8 GB; now 6.5 s,
  0.6 GB, same bytes).
- NEXT: tools/nodisx/gcc47/ld.sh, an `ld` that is `pxx --link` with crtl
  as libc (pxxrt-anchor.o pulls crtl's runtime in); build.sh passes it
  as --with-ld and crtl's headers as --with-native-system-header-dir, so
  libgcc and the programs the new gcc builds see crtl only. Not yet:
  crtbegin/crtend's .ctors walk (C++), .eh_frame_hdr/unwinding.
- OWNER DECISION, DEFAULTED 2026-12-23 (for the morning): `pxx --link`
  was scoped to pxx's own objects. It now also takes gcc's: R_X86_64_32
  (non-PIE absolutes, range-checked), a bare .rodata, .eh_frame and
  .gcc_except_table as read-only data. Needed for any program the
  on-site gcc links. Revert = the elfreader.inc hunk of that commit.
- Not chased: on bid64_div the gas front end picks the 5-byte jmp for a
  displacement of exactly -128 where gas uses the 2-byte one (same
  targets, padding absorbs it).
- 2026-12-23, try 13 (ad29c52839, GCC47_PROBES=pxx): the whole build and
  the install pass with pxx only: configure probes by pxx against crtl,
  every compile and link by pxx, ar/ranlib from tools/nodisx/ar, the new
  gcc's `as` = pxx's gas front end and its `ld` = `pxx --link` (ld.sh),
  libgcc compiled against crtl's headers (fenv flags, sigcontext and
  MINSIGSTKSZ added to crtl for it). The smoke link then refused the new
  gcc's own .eh_frame: non-PIC gcc 4.7 writes it "aw". With --link taking
  that, the INSTALLED gcc 4.7.4 compiles smoke.c (cc1 by pxx), assembles
  it with pxx's gas, links it with pxx --link against crtl: a static
  x86-64 program printing 149 249 75025 1.2411 3.
  pxxlog/cmds.txt has the 1312 compile and link lines (PXXGCC_CMDLOG).
- NEXT (on-site form): record.sh from cmds.txt + generated sources +
  libgcc's xgcc lines; onsite.sh replaying them with pxx, sh, toybox. Open:
  the paths configure bakes in (--with-as/--with-ld fall back to PATH; the
  native system header dir needs one agreed location). Then g++.
- 2026-12-23: the on-site recipe. tools/nodisx/gcc47/record.sh WORK R
  (record.py) turns a finished GCC47_PROBES=pxx build into units (1269
  pxx compiles), archives (members matched by content), links (cc1, xgcc,
  cpp, collect2, gcov, ...), libgcc (251 compiles by the new xgcc, its
  archives), install (installed file <- build file), symlinks, dirs and
  gen.tar (232 generated files + predefh.h), WORK as @W@: 45 MB.
  onsite.sh replays it with no gcc, make, configure or binutils, JOBS at
  a time, and the installed gcc builds smoke.c: PASS on seven (20 min at
  -j12, seven job 20261223-082254-815f). Found on the way: pxx's ar took
  `q` as `r`, so gmp's same-named members (mpz/sub.o, mpf/sub.o)
  replaced each other; q appends now.
- NEXT: the same replay with PATH holding only pxx, sh and toybox (the
  host's coreutils, sed, tar, bzip2 still served this run). Then g++.
- 2026-12-23, STEP 4 PASS: onsite.sh under `env -i PATH=<dir>` where the
  dir holds only toybox's applets (toybox built by pxx from its recipe),
  mksh as sh (built by pxx) and pxx: gcc 4.7.4 rebuilt from the recipe
  (1269 compiles, 10 links, 251 libgcc compiles, install) and the
  installed gcc compiles and links smoke.c, PASS (seven job
  20261223-084516-e953, 23 min at -j12).
- NEXT: step 5, g++ 4.7.4 (cc1plus by pxx; libstdc++-v3 by the new g++
  against crtl's headers).
- 2026-12-23, step 5 started (GCC47_LANGS=c,c++): cc1plus is built by pxx
  and links; libstdc++-v3 configures against crtl. Its compiles needed,
  in the recipe: libstdc++'s generic os model (gnu-linux's reads glibc's
  ctype tables and __GLIBC_PREREQ), os_defines.h's gets arm, and
  crtl-cxx-fix.sh on the copy of crtl's headers the new gcc uses (extern
  "C" for C++, time() as a function asm-named __crtl_time, no l-macros
  over the double maths in C++, no __size_t typedef: gcc's <stddef.h>
  uses that name as a guard). pxx defines no macro of its own crtl could
  test, so these live in the copy, as fixincludes does for a libc.
  The gas front end learned cmp<pred>ss/sd/ps/pd and cmpss/cmpps.
- 2026-12-23, step 5: libstdc++.a builds (census 4, every compile by the
  pxx-built cc1plus, assembled by pxx's gas). The full g++ run's C smoke
  passed; the C++ smoke's link met .gnu.linkonce.* (this gcc found no
  COMDAT-group support in pxx's gas, so vague linkage is linkonce +
  weak): pxx --link takes them now, every copy laid out, first weak
  definition standing. Next refusal was .ctors: build.sh now configures
  --enable-initfini-array (static constructors in .init_array, which
  pxx --link runs; crtbegin, which walks .ctors, is dropped by ld.sh).
  ld.sh drops -lgcc_eh (the unwinder is in libgcc.a with
  --disable-shared). C++ exceptions still need .eh_frame_hdr and are
  not in smoke.cc.
- 2026-12-23: with --enable-initfini-array the C++ smoke links and runs
  (static constructor, strings, map keys right), but chars and numbers
  came out as NUL: pxx's gas wrote `movb %sil, -28(%rbp)` (and every
  spl/bpl/sil/dil store or load against an explicit memory operand)
  without the empty REX, i.e. as %dh. Fixed in AsmPrefixAndREX's AOP_MEMR
  path; row gas_byte_registers_rex. Next: rebuild (libstdc++.a was
  assembled with the bug) and rerun the smoke.
- 2026-12-23, STEP 5 PASS (seven job 20261223-120819-c944, master
  71ac28e2af, 35 min on 12 cores): GCC47_LANGS=c,c++ GCC47_PROBES=pxx
  build.sh pxx from a clean tree. pxx compiles 1301 units (0 bypassed),
  437 links by pxx --link (the other 163 lines in links.txt are configure
  conftests meant to fail); cc1plus, libstdc++.a and libsupc++ built by
  pxx and the pxx-built gcc, assembled by pxx's gas. C smoke and C++
  smoke (iostream, string, vector, map, sort, virtual call, template,
  static constructor) both print what host g++'s build prints.
  Open: C++ exceptions (pxx --link writes no .eh_frame_hdr), and the
  on-site replay (record.sh/onsite.sh) for the c,c++ build.
- 2026-12-23, STEP 5 ON SITE PASS (seven job 20261223-133559-54c5):
  record.sh of the c,c++ build, then onsite.sh from nothing: 1301 pxx
  compiles, 12 pxx links (cc1plus and g++ among them), 375 compiles by the
  new gcc (libgcc, libsupc++, libstdc++, through pxx's gas), 10 archives by
  pxx's ar, install; C and C++ smoke print host g++'s output. 24 min on 12
  cores. record.py now takes every new-gcc compile under the target tree
  (a libtool line's directory is the one holding its output; .deps decides
  between c++98/ and c++11/), rebuilds every target archive, and creates
  each output's directory (cp/ under build/gcc). The toybox-only replay
  was not rerun for C++.
- 2026-12-23, STEP 5 WITH ONLY PXX, SH AND TOYBOX PASS (seven job
  20261223-143755-c477, 26 min): the c,c++ recipe recorded from a clean
  build of 15cb9c745a (seven job 20261223-140050-d0b0, which also had
  frank's crtl long double functions: no double definitions), replayed
  under `env -i` with PATH = toybox's 244 applets, mksh as sh, and pxx.
  gcc and g++ 4.7.4; C and C++ smoke print host g++'s output.
  All five of pixx-cc's steps are done. Open: C++ exceptions (pxx --link
  writes no .eh_frame_hdr and ld.sh drops crtbegin/crtend).
- 2026-12-23, C++ EXCEPTIONS WORK (seven job 20261223-151058-e59f): pxx
  --link lays .eh_frame out as the zero-terminated link set pxx_eh_frame
  and pxxrt-anchor.c registers it with __register_frame_info (this
  libgcc has no .eh_frame_hdr path). smoke-eh.cc prints host g++'s
  output; build.sh and onsite.sh now run it. Unwinding through
  pxx-compiled frames (no .eh_frame from pxx) is not possible: a throw
  must not cross a C callback compiled by pxx.
- 2026-12-23, DONE. Clean c,c++ build from 34758858d3 (seven job
  20261223-152404-b683, 39 min): 1301 pxx compiles, C, C++ and C++
  exceptions smoke all print host gcc's output. With the on-site and
  toybox-only replays above, all five of pixx-cc's steps pass. Next link
  of the chain: feature-nodisx-gcc-4-8-5-built-by-pxx-gxx-4-7-4.
