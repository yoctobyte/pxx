---
summary: "A record constant refused an array field in a nested record or in a routine"
type: bug
prio: 50
track: P
---

# A record constant refused an array field in a nested record or in a routine

**Status: fixed 2026-12-25 (dupwt).** The target of an initialiser had room for
one index, right after the first field. The path holds names and indexes alike
now, and globals and routine locals build their targets with one function
(InitTarget). Array fields of two or more dimensions and `c: 'abc'` for an array
of Char work too, and `var a: array[..] of TRec = (...)` in a routine, which died
with "invalid symbol in lea". Open: a typed constant that is a dynamic array of
fixed rows is refused by name.
