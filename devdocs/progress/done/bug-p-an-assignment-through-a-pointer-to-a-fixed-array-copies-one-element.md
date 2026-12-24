---
summary: "`p^ := a` through a pointer to a fixed array copied one element"
type: bug
prio: 55
track: P
---

# `p^ := a` through a pointer to a fixed array copied one element

**Status: fixed 2026-12-24 (dupwt).** Silent. `p^ := a`, `p^ := f()`, `r.a := f()` and `x[i] := f()` copied one element
of the array. A field declared inline as `p: ^TArr` had no array type recorded at
all, so its `h.p^ := a` did the same (new column UFldPtrElemArrAi).

A record field of a named array type with string[10] elements was also laid out
with 256-byte elements, so assigning such an array to it was wrong.

Tests: test_fixed_array_pointer_whole_assignment,
test_fixed_array_values_strings_and_two_dimensions.
