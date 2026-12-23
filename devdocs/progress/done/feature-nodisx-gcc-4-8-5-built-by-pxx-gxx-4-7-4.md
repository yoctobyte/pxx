---
slug: feature-nodisx-gcc-4-8-5-built-by-pxx-gxx-4-7-4
title: "Nodisx: gcc 4.8.5 built by the g++ 4.7.4 that pxx built (next link to gcc 15)"
track: nodisx
prio: 60
type: feature
status: done
created: 2026-12-23
found-by: pxx2 (feature-nodisx-gcc-4-7-4-built-by-pxx, done)
owner: pxx2
blocked-by: []
summary: "The owner's chain is pxx -> gcc 4.7.4 -> gcc 15. gcc 15 needs a C++11 compiler, and gcc's docs name 4.8.3 or newer; g++ 4.7.4's C++11 is partial. gcc 4.8 is the first gcc written in C++ (C++98), so the g++ 4.7.4 that tools/nodisx/gcc47 builds should build it: then 4.8.5 builds gcc 15."
---

Starting point: tools/nodisx/gcc47 with GCC47_LANGS=c,c++ gives gcc and
g++ 4.7.4 whose compiles, links (pxx --link through ld.sh), assembly
(pxx's gas through as.sh) and libc (crtl) are all pxx's. C, C++ and C++
exceptions work (smoke.c, smoke.cc, smoke-eh.cc).

What a 4.8.5 build would meet, from the 4.7.4 work:
- the same crtl gaps libstdc++ met (crtl-cxx-fix.sh), now in gcc's own
  C++ sources too, compiled by g++ 4.7.4 against crtl's headers;
- a throw cannot cross a frame pxx compiled (pxx writes no .eh_frame);
  gcc itself does not throw, so this should not matter for the build;
- gmp, mpfr and mpc versions 4.8.5 asks for (it accepts 4.3.2/2.4.2/0.8.1).

Not decided: whether the gcc 15 step can then be the plain gcc 15 recipe
(frank's, built by pxx's own C++ front end today) with CXX=g++ 4.8.5, or
needs its own.

## 2026-12-23: first census on seven

Configure and most of the build go through with CC=gcc CXX=g++ being the
pxx-built 4.7.4 (W=$SEVEN_CACHE/g48c, compilers from g47cxx2, flags as
the 4.7 build plus --disable-libsanitizer --disable-libatomic). At -j12
the job was OOM-killed at 24 GB on the generated files:
- pxx's gas used more than 20 GB on insn-recog.s (15 MB, ~300k labels).
  Cause: the ELF writer appended to .strtab one symbol at a time, two
  whole-table copies per symbol, none reusable by the allocator.
  Fixed: 80k labels 1.17 GB/73 s -> 60 MB/31 s, objects byte-identical.
- cc1plus (the pxx-built g++ 4.7.4) peaked at 10.9 GB and 291 s on
  insn-recog.c. Not chased yet: crtl malloc never giving memory back,
  or gcc's GC parameters (ggc-min-heapsize) seeing a strange RAM size.
- pxx's gas writes every .L label into .symtab (GNU as drops them), so
  objects are larger than they need to be. Not changed.
Next: rerun at -j4 with the gas fix.

## 2026-12-23: the census builds, and gcc 4.8.5 passes the smoke

With the gas fixes (fb20e37c83, e4624b00b0) the make resumed at -j4 and
built cc1, cc1plus and xgcc (peak 19.5 GB over 4 jobs, 26 min). libstdc++
then needed what the 4.7 recipe already does: os_include_dir os/generic
in libstdc++-v3/configure.host, not gnu-linux, whose ctype_base.h uses
glibc's _IS* masks and whose os_defines.h uses __GLIBC_PREREQ (crtl
defines neither, on purpose). With that, the whole make and install
pass. The installed gcc/g++ 4.8.5 compile smoke.c, smoke.cc and
smoke-eh.cc, and all three print their .expected line (seven job
20261223-182709-898d).

For the recipe (not written yet), beyond the 4.7 build's flags:
--disable-libsanitizer --disable-libatomic; the configure.host sed;
CC=gcc CXX=g++ from the 4.7 recipe's prefix; PXX and PXX_HOME exported
for as.sh and ld.sh; -j4 or fewer (insn-recog and insn-output each take
several GB in cc1plus, see the heap ticket).

## 2026-12-23: tools/nodisx/gcc48/build.sh

The census as a script: `build.sh G47-WORK WORK [JOBS]`, G47 a finished
gcc47 pxx build with C++ and GCC47_PROBES=pxx. Clean run on seven
(job 20261223-183326-1e65, -j4): 42 min, 20.8 GB peak, the three smoke
programs pass. Still to do: the on-site form (record.sh/onsite.sh, as
gcc47 has), and the cc1plus memory (the heap ticket).

## Done 2026-12-23

tools/nodisx/gcc48/build.sh (c4e7cb6be9): clean seven run PASS, smoke C,
C++ and C++ exceptions. The question left open above is answered by gcc
15's own INSTALL/prerequisites.html: gcc 15 needs an ISO C++14 compiler
(GCC 5.4 or newer); "versions of GCC prior to 15 allow bootstrapping
with an ISO C++11 compiler". g++ 4.8.5 is C++11, so it cannot build gcc
15 directly. Next step: feature-nodisx-gcc-14-built-by-gxx-4-8-5.
