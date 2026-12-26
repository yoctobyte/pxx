---
summary: "A method of a nested class could not name an alias declared in the outer class"
type: bug
prio: 55
track: P
---

# A method of a nested class could not name an alias declared in the outer class

**Status: fixed 2026-12-25 (dupwt).** AliasOwnsThroughOuter walks the enclosing classes and their ancestors.
