---
title: "a fixed array of dynamic arrays of rows loses the row"
status: backlog
owner: ""
area: pascal
blocked-by: []
---

## Measured 2026-12-08 (claude-pxx), compiler 6248b25669

```pascal
type TRow = array[0..2] of LongInt; TDR = array of TRow;
var w: array[0..1] of TDR = (((1,2,3),(4,5,6)), ((7,8,9)));
writeln(Length(w[0]), Length(w[1]), w[0][1][2], w[1][0][1], w[0,1,2]);
```

fpc 3.2.2 prints `21686`; pxx prints `21000` -- the lengths are right and
every element read is 0, with no diagnostic. The fixed array's element is a
handle to a dynamic array of ROWS, and the row length is not carried to the
element: SymDynElemRowLen is a property of a depth-1 dynamic-array SYMBOL, and
a fixed array's ELEMENT has only LastTypeElemDynDepth (pasparser_decl.inc,
the `array[..] of TA` alias arm), no row.

The inline spelling, fpc-testsuite tarray15 line 37
(`v7: array[0..2] of array of array[0..2] of LongInt = (...)`), does not
parse at all (`unknown type: array`): the anonymous `array[..] of array of`
arm loops only over `array of` and hands `array[0..2] of LongInt` to
ParseTypeKind.

## What a fix needs

- a per-symbol element-row column for a fixed array whose element is a dyn
  array of rows (or reuse SymDynElemRowLen with a defined meaning for it), set
  by both spellings;
- indexing `w[i][j][k]` / `w[i, j, k]` honouring it (row stride), and
  initialisation, SetLength and finalisation of the elements;
- tarray15 also needs `{$J-}` typed consts to fault on write
  (`target_supports_rodata`, Halt(19)) -- a separate decision.
