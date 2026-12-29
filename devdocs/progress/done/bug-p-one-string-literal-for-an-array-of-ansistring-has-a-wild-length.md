---
summary: "one string literal or ShortString for an `array of AnsiString` had a wild length"
type: bug
prio: 55
track: P
---

# one string literal or ShortString for an `array of AnsiString` had a wild length

**Status: done 2026-12-29 (dupwt).** The pointer to its characters was taken for the array. It is an array of one now, as a string variable is; fpc refuses the literal. Track T run 50.
