---
summary: "`F()[1].names[2]` printed one byte of the string handle"
type: bug
prio: 65
track: P
---

# `F()[1].names[2]` printed one byte of the string handle

**Status: fixed 2026-12-25 (dupwt).** The selector walk
took an index after a string-kinded field for a character index, without asking whether the field is an array. Test
test_string_array_field_of_an_indexed_call_result.
