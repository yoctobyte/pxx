---
summary: "`PObj(@x)^.Free;` as a statement was refused"
type: bug
prio: 40
track: P
---

# `PObj(@x)^.Free;` as a statement was refused

**Status: fixed 2026-12-24 (dupwt).** Free becomes an `if`, which the statement check did not know.

Test: test_free_through_a_pointer_cast.
