---
slug: bug-p-a-string-assigned-to-a-char-array-field-is-refused-as-a-char
title: "A ShortString assigned to a char-array field is refused as a Char, and a string[N] field source copies its length byte"
track: P
prio: 50
type: bug
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [fpc-corpus, strings, arrays]
blocked-by: []
summary: "DONE 2026-12-05. `m.segname := seg.segname` (segname: array[0..15] of char; string[16] source; FPC machoutils.pas:624) was refused `cannot assign ShortString to Char`: AssignSideKind's field/deref arm typed a whole static array as its element. And `a := s.segname` to a plain char array was accepted but copied the length byte into a[0], because the string-to-char-array arm took tyString but not tyShortString. Both fixed in ir.inc."
---

# A ShortString into a char-array field

Two defects on one line of FPC machoutils.pas:624:

1. **False reject.** AssignSideKind's AN_FIELD/AN_DEREF arm bails for a
   dynamic array (NodeDynDepth) but not for a whole fixed array, which also
   types as its element. Now it asks ASTNodeIsWholeArray (not for AN_INDEX,
   which is an element and keeps the check: `m.segname[0] := s` is still
   refused, as fpc refuses it).
2. **Miscompile, pre-existing.** The AN_ASSIGN "a char array IS a string"
   arm accepted [tyString, tyAnsiString, tyChar] sources. A `string[16]`
   record field is tyShortString, so `a := s.segname` fell through to a byte
   move: `6 95 95 84 ...` where fpc gives `95 95 84 ...`. It now takes every
   TypeIsFrozenString kind.

Fixing (1) without (2) would have turned the refusal into the wrong bytes.

## Done

Test shortstring_into_a_char_array_field (fpc 3.2.2): field, `with`, deref,
truncation, a string[N] field source. -O2, i386, aarch64, arm32, riscv32,
wasm32 by hand.

## Log
- 2026-12-05 — resolved.
