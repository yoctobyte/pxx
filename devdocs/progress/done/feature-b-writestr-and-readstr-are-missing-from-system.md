---
slug: feature-b-writestr-and-readstr-are-missing-from-system
title: "WriteStr / ReadStr are missing from System"
track: B
prio: 40
type: feature
status: done
owner: ""
found-by: claude-pxx
created: 2026-12-06
tags: [rtl, system, io]
blocked-by: []
summary: "DONE 2026-12-06. WriteStr is `s := TextStrArg(a) + ...`, Write-to-Text's formatting table (and it found that Str and Write(Text) printed an enum's ordinal; fixed with StrEnum). ReadStr opens a hidden Text ON the string (TextOpenString) and runs Read's own lowering, ParseTextReadRest, against it."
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

## Done 2026-12-06: ReadStr

- TextOpenString (lib/rtl/textfile.pas) opens a Text for reading FROM A
  STRING. The string is kept alive in f.Name and the buffer points at its
  characters. HitEof is set from the start, so a drained buffer is an
  ordinary end of file. No new field, no new reader.
- The ReadStr statement arm allocates a hidden Text, opens it on the
  source, and hands the destinations to ParseTextReadRest, so numbers, Char,
  strings and ShortStrings follow Read's rules from one copy. `readstr` joins
  the tokens that pull the textfile unit.

Test readstr_reads_like_read (fpc 3.2.2; valgrind clean; -O2, i386,
aarch64, arm32, riscv32, wasm32 by hand).

## Log
- 2026-12-06 — WriteStr, enum names in Str and Write(Text) (claude-pxx).
- 2026-12-06 — ReadStr; resolved.
