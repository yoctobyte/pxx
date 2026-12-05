---
slug: bug-p-pwidechar-of-a-non-string-is-refused-without-the-wide-payload-define
title: "PWideChar(x) of a non-string is refused; PWideChar(x)[i] steps one byte"
track: P
prio: 60
type: bug
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [unicode, casts, fpc-corpus]
blocked-by: []
summary: "DONE 2026-12-05. Three defects on one cast. (1) The PXX_WIDE_PAYLOAD refusal fired on the type NAME, before the operand was parsed, so `punicodechar(r.data)` on an `array of word` (FPC widestr.pas:229) was refused; it now refuses only a string or character operand. (2) `PWideChar(x)[i]` read at a 1-byte stride, also under the define: 'hij' gave 26880 for [1] where fpc says 105. (3) `PWideChar(p)[i] := c` at statement start was `undefined variable`. 12 corpus units moved from widestr.pas:229 to :358 defaultsystemcodepage."
---

# PWideChar(x) of a non-string

## Found

FPC widestr.pas:229, `Utf8ToUnicode(punicodechar(r.data), ...)` with
`data: array of word`, refused with "PWideChar(...) needs {$define
PXX_WIDE_PAYLOAD}". The refusal exists for a WideString operand (its
payload is UTF-8 without the define, so a two-byte walk would read packed
byte pairs), but it was asked before the operand was parsed.

Writing the test found two more on the same cast:

- `PWideChar(x)[i]` indexed at a ONE-byte stride. The IR adapter arm for a
  built-in pointer cast hardcoded a Char element. Under the define, 'hij'
  read 104 26880 105 where fpc reads 104 105 106: a plausible wrong value,
  so pre-existing and silent.
- `PWideChar(p)[i] := c` at the head of a statement was `undefined
  variable (PWideChar)`; the cast-headed-statement list had PChar only.

## Fix

- pasparser_expr.inc: the refusal moves after the operand and asks its
  kind (string or character operand only).
- ir.inc: the adapter's index reads the element kind the parser stamps on
  the index node (ptrCastElemTk): WideChar, 2-byte stride.
- pasparser_stmt.inc: IsPWideCharTypeName joins the cast-headed list.

Tests (fpc 3.2.2): pwidechar_of_a_non_string (array of word, typed and
untyped pointer, stores, the widestr call shape) and
pwidechar_index_steps_two_bytes (under the define). -O2, i386, aarch64,
arm32, riscv32 by hand; wasm32 for the first. The second traps on wasm32 at
the WideString assignment, which is
[[bug-a-three-wide-payload-unicodestring-paths-are-wrong]], not this.

widestr now stops at :358 `defaultsystemcodepage` (a system-unit name in
fpc that pxx keeps in sysutils, with a different value by a documented
choice) and :365 `utf8codepointlen`.

## Log
- 2026-12-05 — resolved.
