---
summary: "f := SomeObject, f a procedural variable, compiled; the call ran into the object"
type: bug
prio: 70
track: P
---

# f := SomeObject, f a procedural variable, compiled; the call ran into the object

**Status: fixed 2026-12-27 (dupwt).** Objects, interfaces, records, text, floats and the other kind of procedural
value are refused, for parameters too.
