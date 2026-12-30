---
slug: bug-p-pointers-to-arrays-of-dynamic-arrays-are-refused-in-some-spellings
track: P
prio: 70
type: bug
status: done
created: 2026-12-30
summary: "p a pointer to a fixed array of dynamic arrays: p^[1][2], Length(p^[1]) and stores read and wrote the wrong memory, silently; p^ := g copied nothing useful; SetLength(p^[i], n), p^[i] := v and Copy were compile errors."
---

# A pointer to a fixed array of dynamic arrays

`p^[i]` stepped by the size of the innermost element instead of a handle's, so on `array[0..1] of
array of LongInt` every access through the pointer hit the wrong place. The variable and field
spellings were right; the index lowering, `NodeDynDepth` and the helpers for the base element had
no arm for the pointer. `p^ := g` copies the array with its references now. In pin v457 too.

Tests: `test/test_pointers_to_arrays_of_dynamic_arrays.pas`,
`test/test_copies_through_pointers_to_arrays_of_dynamic_arrays.pas`, six targets, output from fpc.

Still compile errors, in `bug-p-rows-of-arrays-of-dynamic-arrays-are-refused-in-some-spellings`.
