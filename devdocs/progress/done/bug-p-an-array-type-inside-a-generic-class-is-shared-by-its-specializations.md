---
summary: "`type TArr = array of T` in a generic class had the element type of the first specialization"
type: bug
prio: 55
track: P
---

# `type TArr = array of T` in a generic class had the element type of the first specialization

**Status: fixed 2026-12-24 (dupwt).** Refused: `cannot assign class to Integer` in TC<TObject> when TC<Integer> came first. Array type names now carry the class they were declared in and the own
class's one is found first.

Test: test_generic_class_array_type_per_type.
