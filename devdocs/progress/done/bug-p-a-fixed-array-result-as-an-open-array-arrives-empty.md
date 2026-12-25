---
summary: "Sum(MakeArr), a function returning a fixed array passed to an open array, had no elements"
type: bug
prio: 75
track: P
---

# Sum(MakeArr), a function returning a fixed array passed to an open array, had no elements

**Status: fixed 2026-12-25 (dupwt).** IRLowerCallArg takes the bounds from the type of the result.
