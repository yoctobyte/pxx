---
slug: bug-p-a-statement-headed-by-an-array-type-cast-is-undefined
title: "`T(x)[i] := v` with T a named array type is `undefined variable (T)`, and the second array cast in a program reads garbage"
track: P
prio: 60
type: bug
status: done
owner: "claude-pxx"
found-by: claude-pxx
created: 2026-12-05
tags: [casts, arrays, fpc-corpus]
blocked-by: []
summary: "FPC entfile.pas:376 `entryreal_bytes(result)[i] := entryreal_bytes(d)[high(entryreal_bytes)-i]` (4 corpus units). Two bugs: the statement parser did not hand an array-type-headed statement to the expression parser (record/pointer casts it did), and the hidden pointer alias an array cast stands for was registered under the ARRAY's own name, so every cast after the first found it as a plain pointer alias and used the operand's value as an address (segfault). Fixed 2026-12-05."
---

# A statement headed by an array-type cast

```pascal
type t4 = array[0..3] of byte;
var x: longint;
begin
  x := $01020304;
  t4(x)[1] := 9;          { pxx: undefined variable (t4) }
  writeln(t4(x)[1]);      { pxx (once the first parsed): segfault }
end.
```

1. The statement-start cast guard (pasparser_stmt.inc, the arm that hands a
   cast-headed statement whole to ParseExpr) listed record, alias, builtin
   pointer and PChar names but not array types. Added
   `FindArrayType(name) >= 0` (and no variable of that name).
2. EnsureArrayPtrAlias registered its pointer alias under `nm`. The cast site
   asks FindTypeAlias first and only marks the cast as an ARRAY cast (take the
   address, deref) when that misses -- so from the second cast on, it found
   the hidden row, took the pointer-alias path and indexed the VALUE. The row
   is now `$arrptr<array row>`, found again by that key, which also keeps two
   same-named local types of different sizes apart.

Test array_type_cast_as_a_statement_target (fpc 3.2.2; -O2, i386, aarch64,
arm32, riscv32, wasm32 by hand). test_cast_to_array_type still passes.
