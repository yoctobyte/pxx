---
summary: "p + 1, Inc(p), p - q and p[i] of a pointer to a fixed array stepped one element, not the array; silent"
type: bug
prio: 90
track: P
---

# p + 1, Inc(p), p - q and p[i] of a pointer to a fixed array stepped one element, not the array; silent

**Status: fixed 2026-12-25 (dupwt).** IRPointerStride now asks PtrPointeeArrAi for the array type. Outside mode delphi p[i] is parsed as (p + i)^, so further subscripts index that array.
