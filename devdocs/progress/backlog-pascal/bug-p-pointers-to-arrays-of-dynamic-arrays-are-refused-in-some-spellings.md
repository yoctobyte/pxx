---
slug: bug-p-pointers-to-arrays-of-dynamic-arrays-are-refused-in-some-spellings
track: P
prio: 40
type: bug
status: open
created: 2026-12-30
summary: "p a pointer to a fixed array of dynamic arrays, or to an array of an array of string[N]: SetLength(p^[i], n), p^[i][j].f and p^[i][j] := 'text' are compile errors; so is a set expression stored in such an element. fpc accepts them."
---

# Pointers to arrays of dynamic arrays are refused in some spellings

Honest compile errors, found by the random assignment generator:

- `p0^[1][0].f0 := 'x'`: "T0 has no default indexed property, so it cannot be subscripted"
- `p1^[0][0] := 'baecbc'`, elements `string[7]`: "cannot assign ShortString to Char"
- `SetLength(p1^[1], 2)`: "SetLength expects an array variable"
- `p2^[1][i - 2] := s1 * s2 + [eb]`, elements sets: "cannot assign set to Integer"

The same accesses through a variable instead of a pointer compile and are right.
