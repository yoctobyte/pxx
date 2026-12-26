---
summary: "P(MkHand), a function returning an array of records as an argument, crashed"
type: bug
prio: 75
track: P
---

# P(MkHand), a function returning an array of records as an argument, crashed

**Status: fixed 2026-12-25 (dupwt).** The call answers the address of the array; typed as a record it was loaded from.
