---
summary: "v * 2 with only operator * (TVec; Single) called * (TVec; TVec)"
type: bug
prio: 55
track: P
---

# An operator's scalar operand was not converted

**Status: fixed 2026-12-25 (dupwt).** Without an exact row, the first operator with the same left record was taken,
whatever its right operand, and `2 * v` found none. A number or string beside
a record now takes the operator it converts to.
