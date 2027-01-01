---
summary: "procedure o(x: array of T) wrote into the caller s array unless the argument was a plain variable of a simple type"
type: bug
prio: 80
track: P
status: done
---
# A dynamic array passed by value to an open array is not always copied

`OpenArrayCopyEligible` knew a plain variable with unmanaged elements. A field, an
element, `p^`, a parameter, a function result, and every array of Variants, of
interfaces or of arrays went in by reference, so the writes of the callee reached
the caller. fpc copies.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_dynamic_arrays_given_to_value_open_arrays.pas`, `test/test_managed_arrays_given_to_value_open_arrays.pas` (compared with fpc).
