---
summary: "e[1] := f, a row of a fixed array of interfaces, stored the first element only"
type: bug
prio: 75
track: P
status: done
---
# A row of interfaces assigned from a function stores one element

The assignment took the row for one interface value: the other elements stayed nil
and their objects leaked.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_rows_of_interfaces_from_functions.pas` (compared with fpc).
