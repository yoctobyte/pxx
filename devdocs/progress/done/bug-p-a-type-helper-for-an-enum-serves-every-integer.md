---
summary: "A helper for an enum took over every Integer, and helpers missed LongInt, fields and Integer.Parse"
type: bug
prio: 50
track: P
---

# A helper for an enum took over every Integer, and helpers missed LongInt, fields and Integer.Parse

**Status: fixed 2026-12-24 (dupwt).** The helper row recorded only the kind, and an enum has the kind of an integer; it now records the enum itself. LongInt finds a helper for Integer, SizeInt the one of its width; `a[1].Bump` and `r.v.Bump` change the element or field; `Integer.Name` reaches the helper. test_type_helpers_on_numbers_and_enums, test_type_helper_by_integer_alias.
