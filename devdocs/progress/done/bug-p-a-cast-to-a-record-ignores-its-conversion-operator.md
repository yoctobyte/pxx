---
summary: "TSmallPoint(p) copied bytes although TPoint has an Explicit operator"
type: bug
prio: 55
track: P
---

# A cast to a record ignored its conversion operator

**Status: fixed 2026-12-25 (dupwt).** `TRec(x)` always reinterpreted the bytes of x. An operator Explicit or := that
makes a TRec from x is called now, as in fpc.
