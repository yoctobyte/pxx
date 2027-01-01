---
slug: bug-p-a-pointer-field-of-a-call-result-cannot-be-dereferenced
track: P
prio: 50
type: bug
status: done
created: 2027-01-01
summary: "f().p^, f()[1, 2][3, 4] and other chains after a call were refused"
---

# Chains after a call result

Fixed 2027-01-01. `f().p^`, `f().r^.n`, `f().a[1, 5]`, `f()[6][1][1]` with rows, `f()^[1, 2]` and
`z[0, 1][1, 0]` with dynamic elements were syntax errors. Also in this batch:
sizeof(p^) of a dynamic array (1 instead of 8), sizeof and Length of rows whose
elements are dynamic arrays, Length of a row of arrays of sets, and `p^` as an
argument where the parameter is a dynamic array of rows of records.
Found by random nested types compared with fpc. Test: test_pointers_in_nested_arrays.
