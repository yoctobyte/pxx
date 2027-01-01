---
summary: "WriteLn(r.p^) with p: ^TE, a[0]^, pa^[0], and an element of an array parameter or result print the number of an enumeration"
type: bug
prio: 25
track: P
status: done
---

# An enumeration behind some pointers, or in an array parameter, prints its number

Fixed 2027-01-01. A pointer field or element without a named type now records
what it points at, as a variable does, and an element of `pa^` asks the array
type. Found on the way: for a parameter of a named array type the element's
identity was whatever the type parsed before it had left, so `WriteLn(q[1])`
printed a name or a number by luck; `f()[1]` and `Result[1]` printed the number,
and an array parameter of WordBool printed -1 and 0 for TRUE and FALSE.
Tests: test_enum_behind_any_pointer, test_enum_element_of_array_parameters_and_results,
test_sized_boolean_array_parameters, compared with fpc.
