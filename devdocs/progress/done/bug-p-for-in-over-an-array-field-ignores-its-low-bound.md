---
summary: "`for x in r.a` over `a: array[1..2]` iterated 0..1"
type: bug
prio: 75
track: P
---

# `for x in r.a` over `a: array[1..2]` iterated 0..1

**Status: fixed 2026-12-25 (dupwt).** It read one element before the array and
left out the last; with strings it crashed. All three spellings (`r.a`, a bare field in a method, a field found by `with`, which was
refused) count over the declared bounds now. Test test_for_in_over_an_array_field_with_a_low_bound.
