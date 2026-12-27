---
summary: "Dict[2] := x with a read-only property Dict: property is read-only"
type: bug
prio: 65
track: P
---

# Dict[2] := x with a read-only property Dict: property is read-only

**Status: fixed 2026-12-27 (dupwt).** Reading the owner is what the statement does; PropIsWritten looks past the index.
