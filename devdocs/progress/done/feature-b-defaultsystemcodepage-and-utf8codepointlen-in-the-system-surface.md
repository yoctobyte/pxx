---
slug: feature-b-defaultsystemcodepage-and-utf8codepointlen-in-the-system-surface
title: "DefaultSystemCodePage and Utf8CodePointLen are not visible without sysutils"
track: B
prio: 55
type: feature
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [rtl, unicode, fpc-corpus]
blocked-by: []
summary: "DONE 2026-12-05. FPC widestr.pas:358 and :365 name two system-unit things with no `uses`: DefaultSystemCodePage (pxx declared it in sysutils) and Utf8CodePointLen (absent). The variable MOVED to builtinwide, one declaration, value unchanged (CP_UTF8, sysutils' documented choice; fpc 3.2.2 reports 0); Utf8CodePointLen added with 3.2.2's rules. Both pulled by name from the program and per-unit scans; the per-unit scan's 10..13-character length filter widened to 21, which had silently excluded both names. widestr now stops at :377 strlen."
---

# DefaultSystemCodePage and Utf8CodePointLen in the system surface

## Done

- **DefaultSystemCodePage moved** from lib/rtl/sysutils.pas to
  compiler/builtin/builtinwide.pas, an initialized variable. Moved, not
  copied: two declarations would shadow each other wherever sysutils is
  used, and a store through one would not be seen through the other. The
  value stays CP_UTF8, the choice sysutils documents (byte-transparent RTL,
  UTF-8 bytes); fpc 3.2.2 on Linux without cwstring says 0. That divergence
  was already there and is not this ticket's.
- **Utf8CodePointLen** in builtinwide with fpc 3.2.2's rules
  (rtl/inc/generic.inc), including its loose `b and $CC = $CC` combining-mark
  test, kept as it is.
- **The pulls**: both names join the program token scan and the per-unit
  scan. The per-unit scan only looked at identifiers of 10..13 characters
  (the floatrec names); `Utf8ToUnicode` fit by luck, these two (16 and 21)
  did not, so the bound is now 21.

Tests (fpc 3.2.2): utf8codepointlen_matches_fpc (hand cases plus 4000
generated buffers at every look-ahead, both flag values) and
defaultsystemcodepage_is_one_variable (a unit without sysutils and the
program see one variable; the initial value is not printed). -O2, i386,
aarch64, arm32, riscv32, wasm32 by hand.

widestr now stops at :377, `strlen` (system unit in fpc, sysutils here).

## Log
- 2026-12-05 — resolved.
