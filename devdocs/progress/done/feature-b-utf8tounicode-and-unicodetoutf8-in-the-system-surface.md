---
slug: feature-b-utf8tounicode-and-unicodetoutf8-in-the-system-surface
title: "Utf8ToUnicode / UnicodeToUtf8, fpc system-unit routines, do not exist"
track: B
prio: 55
type: feature
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [rtl, unicode, fpc-corpus]
blocked-by: []
summary: "DONE 2026-12-05. FPC widestr.pas:229 calls the system unit's Utf8ToUnicode with no `uses`; 12 corpus units stopped there. Both transcoders, every fpc 3.2.2 overload, now live in builtinwide with 3.2.2's rules (which are not trunk's), pulled by the program token scan AND by the per-unit scan, since the callers are units. widestr.pas:229 now stops at `punicodechar(r.data)` on a dynamic array of word."
---

# Utf8ToUnicode / UnicodeToUtf8 in the system surface

fpc declares both in `system`, so FPC's compiler calls them with no `uses`
(widestr.pas:229). pxx had neither.

## Done

- `compiler/builtin/builtinwide.pas`: the four overloads fpc 3.2.2 has
  (ustringh.inc:134-137). The rules are 3.2.2's, measured against the
  installed fpc 3.2.2 rather than read from trunk, because they differ:
  3.2.2 takes a sequence's length from the lead byte's leading ones, stores
  no terminator, and skips a surrogate pair that does not fit instead of
  stopping. UnicodeToUtf8 is the same in both.
- The pull: the program token scan (pasparser_prog.inc) and the per-unit
  token scan (pasparser_proc.inc, beside floatrec) bring in builtinwide on
  either name. The callers in the corpus are units, which the program scan
  cannot see.
- Kept fpc's `SizeUInt(MaxDestBytes - 1)` cast: without it a 32-bit target
  promotes to signed Int64 and `MaxDestBytes = 0` stores to `Dest[-1]`
  (found by the i386 row of the test).

Tests (fpc 3.2.2): utf8tounicode_and_unicodetoutf8 (87 rows: every room
size from 0 over valid, overlong, truncated, surrogate, 5- and 8-bit lead
input; nil Dest counting), utf8tounicode_from_a_unit_only (the unit pull).
-O2, i386, aarch64, arm32, riscv32, wasm32 by hand.

## Not done

`DefaultSystemCodePage` (widestr.pas:358), also a system-unit name in fpc,
lives in pxx's sysutils and reports CP_UTF8 by a documented choice where
fpc 3.2.2 reports 0. Moving it is that choice reopened, not a port.

## Log
- 2026-12-05 — resolved.
