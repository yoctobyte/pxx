---
summary: "another unit's generic with a type of the program, first used in a routine or a class field, was an unknown type"
type: bug
prio: 55
track: P
---

# another unit's generic with a type of the program, first used in a routine or a class field, was an unknown type

**Status: fixed 2026-12-24 (dupwt).** The alias of such a use is now declared in front of the top-level item that uses it.

Tests: test_unit_generic_of_a_program_record_field, test_unit_generic_of_a_program_record_in_code.
