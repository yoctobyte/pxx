---
summary: "High(r.B) was -1 and Low(r.I) was 0, silently"
type: bug
prio: 80
track: P
---

# High(r.B) was -1 and Low(r.I) was 0, silently

**Status: fixed 2026-12-25 (dupwt).** Only plain variables had bounds. NodeOrdinalBound answers for fields,
elements, dereferences and calls without evaluating them.
