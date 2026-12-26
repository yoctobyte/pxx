---
summary: "under R+, p^ := v with p of a named pointer type to a subrange, and r.f[i] := v with a subrange element, are not checked"
type: bug
prio: 25
track: P
---

The bounds are kept per symbol (SymSubLo) and per array type (ArrTypeElemSubLo), not per pointer alias or array field. Left over from bug-p-range-checks-refuse-good-values-and-miss-bad-ones.

Done: a pointer alias keeps the bounds of what it points at (AliasPtrIsSub), and IRSubBoundsOf answers for variables, fields, elements, dereferences, casts and results.
