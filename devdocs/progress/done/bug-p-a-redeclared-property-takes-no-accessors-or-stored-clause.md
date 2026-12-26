---
summary: "property P write SetP; and property P stored False; of an inherited property were refused"
type: bug
prio: 50
track: P
---

# property P write SetP; and property P stored False; of an inherited property were refused

**Status: fixed 2026-12-25 (dupwt).** ReadAccessors runs for a redeclaration too; what it gives replaces the ancestors.
