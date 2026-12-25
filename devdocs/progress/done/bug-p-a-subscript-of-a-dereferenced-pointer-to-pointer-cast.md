---
summary: "F^[i], T(p)^[i], Obj.Prop^[i], P^^[i] over a pointer to a pointer: wrong stride or wrong type, silently"
type: bug
prio: 60
track: P
---

# A subscript of a dereferenced pointer to a pointer

**Status: fixed 2026-12-25 (dupwt).** With `PPI = ^PI`, `F^[1]` stepped one BYTE
when F is a function, a method, a cast or a field, and so did `P^^[1]`: these
arms of IRPointerStride were for C only. `T(p)^[i]`, `(Obj.M)^[i]`,
`Obj.Prop^[i]` and `Obj.Prop[i]` were typed as the pointer, so a string printed
as a number.
