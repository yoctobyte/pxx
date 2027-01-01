---
summary: "two copies of an array of Variants, or of a record with a fixed array of them, shared their strings uncounted"
type: bug
prio: 85
track: P
status: done
---
# Copies of arrays of Variants do not count their references

The retain walk was given element size 0 for a dynamic array of Variants, and
`RecordHasManagedFields` said no for `record v: array[1..2] of Variant end`, which
is also the element of `array of array[1..2] of Variant`. Changing one copy freed
the strings of the other: a use after free, wrong text without a message.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_copies_of_records_with_variant_arrays.pas`, `test/test_copies_of_arrays_of_variant_rows.pas` (compared with fpc).
