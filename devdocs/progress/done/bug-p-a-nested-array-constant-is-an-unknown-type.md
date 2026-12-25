---
summary: "const T: array[0..1] of array[0..2] of Integer was refused as an unknown type"
type: bug
prio: 55
track: P
---

# const T: array[0..1] of array[0..2] of Integer was refused as an unknown type

**Status: fixed 2026-12-25 (dupwt).** ParseTypedConst knew the comma spelling only.
