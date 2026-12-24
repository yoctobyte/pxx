---
summary: "a guessed `uses math` hid a routine of a unit the program uses"
type: bug
prio: 60
track: P
---

# a guessed `uses math` hid a routine of a unit the program uses

**Status: fixed 2026-12-24 (dupwt).** A unit that calls Sqrt without `uses math` gets math from the compiler, and a
program using that unit then saw Math's Sum, Norm or Max instead of the unit's
own. A guessed math now gives way to any other visible routine
(AmbientMathYields).
