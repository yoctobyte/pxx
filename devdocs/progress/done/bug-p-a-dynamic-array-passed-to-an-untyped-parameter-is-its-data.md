---
summary: "P(a) with var x untyped passed the address of the elements, so swapping or clearing the variable wrote into the array"
type: bug
prio: 75
track: P
---

# P(a) with var x untyped passed the address of the elements, so swapping or clearing the variable wrote into the array

**Status: fixed 2026-12-25 (dupwt).** IRLowerCallArg passes the address of the variable, as fpc does.
