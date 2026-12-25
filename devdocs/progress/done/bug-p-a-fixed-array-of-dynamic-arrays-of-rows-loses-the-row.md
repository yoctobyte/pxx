---
title: "a dynamic array of rows as an array element or record field loses the row"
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

## Re-measured and narrowed 2026-12-08 (claude-pxx)

It was wider than the initialiser. With `TRow = array[0..2] of LongInt;
TDR = array of TRow`, filling rows by assignment and reading them back gave
`0 10 20 10 20 21 20 21 22` where fpc gives `0 1 2 10 11 12 20 21 22` -- rows
ONE ELEMENT apart, SetLength under-allocating -- for every spelling whose row
does not reach a symbol: `array[0..1] of TDR`, `array of TDR`, a record field
`e: TDR` or `e: array[0..1] of TDR`, a `const p: TDR` PARAMETER, and a
`function F: TDR` RESULT. Only a variable of the type was right.

Fixed in the same commit:
- the named-type PARAMETER (pasparser_proc.inc: the row comes off the alias,
  as the open-array spelling already did);
- the RESULT (ParseFuncReturnTypeShape now keeps retArrAi for a dynamic alias;
  both outside readers test `not ArrTypeIsDyn` first).
Test test_named_dynamic_array_of_rows_param_and_result (fpc's output).

REFUSED, rather than left wrong, in the same commit: the type as an array
ELEMENT (fixed or dynamic, var or type section) or a record FIELD
(RefuseDynRowAliasHere, pasparser_decl.inc). Test
test_dynamic_array_of_rows_as_an_element_refused. What remains of this ticket
is lifting that refusal: the indexing stride and sub-index low bound
(ir.inc ~3400), the element SetLength (ir_codegen and each backend, keyed on
a symbol), row copies and initialisers all need the row to follow the NODE
(AN_INDEX / AN_FIELD) rather than the base symbol.

## 2026-12-23

A dynamic array of rows as a record field, or as the element of a fixed array,
is refused in the inline spelling too (`x: array of array[1..5] of T` in a
record); it compiled and overlapped before. Rows of several dimensions work for
variables, parameters and results.

**Status: fixed 2026-12-25 (dupwt).** A dynamic array of rows below the top level (an element, a field, a deeper level, or rows of
managed elements) holds hidden one-field records (`$row`, RowWrapRec), so stride, copies, release and SetLength are those of records;
a subscript selects the field (RowElemNode). A depth-1 variable, parameter or result with plain elements keeps the row columns: the
bytes are the same, and ArgKindOf lets one bind to the other. Element lists fill rows (IRStoreRowList), and `TDyn.Create(r1, r2)`
takes them. Still refused: an open array PARAMETER of managed rows. tarray15's `{$J-}` fault on write is a separate decision.
