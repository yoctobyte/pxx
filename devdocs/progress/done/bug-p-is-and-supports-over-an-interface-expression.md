---
summary: "Make is IFoo was False, Supports(x as IBar, IFoo, v) crashed"
type: bug
prio: 80
track: P
---

# Make is IFoo was False, Supports(x as IBar, IFoo, v) crashed

**Status: fixed 2026-12-25 (dupwt).** An interface from a call or a cast lowers to the address of its temp; the
class match and the pointer argument took that for the instance. Silent.
