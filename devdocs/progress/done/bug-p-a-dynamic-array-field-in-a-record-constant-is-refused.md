---
summary: "`r: R = (e: (1, 2, 3))` with a dynamic array `e` was refused"
type: bug
prio: 50
track: P
---

# `r: R = (e: (1, 2, 3))` with a dynamic array `e` was refused

**Status: fixed 2026-12-25 (dupwt).** The element list is recorded
like that of a dynamic array variable, for global and local records. Test test_dynamic_array_field_in_a_record_constant.
