---
summary: "for i in TRange.Create(3, 6) was refused"
type: bug
prio: 35
track: P
---

# for i in TRange.Create(3, 6) was refused

**Status: fixed 2026-12-28 (dupwt).** The constructor of a record was taken for that of a class; the error named builtinheap.
