---
summary: "unknown type: specialize, after a class whose first member is a method"
type: bug
prio: 75
track: P
---

# unknown type: specialize, after a class whose first member is a method

**Status: fixed 2026-12-25 (dupwt).** `= class procedure P` read as the modifier `class procedure`, so the scan of
names missed the class's end. Behind a `=` the word opens a type.
