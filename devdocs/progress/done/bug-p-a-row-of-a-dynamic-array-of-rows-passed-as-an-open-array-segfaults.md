---
title: "a row of a dynamic array of rows passed as an open array segfaults"
status: done
owner: claude-pxx
area: pascal
---

## Problem (found 2026-12-08, claude-pxx, through fpc-testsuite tarray15)

```pascal
type TRow = array[0..2] of LongInt;
procedure P(a: array of LongInt); begin writeln(Length(a), ' ', a[2]); end;
var w: array of TRow;
SetLength(w, 1); w[0][2] := 9; P(w[0]);
```

fpc 3.2.2 prints `3 9`; pxx printed `0` and SEGFAULTED on `a[2]`. Every
direction (value, const, var) and both spellings of the row type.

## Fixed 2026-12-08 (claude-pxx)

ir.inc, StaticArraySourceInfo: its AN_INDEX arm knew only the N-D row of a
STATIC array (NDRowSourceInfo). `d[i]` of a depth-1 dynamic array of fixed rows
is the same thing reached through a handle -- IRLowerAddress already answers
the row's address -- so the arm now answers the row's count, element kind and
record from the base symbol, and the four existing copy paths (frame buffer,
heap temp, var copy-out) carry it unchanged.

Test test_row_of_a_dynamic_array_of_rows_as_an_open_array (value, generic,
const through a copy, and the var write-back); .expected is fpc 3.2.2's.
