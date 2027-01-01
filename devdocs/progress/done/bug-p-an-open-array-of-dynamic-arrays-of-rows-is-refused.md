---
summary: "x: array of T2 with T2 = array of a fixed array matched no argument"
type: bug
prio: 50
track: P
status: done
---
# An open array of dynamic arrays of rows is refused

`ParseOpenArrayElem` forgot that the elements of T2 are rows. Refused at compile time.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_open_arrays_of_dynamic_arrays_of_rows.pas` (compared with fpc).
