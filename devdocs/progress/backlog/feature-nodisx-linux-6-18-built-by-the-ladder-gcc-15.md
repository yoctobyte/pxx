---
slug: feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
title: "Nodisx: Linux 6.18 built by the ladder's gcc 15.2 with pxx's as and ld"
track: nodisx
prio: 55
type: feature
status: open
created: 2026-12-25
found-by: Pixx (Nodisx ticket 0012)
owner: pxx2
blocked-by: []
summary: "The reason Nodisx needs gcc: build a Linux 6.18 kernel with the gcc 15.2 of the pxx ladder (pxx -> 4.7.4 -> 4.8.5 -> 14.3 -> 15.2), still with pxx's as, ld and ar."
---

The ladder (tools/nodisx/gcc47, gcc48, gcc14, gcc15; tickets in done/)
ends in a gcc 15.2.0 whose assembler, linker and archiver are pxx's
(gcc47/as.sh, ld.sh, pxx ar). It builds and runs gcc's smoke programs.
It has never built a kernel.

Expected blockers, most likely first, all on pxx's side, not gcc's:

- ld: the kernel's linker scripts (vmlinux.lds: SECTIONS with expressions,
  PROVIDE, ASSERT, KEEP, alignment, /DISCARD/), `-r` partial links of
  built-in.a, --whole-archive, --build-id, -z options.
- as: kernel asm (.pushsection/.popsection, .altinstructions,
  __ex_table, .macro-heavy entry code, CFI directives, -Wa options).
- host tools: objtool, modpost, kallsyms, sortextable (they are host C,
  built by the same gcc; elfutils/libelf for objtool).
- the build scripts themselves: bash, GNU make 4, perl in a few places,
  bc for timeconst.

Plan: x86_64 defconfig of 6.18 with the ladder's gcc as CC and HOSTCC;
first record what fails (make -k), then fix in pxx's as/ld one class at a
time. A tinyconfig first may be faster to a first boot under QEMU.
Measure peak memory and wall time, as for the rungs.
