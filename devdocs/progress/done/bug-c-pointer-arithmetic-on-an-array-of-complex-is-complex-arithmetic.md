---
summary: "`*(z + 1)` of an array of _Complex read the wrong value"
type: bug
prio: 55
track: C
---

# `*(z + 1)` of an array of _Complex read the wrong value

**Status: done 2026-12-29 (dupwt).** z + 1 was taken as arithmetic on a complex value.
