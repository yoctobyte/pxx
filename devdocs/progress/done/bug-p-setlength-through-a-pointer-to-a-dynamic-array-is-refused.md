---
summary: "SetLength(p^, n) through a pointer to a dynamic array was refused"
type: bug
prio: 40
track: P
---

# SetLength(p^, n) through a pointer to a dynamic array was refused

**Status: fixed 2026-12-24 (dupwt).** Refused by name since the address-of fix; the by-address resize it needed exists
in every back end. Several dimensions, `h.p^`, and a string behind a pointer held
in a field (`SetLength(h.s^, n)`) work as well.

Tests: test_setlength_through_a_pointer_to_a_dynamic_array,
test_setlength_through_a_pointer_strings_and_records.
