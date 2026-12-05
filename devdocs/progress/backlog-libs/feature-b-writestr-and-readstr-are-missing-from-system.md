---
slug: feature-b-writestr-and-readstr-are-missing-from-system
title: "WriteStr / ReadStr are missing from System"
track: B
prio: 40
type: feature
status: backlog
owner: ""
found-by: claude-pxx
created: 2026-12-06
tags: [rtl, system, io]
blocked-by: []
summary: "WRITESTR DONE 2026-12-06 (claude-pxx); ReadStr remains. fpc 3.2.2 System has WriteStr(var s; args...) and ReadStr(const s; var args...). WriteStr is a parse-time rewrite to `s := TextStrArg(a) + TextStrArg(b:w) + ...`, Write-to-Text's own formatting table; doing it found that Str and Write to a Text file printed an enum's ordinal (fixed: StrEnum)."
---

# WriteStr / ReadStr

`WriteStr(s, 'box ', c.v, ' ', c.neg)` under fpc 3.2.2 fills `s` the way
`Write` would print it, with field widths and Boolean spelling. ReadStr is
the reverse. Both are compiler intrinsics in fpc, the same family as
Write/Read, so the natural home is beside pxx's Write lowering rather than a
library routine.

## Done 2026-12-06: WriteStr

- A statement arm beside Str (pasparser_stmt.inc). Every argument goes
  through TextStrArg, the table Write to a Text file uses, so kinds, widths,
  decimals and the float default are Write's. The pieces are concatenated
  into one value assigned at the end, so `WriteStr(t, t, ...)` reads the old
  t, as fpc does. No values is refused, as fpc refuses it.
- TextStrArg had no ENUM arm: `Str(e, s)` and `WriteLn(f, e)` gave `1` where
  fpc gives `green`. StrEnum (strfmt.pas) takes an `ord:name;` table the
  parser builds from the declaration. The name is left-aligned in its field,
  and an ordinal with no member is right-aligned, as console write does.

Test writestr_formats_like_write (fpc 3.2.2).

## Left

- ReadStr, the reverse, through Read's parsing.

## Log
- 2026-12-06 — WriteStr, enum names in Str and Write(Text) (claude-pxx).
