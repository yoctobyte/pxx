---
summary: "A program with `type Integer = Byte` changes a unit generic body"
type: bug
prio: 25
track: P
---

Type names in the body of a unit generic are looked up in the scope that specializes it. Variables, constants and routines are not (fixed 2026-12-27).
