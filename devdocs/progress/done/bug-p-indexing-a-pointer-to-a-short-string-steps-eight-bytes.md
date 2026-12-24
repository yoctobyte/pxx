---
summary: "`p[1]` and `p + 1` on a pointer to `string[N]` stepped 8 bytes, and `p[1] := s` did not clamp to N"
type: bug
prio: 85
track: P
---

# `p[1]` and `p + 1` on a pointer to `string[N]` stepped 8 bytes, and `p[1] := s` did not clamp to N

**Status: fixed 2026-12-24 (dupwt).** Silent: wrong strings read, neighbours overwritten. The size of a short string does
not follow from its kind; the stride, the clamp, SizeOf and the character index now
ask what N the pointer expression has (PtrPointeeStrCap): a variable, a field, an
array element, a cast, a function result, `p + i`.

Left: an unnamed `^string[8]` as a field or result type is taken for a ShortString.

Tests: test_index_a_pointer_to_a_short_string, test_index_a_pointer_to_a_short_string_everywhere,
test_index_an_element_of_an_array_of_pointers.
