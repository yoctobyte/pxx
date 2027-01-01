---
summary: "om(c[1]), om(f) and oc(p^[0..1]) are refused for an open array of rows when the rows hold strings; with rows of Variants the array silently arrived with length 0"
type: bug
prio: 80
track: P
status: done
---
# A plane of string rows is refused for an open array

With `M = array[1..2] of string; MM = array[1..2] of M; M3 = array[0..1] of MM` and
`procedure om(x: array of M)`, `om(c[1])` (c: M3) and `om(f)` (f returning MM) give "no
overload of om matches these arguments"; fpc accepts them. So is `oc(p^[0..1])`, a slice of an
array of rows behind a pointer. Plain numbers work. `MatchArgFlat` is filled from
`NodeArrShape`, which answers for neither an index nor a call; the codegen half is the
`RecIsRowWrap` arm of `OpenArraySourceInfo`.

Fixed 2027-01-01 (`NodePlaneShape`). With Variants, records with strings, interfaces or dynamic
arrays in the rows it was no refusal: the open array had length 0, or the program crashed
(found by random programs, in v458 and before). A single row that a function gives is an array
of one row, and the result of a function may have dynamic arrays as elements. Tests:
`test_planes_of_managed_rows_to_open_arrays`, `test_planes_of_rows_to_open_arrays_in_nested_routines`,
`test_array_results_to_open_arrays_of_rows`.
