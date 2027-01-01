---
summary: "s := a + b and s := F with a record result and an operator := to string were refused: cannot assign record to AnsiString"
type: bug
prio: 50
track: P
status: done
---
# An implicit operator is not found for a call

The check before the store asked the record's identity only for variables, fields, elements and
pointers, so the result of a function or of an overloaded operator had none. It asks calls now.

Found by small programs compared with fpc, 2027-01-01. Test: `test_implicit_operator_on_a_call`.
