---
slug: bug-p-a-short-string-in-a-nested-dynamic-array-is-not-truncated
track: P
prio: 70
type: bug
status: done
created: 2026-12-30
summary: "l[1][0] := s, l an array of array of string[7], stored the whole of a longer s and overwrote the next element; so did p^[0] := s through a pointer to a dynamic array. l[1][0][2] read the wrong character."
---

# A string[N] element of a nested dynamic array lost its N

The store asks `FrozenStrElemCapOf` for N. It knew a variable, a field and a pointer to a
fixed array, but not an element of a dynamic array inside another array, nor `p^` with p a
pointer to a dynamic array, so the source length was copied: memory corruption, on every
target, in pin v457 too. The same missing N gave the character index an eight-byte prefix.
Both now ask `NodeDynBaseStrCap`.

Tests: `test/test_short_strings_in_nested_dynamic_arrays.pas`,
`test/test_short_strings_read_from_nested_dynamic_arrays.pas`, six targets, output from fpc.
