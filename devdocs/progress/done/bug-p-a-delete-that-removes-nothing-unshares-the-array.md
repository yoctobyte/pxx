---
summary: "delete(x, 9, 1) gave x a copy of its own; fpc leaves it shared"
type: bug
prio: 40
track: P
status: done
---
# A Delete that removes nothing unshares the array

`y := x; delete(x, length(x), 1); y[0] := 9` must show in x. The same for
Insert of an empty array.

Fixed 2027-01-01. Test: `test/test_delete_and_insert_of_nothing.pas` (compared with fpc).
