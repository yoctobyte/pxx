---
summary: "procedure P(const s: string = CC) with const CC = 'text' was refused: not a constant"
type: bug
prio: 50
track: P
---

# A named constant as a string parameter's default

**Status: fixed 2026-12-25 (dupwt).** Only one string literal was accepted as
the default of a string or PChar parameter. Named string and character
constants, LineEnding, and `+` between them are accepted now, in every kind of
parameter list. Typed constants are refused, as in fpc.
