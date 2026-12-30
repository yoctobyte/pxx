---
slug: bug-p-a-copy-of-an-array-of-char-stops-at-a-zero
track: P
prio: 65
type: bug
status: done
created: 2026-12-30
summary: "b := a for two arrays of Char of the same length stopped at the first #0, and b := F with F returning such an array stored garbage."
---

# Copying an array of Char stopped at #0

The assignment converted the source to a string first. Arrays of the same length, and a
function's array result, are copied whole now; a string into an array of Char still converts.

Test: `test/test_array_of_char_copies.pas`, six targets, output from fpc.
