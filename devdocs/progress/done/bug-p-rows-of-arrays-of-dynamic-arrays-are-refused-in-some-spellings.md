---
slug: bug-p-rows-of-arrays-of-dynamic-arrays-are-refused-in-some-spellings
track: P
prio: 35
type: bug
status: done
created: 2026-12-30
summary: "A fixed matrix of dynamic arrays: p^[1][5][1] through a pointer read garbage, and its rows were refused as arguments and destinations"
---

# A matrix of dynamic arrays, behind a pointer or by rows

Fixed 2027-01-01. Worse than first filed: with elements of a plain type
`p^[1][5][1]`, `length(p^[1][5])` and `sizeof(p^[1])` compiled and gave wrong
numbers, and `finalize(p^)` did nothing (v458 too); only record elements gave the
error. A subscript for every dimension is stamped like a row (ASTNDRowSubs), and
the readers took it for one; and a real row, `m[1]`, counted as a dynamic array,
so it was refused as an argument, and as the destination of a whole array.
Also accepted now: `m[1][5, 0]`, Insert and Delete on `m[i][5]`.
Test: test_matrix_of_dynamic_arrays_behind_a_pointer, compared with fpc.
