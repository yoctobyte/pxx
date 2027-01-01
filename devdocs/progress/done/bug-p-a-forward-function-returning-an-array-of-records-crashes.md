---
summary: "A call above the body of a function returning array[..] of record moved one word per element: crash or leak"
type: bug
prio: 90
track: P
status: done
---
# A forward function returning an array of records crashes

Any function called before its body was parsed: forward, unit interface, method, nested.
The size in the header counted a machine word per record, and was restated only with the
body. Elements with strings or interfaces crashed or leaked.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_forward_functions_returning_arrays_of_records.pas`, `test/test_array_results_called_above_their_bodies.pas` (compared with fpc).
