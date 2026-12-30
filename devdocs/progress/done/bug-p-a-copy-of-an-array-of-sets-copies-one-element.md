---
slug: bug-p-a-copy-of-an-array-of-sets-copies-one-element
track: P
prio: 70
type: bug
status: done
created: 2026-12-30
summary: "b := a for array[0..2] of a set copied the first element only, silently; a row of an array of Pointer copied garbage."
---

# Copying an array of sets copied one element

The assignment looked at the element kind and took the whole array for one set. A row of an
array of pointers was stored as if it were a pointer. Both go through the whole-array copy now.
On every target, in pin v457 too.

Tests: `test/test_array_of_set_copies.pas`, `test/test_array_of_set_copies_everywhere.pas`,
`test/test_rows_of_pointers_copy.pas`, six targets, output from fpc.
