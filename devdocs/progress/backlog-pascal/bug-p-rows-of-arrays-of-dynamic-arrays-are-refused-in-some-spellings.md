---
slug: bug-p-rows-of-arrays-of-dynamic-arrays-are-refused-in-some-spellings
track: P
prio: 35
type: bug
status: open
created: 2026-12-30
summary: "Two compile errors fpc does not give, both on a multi-dimensional fixed array whose elements are dynamic arrays: p^[1][5][0].f through a pointer, and a row of one as a value argument."
---

# Rows of arrays of dynamic arrays are refused in some spellings

Honest compile errors, found by the random assignment generator:

- `p1^[1][5][0].f0 := True`, p1 a pointer to `array[1..4] of array[5..7] of array of TRec`:
  "TRec has no default indexed property, so it cannot be subscripted"
- `r.f1[-2] := Same(r.f1[-1])`, f1 an `array[-2..0] of T4`, T4 = `array[5..6] of array of TSt`,
  `Same(x: T4): T4`: "no overload of Same matches these arguments"
