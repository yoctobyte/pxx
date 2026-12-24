---
summary: "three generic shapes were refused: nested object types, a second `generic` in a section, a generic used in its own unit"
type: bug
prio: 60
track: P
---

# three generic shapes were refused: nested object types, a second `generic` in a section, a generic used in its own unit

**Status: fixed 2026-12-24 (dupwt).** Template capture did not count the `end` of a nested `object`, anchored hoisted
declarations between `generic` and the name after it, and read past
`implementation` when looking for the end of a type header.
