---
summary: "q[1] + 3, Inc(d[1]) and pp^ + 1 stepped bytes, not elements, silently"
type: bug
prio: 95
track: P
---

# q[1] + 3, Inc(d[1]) and pp^ + 1 stepped bytes, not elements, silently

**Status: fixed 2026-12-25 (dupwt).** IRPointerStride knew the pointee of a variable and a field only; an element and a dereference ask ResolveDerefShape now.
