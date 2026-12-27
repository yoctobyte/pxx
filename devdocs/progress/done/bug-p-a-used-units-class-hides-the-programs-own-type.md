---
summary: "A program could not declare TList = array[0..3] of Integer beside `uses Classes`"
type: bug
prio: 60
track: P
---

# A program could not declare TList = array[0..3] of Integer beside `uses Classes`

**Status: fixed 2026-12-27 (dupwt).** A class of a used unit won over any type of another kind: a number, an enumeration, a pointer, a procedural type.
