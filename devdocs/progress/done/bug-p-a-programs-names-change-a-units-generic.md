---
summary: "A program with its own Copy, High, Abs, Default changed what the generic containers of a unit do"
type: bug
prio: 75
track: P
---

# A program with its own Copy, High, Abs, Default changed what the generic containers of a unit do

**Status: fixed 2026-12-27 (dupwt).** The body of a unit generic is compiled where it is specialized and saw the variables, constants and routines there. Types are not covered: bug-p-a-program-that-redefines-integer-changes-a-units-generic.
