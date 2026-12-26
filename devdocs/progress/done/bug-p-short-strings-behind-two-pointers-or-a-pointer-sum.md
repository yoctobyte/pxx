---
summary: "(p + 1)^[i] := c on a pointer to short strings was dropped, and pp^[1] was empty"
type: bug
prio: 60
track: P
---

# (p + 1)^[i] := c on a pointer to short strings was dropped, and pp^[1] was empty

**Status: fixed 2026-12-25 (dupwt).** PtrPointeeStrCap knows a dereference; (p + n)^[i] is an AN_INDEX that can be stored to.
