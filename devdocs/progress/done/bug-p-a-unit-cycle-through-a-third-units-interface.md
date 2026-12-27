---
summary: "A uses B, B uses C, the implementation of C uses A"
type: bug
prio: 60
track: P
---

# A uses B, B uses C, the implementation of C uses A

**Status: fixed 2026-12-27 (dupwt).** The implementation waits until the open interface is complete; the order of the initializations is that of fpc.
