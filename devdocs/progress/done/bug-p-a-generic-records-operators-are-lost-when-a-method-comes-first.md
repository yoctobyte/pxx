---
summary: "a * b was refused on a generic record specialized above its method bodies"
type: bug
prio: 70
track: P
---

# a * b was refused on a generic record specialized above its method bodies

**Status: fixed 2026-12-25 (dupwt).** The read-ahead of the bodies did not know class operator headers.
