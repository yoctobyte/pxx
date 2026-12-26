---
summary: "x.F[1]^[2], F a field array[0..1] of ^array of Byte, stepped 4 or 8 bytes; q^[1]^[2] too"
type: bug
prio: 90
track: P
---

# x.F[1]^[2], F a field array[0..1] of ^array of Byte, stepped 4 or 8 bytes; q^[1]^[2] too

**Status: fixed 2026-12-25 (dupwt).** DerefPtrElemArrAi had no arm for an element of a field or of a dereferenced array.
