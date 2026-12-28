---
summary: "{$R+} checked one index of a nested dynamic array only"
type: bug
prio: 60
track: P
---

# {$R+} checked one index of a nested dynamic array only

**Status: fixed 2026-12-28 (dupwt).** a[1][i] and a[i][0] of an array of array, static arrays of dynamic arrays, fixed rows of dynamic and open arrays, and p^[i] of a pointer to a fixed array went unchecked. Each index has its own check now (PXXDynElemChk). Not checked: rows of a multi-dimensional pointee.
