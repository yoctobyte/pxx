---
summary: "New of a field, an element or `p^.q` allocated a block of the wrong size"
type: bug
prio: 70
track: P
---

# New of a field, an element or `p^.q` allocated a block of the wrong size

**Status: fixed 2026-12-24 (dupwt).** Silent heap corruption. New took the size from the variable the designator starts
with: `New(h.b)` sized the block from `h`, so a 200-byte record got a few bytes.
16 of the 28 spellings tried outside a method were too small in the published compiler;
`New(b)` on a field of Self inside a method was refused. The size now comes from
the type the whole designator points at. SizeOf(p^) of an array of string[N] was
also wrong through a field or an element.

Tests: test_new_sizes_the_pointee_of_any_designator,
test_new_of_a_pointer_to_an_array_any_spelling.
