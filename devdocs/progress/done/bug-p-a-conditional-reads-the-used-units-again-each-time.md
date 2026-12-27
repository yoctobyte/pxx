---
summary: "{$if datatype<>single} in a unit compiled for minutes: each one read all used units again"
type: bug
prio: 35
track: P
---

# {$if datatype<>single} in a unit compiled for minutes: each one read all used units again

**Status: fixed 2026-12-27 (dupwt).** The unit matrix of fpc took 200 seconds, now 29. What is left: the conditionals of the unit scan all tokens for each name.
