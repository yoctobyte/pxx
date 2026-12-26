---
summary: "High(F[2]) and Length(F[1]), F returning array[1..2, 0..3], crash at run time"
type: bug
prio: 25
track: P
---

# High of a row of a two-dimensional function result

`NDRowDimBounds` reads the dimensions of the base through `NodeArrNDInfo`,
which knows variables and fields, not calls. `High(F)` and `F[2, 3]` are right.

Done 2026-12-26: a subscript with fewer indexes than the result has dimensions is a row, for High, assignment and arguments; it crashed. test_rows_of_an_array_result.
