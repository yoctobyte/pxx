---
summary: "a class's property was unknown after a nested class declared one of its own"
type: bug
prio: 55
track: P
---

# a class's property was unknown after a nested class declared one of its own

**Status: fixed 2026-12-24 (dupwt).** The property rows of a class must be one run; the nested class's row landed in the
middle and the outer class kept the part behind it. AddUProperty relocates the run
(KeepUPropsTogether), as AddUField does for fields.

Tests: test_generic_nested_class_and_outer_property, test_generic_nested_enumerator_property.
