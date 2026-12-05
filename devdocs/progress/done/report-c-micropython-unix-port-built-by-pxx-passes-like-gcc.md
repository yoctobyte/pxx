---
title: "MicroPython v1.24.1 unix port built by pxx: its test suite gives gcc's result"
status: done
owner: claude-dupwt
prio: 40
area: cfront
created: 2026-12-05
closed: 2026-12-05
found-by: claude-dupwt (idea-c-realworld-test-targets: micropython)
---

MicroPython v1.24.1, ports/unix, VARIANT=standard, FROZEN_MANIFEST= (no
micropython-lib submodule), FFI/BTREE/SSL/THREAD off. Built once with gcc
15 through a logging wrapper (CWARN=-Wall: gcc 15's
-Wunterminated-string-initialization is an error under -Werror in v1.24);
then each of the 216 compiles replayed through pxx (rainyday's
tools/rump-pxx/pxxcc.py, --system-libs) and the objects linked by the
port's own Makefile with gcc. Scratch tree: /data/tmp/dupwt-mpy (not kept).

- latest-9e8d0f94f3: 184 of 216 failed, all one cause:
  bug-c-the-complex-layouts-were-pulled-into-the-middle-of-a-declaration
  (fixed in 047fff63a8).
- latest-047fff63a8: 214 of 216 compile. The two left are open owner
  decisions, worked around per unit as claude-pxx's scratch build did:
  py/nlrx64.c with -U__GNUC__ -D__GNUC__=8
  (decide-what-gcc-version-pxx-claims), py/modmath.c with
  -DMICROPY_PY_MATH_SPECIAL_FUNCTIONS=0
  (decide-crtl-special-math-functions-erf-tgamma-lgamma-and-their-licence).
- tests/run-tests.py -j3 over basics float micropython misc extmod stress
  unicode cmdline import io:
  - gcc build: 910 run, 899 passed, 11 failed;
  - pxx build: 908 run, 898 passed, 10 failed: the SAME ten as gcc
    (complex1 math_fun re_sub select_poll_fd and six try_finally_*,
    environment/version), gcc's eleventh is math_fun_special, which the pxx
    build skips without the special functions.

The same replay at -O2 and at -O3 (pxxcc.py drops the build's -Os, so the
first pass was pxx's default level): both 898 passed, the same ten failed.

Speed, one CPU-bound script (fib(28), 300k str()/len, 200 sorts of 2000
floats with a key lambda), wall clock on plexus, single runs:
gcc -Os 102 s; pxx default 258 s; pxx -O2 239 s; pxx -O3 277 s. The -O3
run overlapped a peer's gate, so -O3 vs -O2 is not settled; 2.3-2.5x gcc is.

Size: text 4,424,272 vs gcc's 495,411, bss 7,646,928 vs 6,768. Every pxx
object carries its own runtime (35.8 KB of .bss each, 216 objects); that
is the known "N copies of crtl" item under meta-a-pxx-produces-linkable-code
(--shared-runtime is the remedy), not new.

## i386 (MICROPY_FORCE_32BIT), 2026-12-05

gcc -m32 reference: 897 passed, 12 failed. pxx --target=i386 --system-libs
objects, linked by the port's Makefile with gcc -m32:

- all 216 compile with -DMICROPY_NLR_SETJMP=1 (py/nlrx86.c needs naked on
  i386: feature-c-naked-functions-and-file-scope-code-asm-on-i386);
- GNU ld 2.46 crashed on the objects: fixed,
  bug-a-i386-object-loads-an-external-routine-address-absolutely;
- the PIE link refused R_386_PC32 against glibc's stderr: linked -no-pie,
  bug-a-i386-object-reads-an-imported-variable-pc-relatively-so-a-pie-refuses-it;
- os.listdir gave empty names and stat read the wrong fields: fixed,
  bug-crtl-stat-and-readdir-take-crtl-s-layout-to-i386-glibc.

Then: 886 passed, 17 failed = gcc's failures (minus asyncio_fair, a
timing test, and math_fun_special, skipped without the special functions)
plus 7 native_*/viper_* tests. Those follow from the NLR_SETJMP workaround,
by the source: x86's native emitter calls nlr_push directly and only
xtensawin has a setjmp arm (N_NLR_SETJMP). Not measured with a gcc build in
the same configuration.

### i386 with its own nlrx86.c, as a PIE (master 5323c1b189)

No -DMICROPY_NLR_SETJMP, no -no-pie: naked bodies on i386
(feature-c-naked-functions-and-file-scope-code-asm-on-i386), imported data
through a .data slot (pxx2, 8f3461912c), and the caller's esp kept in the frame
across a call that returns twice
(bug-a-i386-a-c-call-that-returns-twice-restores-esp-from-a-reused-slot;
before it, 334 tests crashed on any exception raised from C). Per-unit
workarounds left: nlrx86.c -U__GNUC__ -D__GNUC__=8 and modmath.c
-DMICROPY_PY_MATH_SPECIAL_FUNCTIONS=0, as on x86-64.

Result: 893 passed, 10 failed (complex1 math_fun re_sub select_poll_fd and
six try_finally_*), every one among gcc -m32's 12. The native/viper tests pass.
