---
summary: "`v := @G` and `c.M(@G)` compiled for a type `of object` or `is nested`, and `p := @c.Method` for a plain one; the call then shifted every argument or crashed"
type: bug
prio: 50
track: P
status: done
---
# A routine's address for a method pointer is accepted

Only the call of an ordinary routine refused it. Assignments, arguments of methods and
constructors, and results refuse it now (ProcAddrMisfit in ir.inc), as fpc does for `of object`.
For `is nested` fpc accepts a global routine: feature-p-a-global-routine-for-a-nested-procedural-type.

Tests: `test_routine_address_for_a_method_pointer_refused`,
`test_method_address_for_a_plain_type_refused`.
