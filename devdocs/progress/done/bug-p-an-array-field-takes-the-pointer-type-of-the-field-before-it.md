---
summary: "TC = class L: PA; D: TD; end, TD = array of PR: c.D[1].A was refused, the elements of D had the type PA"
type: bug
prio: 55
track: P
---

# TC = class L: PA; D: TD; end, TD = array of PR: c.D[1].A was refused, the elements of D had the type PA

**Status: fixed 2026-12-25 (dupwt).** LoadPointeeFromArrType did not load the alias.
