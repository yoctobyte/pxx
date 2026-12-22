---
title: "gcc 15 built with its own make and pxx: what the first end-to-end run stopped on"
status: done
area: cxx17-frontend
created: 2026-12-22
---

tools/nodisx/gcc15/build.sh census, first run on seven (20261222-212726-5afd):
94 files compiled, 3 not, then `build/genhooks` crashed (s-tm-texi).

- genhooks: libiberty's C used pxx's crtl, so its fopen returned a crtl FILE,
  which the C++ side passed to glibc's fscanf. The recipe now compiles C
  against glibc's headers (PXXGCC_GLIBC), as the earlier cc1plus links did.
  All 67 libiberty files compile, and the all-pxx genhooks prints the same.
- wide-int.cc (found beside it; the published compiler fails on it too):
  __attribute__ ((mode (DI))) was silently ignored in C++, so UDItype was 4
  bytes. Honoured now; an unknown mode is an error.
  Row cpp17/a_machine_mode_sets_the_width.
- the same file's longlong.h asm: dialect alternatives `{att|intel}` and the
  constraint "rme". Row c_asmdialect26.
- libcpp/lex.cc and libiberty/sha1.c use SSE vectors in an optional fast path:
  turned off by the recipe (bug-c-vector-size-is-silently-ignored).

Correction, same day: this run and the next one tested much less than their
counts said. `make all` re-invokes itself without CC and CXX, so 1132 compiles
of the host programs (all of gcc/ itself) ran the gcc that configure had
recorded; only the build-machine copies went through pxx. The recipe now
configures with the wrapper, and fails if make.log shows a compile that
bypassed it.

Fourth census (2026-12-23, at 207f8148d4): 1526 files compiled by pxx, 286 by
the gcc fallback; cc1, cc1plus and xgcc link, and the new xgcc/xg++ build
libgcc and libstdc++. The 286: 241 mpfr (_Float128 found by its configure:
--enable-float128=no), 40 __builtin_FILE, 3 .c files compiled as C++, 1
designated initializer (all fixed), 1 mpc/src/get_x.c (complex arithmetic,
compiled out in the recipe; gcc does not call it).
