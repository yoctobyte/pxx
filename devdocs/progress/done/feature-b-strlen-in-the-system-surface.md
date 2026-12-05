---
slug: feature-b-strlen-in-the-system-surface
title: "StrLen is not visible without sysutils"
track: B
prio: 55
type: feature
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [rtl, fpc-corpus]
blocked-by: []
summary: "DONE 2026-12-05. fpc declares `StrLen(p: PChar): SizeInt` in System; FPC widestr.pas:377 calls it with no `uses`, and pxx had it in sysutils only. It is now in compiler/builtin/builtin.pas (System's analogue, as InterLocked), pulled by `StrLen(` in the program scan and the per-unit scan, not by a routine's own header. sysutils keeps its own, which shadows it. widestr.pas now compiles end to end."
---

# StrLen in the system surface

`function StrLen(p: PChar): SizeInt` is in fpc 3.2.2's System
(systemh.inc:1150), nil giving 0. pxx had only sysutils' copy, so FPC
widestr.pas:377 was `undefined variable (strlen)` in 11 corpus units.

## Done

- builtin.pas declares it, the system-unit analogue that already carries
  InterLocked* for the same reason. sysutils' declaration stays and
  shadows it where sysutils is used; it is a function of its argument
  alone, so the two cannot disagree the way two variables could.
- Pulled by `StrLen(` in the program token scan and in the per-unit scan,
  except where the token is a routine header (sysutils' own declaration
  would otherwise pull builtin into every sysutils user).

Tests (fpc 3.2.2): strlen_is_a_system_routine (program and unit, nil,
SizeInt result) and strlen_with_sysutils. -O2, i386, aarch64, arm32,
riscv32, wasm32 by hand.

FPC widestr.pas now compiles end to end.

## Log
- 2026-12-05 — resolved.
