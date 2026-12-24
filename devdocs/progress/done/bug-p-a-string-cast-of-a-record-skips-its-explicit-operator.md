---
summary: "`string(rec)` did not call the `Explicit` operator of the record"
type: bug
prio: 60
track: P
---

# `string(rec)` did not call the `Explicit` operator of the record

**Status: fixed 2026-12-24 (dupwt).** The keyword spelling had its own cast code that never asked for the operator, so
the record was read as a string pointer (a crash).

Test: test_record_operator_converts_a_scalar_operand.
