---
summary: "P(d[1]), d: array of array[0..2], passed the row's first number to an open array"
type: bug
prio: 95
track: P
---

# A row of a dynamic array is passed as one value

From 9780ecdb1e to the commit that adds this file: NodeIsOneValue did not ask
NodeFixedRowInfo. Found by test_row_of_a_dynamic_array_of_rows_as_an_open_array
in the full rows. `n[1][0]` of a two-dimensional array was taken for a row.

**Status: fixed 2026-12-25 (dupwt).** test/test_rows_and_elements_as_an_open_array.pas.

Still open: `P(pp^[1])`, pp a pointer to a dynamic array of rows, passes one value.
