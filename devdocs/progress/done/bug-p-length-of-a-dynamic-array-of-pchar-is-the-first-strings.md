---
summary: "Length(d) for d: array of PChar was the length of d[0], silently"
type: bug
prio: 80
track: P
---

# Length(d) for d: array of PChar was the length of d[0], silently

**Status: fixed 2026-12-25 (dupwt).** The PChar test looked at the kind, which is the element kind.
