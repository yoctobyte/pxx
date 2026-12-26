---
summary: "A Char parameter with a literal default got a garbage character"
type: bug
prio: 75
track: P
---

# A Char parameter with a literal default got a garbage character

**Status: fixed 2026-12-25 (dupwt).** ParseParamDefaultValue evaluates a one character literal as an ordinal for Char and WideChar.
