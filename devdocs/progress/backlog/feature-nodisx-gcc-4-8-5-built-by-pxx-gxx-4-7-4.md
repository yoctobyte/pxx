---
slug: feature-nodisx-gcc-4-8-5-built-by-pxx-gxx-4-7-4
title: "Nodisx: gcc 4.8.5 built by the g++ 4.7.4 that pxx built (next link to gcc 15)"
track: nodisx
prio: 60
type: feature
status: open
created: 2026-12-23
found-by: pxx2 (feature-nodisx-gcc-4-7-4-built-by-pxx, done)
owner: unassigned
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
