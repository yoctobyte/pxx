---
summary: "TArr([1, 2]) had no lowering"
type: bug
prio: 45
track: P
---

# TArr([1, 2]) had no lowering

**Status: fixed 2026-12-24 (dupwt).** It is `TArr.Create(1, 2)` in another spelling and now takes the same route.

Test: test_cast_element_list_to_dynamic_array.
