---
summary: "insert(r.a, x, 1) put the address of r.a into x as one element"
type: bug
prio: 70
track: P
status: done
---
# Insert of an array that is no variable stores its address

`insert(r.a, x, 1)`, `insert(m[0], x, 1)`, `insert(p^, x, 1)` inserted one
element holding an address; into nested arrays they were refused.

Fixed 2027-01-01. Test: `test/test_insert_an_array_that_is_no_variable.pas` (compared with fpc).
