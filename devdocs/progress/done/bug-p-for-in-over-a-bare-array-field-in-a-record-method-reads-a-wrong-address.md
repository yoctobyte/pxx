---
summary: "for x in Field in a record method crashed or read nothing"
type: bug
prio: 85
track: P
---

# for x in Field in a record method crashed or read nothing

**Status: fixed 2026-12-25 (dupwt).** ParseForInFieldAST indexed through the address of Self. Removed: the bare
field is parsed as Self.Field is, which also gives sets and for var over
records.
