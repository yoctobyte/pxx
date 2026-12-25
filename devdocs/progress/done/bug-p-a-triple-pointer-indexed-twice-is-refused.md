---
summary: "e[0][1]^ with e a pointer to pointers to pointers was refused or read through the wrong pointer"
type: bug
prio: 80
track: P
---

# e[0][1]^ with e a pointer to pointers to pointers was refused or read through the wrong pointer

**Status: fixed 2026-12-25 (dupwt).** ResolveDerefShapeAt takes a level for an index on a pointer that is itself an expression.
