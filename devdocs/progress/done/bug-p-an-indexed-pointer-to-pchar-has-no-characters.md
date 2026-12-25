---
summary: "q[k][i] with q: ^PChar was a number, and q[i][k].S read the field at offset 0, both silently"
type: bug
prio: 80
track: P
---

# q[k][i] with q: ^PChar was a number, and q[i][k].S read the field at offset 0, both silently

**Status: fixed 2026-12-25 (dupwt).** The second index takes its element type, address and record from what q[k] points to.
