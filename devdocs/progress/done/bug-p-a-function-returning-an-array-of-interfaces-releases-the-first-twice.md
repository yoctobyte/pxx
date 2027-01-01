---
summary: "function f: TArr with array[1..n] of IFoo crashed on aarch64 and arm32, and released one object early elsewhere"
type: bug
prio: 80
track: P
status: done
---
# A function returning an array of interfaces releases the first twice

`IRIntfDestReady` releases what the last call left in the result temporary. An
array result is moved out of it, so it owns nothing: the first slot was released
again, and on the first call it held stack bytes (aarch64 and arm32 crashed).

In v458 and before. Fixed 2027-01-01. Tests: `test/test_functions_returning_arrays_of_interfaces.pas`, `test/test_heap_balance_of_returned_arrays.pas` (compared with fpc).
