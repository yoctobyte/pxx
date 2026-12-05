---
slug: feature-b-align-in-the-system-surface
title: "System's Align does not exist"
track: B
prio: 50
type: feature
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [rtl, fpc-corpus]
blocked-by: []
summary: "DONE 2026-12-05. fpc 3.2.2's System declares Align(PtrUInt, PtrUInt) and Align(Pointer, PtrUInt); FPC machoutils.pas:505 calls it with no `uses`. Both are now in compiler/builtin/builtin.pas with fpc's arithmetic, pulled by `Align(` like StrLen. A unit's own align (cutils declares three) still wins inside it."
---

# System's Align

fpc 3.2.2 systemh.inc:837-838, rtl/inc/generic.inc:2428: the address
rounded up to a multiple of the alignment,
`tmp := addr + (alignment - 1); tmp - tmp mod alignment`. FPC
machoutils.pas:505 calls it with only `macho` in its uses.

## Done

Both overloads in builtin.pas, pulled by `Align(` in the program and
per-unit scans the way StrLen is (a routine's own header excluded).

Tests (fpc 3.2.2): align_is_a_system_routine (both overloads, `System.`
qualified, a user `align` of the same name winning, 1000 values) and
align_bare. -O2, i386, aarch64, arm32, riscv32, wasm32 by hand.

## Log
- 2026-12-05 — resolved.
