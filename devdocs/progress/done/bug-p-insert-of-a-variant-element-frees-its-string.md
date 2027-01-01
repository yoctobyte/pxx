---
summary: "insert(v, a, i) on an array of Variants moved the value without counting it; a Variant into an array of strings was not converted"
type: bug
prio: 80
track: P
status: done
---
# Insert of a Variant element frees its string

The value was parked without an assignment: no reference, and no conversion when the
types differ.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_insert_of_variant_elements.pas`, `test/test_insert_converts_its_value.pas` (compared with fpc).
