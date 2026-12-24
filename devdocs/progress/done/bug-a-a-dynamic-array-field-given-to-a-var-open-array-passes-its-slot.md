---
summary: "A dynamic array field or element given to `var x: array of T` passed the address of its slot"
type: bug
prio: 75
track: A
---

# A dynamic array field or element given to `var x: array of T` passed the address of its slot

**Status: fixed 2026-12-24 (dupwt).** Silent. `Sr(r.d)`, `Sr(dd[1])` and `Sr(p^)` handed the callee the address of the
handle, so it read and wrote the record's memory; High was garbage. Only a plain
variable worked. The elements are passed now.

Test: test_var_open_array_given_a_dynamic_field_or_element.
