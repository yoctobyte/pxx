---
summary: "A unit whose implementation uses a unit with the same names read and wrote the other unit's variables and constants"
type: bug
prio: 80
track: P
---

# A unit whose implementation uses a unit with the same names read and wrote the other unit's variables and constants

**Status: fixed 2026-12-27 (dupwt).** Symbols were found newest first, and the units of an implementation are loaded after the interface. With `uses a, b` where a uses b, the names of a won too. Overloads that fit equally well came from the unit loaded first. All now follow the uses clause, as types and plain routines did.
