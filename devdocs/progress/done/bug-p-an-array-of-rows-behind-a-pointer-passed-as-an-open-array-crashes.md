---
summary: "o(p^), p a pointer to an array of rows, crashed; o(c[1]) of three dimensions, a function result and one row had the wrong length"
type: bug
prio: 85
track: P
status: done
---
# An array of rows behind a pointer passed as an open array crashes

`OpenArraySourceInfo` counted rows for variables and fields only. The rest passed an
address without a length, or counted elements instead of rows.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_arrays_of_rows_behind_a_pointer_as_open_arrays.pas`, `test/test_planes_rows_and_results_as_open_arrays_of_rows.pas` (compared with fpc).
